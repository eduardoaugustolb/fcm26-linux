#!/usr/bin/env python3
"""Extrai os assets abertos do FCM26 (bundles UnityFS) para o port nativo.

Entrada: assets/bin/Data/datapack.unity3d e data.unity3d (abertos, sem cifra).
Saída:  assets/extracted/{textassets,audio,fonts,textures,sprites}/ + manifest.json

Uso:
    python3 tools/extract_assets.py [--out DIR] [--only textassets,audio,fonts,textures,sprites]
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import struct
import sys
import tempfile
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path

try:
    import UnityPy
except ImportError:  # pragma: no cover
    sys.exit("UnityPy não instalado: pip install --user UnityPy")

try:
    from convert_audio import ConversionError, convert_file
except ImportError:  # pragma: no cover - execução como módulo
    from tools.convert_audio import ConversionError, convert_file

ROOT = Path(__file__).resolve().parent.parent
BUNDLES = [
    ROOT / "extracted/assets/assets/bin/Data/datapack.unity3d",
    ROOT / "extracted/base-data/assets/bin/Data/data.unity3d",
]


def raw_bytes(value) -> bytes:
    """UnityPy pode devolver bytes, lista de inteiros ou str latin-1."""
    if value is None:
        return b""
    if isinstance(value, (bytes, bytearray, memoryview)):
        return bytes(value)
    if isinstance(value, list):
        try:
            return bytes(value)
        except (TypeError, ValueError):
            return b"".join(int(item).to_bytes(1, "little", signed=True) for item in value)
    if isinstance(value, str):
        return value.encode("latin-1", errors="ignore")
    return bytes(value)


def safe_name(name: str) -> str:
    keep = "".join(c if c.isalnum() or c in "._-" else "_" for c in name)
    return keep[:120] or "sem_nome"


def unique_path(directory: Path, stem: str, suffix: str, used: set[str]) -> Path:
    candidate = directory / f"{stem}{suffix}"
    counter = 2
    while str(candidate) in used:
        candidate = directory / f"{stem}_{counter}{suffix}"
        counter += 1
    used.add(str(candidate))
    return candidate


def relative(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return str(path)


def load_environment(bundle: Path):
    """Carrega o diretório para resolver AudioClip em arquivos .resource externos."""
    return UnityPy.load(str(bundle.parent))


def bundle_objects(env, bundle: Path):
    """Ignora assets extras do diretório (por exemplo unity default resources)."""
    for obj in env.objects:
        assets_file = obj.assets_file
        source = getattr(assets_file, "name", "")
        if source == "unity default resources":
            continue
        yield obj


def export_textassets(env, out: Path, records: list[dict], bundle: str, used: set[str]) -> None:
    out.mkdir(parents=True, exist_ok=True)
    for obj in bundle_objects(env, None):
        if obj.type.name != "TextAsset":
            continue
        try:
            data = obj.read()
        except Exception as error:
            records.append({"name": obj.path_id, "category": "textasset", "origin": bundle,
                            "status": "error", "error": str(error)})
            continue
        blob = raw_bytes(getattr(data, "m_Script", b""))
        if not blob:
            continue
        path = unique_path(out, safe_name(data.m_Name), ".bin", used)
        path.write_bytes(blob)
        records.append({
            "name": data.m_Name,
            "file": relative(path),
            "bytes": len(blob),
            "category": "textasset",
            "origin": bundle,
            "format": "raw",
        })


def export_audio(env, out: Path, records: list[dict], bundle: str, used: set[str]) -> None:
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="fcm26-audio-") as temporary_dir:
        temporary_path = Path(temporary_dir)
        for obj in bundle_objects(env, None):
            if obj.type.name != "AudioClip":
                continue
            try:
                data = obj.read()
            except Exception as error:
                records.append({"name": obj.path_id, "category": "audio", "origin": bundle,
                                "status": "error", "error": str(error)})
                continue
            name = data.m_Name
            try:
                samples = data.samples
            except Exception as error:
                records.append({
                    "name": name,
                    "category": "audio",
                    "origin": bundle,
                    "status": "unavailable",
                    "error": str(error),
                    "channels": int(getattr(data, "m_Channels", 0) or 0),
                    "frequency": int(getattr(data, "m_Frequency", 0) or 0),
                })
                continue

            for sample_name, sample_bytes in samples.items():
                blob = raw_bytes(sample_bytes)
                if not blob:
                    continue
                source_suffix = Path(sample_name).suffix.lower() or ".bin"
                raw_path = temporary_path / f"{safe_name(sample_name)}{source_suffix}"
                raw_path.write_bytes(blob)
                suffix = source_suffix if source_suffix == ".wav" else ".wav"
                path = unique_path(out, safe_name(name), suffix, used)
                try:
                    convert_file(raw_path, path)
                except ConversionError as error:
                    records.append({
                        "name": name,
                        "category": "audio",
                        "origin": bundle,
                        "status": "conversion_error",
                        "error": str(error),
                        "source_format": source_suffix,
                    })
                    continue
                records.append({
                    "name": name,
                    "file": relative(path),
                    "bytes": path.stat().st_size,
                    "category": "audio",
                    "origin": bundle,
                    "format": "wav-pcm-s16le",
                    "channels": int(getattr(data, "m_Channels", 0) or 0),
                    "frequency": int(getattr(data, "m_Frequency", 0) or 0),
                    "samples": int(getattr(data, "m_SampleCount", 0) or 0),
                    "duration": float(getattr(data, "m_Length", 0.0) or 0.0),
                    "source_format": source_suffix,
                })


def export_fonts(env, out: Path, records: list[dict], bundle: str, used: set[str]) -> None:
    out.mkdir(parents=True, exist_ok=True)
    for obj in bundle_objects(env, None):
        if obj.type.name != "Font":
            continue
        try:
            data = obj.read()
        except Exception as error:
            records.append({"name": obj.path_id, "category": "font", "origin": bundle,
                            "status": "error", "error": str(error)})
            continue
        blob = raw_bytes(getattr(data, "m_FontData", b""))
        name = data.m_Name
        if blob[:4] in (b"\x00\x01\x00\x00", b"OTTO", b"true", b"ttcf"):
            suffix = ".otf" if blob[:4] == b"OTTO" else ".ttf"
            path = unique_path(out, safe_name(name), suffix, used)
            path.write_bytes(blob)
            records.append({
                "name": name,
                "file": relative(path),
                "bytes": len(blob),
                "category": "font",
                "origin": bundle,
                "format": suffix[1:].upper(),
                "sdl_ttf_loadable": True,
            })
            continue

        # Fontes bitmap legado do Unity não contêm TTF. Exportamos a atlas e os metadados.
        atlas_path = None
        try:
            texture = data.m_Texture.read()
            atlas_path = unique_path(out, safe_name(name) + "_atlas", ".png", used)
            texture.image.save(atlas_path)
        except Exception:
            atlas_path = None

        metadata = {
            "name": name,
            "type": "unity-legacy-bitmap-font",
            "font_data_bytes": len(blob),
            "atlas": relative(atlas_path) if atlas_path else None,
            "font_names": list(getattr(data, "m_FontNames", []) or []),
            "font_size": int(getattr(data, "m_FontSize", 0) or 0),
            "ascent": int(getattr(data, "m_Ascent", 0) or 0),
            "descent": int(getattr(data, "m_Descent", 0) or 0),
            "line_spacing": int(getattr(data, "m_LineSpacing", 0) or 0),
            "character_count": len(getattr(data, "m_CharacterRects", []) or []),
        }
        path = unique_path(out, safe_name(name), ".fontsettings.json", used)
        path.write_text(json.dumps(metadata, indent=2, ensure_ascii=False))
        records.append({
            "name": name,
            "file": relative(path),
            "bytes": path.stat().st_size,
            "category": "font",
            "origin": bundle,
            "format": "unity-legacy-bitmap-font",
            "sdl_ttf_loadable": False,
            "atlas": relative(atlas_path) if atlas_path else None,
            "font_data_bytes": len(blob),
        })


def texture_image(data):
    """Obtém a imagem, contornando o bug de half-float do UnityPy 1.25.4."""
    try:
        return data.image
    except Exception as original_error:
        texture_format = int(getattr(data, "m_TextureFormat", -1))
        width = int(getattr(data, "m_Width", 0) or 0)
        height = int(getattr(data, "m_Height", 0) or 0)
        if texture_format != 17 or not width or not height:
            raise original_error

        from PIL import Image

        raw = getattr(data, "image_data", None)
        if not raw:
            raw = data.get_image_data()
        raw = bytes(raw)
        expected = width * height * 8
        if len(raw) < expected:
            raise original_error
        pixels = bytearray(width * height * 4)
        for index, (red, green, blue, alpha) in enumerate(struct.iter_unpack("<4e", raw[:expected])):
            offset = index * 4
            pixels[offset:offset + 4] = bytes((
                min(255, max(0, int(red * 256))),
                min(255, max(0, int(green * 256))),
                min(255, max(0, int(blue * 256))),
                min(255, max(0, int(alpha * 256))),
            ))
        return Image.frombytes("RGBA", (width, height), bytes(pixels)).transpose(
            Image.Transpose.FLIP_TOP_BOTTOM
        )


def export_images(env, out: Path, records: list[dict], bundle: str, used: set[str],
                  object_type: str, category: str, limit: int = 0) -> None:
    out.mkdir(parents=True, exist_ok=True)
    count = 0
    for obj in bundle_objects(env, None):
        if obj.type.name != object_type:
            continue
        if limit and count >= limit:
            break
        data = None
        try:
            data = obj.read()
            if (category == "texture" and not int(getattr(data, "m_Width", 0) or 0)
                    and not int(getattr(data, "m_Height", 0) or 0)):
                records.append({"name": data.m_Name, "category": category, "origin": bundle,
                                "status": "empty", "error": "textura sem dimensões/dados"})
                continue
            image = texture_image(data)
            path = unique_path(out, safe_name(data.m_Name), ".png", used)
            image.save(path)
        except Exception as error:
            name = getattr(locals().get("data", None), "m_Name", obj.path_id)
            records.append({"name": name, "category": category, "origin": bundle,
                            "status": "error", "error": str(error)})
            continue
        record = {
            "name": data.m_Name,
            "file": relative(path),
            "bytes": path.stat().st_size,
            "category": category,
            "origin": bundle,
            "format": "png",
            "width": int(image.width),
            "height": int(image.height),
        }
        if category == "sprite":
            rect = getattr(data, "m_Rect", None)
            if rect is not None:
                record["rect"] = {"x": float(rect.x), "y": float(rect.y),
                                  "width": float(rect.width), "height": float(rect.height)}
            pivot = getattr(data, "m_Pivot", None)
            if pivot is not None:
                record["pivot"] = {"x": float(pivot.x), "y": float(pivot.y)}
        records.append(record)
        count += 1


def load_existing_records(path: Path) -> list[dict]:
    if not path.is_file():
        return []
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return []
    if isinstance(data, dict):
        data = data.get("assets", [])
    converted: list[dict] = []
    for item in data if isinstance(data, list) else []:
        if not isinstance(item, dict):
            continue
        if "file" in item and "category" in item:
            converted.append(item)
            continue
        path_value = item.get("path")
        if not path_value:
            continue
        converted.append({
            "name": item.get("name", ""),
            "file": path_value,
            "bytes": item.get("bytes", 0),
            "category": item.get("kind", "textasset"),
            "origin": "previous extraction",
            "format": item.get("format", "raw"),
        })
    return converted


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(ROOT / "assets/extracted"))
    parser.add_argument("--only", default="textassets,audio,fonts,textures,sprites")
    parser.add_argument("--texture-limit", type=int, default=0)
    args = parser.parse_args()

    wanted = {part.strip() for part in args.only.split(",") if part.strip()}
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest_path = out / "manifest.json"
    category_aliases = {
        "textassets": "textasset",
        "audio": "audio",
        "fonts": "font",
        "textures": "texture",
        "sprites": "sprite",
    }
    requested_categories = {category_aliases.get(name, name) for name in wanted}
    records = [record for record in load_existing_records(manifest_path)
               if record.get("category") not in requested_categories]
    used: set[str] = set()

    for bundle in BUNDLES:
        if not bundle.is_file():
            print(f"[assets] bundle ausente: {bundle}", file=sys.stderr)
            continue
        print(f"[assets] abrindo {bundle.name} ({bundle.stat().st_size:,} B)")
        env = load_environment(bundle)
        bundle_name = bundle.name
        if "textassets" in wanted:
            export_textassets(env, out / "textassets", records, bundle_name, used)
        if "audio" in wanted:
            export_audio(env, out / "audio", records, bundle_name, used)
        if "fonts" in wanted:
            export_fonts(env, out / "fonts", records, bundle_name, used)
        if "textures" in wanted:
            export_images(env, out / "textures", records, bundle_name, used,
                          "Texture2D", "texture", args.texture_limit)
        if "sprites" in wanted:
            export_images(env, out / "sprites", records, bundle_name, used,
                          "Sprite", "sprite", args.texture_limit)

    sprites_by_name: dict[str, str] = {}
    for record in records:
        if record.get("category") == "sprite" and "file" in record:
            sprites_by_name[record.get("name", "")] = record["file"]

    counts = Counter(record.get("category", "unknown") for record in records
                     if record.get("status") is None)
    failures = [record for record in records if record.get("status")]
    manifest = {
        "generated_at": datetime.now(timezone.utc).isoformat(),
        "source_bundles": [str(bundle.relative_to(ROOT)) for bundle in BUNDLES],
        "counts": dict(sorted(counts.items())),
        "assets": records,
        "sprites_by_name": dict(sorted(sprites_by_name.items())),
        "failures": failures,
    }
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[assets] {len(records)} itens ({len(failures)} falhas) -> {manifest_path}")
    for kind, total in sorted(counts.items()):
        print(f"         {kind}: {total}")
    if failures:
        print(f"[assets] falhas registradas no manifest: {len(failures)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
