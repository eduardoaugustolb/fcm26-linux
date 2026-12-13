#!/usr/bin/env python3
"""Rebind AssetRipper scenes from the extracted UnityEngine.UI plugin to the
Unity 6 ``com.unity.ugui`` package.

AssetRipper exports uGUI components against the game's bundled
``UnityEngine.UI.dll`` (one shared GUID, class encoded in ``fileID``). That old
plugin assembly loads in the Unity 6000 player, but its ``Graphic`` types never
register with the engine ``Canvas`` (``Graphic.canvas == null`` for every
component), so HUD/UI draws nothing. The package scripts use ``fileID: 11500000``
with a per-class GUID. This tool rewrites every plugin reference to the package
reference for the same class. The fileID->class mapping was obtained by
serializing each class from both assemblies in Unity 6000.0.63f1.
"""

from __future__ import annotations

import argparse
import json
import re
from pathlib import Path
import sys

PLUGIN_GUID = "d3e719b59ab71ba3f6b398058c866280"

# plugin fileID -> com.unity.ugui 2.0.0 script GUID (Unity 6000.0.63f1)
CLASS_GUIDS: dict[int, tuple[str, str]] = {
    -765806418: ("Image", "fe87c0e1cc204ed48ad3b37840f39efc"),
    708705254: ("Text", "5f7201a12d95ffc409449d95f23cf332"),
    -98529514: ("RawImage", "1344c3c82d62a2a41a3576d8abb8e3ea"),
    1392445389: ("Button", "4e29b1a8efbd4b44bb3f3716e73f07ff"),
    -113659843: ("Slider", "67db9e8f0e2ae9c40bc1e2b64352a6b4"),
    2109663825: ("Toggle", "9085046f02f69544eb97fd06b6048fe2"),
    -2061169968: ("Scrollbar", "2a4db7a114972834c8e4117be1d82ba3"),
    1367256648: ("ScrollRect", "1aa08ab6e0800fa44ae55d278d1423e3"),
    -1200242548: ("Mask", "31a19414c41e5ae4aae2af33fee712f6"),
    -146154839: ("RectMask2D", "3312d7739989d2b4e91e6319e9a96d76"),
    1980459831: ("CanvasScaler", "0cd44c1031e13a943bb63640046fad76"),
    1301386320: ("GraphicRaycaster", "dc42784cf147c0c48a680349fa168899"),
    -405508275: ("HorizontalLayoutGroup", "30649d3a9faa99c48a7b1166b86bf2a0"),
    1297475563: ("VerticalLayoutGroup", "59f8146938fff824cb5fd77236b75775"),
    -2095666955: ("GridLayoutGroup", "8a8695521f0d02e499659fee002a26c2"),
    1741964061: ("ContentSizeFitter", "3245ec927659c4140ac4f8d17403cc18"),
    -1254083943: ("AspectRatioFitter", "86710e43de46f6f4bac7c8e50813a599"),
    -900027084: ("Outline", "e19747de3f5aca642ab2be37e372fb86"),
    1573420865: ("Shadow", "cfabb0440166ab443bba8876756fdfa9"),
    1679637790: ("LayoutElement", "306cc8c2b49d7114eaa3623786fc2126"),
    -1184210157: ("ToggleGroup", "2fafe2cfe61f6974895a912c3755e8f1"),
    853051423: ("Dropdown", "0d0b652f32a2cc243917e4028fa0f046"),
    575553740: ("InputField", "d199490a83bb2b844b9695cbf13b01ef"),
    -619905303: ("EventSystem", "76c392e42b5098c458856cdf6ecaaaa1"),
    1077351063: ("StandaloneInputModule", "4f231c4fb786f3946a6b90b886c48677"),
    -1862395651: ("EventTrigger", "d0b148fe25e99eb48b9724523833bab1"),
}

REF_RE = re.compile(r"\{fileID:\s*(-?\d+),\s*guid:\s*(" + PLUGIN_GUID + r")([,}])")


def iter_yaml_files(assets: Path):
    yield from sorted(assets.rglob("*.unity"))
    yield from sorted(assets.rglob("*.prefab"))


def scan(assets: Path) -> dict:
    refs: dict[int, int] = {}
    files = 0
    for path in iter_yaml_files(assets):
        text = path.read_text(encoding="utf-8", errors="replace")
        found = REF_RE.findall(text)
        if found:
            files += 1
            for file_id, _guid, _sep in found:
                refs[int(file_id)] = refs.get(int(file_id), 0) + 1
    unknown = sorted(set(refs) - set(CLASS_GUIDS))
    return {"files": files, "refs": refs, "unknown_file_ids": unknown}


def apply_rebind(assets: Path) -> dict:
    report = scan(assets)
    if report["unknown_file_ids"]:
        return {**report, "rewritten": 0, "error": "unknown plugin fileIDs: "
                + ", ".join(str(i) for i in report["unknown_file_ids"])}

    def repl(match: re.Match) -> str:
        _cls, guid = CLASS_GUIDS[int(match.group(1))]
        return "{fileID: 11500000, guid: " + guid + match.group(3)

    rewritten = 0
    for path in iter_yaml_files(assets):
        text = path.read_text(encoding="utf-8", errors="replace")
        new_text, count = REF_RE.subn(repl, text)
        if count:
            path.write_text(new_text, encoding="utf-8")
            rewritten += count
    return {**report, "rewritten": rewritten}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="Unity project root (contains Assets/)")
    parser.add_argument("--apply", action="store_true", help="rewrite scene/prefab YAML")
    parser.add_argument("--verify", action="store_true", help="only report remaining plugin refs")
    parser.add_argument("--json-out", type=Path)
    args = parser.parse_args(argv)

    root = args.project
    if not (root / "Assets").is_dir():
        root = root / "ExportedProject"
    if not (root / "Assets").is_dir():
        print(f"Unity project Assets/ not found under {args.project}", file=sys.stderr)
        return 2

    assets = root / "Assets"
    if args.verify:
        report = scan(assets)
        remaining = sum(report["refs"].values())
        out = {"project": str(root), "remaining_refs": remaining,
               "unknown_file_ids": report["unknown_file_ids"]}
        code = 1 if remaining or out["unknown_file_ids"] else 0
    elif args.apply:
        out = apply_rebind(assets)
        out["project"] = str(root)
        code = 1 if "error" in out else 0
    else:
        report = scan(assets)
        out = {"project": str(root), "dry_run": True, "refs": sum(report["refs"].values()),
               "unknown_file_ids": report["unknown_file_ids"]}
        code = 1 if out["unknown_file_ids"] else 0

    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(out, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps(out, indent=2, sort_keys=True))
    return code


if __name__ == "__main__":
    sys.exit(main())
