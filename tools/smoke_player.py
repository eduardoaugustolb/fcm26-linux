#!/usr/bin/env python3
"""Linux player smoke scenarios."""

import re
import signal
import sys
from pathlib import Path

from Xlib.error import ConnectionClosedError, DisplayConnectionError

from smoke_match import match_flow
from smoke_session import SmokeError, SmokeSession, xvfb


def panel(smoke, name, since=0, state="open"):
    smoke.event(r"\[smoke\] panel " + state + " " + name, since, unlocked=True)
    smoke.stable(name + " renderizado", (30, 300, 510, 880))


def boot(smoke):
    smoke.start()
    smoke.loadsave_ready()


def desktop(smoke, mode, variant):
    boot(smoke)
    smoke.shot("01-loadsave.png")
    if variant == "--landscape":
        smoke.click(1188, 622)
        smoke.shot("02-landscape-settings.png")
        smoke.key("Escape")
        smoke.shot("03-landscape-esc.png")
        return

    if mode == "m23":
        panel(smoke, "SettingsPanel", smoke.click(502, 1017))
        smoke.shot("02-settings.png")
        panel(smoke, "SettingsPanel", smoke.key("Escape"), "closed")
        smoke.shot("03-settings-esc.png")
        for x, handler in ((90, "OnTwitter"), (253, "OnFaceBook"), (445, "OnForum")):
            smoke.event(r"\[ui\] " + handler, smoke.click(x, 915))
            smoke.wait(handler + " URL interceptada", lambda: (
                (smoke.out / "urls.log").is_file() and
                re.search(URLS[handler], (smoke.out / "urls.log").read_text())
            ))
        smoke.shot("04-social.png")

    panel(smoke, "SelectDataSetPanel", smoke.click(300, 445))
    smoke.shot("05-dataset.png")
    if mode == "m23":
        panel(smoke, "SelectDataSetPanel", smoke.key("Escape"), "closed")
        smoke.shot("06-dataset-esc.png")
        panel(smoke, "SelectDataSetPanel", smoke.click(300, 445))
        panel(smoke, "SelectDataSetPanel", smoke.click(269, 1081), "closed")
        smoke.shot("08-after-back.png")
        panel(smoke, "SelectDataSetPanel", smoke.click(300, 445))
        mark = smoke.click(269, 686)
        smoke.event(r"\[smoke\] scene (?:FCM|FTM) - User Creation", mark, timeout=60)
        smoke.shot("10-post-dataset.png")


URLS = {
    "OnTwitter": r"https://twitter\.com/clubsoccergame",
    "OnFaceBook": r"https://www\.facebook\.com/footballclubmanagement/",
    "OnForum": r"http://www\.footballclubmanagement\.co\.uk",
}


def interrupted(_signal, _frame):
    raise SmokeError("execução interrompida")


def main(mode, player, out, variant):
    signal.signal(signal.SIGTERM, interrupted)
    size = (1280, 720) if variant == "--landscape" else (540, 1170)
    try:
        screen = size if variant == "--landscape" else (600, 1300)
        with xvfb(Path(out), screen), SmokeSession(Path(player), Path(out), size) as smoke:
            if mode in ("m41", "m42", "m42-fast", "m42-prepare", "m44", "m45", "m61", "m62", "m63", "m71", "m72", "m73", "m74", "m75", "m76", "m77", "m81", "m83"):
                match_flow(smoke, variant, mode)
            else:
                desktop(smoke, mode, variant)
            smoke.refresh()
    except (SmokeError, OSError, ValueError, KeyboardInterrupt,
            ConnectionClosedError, DisplayConnectionError) as error:
        print(f"FAIL: {error} ({out})", file=sys.stderr)
        return 1
    print(f"smoke {mode} OK: {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
