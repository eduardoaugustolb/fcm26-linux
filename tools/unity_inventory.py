#!/usr/bin/env python3
"""Inventário reproduzível dos assets Unity e do subconjunto focado em UI.

Uso a partir da raiz do workspace:
    python3 tools/unity_inventory.py --root extracted --out analysis/ui

O script procura bundles/serialized files Unity por assinatura ou extensão,
carrega cada candidato com UnityPy e continua após falhas. Gera:
  - unity-index.json: índice global, contagens e objetos UI;
  - unity-index.md: resumo legível;
  - prefabs/*.json: dumps dos GameObject/MonoBehaviour que parecem telas.

Somente os arquivos gerados em ``--out`` são modificados.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any

import UnityPy

TRACKED_TYPES = {
    "Texture2D",
    "Sprite",
    "GameObject",
    "MonoBehaviour",
    "TextAsset",
    "Font",
    "AudioClip",
    "Material",
    "AnimationClip",
}

UI_TERMS = (
    "menu", "screen", "panel", "button", "btn", "header", "footer", "tab",
    "nav", "home", "hub", "dashboard", "squad", "team", "player", "transfer",
    "market", "training", "tactic", "calendar", "fixture", "table",
    "standings", "league", "cup", "settings", "options", "profile", "club",
    "finances", "finance", "staff", "scout", "youth", "academy", "inbox",
    "message", "negotiation", "offer", "contract", "birthday", "injury",
    "morale", "energy", "background", "bg", "frame", "card", "list", "tile",
    "badge", "icon", "logo", "loader", "loading", "splash", "popup", "dialog",
    "modal", "tooltip", "tutorial",
)

SCREEN_PATTERNS = (
    "mainmenu", "main_menu", "main-menu", "home", "squad", "transfer",
    "training", "tactic", "calendar", "standings", "settings", "match",
    "club", "youth", "scout", "staff",
)

CANDIDATE_EXTENSIONS = {
    ".bundle", ".assets", ".ress", ".resource", ".unity3d", ".unityweb",
    ".ab", ".unitybundle",
}
UNITY_HEADERS = (b"UnityFS\x00", b"UnityRaw\x00", b"UnityWeb\x00")
SCRIPT_NAME = "tools/unity_inventory.py"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default="extracted", help="diretório Unity a varrer")
    parser.add_argument("--out", default="analysis/ui", help="diretório de saída")
    return parser.parse_args()


def workspace_root() -> Path:
    return Path(__file__).resolve().parent.parent


def relative_path(path: Path, root: Path) -> str:
    try:
        return path.resolve().relative_to(root).as_posix()
    except ValueError:
        return path.resolve().as_posix()


def is_candidate(path: Path) -> bool:
    if path.suffix.lower() in CANDIDATE_EXTENSIONS:
        return True
    try:
        with path.open("rb") as handle:
            return handle.read(16).startswith(UNITY_HEADERS)
    except OSError:
        return False


def find_candidates(root: Path) -> list[Path]:
    return sorted(
        path for path in root.rglob("*")
        if path.is_file() and is_candidate(path)
    )


def ui_matches(*values: str) -> bool:
    haystack = " ".join(value or "" for value in values).casefold()
    return any(term in haystack for term in UI_TERMS)


def looks_like_screen(name: str) -> bool:
    normalized = re.sub(r"[^a-z0-9]+", "", name.casefold())
    return any(pattern.replace("_", "").replace("-", "") in normalized for pattern in SCREEN_PATTERNS)


def safe_filename(name: str, path_id: int, used: set[str]) -> str:
    base = re.sub(r"[^A-Za-z0-9._-]+", "_", name).strip("._") or f"unnamed_{path_id}"
    candidate = f"{base}.json"
    if candidate not in used:
        used.add(candidate)
        return candidate
    candidate = f"{base}__{path_id}.json"
    suffix = 2
    while candidate in used:
        candidate = f"{base}__{path_id}_{suffix}.json"
        suffix += 1
    used.add(candidate)
    return candidate


def read_mono_behaviour_fallback(
    reader: Any, script_index: dict[tuple[str, int], str]
) -> tuple[str | None, str | None, int | None]:
    """Extrai m_Name e m_Script de MonoBehaviour sem typetree.

    Layout base: PPtr<GameObject> (12), m_Enabled + padding (4),
    PPtr<MonoScript> (12), string m_Name. O pointer usa file_id int32 e
    path_id int64. O file_id pode apontar para um assets file externo, como
    globalgamemanagers.assets, onde ficam os MonoScript.
    """
    try:
        raw = reader.get_raw_data()
    except Exception:
        return None, None, None
    if len(raw) < 32:
        return None, None, None

    script_file_id = struct.unpack_from("<i", raw, 16)[0]
    script_path_id = struct.unpack_from("<q", raw, 20)[0]
    script_name = None
    try:
        assets_file = reader.assets_file
        if script_file_id == 0:
            target_name = assets_file.name
        else:
            target_name = assets_file.externals[script_file_id - 1].path
        script_name = script_index.get((target_name, script_path_id))
    except Exception:
        pass

    name = None
    try:
        name_length = struct.unpack_from("<i", raw, 28)[0]
        if 0 <= name_length <= len(raw) - 32:
            name_bytes = raw[32:32 + name_length]
            if name_length == 0 or b"\x00" not in name_bytes:
                name = name_bytes.decode("utf-8", errors="replace") or None
    except (struct.error, UnicodeError):
        pass
    return name, script_name, script_file_id


def object_name(reader: Any, script_index: dict[tuple[str, int], str]) -> tuple[str, dict[str, Any]]:
    extra: dict[str, Any] = {}
    type_name = reader.type.name
    if type_name == "MonoBehaviour":
        name, script_name, script_file_id = read_mono_behaviour_fallback(reader, script_index)
        extra["script"] = script_name
        extra["script_file_id"] = script_file_id
        if not name:
            try:
                data = reader.read()
                name = getattr(data, "m_Name", None)
            except Exception:
                pass
        return name or "unnamed", extra

    try:
        data = reader.read()
        name = getattr(data, "m_Name", None)
        if name is None and type_name == "Sprite":
            name = getattr(data, "m_Name", None)
        return name or "unnamed", extra
    except Exception as exc:
        extra["read_error"] = f"{type(exc).__name__}: {exc}"
        return "unnamed", extra


def pointer_object(pointer: Any, assets_file: Any) -> Any:
    path_id = getattr(pointer, "path_id", None)
    if path_id is None:
        return None
    try:
        return assets_file.objects.get(path_id)
    except Exception:
        return None


def component_info(component_pointer: Any, script_index: dict[tuple[str, int], str]) -> dict[str, Any]:
    component_reader = component_pointer
    if hasattr(component_pointer, "deref"):
        try:
            component_reader = component_pointer.deref()
        except Exception:
            component_reader = component_pointer
    info: dict[str, Any] = {
        "type": component_reader.type.name,
        "path_id": component_reader.path_id,
    }
    if component_reader.type.name == "MonoBehaviour":
        _, script_name, script_file_id = read_mono_behaviour_fallback(component_reader, script_index)
        info["script"] = script_name
        info["script_file_id"] = script_file_id
    else:
        try:
            data = component_reader.read()
            info["name"] = getattr(data, "m_Name", None)
        except Exception:
            pass
    return info


def game_object_children(reader: Any) -> list[dict[str, Any]]:
    try:
        data = reader.read()
    except Exception:
        return []
    children: list[dict[str, Any]] = []
    for component in getattr(data, "m_Component", []) or []:
        component_reader = getattr(component, "component", None)
        if component_reader is None or component_reader.type.name not in {"Transform", "RectTransform"}:
            continue
        try:
            transform = component_reader.read()
            for child_pointer in getattr(transform, "m_Children", []) or []:
                child_transform = pointer_object(child_pointer, reader.assets_file)
                if child_transform is None:
                    continue
                transform_data = child_transform.read()
                go_pointer = getattr(transform_data, "m_GameObject", None)
                go_reader = pointer_object(go_pointer, reader.assets_file)
                child_name = "unnamed"
                child_path_id = None
                if go_reader is not None:
                    child_path_id = go_reader.path_id
                    try:
                        child_name = getattr(go_reader.read(), "m_Name", None) or "unnamed"
                    except Exception:
                        pass
                children.append({
                    "path_id": child_path_id,
                    "name": child_name,
                    "transform_path_id": child_transform.path_id,
                })
        except Exception:
            continue
    return children


def owning_game_object(reader: Any) -> tuple[int | None, str | None]:
    if reader.type.name == "GameObject":
        return None, None
    try:
        raw = reader.get_raw_data()
        if len(raw) < 12:
            return None, None
        game_file_id = struct.unpack_from("<i", raw, 0)[0]
        game_path_id = struct.unpack_from("<q", raw, 4)[0]
        if game_file_id == 0:
            go_reader = reader.assets_file.objects.get(game_path_id)
        else:
            return game_path_id, None
        if go_reader is None or go_reader.type.name != "GameObject":
            return game_path_id, None
        return game_path_id, getattr(go_reader.read(), "m_Name", None)
    except Exception:
        return None, None


def bundle_error(exc: BaseException) -> str:
    return f"{type(exc).__name__}: {exc}"


def build_script_index(candidates: list[Path]) -> dict[tuple[str, int], str]:
    """Indexa MonoScript por (assets file, path_id) para resolver externos."""
    script_index: dict[tuple[str, int], str] = {}
    script_files = [
        path for path in candidates
        if path.name.lower() in {"data.unity3d", "globalgamemanagers.assets"}
    ]
    for path in script_files:
        try:
            env = UnityPy.load(str(path))
        except Exception:
            continue
        for reader in env.objects:
            if reader.type.name != "MonoScript":
                continue
            try:
                data = reader.read()
                name = getattr(data, "m_Name", None) or getattr(data, "m_ClassName", None)
                if name:
                    script_index[(reader.assets_file.name, reader.path_id)] = name
            except Exception:
                continue
    return script_index


def analyse_bundle(
    path: Path, root: Path, script_index: dict[tuple[str, int], str]
) -> tuple[dict[str, Any], list[dict[str, Any]]]:
    bundle_rel = relative_path(path, root)
    bundle: dict[str, Any] = {
        "path": bundle_rel,
        "size": path.stat().st_size,
        "load": "ok",
        "error": None,
        "objects": [],
    }
    screens: list[dict[str, Any]] = []
    try:
        env = UnityPy.load(str(path))
        for reader in env.objects:
            type_name = reader.type.name
            if type_name not in TRACKED_TYPES:
                continue
            name, extra = object_name(reader, script_index)
            container = getattr(reader, "container", None)
            assets_file_name = getattr(reader.assets_file, "name", None)
            extra["container"] = container
            extra["assets_file"] = assets_file_name
            item = {
                "type": type_name,
                "name": name,
                "path_id": reader.path_id,
                "extra": extra,
            }
            bundle["objects"].append(item)
            if ui_matches(name, container, assets_file_name):
                screens.append(item)
    except Exception as exc:
        bundle["load"] = "error"
        bundle["error"] = bundle_error(exc)
    return bundle, screens


def screen_dump(
    reader: Any, bundle_rel: str, script_index: dict[tuple[str, int], str]
) -> dict[str, Any]:
    name, extra = object_name(reader, script_index)
    components: list[dict[str, Any]] = []
    children: list[dict[str, Any]] = []
    owner_path_id, owner_name = owning_game_object(reader)
    if reader.type.name == "GameObject":
        try:
            data = reader.read()
            for component in getattr(data, "m_Component", []) or []:
                component_reader = getattr(component, "component", None)
                if component_reader is not None:
                    components.append(component_info(component_reader, script_index))
        except Exception as exc:
            extra["read_error"] = bundle_error(exc)
        children = game_object_children(reader)
    elif reader.type.name == "MonoBehaviour":
        owner_path_id, owner_name = owning_game_object(reader)
    return {
        "name": name,
        "path_id": reader.path_id,
        "bundle": bundle_rel,
        "type": reader.type.name,
        "components": components,
        "children": children,
        "owning_game_object": {
            "path_id": owner_path_id,
            "name": owner_name,
        },
        "extra": extra,
    }


def collect_screens(
    path: Path,
    root: Path,
    used_names: set[str],
    script_index: dict[tuple[str, int], str],
) -> list[dict[str, Any]]:
    bundle_rel = relative_path(path, root)
    results: list[dict[str, Any]] = []
    try:
        env = UnityPy.load(str(path))
        for reader in env.objects:
            if reader.type.name not in {"GameObject", "MonoBehaviour"}:
                continue
            name, _ = object_name(reader, script_index)
            if not looks_like_screen(name):
                continue
            dump = screen_dump(reader, bundle_rel, script_index)
            filename = safe_filename(name, reader.path_id, used_names)
            results.append({**dump, "output": f"prefabs/{filename}"})
    except Exception:
        return results
    return results


def write_json(path: Path, data: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def build_markdown(
    bundles: list[dict[str, Any]],
    ui_objects: list[dict[str, Any]],
    type_counts: Counter[str],
    screen_candidates: list[dict[str, Any]],
) -> str:
    failed = sum(1 for bundle in bundles if bundle["load"] == "error")
    lines = [
        "# Inventário global de assets Unity",
        "",
        f"- Bundles/candidatos analisados: **{len(bundles)}**",
        f"- Falhas de carga: **{failed}**",
        f"- Objetos UI: **{len(ui_objects)}**",
        "",
        "## Contagem de objetos UI por tipo",
        "",
        "| Tipo | Quantidade |",
        "|---|---:|",
    ]
    for type_name, count in sorted(type_counts.items(), key=lambda item: (-item[1], item[0])):
        lines.append(f"| {type_name} | {count} |")

    by_bundle: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for item in ui_objects:
        by_bundle[item["bundle"]].append(item)

    lines.extend(["", "## Assets de UI por bundle", ""])
    if not by_bundle:
        lines.append("Nenhum objeto UI identificado.")
    for bundle in bundles:
        items = by_bundle.get(bundle["path"], [])
        if not items:
            continue
        items.sort(key=lambda item: (item["type"], item["name"].casefold(), item["path_id"]))
        lines.extend([
            f"### `{bundle['path']}` ({len(items)} objetos UI; top 100)",
            "",
            "| Tipo | Nome | Path ID |",
            "|---|---|---:|",
        ])
        for item in items[:100]:
            name = str(item["name"]).replace("|", "\\|")
            lines.append(f"| {item['type']} | {name} | {item['path_id']} |")
        if len(items) > 100:
            lines.append(f"\n_Exibidos 100 de {len(items)} objetos UI deste bundle._")
        lines.append("")

    lines.extend(["## Candidatos a tela", "", "| Nome | Tipo | Bundle | Path ID | Dump |", "|---|---|---|---:|---|"])
    ranked = sorted(screen_candidates, key=lambda item: (item["name"].casefold(), item["bundle"], item["path_id"]))
    for item in ranked:
        name = str(item["name"]).replace("|", "\\|")
        lines.append(
            f"| {name} | {item['type']} | `{item['bundle']}` | {item['path_id']} | `{item['output']}` |"
        )
    lines.append("")
    return "\n".join(lines)


def main() -> int:
    args = parse_args()
    workspace = workspace_root()
    root = Path(args.root)
    if not root.is_absolute():
        root = (Path.cwd() / root).resolve()
    out = Path(args.out)
    if not out.is_absolute():
        out = (Path.cwd() / out).resolve()
    if not root.is_dir():
        print(f"ERRO: diretório raiz inexistente: {root}", file=sys.stderr)
        return 2

    candidates = find_candidates(root)
    script_index = build_script_index(candidates)
    print(f"Catálogo MonoScript: {len(script_index)} scripts", flush=True)
    bundles: list[dict[str, Any]] = []
    ui_objects: list[dict[str, Any]] = []
    type_counts: Counter[str] = Counter()
    screen_candidates: list[dict[str, Any]] = []
    used_names: set[str] = set()
    prefab_dir = out / "prefabs"
    prefab_dir.mkdir(parents=True, exist_ok=True)
    for stale in prefab_dir.glob("*.json"):
        stale.unlink()

    for index, path in enumerate(candidates, 1):
        bundle, bundle_ui = analyse_bundle(path, workspace, script_index)
        bundles.append(bundle)
        for item in bundle_ui:
            flat = {
                "bundle": bundle["path"],
                "type": item["type"],
                "name": item["name"],
                "path_id": item["path_id"],
                "extra": item["extra"],
            }
            ui_objects.append(flat)
            type_counts[item["type"]] += 1
        for screen in collect_screens(path, workspace, used_names, script_index):
            write_json(prefab_dir / Path(screen["output"]).name, screen)
            screen_candidates.append(screen)
        print(
            f"[{index}/{len(candidates)}] {bundle['path']}: "
            f"{bundle['load']} ({len(bundle['objects'])} objects, {len(bundle_ui)} UI)",
            flush=True,
        )

    index_data = {
        "generated_by": SCRIPT_NAME,
        "bundles": bundles,
        "ui_objects": ui_objects,
    }
    write_json(out / "unity-index.json", index_data)
    markdown = build_markdown(bundles, ui_objects, type_counts, screen_candidates)
    (out / "unity-index.md").write_text(markdown, encoding="utf-8")

    failed = sum(1 for bundle in bundles if bundle["load"] == "error")
    print(f"Concluído: {len(bundles)} bundles, {failed} falhas, {len(ui_objects)} objetos UI.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
