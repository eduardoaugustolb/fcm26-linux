#!/usr/bin/env python3
"""Exercise production SDL routes with an independently generated dataset."""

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
SCREENS = """
main squad market vault cups tactics training staff calendar league settings finance
academy scouting budgets player-detail pre-match match-stats post-match fixtures-results
team messages help options save-load end-game transfer-offer transfer-room half-time
tutorial select-dataset profile rewards settings-hub start-game processing login
login-email create-account
""".split()


def field(text):
    data = text.encode("ascii")
    return struct.pack("<H", len(data)) + data


def fixture(directory):
    clubs = bytearray()
    players = bytearray()
    for club in range(1, 25):
        clubs += struct.pack("<H", club) + field(f"Fixture Club {club:02}") + bytes(4)
        clubs += field("Fixture Stadium")
        clubs += b"".join(map(field, ("113355", "CCDDEE", "227755")))
        clubs += struct.pack("<H", 1) + bytes(8)
        for player in range(18):
            suffix = bytearray(123)
            struct.pack_into("<H", suffix, 0, 38000)
            struct.pack_into("<H", suffix, 6, club)
            struct.pack_into("<H", suffix, 16, 2030)
            suffix[18] = (0, 1, 2, 3, 6, 7, 8, 11)[player % 8]
            suffix[70] = player + 1
            suffix[121] = 60 + player
            players += field(f"A.Fixture{club:02}{player:02}") + suffix
    (directory / "ClubsBinary.csd").write_bytes(clubs)
    for name in ("DataSet1", "DataSet2"):
        (directory / name).mkdir()
        (directory / name / "PlayerBinary.csd").write_bytes(players)


def bitmap(path):
    data = path.read_bytes()
    if len(data) < 54 or data[:2] != b"BM":
        raise ValueError("BMP inválido")
    size, offset = struct.unpack_from("<I4xI", data, 2)
    width, height, planes, depth = struct.unpack_from("<iiHH", data, 18)
    stride = ((width * depth + 31) // 32) * 4
    if (size != len(data) or (width, height) != (1360, 820) or planes != 1
            or depth not in (24, 32) or offset < 54 or len(data) - offset != stride * height):
        raise ValueError("Dimensões ou conteúdo do BMP inválidos")
    return hashlib.sha256(data[offset:]).hexdigest()


def capture(run, name, expected, **overrides):
    destination = run / f"{name}.bmp"
    log = run / f"{name}.log"
    command = [str(ROOT / "fcm26-sdl"), str(run / "data")]
    environment = {key: value for key, value in os.environ.items() if not key.startswith("FCM26_")}
    environment.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software",
                       LC_ALL="C.UTF-8", TZ="UTC", XDG_DATA_HOME=str(run / "preferences"),
                       FCM26_ASSETS=str(ROOT / "assets" / "extracted"),
                       FCM26_SCREENSHOT=str(destination), **overrides)
    start = monotonic()
    result = {"case": name, "route": expected, "command": command, "inputs": overrides,
              "log": log.name, "state": "falhou"}
    try:
        with log.open("wb") as output:
            subprocess.run(command, cwd=run, env=environment, stdin=subprocess.DEVNULL,
                           stdout=output, stderr=subprocess.STDOUT, check=True, timeout=15)
        routes = re.findall(r"^\[ui\] captura tela=(\S+) arquivo=", log.read_text(), re.MULTILINE)
        if routes != [expected]:
            raise ValueError(f"rota observada: {routes}; esperada: {expected}")
        result.update(state="verificado", sha256=bitmap(destination))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        result["error"] = str(error)
    result["seconds"] = round(monotonic() - start, 3)
    return result


