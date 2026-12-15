"""Exercise the real Hub, live Match Day, save and reload."""

import json
import os
import re
from pathlib import Path

from PIL import ImageChops

from smoke_fixtures import Result, next_fixture, verify_saved
from smoke_session import SmokeError

MATCH = r"(-?\d+(?: -?\d+){9})"
CAREER = r"\[smoke\] career 1 (-?\d+) (\d+)"
HUB = r"\[smoke\] scene (?:FCM|FTM) - Game Hub"
MATCHDAY = r"\[smoke\] scene (?:FCM|FTM) - Match Day"
ADVANCE = r"\[smoke\] advance (\d+) ([01])"
SAVE = r"\[smoke\] save 1 (\d+)"


def coordinate(name, fallback):
    return tuple(map(int, os.environ.get(name, fallback).split(",")))


def load_hub(smoke, restarted=False):
    smoke.loadsave_ready(career=True)
    smoke.shot("10-reload-loadsave.png" if restarted else "01-loadsave.png")
    start = smoke.click(380, 420)
    career = smoke.event(CAREER, start, timeout=90)
    smoke.event(HUB, start, timeout=90)
    smoke.event(r"\[smoke\] panel (?:open|initial) HomeScreen_Panel", start, timeout=25, unlocked=True)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("11-reload-hub.png" if restarted else "02-hub.png")
    return tuple(map(int, career.groups())), start


def image_delta(a, b, crop):
    hist = ImageChops.difference(a.crop(crop), b.crop(crop)).convert("L").histogram()
    return 1 - hist[0] / sum(hist)


def live(smoke, club, mode):
    start = smoke.click(*coordinate("M41_SIMULATE_XY" if mode == "m41" else "M42_START_XY",
                                     "395,1145"))
    fixture = Result.from_log(smoke.event(r"\[smoke\] start " + MATCH, start)[1])
    if not fixture.involves(club) or fixture.played:
        raise SmokeError("START GAME não abriu um fixture pendente do clube")
    smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", start)
    smoke.event(r"\[smoke\] tick (?:5|25|[1-9]\d\d)", start)
    first = smoke.shot("04-live-start.png")
    mark = smoke.mark()
    smoke.event(r"\[smoke\] tick (?:25|[1-9]\d\d)", mark, timeout=45)
    clock = (240, 55, 360, 115)
    pitch = (60, 350, 480, 900)
    smoke.wait("relógio e quadro do campo avançaram", lambda: (
        image_delta(first, frame := smoke.frame(), clock) > 0.005
        and image_delta(first, frame, pitch) > 0.001
    ), timeout=20)
    smoke.shot("05-live-mid.png")
    if os.environ.get("M42_SKIP_XY"):
        smoke.click(*coordinate("M42_SKIP_XY", ""))

    finished = Result.from_log(smoke.event(r"\[smoke\] finished " + MATCH, start, 900)[1])
    ticks = int(smoke.event(r"\[smoke\] end-tick (\d+)", start)[1])
    if finished.identity != fixture.identity or not finished.played or ticks < 900:
        raise SmokeError(f"fim da partida não confirmou o fixture inicial e os 900 ticks: {finished}, {ticks}")
    smoke.event(HUB, start, timeout=60)
    smoke.event(r"\[smoke\] panel (?:open|initial) HomeScreen_Panel", start, timeout=25, unlocked=True)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("08-hub-after-match.png")
    return finished, ticks


def match_flow(smoke, variant, mode):
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start("player1")
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures generated", load)
    files = smoke.config / "unity3d/Go Play Games/FCM26/LastSave1"

    for _ in range(75):
        result = smoke.event(ADVANCE, smoke.click(300, 990), timeout=1200)
        if int(result[1]) != today + 1:
            raise SmokeError("Advance não avançou exatamente um dia")
        today = int(result[1])
        if result[2] == "1":
            break
    else:
        raise SmokeError("calendário não chegou ao Match Day no limite de avanços")
    smoke.event(MATCHDAY, timeout=60)
    smoke.event(r"\[smoke\] panel (?:open|initial) TeamSelection_Panel", timeout=30, unlocked=True)
    smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
    smoke.shot("03-matchday.png")

    finished, ticks = live(smoke, club, mode)

    saved = smoke.event(SAVE, smoke.click(505, 85), timeout=45)
    fixtures = files / "FixturesBinary.csd"
    results = verify_saved(fixtures, finished)
    smoke.shot("09-save.png")

    smoke.start("player2", FCM26_SMOKE_FIXTURE=str(finished.game))
    restarted, load = load_hub(smoke, restarted=True)
    if restarted != (club, int(saved[1])):
        raise SmokeError("reload voltou a outro clube ou outra data")
    loaded = Result.from_log(smoke.event(r"\[smoke\] reloaded " + MATCH, load)[1])
    if loaded != finished:
        raise SmokeError(f"fixture recarregado diverge: esperado {finished}, lido {loaded}")
    verify_saved(fixtures, loaded)
    next_game = next_fixture(results, club, restarted[1])
    if next_game is not None:
        reported = Result.from_log(smoke.event(r"\[smoke\] next " + MATCH, load)[1])
        if reported != next_game:
            raise SmokeError(f"próximo fixture divergente após reload: {reported}")
    evidence = {"fixture": finished.__dict__, "reloaded": loaded.__dict__, "ticks": ticks, "club": club}
    (smoke.out / "match.json").write_text(json.dumps(evidence, indent=2) + "\n")
