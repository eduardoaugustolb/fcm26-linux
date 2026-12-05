#!/usr/bin/env python3
"""Reconstrói a hierarquia/geometria da UI original do FCM26 a partir dos
bundles Unity em claro (sem cifra).

Uso:
    python3 tools/unity_ui_dump.py [--out analysis/ui-layout]

Saídas:
    <out>/UI_Manager.json         hierarquia da cena de boot/login
    <out>/datapack/levelN.json    hierarquia de cada cena do datapack
    <out>/datapack/index.json     índice por cena
"""

import argparse
import glob
import json
import os
from collections import defaultdict

import UnityPy

UI_HINTS = ("screen", "panel", "canvas", "popup", "menu", "hud", "window")


def dump_scene(path, out_file):
    env = UnityPy.load(path)
    game_objects = {}
    transforms = {}
    for obj in env.objects:
        try:
            if obj.type.name == "GameObject":
                game_objects[obj.path_id] = obj.read()
            elif obj.type.name in ("Transform", "RectTransform"):
                transforms[obj.path_id] = obj.read()
        except Exception:
            continue

    children = defaultdict(list)
    for pid, transform in transforms.items():
        for child in transform.m_Children:
            children[pid].append(child.path_id)

    def walk(transform_id, prefix, out, depth=0):
        transform = transforms.get(transform_id)
        if not transform:
            return
        game_object = game_objects.get(transform.m_GameObject.path_id)
        name = game_object.m_Name if game_object else "?"
        entry = {"name": name, "path": prefix + "/" + name, "depth": depth}
        if hasattr(transform, "m_SizeDelta"):
            size = transform.m_SizeDelta
            pos = transform.m_AnchoredPosition
            entry["rect"] = {"x": pos.x, "y": pos.y, "w": size.x, "h": size.y}
            entry["anchorMin"] = [transform.m_AnchorMin.x, transform.m_AnchorMin.y]
            entry["anchorMax"] = [transform.m_AnchorMax.x, transform.m_AnchorMax.y]
        out.append(entry)
        for child in children.get(transform_id, []):
            walk(child, entry["path"], out, depth + 1)

    roots = [pid for pid, t in transforms.items() if t.m_Father.path_id == 0]
    elements = []
    for root in roots:
        walk(root, "", elements)
    json.dump(elements, open(out_file, "w"), ensure_ascii=False, indent=1)
    return elements


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="analysis/ui-layout")
    args = parser.parse_args()

    os.makedirs(args.out, exist_ok=True)
    index = []

    boot = "extracted/base-data/assets/bin/Data/data.unity3d"
    if os.path.exists(boot):
        elements = dump_scene(boot, os.path.join(args.out, "UI_Manager.json"))
        index.append({"file": boot, "elements": len(elements)})

    pack_dir = os.path.join(args.out, "datapack")
    os.makedirs(pack_dir, exist_ok=True)
    for path in sorted(glob.glob("extracted/rebuilt-datapack/level*")):
        if path.endswith(".resS"):
            continue
        try:
            elements = dump_scene(path, os.path.join(pack_dir, os.path.basename(path) + ".json"))
        except Exception as exc:
            print("ERR", path, type(exc).__name__, str(exc)[:80])
            continue
        tops = sorted({e["path"].split("/")[1] for e in elements if e["depth"] == 1})
        ui_trees = sum(1 for e in elements if any(h in e["name"].lower() for h in UI_HINTS))
        index.append({"file": path, "elements": len(elements), "ui_trees": ui_trees, "tops": tops[:60]})
        print(os.path.basename(path), len(elements), ui_trees, tops[:6])

    json.dump(index, open(os.path.join(pack_dir, "index.json"), "w"), indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