def main():
    output = ROOT / ".quality"
    output.mkdir(exist_ok=True)
    run = Path(mkdtemp(prefix="smoke-", dir=output))
    data = run / "data"
    data.mkdir()
    fixture(data)
    results = []
    for language in ("pt", "en"):
        seen = {}
        for screen in SCREENS:
            result = capture(run, f"{language}-{screen}", screen,
                             FCM26_SHOT_SCREEN=screen, FCM26_SHOT_LANGUAGE=language)
            results.append(result)
            if result["state"] == "verificado":
                digest = result["sha256"]
                if digest in seen:
                    result.update(state="falhou", error=f"pixels idênticos a {seen[digest]}")
                seen[digest] = result["case"]
    pt, en = (next(item for item in results if item["case"] == name) for name in ("pt-main", "en-main"))
    if pt.get("sha256") == en.get("sha256"):
        en.update(state="falhou", error="a Home não mudou com o idioma")
    rejected = capture(run, "invalid-route-control", "nonexistent-screen",
                       FCM26_SHOT_SCREEN="nonexistent-screen")
    if rejected.get("error", "").startswith("rota observada:"):
        rejected["observed_failure"] = rejected.pop("error")
        rejected["state"] = "verificado"
    elif rejected["state"] == "verificado":
        rejected.update(state="falhou", error="uma rota inexistente foi aceita")
    results.append(rejected)
    results.append(capture(run, "startup", "create-account"))
    results.append(capture(run, "career", "main", FCM26_SHOT_KEYS="+"))
    results.append(capture(run, "collect", "vault", FCM26_SHOT_KEYS="+", FCM26_SHOT_CLICK="875,198"))

    for selector, click, expected_language, expected_home in (
        ("settings-hub", "720,342", "en", en),
        ("settings", "100,600", "pt", pt),
    ):
        result = capture(run, f"choose-{expected_language}", selector,
                         FCM26_SHOT_SCREEN=selector, FCM26_SHOT_CLICK=click)
        results.append(result)
        persisted = capture(run, f"persisted-{expected_language}", "main", FCM26_SHOT_SCREEN="main")
        results.append(persisted)
        if persisted["state"] == "verificado" and persisted["sha256"] != expected_home.get("sha256"):
            persisted.update(state="falhou", error="a próxima sessão não renderizou o idioma escolhido")

    cli = [str(ROOT / "fcm26"), str(data)]
    commands = "0\nj\ng\nj\nl\nq\n"
    log = run / "round-and-save.log"
    result = {"case": "round-and-save", "state": "falhou", "command": cli,
              "stdin": commands, "log": log.name}
    start = monotonic()
    try:
        with log.open("w") as output:
            subprocess.run(cli, input=commands, text=True, cwd=run,
                           stdout=output, stderr=subprocess.STDOUT, check=True, timeout=15)
        text = log.read_text()
        if len(re.findall(r"^=== Fixture Club .* \d+ x \d+ Fixture Club .* ===$", text, re.MULTILINE)) != 2:
            raise ValueError("dois resultados de partida esperados")
        if "carregado (rodada 2)" not in text or not (run / "fcm26-save.txt").stat().st_size:
            raise ValueError("o carregamento não restaurou a rodada gravada")
        result["state"] = "verificado"
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        result["error"] = str(error)
    result["seconds"] = round(monotonic() - start, 3)
    results.append(result)

    def git(*args):
        return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()

    # Keep representative captures and failure artifacts. Hashes cover the full matrix.
    keep = {"pt-main", "en-main", "startup", "choose-en", "choose-pt"}
    for result in results:
        path = run / f"{result['case']}.bmp"
        if result["case"] in keep or result["state"] == "falhou":
            if path.is_file():
                result["bitmap"] = path.name
        else:
            path.unlink(missing_ok=True)

    report = {"revision": git("rev-parse", "HEAD"), "worktree": git("status", "--porcelain"),
              "binary_sha256": hashlib.sha256((ROOT / "fcm26-sdl").read_bytes()).hexdigest(),
              "environment": {"video": "dummy", "audio": "dummy", "renderer": "software",
                              "locale": "C.UTF-8", "timezone": "UTC"}, "results": results}
    (run / "report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
    failures = [result for result in results if result["state"] == "falhou"]
    for result in failures:
        print(f"FALHOU {result['case']}: {result['error']}", file=sys.stderr)
    print(f"{len(results) - len(failures)}/{len(results)} casos verificados. {run}")
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
