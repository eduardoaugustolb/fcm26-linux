#!/usr/bin/env python3
"""Repair AssetRipper exports where extracted assets illegally reference scene objects.

Unity rejects an asset that points into a scene ("Do not use ReadObjectThreaded on
scene objects!"), and the repeated re-import becomes an import cycle. The original
game stored those components inline in the scene, so the repair re-inlines every
offending MonoBehaviour into the scene that owns the referenced object, rewires the
references and drops the now-orphaned extracted asset.
"""

from __future__ import annotations

import argparse
import json
import re
from dataclasses import dataclass, field
from pathlib import Path
import sys

GUID_RE = re.compile(r"\bguid:\s*([0-9a-fA-F]{32})")
PTR_RE = re.compile(r"\{fileID:\s*(-?\d+),\s*guid:\s*([0-9a-fA-F]{32})[^}]*\}")
BLOCK_RE = re.compile(r"(?m)^--- !u!(?P<type>\d+) &(?P<id>-?\d+)\s*$")
COMPONENT_RE = re.compile(r"(?m)^(?P<indent>[ \t]*)- component: \{fileID: (?P<id>-?\d+)\}")
MONOBEHAVIOUR_HEADER = "MonoBehaviour:\n"


@dataclass
class Cycle:
    asset_path: Path
    asset_guid: str
    scene_path: Path
    scene_guid: str
    target_file_ids: list[int] = field(default_factory=list)


@dataclass
class Item:
    cycle: Cycle
    new_file_id: int
    owner_game_object: int


def read_meta_guid(meta_path: Path) -> str | None:
    if not meta_path.is_file():
        return None
    match = GUID_RE.search(meta_path.read_text(encoding="utf-8", errors="replace"))
    return match.group(1).lower() if match else None


def scene_guids(assets: Path) -> dict[str, Path]:
    mapping: dict[str, Path] = {}
    for meta in assets.rglob("*.unity.meta"):
        guid = read_meta_guid(meta)
        if guid:
            mapping[guid] = Path(str(meta)[: -len(".meta")])
    return mapping


def asset_guid(asset_path: Path) -> str | None:
    return read_meta_guid(asset_path.with_name(asset_path.name + ".meta"))


def find_cycles(assets: Path) -> list[Cycle]:
    """Locate extracted assets holding a pointer into a scene."""
    scenes = scene_guids(assets)
    cycles: list[Cycle] = []
    for asset_path in sorted(assets.rglob("*.asset")):
        text = asset_path.read_text(encoding="utf-8", errors="replace")
        targets: dict[str, set[int]] = {}
        for match in PTR_RE.finditer(text):
            guid = match.group(2).lower()
            if guid in scenes:
                targets.setdefault(guid, set()).add(int(match.group(1)))
        if not targets:
            continue
        guid = asset_guid(asset_path)
        if not guid:
            continue
        for scene_guid, file_ids in targets.items():
            cycles.append(Cycle(asset_path, guid, scenes[scene_guid], scene_guid, sorted(file_ids)))
    return cycles


def block_spans(text: str) -> list[tuple[int, int, int, int]]:
    """Return (type, file_id, start, end) for every YAML document block."""
    matches = list(BLOCK_RE.finditer(text))
    spans = []
    for index, match in enumerate(matches):
        end = matches[index + 1].start() if index + 1 < len(matches) else len(text)
        spans.append((int(match.group("type")), int(match.group("id")), match.start(), end))
    return spans


def component_owners(text: str) -> dict[int, int]:
    """Map component file IDs to the GameObject file ID that lists them."""
    owners: dict[int, int] = {}
    for block_type, file_id, start, end in block_spans(text):
        if block_type != 1:
            continue
        for entry in COMPONENT_RE.finditer(text, start, end):
            owners[int(entry.group("id"))] = file_id
    return owners


def game_object_component_positions(text: str) -> dict[int, tuple[int, int]]:
    """Map GameObject file IDs to (insert position, indent) of their component list."""
    positions: dict[int, tuple[int, int]] = {}
    for block_type, file_id, start, end in block_spans(text):
        if block_type != 1:
            continue
        last = None
        for entry in COMPONENT_RE.finditer(text, start, end):
            last = entry
        if last is not None:
            positions[file_id] = (last.start(), len(last.group("indent")))
    return positions


def component_body(asset_text: str) -> str:
    """Return the YAML body of an extracted MonoBehaviour asset."""
    index = asset_text.find(MONOBEHAVIOUR_HEADER)
    if index < 0:
        raise ValueError("asset is not a MonoBehaviour document")
    return asset_text[index + len(MONOBEHAVIOUR_HEADER):]


def inline_body(body: str, owner_game_object: int, scene_guid: str) -> str:
    """Point the component at its GameObject and turn scene pointers into local ones."""
    body = re.sub(r"m_GameObject: \{fileID: \d+\}", f"m_GameObject: {{fileID: {owner_game_object}}}", body)
    return PTR_RE.sub(
        lambda match: f"{{fileID: {match.group(1)}}}" if match.group(2).lower() == scene_guid else match.group(0),
        body,
    )


