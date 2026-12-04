#!/usr/bin/env python3
"""Normaliza clips de áudio para WAV PCM com FFmpeg.

Uso:
    python3 tools/convert_audio.py INPUT OUTPUT
    python3 tools/convert_audio.py --in-dir DIR --out-dir DIR

A entrada pode ser WAV, OGG, M4A ou qualquer formato aceito pelo FFmpeg.
A saída é sempre RIFF/WAVE com PCM signed 16-bit little-endian.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


class ConversionError(RuntimeError):
    pass


def ffmpeg_binary() -> str:
    binary = shutil.which("ffmpeg")
    if not binary:
        raise ConversionError("ffmpeg não encontrado no PATH")
    return binary


def convert_file(source: Path, destination: Path) -> None:
    """Converte source para destination como WAV PCM s16le."""
    if not source.is_file():
        raise ConversionError(f"entrada ausente: {source}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    temporary = destination.with_name(destination.name + ".tmp.wav")
    command = [
        ffmpeg_binary(),
        "-nostdin",
        "-hide_banner",
        "-loglevel",
        "error",
        "-y",
        "-i",
        str(source),
        "-map_metadata",
        "-1",
        "-acodec",
        "pcm_s16le",
        "-f",
        "wav",
        str(temporary),
    ]
    try:
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        if result.returncode != 0:
            message = result.stderr.strip() or f"ffmpeg saiu com código {result.returncode}"
            raise ConversionError(message)
        temporary.replace(destination)
    finally:
        temporary.unlink(missing_ok=True)


def convert_directory(source_dir: Path, destination_dir: Path) -> tuple[int, list[str]]:
    destination_dir.mkdir(parents=True, exist_ok=True)
    converted = 0
    errors: list[str] = []
    for source in sorted(source_dir.iterdir()):
        if not source.is_file() or source.name.endswith(".tmp.wav"):
            continue
        destination = destination_dir / f"{source.stem}.wav"
        try:
            convert_file(source, destination)
            converted += 1
        except ConversionError as error:
            errors.append(f"{source.name}: {error}")
    return converted, errors


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("input", nargs="?", type=Path, help="arquivo de entrada")
    parser.add_argument("output", nargs="?", type=Path, help="arquivo WAV de saída")
    parser.add_argument("--in-dir", type=Path, help="diretório de entrada")
    parser.add_argument("--out-dir", type=Path, help="diretório de saída")
    args = parser.parse_args()

    try:
        if args.in_dir or args.out_dir:
            if not args.in_dir or not args.out_dir:
                parser.error("--in-dir e --out-dir devem ser usados juntos")
            converted, errors = convert_directory(args.in_dir, args.out_dir)
            for error in errors:
                print(f"[audio] erro: {error}", file=sys.stderr)
            print(f"[audio] {converted} arquivos convertidos em {args.out_dir}")
            return 1 if errors else 0
        if not args.input or not args.output:
            parser.error("use INPUT OUTPUT ou --in-dir DIR --out-dir DIR")
        convert_file(args.input, args.output)
        print(f"[audio] {args.output}")
        return 0
    except ConversionError as error:
        print(f"[audio] erro: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
