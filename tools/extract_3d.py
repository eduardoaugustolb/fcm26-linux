#!/usr/bin/env python3
"""Extrai meshes 3D selecionados de datapack.unity3d para Wavefront .obj.

Uso:
    python3 tools/extract_3d.py [--out DIR] [--all]
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

try:
    import UnityPy
except ImportError:  # pragma: no cover
    sys.exit("UnityPy não instalado: pip install --user UnityPy")

ROOT = Path(__file__).resolve().parent.parent
BUNDLE = ROOT / "extracted/assets/assets/bin/Data/datapack.unity3d"

PREFIXES = (
    "Ball_NFlight_L",
    "Pitch",
    "STD_PremierLeagueHigher_Pitch",
    "STD_PremierLeagueHigher_Stadium",
    "YTU6_SmallStadium",
    "PRP_Goal_NonLeague",
    "_E_Head_0",
    "_F_Hair_0",
    "Beard_",
    "Baseball_Hat",
    "Glass_h",
    "_F_Body_Legs",
    "_F_Shoes",
    "_M_Trousers_Suit_",
    "_F_TracksuitTrousers",
    "_F_Shirt_Closed",
    "Top_1_Clothes",
    "Top_2_Clothes",
    "Top_3_Clothes",
    "Top_4_Clothes",
    "Top_5_Clothes",
    "Top_6_Clothes",
)


def want_mesh(name: str, export_all: bool) -> bool:
    if not name:
        return False
    if export_all:
        return True
    if name.endswith("b") and (name.startswith("_E_Head_") or name.startswith("Beard_")):
        return False
    return any(name == p or name.startswith(p) for p in PREFIXES)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "assets/extracted/meshes")
    parser.add_argument("--all", action="store_true", help="Exporta todos os 1629 meshes")
    args = parser.parse_args()

    if not BUNDLE.is_file():
        sys.exit(f"Bundle não encontrado: {BUNDLE}")

    args.out.mkdir(parents=True, exist_ok=True)
    env = UnityPy.load(str(BUNDLE))
    exported: dict[str, str] = {}
    for obj in env.objects:
        if obj.type.name != "Mesh":
            continue
        mesh = obj.read()
        name = getattr(mesh, "m_Name", "") or ""
        if not want_mesh(name, args.all) or name in exported:
            continue
        try:
            obj_text = mesh.export()
        except Exception:
            continue
        if not obj_text or "v " not in obj_text:
            continue
        safe = "".join(c if c.isalnum() or c in "._-" else "_" for c in name) + ".obj"
        (args.out / safe).write_text(obj_text, encoding="utf-8")
        exported[name] = safe

    (args.out / "index.json").write_text(
        json.dumps({"count": len(exported), "meshes": exported}, indent=2),
        encoding="utf-8",
    )
    print(f"[3d] Exportados {len(exported)} meshes para {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
