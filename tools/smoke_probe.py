#!/usr/bin/env python3
"""X11 smoke probe: screenshot the running player and optionally click.

Captures the Xvfb root window to a PNG, reports the number of unique
colors (a correctly rendered boot screen has thousands; a blank or
uniform framebuffer has a handful), and can emit XTest button clicks at
given coordinates (``x,y`` comma-separated, repeatable) so UI input paths
are exercised end-to-end. The probe invalidation log is the player's own
-stdout/stderr logfile; this script only drives the display.

Usage:
  python3 tools/smoke_probe.py --wait 12 --shot out.png [--click 380,340]
"""

from __future__ import annotations

import argparse
import sys
import time

from PIL import Image
from Xlib import X, display
from Xlib.ext import xtest


def capture(disp: display.Display, width: int, height: int) -> Image.Image:
    root = disp.screen().root
    raw = root.get_image(0, 0, width, height, X.ZPixmap, 0xFFFFFFFF)
    return Image.frombytes("RGBX", (width, height), raw.data, "raw", "BGRX").convert("RGB")


def click(disp: display.Display, x: int, y: int) -> None:
    root = disp.screen().root
    root.warp_pointer(x, y)
    disp.sync()
    xtest.fake_input(disp, X.ButtonPress, 1)
    disp.sync()
    time.sleep(0.15)
    xtest.fake_input(disp, X.ButtonRelease, 1)
    disp.sync()


def press_key(disp: display.Display, keysym_name: str) -> None:
    from Xlib import XK

    keysym = XK.string_to_keysym(keysym_name)
    if keysym == 0:
        raise ValueError(f"unknown keysym: {keysym_name}")
    keycode = disp.keysym_to_keycode(keysym)
    xtest.fake_input(disp, X.KeyPress, keycode)
    disp.sync()
    time.sleep(0.15)
    xtest.fake_input(disp, X.KeyRelease, keycode)
    disp.sync()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--display", default=":99")
    parser.add_argument("--width", type=int, default=600)
    parser.add_argument("--height", type=int, default=1300)
    parser.add_argument("--wait", type=float, default=10.0, help="seconds before first capture")
    parser.add_argument("--shot", required=True)
    parser.add_argument("--click", action="append", default=[], metavar="X,Y")
    parser.add_argument("--key", action="append", default=[], metavar="KEYSYM", help="X11 keysym name, e.g. Escape")
    parser.add_argument("--min-colors", type=int, default=1000)
    args = parser.parse_args(argv)

    disp = display.Display(args.display)
    time.sleep(args.wait)
    for spec in args.click:
        x_str, y_str = spec.split(",")
        click(disp, int(x_str), int(y_str))
        time.sleep(3.0)
    for spec in args.key:
        press_key(disp, spec)
        time.sleep(3.0)
    image = capture(disp, args.width, args.height)
    image.save(args.shot)
    colors = image.getcolors(1 << 24)
    unique = len(colors) if colors is not None else 1 << 24
    print(f"screenshot={args.shot} unique_colors={unique}")
    if unique < args.min_colors:
        print(f"FAIL: expected at least {args.min_colors} unique colors", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
