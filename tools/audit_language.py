#!/usr/bin/env python3
"""Capture every SDL route in PT-BR and flag leftover English UI words."""

import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import mkdtemp

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from quality_smoke import SCREENS, fixture  # noqa: E402

ENGLISH = re.compile(
    r"\b(?:the|your|you|and|with|from|this|that|for|not|are|is|can|will|has|have|"
    r"all|new|more|see|set|add|use|per|fee|fees|wage|wages|cost|costs|budget|"
    r"club|player|players|team|match|season|board|staff|transfer|policy|support|"
    r"profile|level|name|date|age|value|rating|contract|offer|status|report|"
    r"search|filter|confirm|cancel|close|open|back|next|continue|apply|reset|"
    r"remove|delete|edit|save|load|start|stop|quit|exit|help|view|show|hide|"
    r"total|amount|year|month|week|day|home|away|win|loss|draw|goal|goals|points|"
    r"position|positions|role|roles|morale|fitness|condition|ability|potential|"
    r"skill|skills|speed|passing|shooting|tackling|heading|strength|stamina|"
    r"agility|jumping|technique|vision|decisions|teamwork|work|rate|injury|"
    r"injuries|suspension|yellow|red|card|cards|training|tactics|finance|"
    r"fixtures|results|league|tables|settings|options|messages|scouting|academy|"
    r"rewards|processing|tutorial|guest|language|currency|sound|volume|music)\b",
    re.IGNORECASE,
)


def capture(run: Path, screen: str, width: int, height: int) -> Path:
    destination = run / f"{screen}.bmp"
    environment = {k: v for k, v in os.environ.items() if not k.startswith("FCM26_")}
    environment.update(
        SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software",
        LC_ALL="C.UTF-8", TZ="UTC", XDG_DATA_HOME=str(run / "preferences"),
        FCM26_ASSETS=str(ROOT / "assets" / "extracted"),
        FCM26_WINDOW_WIDTH=str(width), FCM26_WINDOW_HEIGHT=str(height),
        FCM26_SHOT_SCREEN=screen, FCM26_SHOT_LANGUAGE="pt",
        FCM26_SCREENSHOT=str(destination),
    )
    with (run / f"{screen}.log").open("wb") as output:
        subprocess.run([str(ROOT / "fcm26-sdl"), str(run / "data")], cwd=run,
                       env=environment, stdin=subprocess.DEVNULL,
                       stdout=output, stderr=subprocess.STDOUT, check=True, timeout=20)
    return destination


def main():
    output = ROOT / ".quality"
    output.mkdir(exist_ok=True)
    run = Path(mkdtemp(prefix="language-", dir=output))
    data = run / "data"
    data.mkdir()
    fixture(data)
    width, height = 1920, 1080
    for screen in SCREENS:
        bmp = capture(run, screen, width, height)
        png = run / f"{screen}.png"
        subprocess.run(["magick", str(bmp), str(png)], check=True, timeout=120)
        text = subprocess.run(
            ["tesseract", str(png), "-", "--psm", "11"],
            capture_output=True, text=True, timeout=60,
        ).stdout
        (run / f"{screen}.txt").write_text(text)
        hits = sorted({m.group(0).lower() for m in ENGLISH.finditer(text)})
        if hits:
            print(f"{screen}: {', '.join(hits)}")
    print(f"evidência em {run}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
