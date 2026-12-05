#!/usr/bin/env python3
"""Lista os textos do original que ainda nao aparecem no codigo de cada tela."""

from __future__ import annotations

import json
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from check_ui_parity import ALIASES, SCREENS, UI, is_excluded, normalise, texts_from_capture


def main() -> int:
    only = set(sys.argv[1:])
    for capture in sorted(SCREENS.glob("*.json")):
        if only and capture.stem not in only:
            continue
        name = ALIASES.get(capture.stem, capture.stem.replace("-", "_"))
        if name.startswith("screen_"):
            name = name[len("screen_"):]
        source = UI / f"screen_{name}.cpp"
        if not source.exists():
            continue
        code = normalise(source.read_text(encoding="utf-8", errors="replace"))
        missing = []
        for text in texts_from_capture(capture):
            if is_excluded(text):
                continue
            needle = normalise(text)
            if needle not in code and needle.replace("'", "") not in code:
                missing.append(text)
        if missing:
            print(f"== {capture.stem} ({len(missing)})")
            for text in missing:
                print(f"   - {text!r}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
