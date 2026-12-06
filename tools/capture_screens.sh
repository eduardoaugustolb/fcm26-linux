#!/usr/bin/env bash
# Capturas exploratórias com os dados locais do port.
set -euo pipefail

destination=${1:-/tmp/fcm26-shots}
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p -- "$destination"
destination=$(cd -- "$destination" && pwd)
destination=$(mktemp -d "$destination/run.XXXXXX")
cd "$root"
python3 - "$destination" <<'PY'
from pathlib import Path
import os
import subprocess
import sys

sys.path.insert(0, "tools")
from quality_smoke import bitmap, SCREENS

destination = Path(sys.argv[1]).resolve()
failed = []
for screen in SCREENS:
    output = destination / f"{screen}.bmp"
    env = {key: value for key, value in os.environ.items()
           if key != "FCM26_SHOT_SCREEN" and key != "FCM26_SHOT_LANGUAGE"
           and key != "FCM26_SCREENSHOT"}
    env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               FCM26_SHOT_SCREEN=screen, FCM26_SCREENSHOT=str(output))
    if "FCM26_SHOT_LANGUAGE" in os.environ:
        env["FCM26_SHOT_LANGUAGE"] = os.environ["FCM26_SHOT_LANGUAGE"]
    try:
        with (destination / f"{screen}.log").open("w") as log:
            subprocess.run(["./fcm26-sdl"], stdin=subprocess.DEVNULL, stdout=log,
                           stderr=subprocess.STDOUT, env=env, check=True, timeout=120)
        expected = f"[ui] captura tela={screen} arquivo={output}"
        if expected not in (destination / f"{screen}.log").read_text().splitlines():
            raise ValueError("rota observada difere da esperada")
        bitmap(output)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        failed.append(screen)
        print(f"FALHOU {screen}: {error}", file=sys.stderr)
print(f"Capturas válidas: {len(SCREENS) - len(failed)}/{len(SCREENS)} · {destination}")
sys.exit(bool(failed))
PY
