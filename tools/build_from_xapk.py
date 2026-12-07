#!/usr/bin/env python3
"""Pipeline reproduzivel para extrair um .xapk do FCM26 e compilar o binario Linux.

Uso:
    python3 tools/build_from_xapk.py --xapk com.goplaygames.fcm26-1.1.7.xapk
"""

from __future__ import annotations

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent.parent


def extract_xapk(xapk_path: Path, force: bool = False) -> None:
    if not xapk_path.is_file():
        raise FileNotFoundError(f"XAPK nao encontrado: {xapk_path}")

    datasets_dir = ROOT / "extracted" / "datasets" / "assets"
    base_data = ROOT / "extracted" / "base-data" / "assets" / "bin" / "Data" / "data.unity3d"
    pack_data = ROOT / "extracted" / "assets" / "assets" / "bin" / "Data" / "datapack.unity3d"

    if not force and datasets_dir.is_dir() and base_data.is_file() and pack_data.is_file():
        print("[xapk] Extrações base já presentes; pulando extração do XAPK (--force para refazer).")
        return

    with tempfile.TemporaryDirectory(prefix="fcm26-xapk-") as tmp:
        tmp_dir = Path(tmp)
        with zipfile.ZipFile(xapk_path) as outer:
            for member in ("com.GoPlayGames.FCM26.apk", "UnityDataAssetPack.apk"):
                if member not in outer.namelist():
                    raise RuntimeError(f"Split esperado ausente no XAPK: {member}")
                outer.extract(member, tmp_dir)

        with zipfile.ZipFile(tmp_dir / "com.GoPlayGames.FCM26.apk") as base_apk:
            target = "assets/bin/Data/data.unity3d"
            if target in base_apk.namelist():
                base_data.parent.mkdir(parents=True, exist_ok=True)
                with base_apk.open(target) as src, base_data.open("wb") as dst:
                    shutil.copyfileobj(src, dst)

        with zipfile.ZipFile(tmp_dir / "UnityDataAssetPack.apk") as pack_apk:
            for name in pack_apk.namelist():
                if name == "assets/bin/Data/datapack.unity3d":
                    pack_data.parent.mkdir(parents=True, exist_ok=True)
                    with pack_apk.open(name) as src, pack_data.open("wb") as dst:
                        shutil.copyfileobj(src, dst)
                elif name.startswith("assets/") and name.endswith(".csd"):
                    rel = Path(name).relative_to("assets")
                    out_file = datasets_dir / rel
                    out_file.parent.mkdir(parents=True, exist_ok=True)
                    with pack_apk.open(name) as src, out_file.open("wb") as dst:
                        shutil.copyfileobj(src, dst)

    print("[xapk] Datasets e bundles UnityFS extraídos com sucesso.")


def extract_unity_assets(force: bool = False) -> None:
    manifest = ROOT / "assets" / "extracted" / "manifest.json"
    if manifest.is_file() and not force:
        print("[assets] assets/extracted/manifest.json já existe; pulando extração (--force para refazer).")
    else:
        subprocess.run([sys.executable, str(ROOT / "tools" / "extract_assets.py")], cwd=ROOT, check=True)
    meshes_index = ROOT / "assets" / "extracted" / "meshes" / "index.json"
    if not meshes_index.is_file() or force:
        subprocess.run([sys.executable, str(ROOT / "tools" / "extract_3d.py")], cwd=ROOT, check=True)


def build_web_and_binaries() -> None:
    web_dir = ROOT / "web"
    if (web_dir / "package.json").is_file():
        bun = shutil.which("bun")
        if not bun:
            raise RuntimeError("Bun não encontrado no PATH para compilar a Web UI.")
        subprocess.run([bun, "run", "build"], cwd=web_dir, check=True)
    targets = ["fcm26"]
    makefile_text = (ROOT / "Makefile").read_text(encoding="utf-8")
    if "fcm26-web:" in makefile_text:
        targets.append("fcm26-web")
    subprocess.run(["make", "-j4", *targets], cwd=ROOT, check=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xapk", type=Path, default=ROOT / "com.goplaygames.fcm26-1.1.7.xapk")
    parser.add_argument("--force", action="store_true", help="Reextrai XAPK e assets UnityFS.")
    parser.add_argument("--no-build", action="store_true", help="Apenas prepara dados e assets.")
    args = parser.parse_args()

    extract_xapk(args.xapk, force=args.force)
    extract_unity_assets(force=args.force)
    if not args.no_build:
        build_web_and_binaries()
    print("[xapk] Pipeline concluído.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