def next_file_id(text: str, used: set[int]) -> int:
    candidate = max(used | {0}) + 1
    while candidate in used or candidate <= 0:
        candidate += 1
    return candidate


def plan_scene(scene_path: Path, cycles: list[Cycle]) -> tuple[str, list[Item]]:
    """Return the rewritten scene text and the items that were inlined."""
    text = scene_path.read_text(encoding="utf-8", errors="replace")
    used = {file_id for _, file_id, _, _ in block_spans(text)}
    owners = component_owners(text)
    positions = game_object_component_positions(text)
    items: list[Item] = []
    for cycle in cycles:
        owner = 0
        for target in cycle.target_file_ids:
            owner = owners.get(target, 0)
            if owner:
                break
        if not owner:
            owner = next((owners.get(t, 0) for t in cycle.target_file_ids), 0)
        if not owner:
            continue
        new_file_id = next_file_id(text, used)
        used.add(new_file_id)
        items.append(Item(cycle, new_file_id, owner))
    if not items:
        return text, []

    replacements: dict[int, int] = {}
    edits: list[tuple[int, int, str]] = []
    for item in items:
        replacements[item.cycle.asset_guid] = item.new_file_id

    for match in PTR_RE.finditer(text):
        guid = match.group(2).lower()
        if guid not in replacements:
            continue
        edits.append((match.start(), match.end(), f"{{fileID: {replacements[guid]}}}"))

    additions: dict[int, list[str]] = {}
    for item in items:
        additions.setdefault(item.owner_game_object, []).append(f"- component: {{fileID: {item.new_file_id}}}\n")
    for game_object, lines in additions.items():
        position = positions.get(game_object)
        if position is None:
            continue
        indent = " " * position[1]
        payload = "".join(f"{indent}{line}" for line in lines)
        edits.append((position[0], position[0], payload))

    blocks = []
    for item in items:
        body = inline_body(
            component_body(item.cycle.asset_path.read_text(encoding="utf-8", errors="replace")),
            item.owner_game_object,
            item.cycle.scene_guid,
        )
        blocks.append(f"--- !u!114 &{item.new_file_id}\n{MONOBEHAVIOUR_HEADER}{body}")
    if blocks:
        edits.append((len(text), len(text), "".join(blocks)))

    for start, end, payload in sorted(edits, key=lambda edit: edit[0], reverse=True):
        text = text[:start] + payload + text[end:]
    return text, items


def apply_fixes(project: Path, dry_run: bool = False) -> dict:
    assets = project / "Assets"
    cycles = find_cycles(assets)
    by_scene: dict[Path, list[Cycle]] = {}
    for cycle in cycles:
        by_scene.setdefault(cycle.scene_path, []).append(cycle)

    report = {
        "project": str(project),
        "dry_run": dry_run,
        "cycles_found": len(cycles),
        "scenes_touched": 0,
        "assets_inlined": 0,
        "assets_removed": 0,
        "skipped": [],
    }
    for scene_path, scene_cycles in sorted(by_scene.items()):
        text, items = plan_scene(scene_path, scene_cycles)
        report["scenes_touched"] += 1
        report["assets_inlined"] += len(items)
        inlined_guids = {item.cycle.asset_guid for item in items}
        for cycle in scene_cycles:
            if cycle.asset_guid not in inlined_guids:
                report["skipped"].append(str(cycle.asset_path))
        if dry_run:
            continue
        scene_path.write_text(text, encoding="utf-8")
        for item in items:
            cycle = item.cycle
            cycle.asset_path.unlink(missing_ok=True)
            cycle.asset_path.with_name(cycle.asset_path.name + ".meta").unlink(missing_ok=True)
            report["assets_removed"] += 1
    return report


def verify(project: Path) -> dict:
    assets = project / "Assets"
    cycles = find_cycles(assets)
    return {"project": str(project), "remaining_cycles": len(cycles),
            "sample": [str(cycle.asset_path) for cycle in cycles[:10]]}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="Unity project root (contains Assets/)")
    parser.add_argument("--apply", action="store_true", help="write the repaired scenes")
    parser.add_argument("--verify", action="store_true", help="only report remaining cycles")
    parser.add_argument("--json-out", type=Path)
    args = parser.parse_args(argv)

    root = args.project
    if not (root / "Assets").is_dir():
        root = root / "ExportedProject"
    if not (root / "Assets").is_dir():
        print(f"Unity project Assets/ not found under {args.project}", file=sys.stderr)
        return 2

    report = verify(root) if args.verify else apply_fixes(root, dry_run=not args.apply)
    print(json.dumps(report, indent=2))
    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if args.verify:
        return 1 if report["remaining_cycles"] else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
