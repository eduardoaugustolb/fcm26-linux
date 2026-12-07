#!/usr/bin/env python3
"""Capture every SDL route at supported desktop resolutions and validate pixels."""

import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import mkdtemp
from time import monotonic

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from quality_smoke import SCREENS, fixture  # noqa: E402

RESOLUTIONS = ((1920, 1080), (1440, 900), (1366, 768), (1360, 820))


def inspect_bmp(path: Path, expected: tuple[int, int]):
    data = path.read_bytes()
    if len(data) < 54 or data[:2] != b"BM":
        raise ValueError("BMP inválido")
    size, offset = struct.unpack_from("<I4xI", data, 2)
    width, height, planes, depth = struct.unpack_from("<iiHH", data, 18)
    expected_width, expected_height = expected
    if (size != len(data) or (width, height) != expected or planes != 1
            or depth not in (24, 32) or offset < 54):
        raise ValueError(f"BMP inválido: {width}x{height}, profundidade {depth}")
    stride = ((width * depth + 31) // 32) * 4
    if len(data) - offset != stride * height:
        raise ValueError("payload BMP truncado")
    pixels = data[offset:]
    # Amostragem determinística: detecta tela vazia sem guardar o frame completo.
    samples = {pixels[index:index + min(4, len(pixels) - index)]
               for index in range(0, len(pixels), max(4, stride * height // 64))}
    if len(samples) < 3:
        raise ValueError("frame sem variação visual suficiente")
    return hashlib.sha256(pixels).hexdigest()


def capture(run: Path, screen: str, width: int, height: int):
    name = f"{width}x{height}-{screen}"
    destination = run / f"{name}.bmp"
    log = run / f"{name}.log"
    environment = {key: value for key, value in os.environ.items() if not key.startswith("FCM26_")}
    environment.update(
        SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software",
        LC_ALL="C.UTF-8", TZ="UTC", XDG_DATA_HOME=str(run / "preferences"),
        FCM26_ASSETS=str(ROOT / "assets" / "extracted"),
        FCM26_WINDOW_WIDTH=str(width), FCM26_WINDOW_HEIGHT=str(height),
        FCM26_SHOT_SCREEN=screen, FCM26_SHOT_LANGUAGE="pt",
        FCM26_SCREENSHOT=str(destination),
    )
    start = monotonic()
    result = {"route": screen, "width": width, "height": height, "state": "falhou"}
    try:
        with log.open("wb") as output:
            subprocess.run([str(ROOT / "fcm26-sdl"), str(run / "data")], cwd=run,
                           env=environment, stdin=subprocess.DEVNULL,
                           stdout=output, stderr=subprocess.STDOUT, check=True, timeout=20)
        routes = re.findall(r"^\[ui\] captura tela=(\S+) arquivo=", log.read_text(), re.MULTILINE)
        if routes != [screen]:
            raise ValueError(f"rota observada: {routes}; esperada: {screen}")
        result.update(state="verificado", sha256=inspect_bmp(destination, (width, height)))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        result["error"] = str(error)
    finally:
        destination.unlink(missing_ok=True)
    result["seconds"] = round(monotonic() - start, 3)
    return result


def main():
    output = ROOT / ".quality"
    output.mkdir(exist_ok=True)
    run = Path(mkdtemp(prefix="responsive-", dir=output))
    data = run / "data"
    data.mkdir()
    fixture(data)
    results = []
    for width, height in RESOLUTIONS:
        seen = {}
        for screen in SCREENS:
            result = capture(run, screen, width, height)
            results.append(result)
            if result["state"] == "verificado":
                digest = result["sha256"]
                if digest in seen:
                    result.update(state="falhou", error=f"pixels idênticos a {seen[digest]}")
                seen[digest] = screen
    failures = [result for result in results if result["state"] == "falhou"]
    report = {
        "revision": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "binary_sha256": hashlib.sha256((ROOT / "fcm26-sdl").read_bytes()).hexdigest(),
        "resolutions": [f"{width}x{height}" for width, height in RESOLUTIONS],
        "routes": len(SCREENS),
        "results": results,
    }
    (run / "report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
    for result in failures:
        print(f"FALHOU {result['width']}x{result['height']} {result['route']}: {result['error']}",
              file=sys.stderr)
    print(f"{len(results) - len(failures)}/{len(results)} capturas responsivas verificadas. {run}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
