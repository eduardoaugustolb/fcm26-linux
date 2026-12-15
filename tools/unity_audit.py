#!/usr/bin/env python3
"""Audit an AssetRipper-exported Unity project for scenes, scripts, plugins, and shaders."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys

if __package__:
    from .rebind_ugui_scripts import CLASS_GUIDS, PLUGIN_GUID
else:
    from rebind_ugui_scripts import CLASS_GUIDS, PLUGIN_GUID

CORE_FCM_SCENES = (
    "FCM - StartUp",
    "FCM - User Creation",
    "FCM - Game Hub",
    "FCM - Stadium",
    "FCM - Match Day",
    "Editor&Comps",
    "Restart",
    "Loading",
)

MOBILE_ONLINE_TOKENS = (
    "playfab",
    "purchasing",
    "unity.services",
    "adaptiveperformance",
    "androidjni",
    "notifications",
    "nativeshare",
    "gpgs",
    "udp",
    "adjust",
    "pairip",
    "analytics",
    "gamecenter",
)

GUID_RE = re.compile(r"guid:\s*([0-9a-fA-F]{32})")
SCRIPT_REF_RE = re.compile(r"m_Script:\s*\{([^}]*)\}")
FILE_ID_RE = re.compile(r"fileID:\s*(-?\d+)")
SCENE_PATH_RE = re.compile(r"^\s*-\s*enabled:\s*\d+\s*$|^\s*path:\s*(.+?)\s*$")

# (fileID, guid) pairs for EventSystem and StandaloneInputModule. AssetRipper
# exports both package scripts under one shared stub guid, distinguished only
# by fileID; an Editor-imported project carries the real com.unity.ugui GUIDs.
EVENT_SYSTEM_SCRIPTS = {
    (-619905303, PLUGIN_GUID),
    (11500000, CLASS_GUIDS[-619905303][1]),
}
INPUT_MODULE_SCRIPTS = {
    (1077351063, PLUGIN_GUID),
    (11500000, CLASS_GUIDS[1077351063][1]),
}
# Transitional scenes with no interactive elements (loading spinner shown
# while input is locked, reboot stub). Scenes without any Canvas component
# (the pure-3D STD_* stadium setups) are exempt by the same evidence rule.
INPUT_AUDIT_EXEMPT_SCENES = {"Loading", "Restart"}
EVENT_SYSTEM_GO_RE = re.compile(r"m_Name: Event ?System\s*$", re.M)
SCRIPT_PAIR_RE = re.compile(r"m_Script: \{fileID: (-?\d+), guid: ([0-9a-fA-F]{32})")


def resolve_project_root(path: Path) -> Path:
    if (path / "Assets").is_dir():
        return path
    nested = path / "ExportedProject"
    if (nested / "Assets").is_dir():
        return nested
    raise FileNotFoundError(f"Unity project Assets/ not found under {path}")


def classify_component(name: str) -> str:
    lower = name.lower()
    if lower in ("assembly-csharp", "assembly-csharp-firstpass"):
        return "core_gameplay"
    if any(token in lower for token in MOBILE_ONLINE_TOKENS):
        return "mobile_online_stub"
    if lower.endswith((".aar", ".so", ".jar")):
        return "mobile_online_stub"
    return "reusable_packages"


def read_unity_version(root: Path) -> str:
    version_file = root / "ProjectSettings" / "ProjectVersion.txt"
    if not version_file.is_file():
        return "unknown"
    for line in version_file.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("m_EditorVersion:"):
            return line.split(":", 1)[1].strip()
    return "unknown"


def read_build_scenes(root: Path) -> list[str]:
    build_file = root / "ProjectSettings" / "EditorBuildSettings.asset"
    if not build_file.is_file():
        return []
    scenes = []
    for line in build_file.read_text(encoding="utf-8", errors="replace").splitlines():
        stripped = line.strip()
        if stripped.startswith("path:"):
            scenes.append(stripped.split(":", 1)[1].strip())
    return scenes


def index_scripts(scripts_dir: Path) -> tuple[dict[str, dict[str, str]], dict[str, int]]:
    by_guid: dict[str, dict[str, str]] = {}
    asm_counts: dict[str, int] = {}
    if not scripts_dir.is_dir():
        return by_guid, asm_counts
    for meta_path in sorted(scripts_dir.rglob("*.cs.meta")):
        match = GUID_RE.search(meta_path.read_text(encoding="utf-8", errors="replace"))
        if not match:
            continue
        rel = meta_path.relative_to(scripts_dir)
        cs_rel = Path(str(rel).removesuffix(".meta"))
        assembly = cs_rel.parts[0] if len(cs_rel.parts) > 1 else "(root)"
        asm_counts[assembly] = asm_counts.get(assembly, 0) + 1
        by_guid[match.group(1).lower()] = {
            "path": cs_rel.as_posix(),
            "assembly": assembly,
            "class_name": cs_rel.stem,
        }
    return by_guid, asm_counts


def scan_scene(scene_path: Path, scripts_by_guid: dict[str, dict[str, str]]) -> dict:
    mono_count = 0
    resolved = 0
    external_or_package = 0
    missing = 0
    csharp_scripts: set[str] = set()
    in_mono = False
    text = scene_path.read_text(encoding="utf-8", errors="replace")
    script_pairs = {(int(fid), guid.lower()) for fid, guid in SCRIPT_PAIR_RE.findall(text)}
    for line in text.splitlines():
        if line == "MonoBehaviour:":
            in_mono = True
            mono_count += 1
            continue
        if in_mono and line and not line[0].isspace() and not line.startswith("---"):
            in_mono = False
        if not in_mono:
            continue
        ref = SCRIPT_REF_RE.search(line)
        if not ref:
            continue
        in_mono = False
        body = ref.group(1)
        guid_m = GUID_RE.search(body)
        fid_m = FILE_ID_RE.search(body)
        fid = int(fid_m.group(1)) if fid_m else 0
        if guid_m:
            guid = guid_m.group(1).lower()
            if guid in scripts_by_guid:
                resolved += 1
                info = scripts_by_guid[guid]
                if info["assembly"] == "Assembly-CSharp":
                    csharp_scripts.add(info["class_name"])
            elif fid != 0 and not guid.endswith("0000000000000000"):
                external_or_package += 1
            else:
                missing += 1
        else:
            missing += 1
    return {
        "mono_behaviours": mono_count,
        "resolved_scripts": resolved,
        "external_or_package": external_or_package,
        "missing_scripts": missing,
        "assembly_csharp_scripts": sorted(csharp_scripts),
        "canvas_count": len(re.findall(r"(?m)^Canvas:$", text)),
        "event_system_objects": len(EVENT_SYSTEM_GO_RE.findall(text)),
        "has_event_system": bool(script_pairs & EVENT_SYSTEM_SCRIPTS),
        "has_input_module": bool(script_pairs & INPUT_MODULE_SCRIPTS),
    }


def inventory_dir(base: Path) -> list[str]:
    if not base.is_dir():
        return []
    return sorted(
        p.relative_to(base).as_posix()
        for p in base.rglob("*")
        if p.is_file() and not p.name.endswith(".meta")
    )


def audit_project(project_path: Path) -> dict:
    root = resolve_project_root(project_path)
    assets = root / "Assets"
    scripts_by_guid, asm_counts = index_scripts(assets / "Scripts")
    assemblies_grouped: dict[str, dict[str, int]] = {
        "core_gameplay": {},
        "mobile_online_stub": {},
        "reusable_packages": {},
    }
    for asm, count in sorted(asm_counts.items()):
        assemblies_grouped[classify_component(asm)][asm] = count

    plugins = inventory_dir(assets / "Plugins")
    plugins_grouped: dict[str, list[str]] = {
        "core_gameplay": [],
        "mobile_online_stub": [],
        "reusable_packages": [],
    }
    for plug in plugins:
        plugins_grouped[classify_component(plug)].append(plug)

    scenes_dir = assets / "Scenes"
    scene_files = sorted(scenes_dir.rglob("*.unity")) if scenes_dir.is_dir() else []
    core_scenes: dict[str, dict] = {}
    groups = {"ftm": 0, "stadium_setup": 0, "other": 0}
    totals = {"mono_behaviours": 0, "resolved_scripts": 0, "external_or_package": 0, "missing_scripts": 0}
    input_audit_ok: list[str] = []
    input_audit_missing: list[str] = []
    input_audit_exempt: list[str] = []
    for scene in scene_files:
        stats = scan_scene(scene, scripts_by_guid)
        for key in totals:
            totals[key] += stats[key]
        has_input = (
            stats["event_system_objects"] >= 1
            and stats["has_event_system"]
            and stats["has_input_module"]
        )
        if scene.stem in INPUT_AUDIT_EXEMPT_SCENES or stats["canvas_count"] == 0:
            input_audit_exempt.append(scene.stem)
        elif has_input:
            input_audit_ok.append(scene.stem)
        else:
            input_audit_missing.append(scene.stem)
        if scene.stem in CORE_FCM_SCENES:
            core_scenes[scene.stem] = {
                "path": scene.relative_to(assets).as_posix(),
                **stats,
            }
        elif scene.stem.startswith("FTM "):
            groups["ftm"] += 1
        elif "StadiumSetup" in scene.as_posix() or scene.stem.startswith("STD_"):
            groups["stadium_setup"] += 1
        else:
            groups["other"] += 1

    shaders = sorted(set(inventory_dir(assets / "Shader") + inventory_dir(assets / "Shaders")))
    streaming = inventory_dir(assets / "StreamingAssets")
    return {
        "project_root": str(root),
        "unity_version": read_unity_version(root),
        "build_settings_scene_count": len(read_build_scenes(root)),
        "exported_scene_count": len(scene_files),
        "scene_groups": groups,
        "totals": totals,
        "core_fcm_scenes": core_scenes,
        "input_audit": {
            "ok": sorted(input_audit_ok),
            "missing": sorted(input_audit_missing),
            "exempt": sorted(input_audit_exempt),
        },
        "script_count_total": len(scripts_by_guid),
        "script_assemblies": assemblies_grouped,
        "plugins": plugins_grouped,
        "shader_count": len(shaders),
        "shaders": shaders,
        "streaming_assets": streaming,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project_root", type=Path)
    parser.add_argument("--json-out", type=Path)
    args = parser.parse_args(argv)
    report = audit_project(args.project_root)
    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Unity: {report['unity_version']} | Scenes: {report['exported_scene_count']} | Scripts: {report['script_count_total']}")
    t = report["totals"]
    print(f"MonoBehaviours: {t['mono_behaviours']} | Resolved: {t['resolved_scripts']} | External: {t['external_or_package']} | Missing: {t['missing_scripts']}")
    print(f"Shaders: {report['shader_count']} | StreamingAssets: {len(report['streaming_assets'])}")
    for name in CORE_FCM_SCENES:
        if name in report["core_fcm_scenes"]:
            s = report["core_fcm_scenes"][name]
            print(f"  - {name}: {len(s['assembly_csharp_scripts'])} Assembly-CSharp scripts (missing={s['missing_scripts']})")
    ia = report["input_audit"]
    print(f"Input audit (EventSystem+module): ok={len(ia['ok'])} missing={len(ia['missing'])} exempt={len(ia['exempt'])}")
    for name in ia["missing"]:
        print(f"  - INPUT MISSING: {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
