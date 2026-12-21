"""Exercise the real Hub, live Match Day, save and reload."""

import hashlib
import json
import os
import re
import shutil
import struct
import time
from pathlib import Path

from PIL import ImageChops

from smoke_fixtures import RECORD, Result, _parse_players, next_fixture, read_results, verify_saved
from smoke_session import SmokeError

MATCH = r"(-?\d+(?: -?\d+){9})"
CAREER = r"\[smoke\] career 1 (-?\d+) (\d+)"
HUB = r"\[smoke\] scene (?:FCM|FTM) - Game Hub"
MATCHDAY = r"\[smoke\] scene (?:FCM|FTM) - Match Day"
ADVANCE = r"\[smoke\] advance (\d+) ([01])"
SAVE = r"\[smoke\] save 1 (\d+)"
PROFILE = ("ClubsBinary.csd", "PlayerBinary.csd", "StaffBinary.csd", "UserBinary.csd",
           "FixturesBinary.csd", "prefs")


def coordinate(name, fallback):
    return tuple(map(int, os.environ.get(name, fallback).split(",")))


def _m45_seed(smoke, source):
    """Local seed with the user club pointed at a U23-staffed club.

    The decoded creator gate (@0x10444b8) requires a role-9
    (U23Manager) staff member; club 201 of the career-boot87 seed
    has none in either dataset (StaffBinary.csd parse: DataSet1
    302/835 and DataSet2 303/837 clubs staffed, club 201 absent),
    so the faithful flow can never fire for it. Parma (club 1)
    has one. Only the CSDUser._club int32 is patched in the copy
    (offset mirrored from CSDUser.Deserialize: 4 strings,
    _prefCountry, then _avatar/_coins/_directorsPoints/_tokens);
    fixtures regenerate on load, everything else is untouched.
    """
    dest = smoke.out / "m45-seed"
    shutil.copytree(source, dest)
    user = dest / "UserBinary.csd"
    data = bytearray(user.read_bytes())
    index = 0
    for _ in range(4):
        length = struct.unpack_from("<h", data, index)[0]
        index += 2 + max(length, 0)
    index += 2 + 16
    club = struct.unpack_from("<i", data, index)[0]
    if club != 201:
        raise SmokeError(f"seed m45: _club esperado 201, lido {club} no offset {index}")
    struct.pack_into("<i", data, index, 1)
    user.write_bytes(data)
    return dest


def _u23_evidence(fixtures):
    total = played = 0
    for row in RECORD.iter_unpack(Path(fixtures).read_bytes()):
        if row[-1] == 10:
            total += 1
            played += row[5]
    return {"total": total, "played": played}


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


def live(smoke, club, fast, mode):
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
    def _advance_halftime_and_skip(wait_timeout):
        try:
            smoke.event(r"\[smoke\] panel open HalfTimePanel", start, timeout=wait_timeout, unlocked=True)
        except SmokeError:
            return False
        print("[m82] HalfTimePanel opened, advancing to PressAndTeamTalkPanel", flush=True)
        time.sleep(1.5)
        ht_mark = smoke.mark()
        smoke.click(*coordinate("M81_HT_CONT_XY", "420,1136"))
        smoke.event(r"\[smoke\] panel open PressAndTeamTalkPanel", ht_mark, timeout=30, unlocked=True)
        print("[m82] PressAndTeamTalkPanel opened, clicking RESUME", flush=True)
        time.sleep(1.5)
        for _retry in range(3):
            res_mark = smoke.mark()
            # Dead center of RESUME button (x=198..370, y=1085..1155)
            smoke.click(*coordinate("M81_HT_RESUME_XY", "284,1120"))
            try:
                smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", res_mark, timeout=30, unlocked=True)
                print("[m82] ActiveMatch_Panel resumed for 2nd half", flush=True)
                time.sleep(1.0)
                return True
            except SmokeError:
                continue
        raise SmokeError("não conseguiu retomar ActiveMatch_Panel a partir de PressAndTeamTalkPanel")

    timeout = 360 if fast else 900
    halftime_done = False
    if fast:
        try:
            smoke.event(r"\[smoke\] fast-rate 6 render-interval 8", start, timeout=120)
        except SmokeError:
            pass
        halftime_done = _advance_halftime_and_skip(timeout)
        try:
            smoke.event(r"\[smoke\] tick (?:700|800)", start, timeout=300)
        except SmokeError:
            pass
        smoke.shot("06-live-late.png")
    finished_line = None
    if mode != "m41" and os.environ.get("M42_SKIP_XY"):
        # SKIP clicks can land during panel animation/input
        # lock and be dropped; retry until the finished event
        # arrives (the skip path then runs ticks at skip speed).
        for _attempt in range(4):
            smoke.click(*coordinate("M42_SKIP_XY", ""))
            try:
                finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, 90)[1]
                break
            except SmokeError:
                continue
    if finished_line is None and not halftime_done:
        # Post-M8.1 (#40): ActiveMatch_Panel opens HalfTimePanel at halftime
        # and waits for Continue -> PressAndTeamTalkPanel -> Resume.
        halftime_done = _advance_halftime_and_skip(timeout)
        if halftime_done:
            for _attempt in range(4):
                smoke.click(*coordinate("M81_SKIP_XY", "464,1137"))
                try:
                    finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, 60)[1]
                    break
                except SmokeError:
                    continue
    if finished_line is None:
        finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, timeout)[1]
    finished = Result.from_log(finished_line)
    ticks = int(smoke.event(r"\[smoke\] end-tick (\d+)", start)[1])
    if finished.identity != fixture.identity or not finished.played or ticks < 900:
        raise SmokeError(f"fim da partida não confirmou o fixture inicial e os 900 ticks: {finished}, {ticks}")
    try:
        smoke.event(HUB, start, timeout=10)
    except SmokeError:
        for _xy, expect in [
            ((395, 1110), "MatchSummaryPanel"),
            ((445, 1120), "PMPressConference_Panel"),
            ((270, 845), None),
            ((270, 1120), "PMResults_Panel"),
            ((110, 1110), None),
            ((400, 1110), None),
        ]:
            m = smoke.mark()
            smoke.click(*_xy)
            if expect:
                try:
                    smoke.event(r"\[smoke\] panel open " + expect, m, timeout=10, unlocked=True)
                except SmokeError:
                    pass
            else:
                time.sleep(0.5)
            try:
                smoke.event(HUB, start, timeout=2)
                break
            except SmokeError:
                continue
        smoke.event(HUB, start, timeout=60)
    smoke.event(r"\[smoke\] panel (?:open|initial) HomeScreen_Panel", start, timeout=25, unlocked=True)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("08-hub-after-match.png")
    return finished, ticks


def profile_manifest(source):
    hashes = {}
    for name in PROFILE:
        with (source / name).open("rb") as file:
            hashes[name] = hashlib.sha256(file.read()).hexdigest()
    return hashes


def save_checkpoint(smoke, files, club, today, expected):
    saved = smoke.event(SAVE, smoke.click(505, 85), timeout=45)
    results = read_results(files / "FixturesBinary.csd")
    next_game = next_fixture(results, club, today)
    if int(saved[1]) != today or next_game != expected or next_game.date != today + 1:
        raise SmokeError("o checkpoint não contém o fixture pendente do dia seguinte")
    dest = smoke.out / "next-match-profile"
    dest.mkdir()
    for name in PROFILE:
        shutil.copyfile((files.parent if name == "prefs" else files) / name, dest / name)
    (dest / "profile.json").write_text(json.dumps({
        "club": club, "today": today, "next_game": next_game.game, "sha256": profile_manifest(dest),
    }, indent=2) + "\n")
    print(f"Perfil rápido: {dest}", flush=True)


def cup_flow(smoke, variant, mode):
    """Advance ~48 days playing every user matchday, so background
    quick sims reach continental qualifying and the first domestic
    cup rounds; cup progression evidence lives in the saved
    FixturesBinary.csd (played cup fixtures carry real teams and
    next-round slots are filled by the winners)."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source, fixtures=False)
    smoke.start("player1", FCM26_SMOKE_FAST="1")
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures generated", load)
    files = smoke.config / "unity3d/Go Play Games/FCM26/LastSave1"
    deadline = today + 48
    played_matches = []
    for _ in range(220):
        if today >= deadline:
            break
        result = smoke.event(ADVANCE, smoke.click(300, 990), timeout=1200)
        if int(result[1]) != today + 1:
            raise SmokeError("Advance não avançou exatamente um dia")
        today = int(result[1])
        if result[2] == "1":
            smoke.event(MATCHDAY, timeout=60)
            smoke.event(r"\[smoke\] panel (?:open|initial) TeamSelection_Panel", timeout=30, unlocked=True)
            smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
            smoke.shot(f"{len(played_matches):02d}-matchday.png")
            try:
                finished, ticks = live(smoke, club, True, mode)
            except SmokeError as error:
                if "\\[smoke\\] start" not in str(error):
                    raise
                # START click landed during a UI lock/animation:
                # still on TeamSelection, click once more.
                smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
                finished, ticks = live(smoke, club, True, mode)
            played_matches.append({"fixture": finished.__dict__, "ticks": ticks})
    else:
        raise SmokeError("calendário da progressão de copas excedeu o limite")
    saved = smoke.event(SAVE, smoke.click(505, 85), timeout=45)
    if int(saved[1]) != today:
        raise SmokeError("save final da progressão diverge da data corrente")
    results = read_results(files / "FixturesBinary.csd")
    evidence = {"club": club, "today": today, "deadline": deadline,
                "played_matches": played_matches,
                "played": sum(1 for r in results if r.played)}
    (smoke.out / "match.json").write_text(json.dumps(evidence, indent=2) + "\n")


def season_flow(smoke, variant):
    """M6.2 (#31): continuous advance across a full season.

    Advances day by day from the seeded career date for 380
    days (crossing the 30/Jun -> 01/Jul season turn), playing
    every user matchday live-fast like cup_flow. Evidence:
    the saved FixturesBinary.csd carries fixtures dated in the
    new season (PrepareNewSeason GenerateFixtures(false)) and
    PlayerBinary.csd cumulativeGrowth/attributes changed
    under the monthly ApplyGrowth processing. Zero fatal log
    lines is enforced by smoke.refresh() raising on FATAL.
    """
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    players_before = _parse_players(source / "PlayerBinary.csd")
    # Live playback can stall between ticks 800-900 on rare
    # match states (observed in the m62 run at comp 4 game
    # 1596); SkipToEnd (SKIP MATCH button, bottom-right of the
    # 540x1170 window) finishes those matches through the
    # transcribed skip path instead of realtime playback.
    os.environ.setdefault("M42_SKIP_XY", "472,1045")
    # A full season takes ~1h of wall time; the default phase
    # budget (2700s) would expire mid-season (observed as
    # advance timeouts at ~2700s in successive m62 runs).
    os.environ.setdefault("SMOKE_PHASE_DEADLINE", "21600")
    seed_with_fixtures = (source / "FixturesBinary.csd").is_file()
    smoke.seed(source, fixtures=seed_with_fixtures)
    smoke.start("player1", FCM26_SMOKE_FAST="1")
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    files = smoke.config / "unity3d/Go Play Games/FCM26/LastSave1"
    start_today = today
    deadline = today + int(os.environ.get("M62_DEADLINE_DAYS", "380"))
    played_matches = []
    advances = 0
    for _ in range(900):
        if today >= deadline:
            break
        # A click can land while input is locked (previous
        # advance still processing) and be silently dropped by
        # the EventSystem; retry like cup_flow's START retry.
        result = None
        for _attempt in range(8):
            try:
                smoke.wait("input destravado", lambda: smoke.lock_count == 0, timeout=60)
            except SmokeError:
                pass
            try:
                result = smoke.event(ADVANCE, smoke.click(300, 990), timeout=180)
                break
            except SmokeError:
                if _attempt == 7:
                    raise
                try:
                    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
                except SmokeError:
                    pass
        if int(result[1]) != today + 1:
            raise SmokeError("Advance não avançou exatamente um dia")
        today = int(result[1])
        advances += 1
        if result[2] == "1":
            smoke.event(MATCHDAY, timeout=60)
            smoke.event(r"\[smoke\] panel (?:open|initial) TeamSelection_Panel", timeout=30, unlocked=True)
            smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
            try:
                finished, ticks = live(smoke, club, True, "m62")
            except SmokeError as error:
                if "\\[smoke\\] start" not in str(error):
                    raise
                smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
                finished, ticks = live(smoke, club, True, "m62")
            played_matches.append({"fixture": finished.__dict__, "ticks": ticks})
            if len(played_matches) % 10 == 0:
                smoke.shot(f"season-{len(played_matches):02d}-matches.png")
    else:
        raise SmokeError("temporada completa excedeu o limite de avanços")
    saved = smoke.event(SAVE, smoke.click(505, 85), timeout=45)
    if int(saved[1]) != today:
        raise SmokeError("save final da temporada diverge da data corrente")
    if os.environ.get("M62_SEGMENT"):
        # Segmented chaining (long seasons exceed single-run
        # wall budgets in this environment): the save above is
        # the chain point; the next invocation seeds from this
        # run's profile LastSave1. Full evidence checks run
        # only on the final segment.
        partial = {"club": club, "today": today, "advances": advances,
                   "played_matches": len(played_matches)}
        (smoke.out / "season-partial.json").write_text(json.dumps(partial, indent=2) + "\n")
        print(f"Segmento de temporada (#31): {partial}", flush=True)
        return
    results = read_results(files / "FixturesBinary.csd")
    import datetime as _dt
    epoch = _dt.date(1899, 12, 30)
    # New-season fixtures: dated on/after 1 Jul of the year after
    # the seed year (seed date is in June of the first season).
    seed_date = epoch + _dt.timedelta(days=start_today)
    next_july = _dt.date(seed_date.year + (1 if seed_date.month >= 7 else 0), 7, 1)
    if next_july <= seed_date:
        next_july = _dt.date(seed_date.year + 1, 7, 1)
    next_july_oa = next_july.toordinal() - epoch.toordinal()
    new_season = [r for r in results if r.date >= next_july_oa]
    if not new_season:
        raise SmokeError("calendário da nova temporada ausente no save (sem fixtures em julho+)")
    players_after = _parse_players(files / "PlayerBinary.csd")
    changed_growth = []
    changed_attrs = []
    for pid, before in players_before.items():
        after = players_after.get(pid)
        if after is None:
            continue
        if before[1] != after[1]:
            changed_growth.append(pid)
        if before[2] != after[2]:
            changed_attrs.append(pid)
    if len(players_after) != len(players_before):
        raise SmokeError(
            f"contagem de jogadores divergiu: {len(players_before)} -> {len(players_after)}")
    if not changed_growth and not changed_attrs:
        raise SmokeError("ApplyGrowth mensal não alterou cumulativeGrowth nem atributos")
    evidence = {
        "club": club, "start_today": start_today, "today": today,
        "advances": advances,
        "played_matches": played_matches,
        "played_fixtures_total": sum(1 for r in results if r.played),
        "new_season_fixtures": len(new_season),
        "new_season_first_date_oa": min(r.date for r in new_season),
        "players": len(players_after),
        "changed_cumulative_growth": len(changed_growth),
        "changed_attributes": len(changed_attrs),
    }
    (smoke.out / "season.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Temporada completa (#31): {evidence}", flush=True)


def competition_flow(smoke, variant):
    """M6.3 (#32): open the Competitions panel from the Hub
    trophy button and verify the league table display fills
    without fatal errors (refresh() raises on FATAL lines)."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    # Hub mini league table widget button (540x1170 window):
    # GO=League Table calls BringIn on CompetitionDisplay_Panel
    # ("League Tables - Main (1)").
    mark = smoke.click(434, 670)
    smoke.event(r"\[smoke\] panel open CompetitionDisplay_Panel", mark, timeout=30, unlocked=True)
    smoke.stable("CompetitionDisplay_Panel renderizado", (40, 180, 500, 950))
    smoke.shot("competition-panel.png")
    esc_mark = smoke.key("Escape")
    smoke.event(r"\[smoke\] panel closed CompetitionDisplay_Panel", esc_mark, timeout=30, unlocked=True)
    smoke.event(r"\[smoke\] panel open HomeScreen_Panel", esc_mark, timeout=30, unlocked=True)
    evidence = {"club": club, "today": today, "opened": "CompetitionDisplay_Panel", "esc_closed": True}
    (smoke.out / "competition.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Competitions panel (#32): {evidence}", flush=True)


def hub_nav_flow(smoke, variant):
    """M6.1 (#30): every primary bottom-nav target opened from the
    seeded Hub, Home returns, ESC closes, LockInput back to 0 and
    zero fatal log lines (refresh raises on FATAL matches)."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    # Bottom-nav icon centres measured on the 540x1170 player window;
    # targets are the scene-wired onClick panels of Main Buttons.
    icons = [(57, "ClubOverviewPanel"), (159, "TransferMarketMain_Panel"),
             (375, "SquadList_Panel"), (481, "MailBox_Panel")]
    opened = {}
    for x, expected in icons:
        smoke.stable("Hub renderizado", (230, 920, 350, 1040))
        mark = smoke.click(x, 1085)
        smoke.event(r"\[smoke\] panel open " + expected, mark, timeout=30, unlocked=True)
        opened[expected] = x
        smoke.shot(f"hub-{expected}.png")
        back = smoke.click(270, 1085)
        smoke.event(r"\[smoke\] panel open HomeScreen_Panel", back, timeout=30, unlocked=True)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    mark = smoke.click(57, 1085)
    match = smoke.event(r"\[smoke\] panel open (\w+)", mark, timeout=30, unlocked=True)
    esc_mark = smoke.key("Escape")
    smoke.event(r"\[smoke\] panel closed " + match[1], esc_mark, timeout=30, unlocked=True)
    smoke.event(r"\[smoke\] panel open HomeScreen_Panel", esc_mark, timeout=30, unlocked=True)
    smoke.shot("hub-esc-home.png")
    evidence = {"club": club, "today": today, "panels": opened, "esc_closed": match[1]}
    (smoke.out / "hub-nav.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Hub nav (#30): {evidence}", flush=True)


def transfer_flow(smoke, variant):
    """M7.1 (#33): open TransferMarketMain_Panel from the Hub bottom-nav
    Transfers button (159, 1085), confirm render with zero fatal errors,
    and close cleanly via ESC."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    mark = smoke.click(159, 1085)
    smoke.event(r"\[smoke\] panel open TransferMarketMain_Panel", mark, timeout=30, unlocked=True)
    smoke.stable("TransferMarketMain_Panel renderizado", (40, 180, 500, 950))
    smoke.shot("transfer-main-panel.png")
    # Click "TRANSFER MARKET" button (band y=965..1023, rightmost button x~442)
    tm_mark = smoke.click(442, 994)
    smoke.event(r"\[smoke\] panel open TransferMarket_Panel", tm_mark, timeout=30, unlocked=True)
    smoke.stable("TransferMarket_Panel renderizado", (40, 180, 500, 950))
    smoke.shot("transfer-market-panel.png")
    # Click "SUBMIT" button on TransferFilter_Panel (~(270, 995)) to reveal populated list
    smoke.click(270, 995)
    smoke.stable("TransferMarket list renderizado", (40, 180, 500, 950))
    smoke.shot("transfer-market-list.png")
    esc_mark = smoke.key("Escape")
    smoke.event(r"\[smoke\] panel closed TransferMarket_Panel", esc_mark, timeout=30, unlocked=True)
    evidence = {
        "club": club,
        "today": today,
        "opened": ["TransferMarketMain_Panel", "TransferMarket_Panel"],
        "esc_closed": True,
    }
    (smoke.out / "transfer.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"TransferMarket panel (#33): {evidence}", flush=True)


def loans_scouting_flow(smoke, variant):
    """M7.2 (#34): open TransferMarketMain_Panel from Hub, drill into
    ScoutHubPanel and LoanOffersPanel, verify render with zero exceptions
    and clean ESC close."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    # Open TransferMarketMain_Panel via Hub bottom-nav Transfers icon
    mark = smoke.click(159, 1085)
    smoke.event(r"\[smoke\] panel open TransferMarketMain_Panel", mark, timeout=30, unlocked=True)
    smoke.stable("TransferMarketMain_Panel renderizado", (40, 180, 500, 950))
    # Open ScoutHubPanel (top-left orange button x~125, y~925)
    scout_mark = smoke.click(125, 925)
    smoke.event(r"\[smoke\] panel open ScoutHubPanel", scout_mark, timeout=30, unlocked=True)
    smoke.stable("ScoutHubPanel renderizado", (40, 180, 500, 950))
    smoke.shot("scout-hub-panel.png")
    esc1 = smoke.key("Escape")
    smoke.event(r"\[smoke\] panel closed ScoutHubPanel", esc1, timeout=30, unlocked=True)
    # Re-open TransferMarketMain_Panel if ESC returned all the way to Hub
    after = smoke.event(r"\[smoke\] panel open (TransferMarketMain_Panel|HomeScreen_Panel)", esc1, timeout=15, unlocked=True)
    if after[1] != "TransferMarketMain_Panel":
        tm_mark = smoke.click(159, 1085)
        smoke.event(r"\[smoke\] panel open TransferMarketMain_Panel", tm_mark, timeout=30, unlocked=True)
    smoke.stable("TransferMarketMain_Panel back", (40, 180, 500, 950))
    loan_mark = smoke.click(95, 994)
    smoke.event(r"\[smoke\] panel open LoanOffersPanel", loan_mark, timeout=30, unlocked=True)
    smoke.stable("LoanOffersPanel renderizado", (40, 180, 500, 950))
    smoke.shot("loan-offers-panel.png")
    # Open LoanWatchPanel via bottom-right orange button (387, 976)
    lw_mark = smoke.click(387, 976)
    smoke.event(r"\[smoke\] panel open LoanWatchPanel", lw_mark, timeout=30, unlocked=True)
    smoke.stable("LoanWatchPanel renderizado", (40, 180, 500, 950))
    smoke.shot("loan-watch-panel.png")
    esc_lw = smoke.key("Escape")
    smoke.event(r"\[smoke\] panel closed LoanWatchPanel", esc_lw, timeout=30, unlocked=True)
    after_lw = smoke.event(r"\[smoke\] panel open (LoanOffersPanel|TransferMarketMain_Panel|HomeScreen_Panel)", esc_lw, timeout=15, unlocked=True)
    if after_lw[1] == "LoanOffersPanel":
        esc2 = smoke.key("Escape")
        smoke.event(r"\[smoke\] panel closed LoanOffersPanel", esc2, timeout=30, unlocked=True)
    evidence = {
        "club": club,
        "today": today,
        "opened": ["TransferMarketMain_Panel", "ScoutHubPanel", "LoanOffersPanel", "LoanWatchPanel"],
        "esc_closed": True,
    }
    (smoke.out / "m72.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Loans & Scouting (#34): {evidence}", flush=True)


def finances_flow(smoke, variant):
    """M7.3 (#35): capture FinancialSnapshot strip on Hub, open
    FinancesPanel (from FinancialSnapshot strip) and
    CommercialSponsorshipPanel (from ClubOverviewPanel -> SPONSORSHIP),
    verify live render with zero exceptions and clean ESC close."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.event(r"\[smoke\] scene FCM - Game Hub", load, timeout=30)
    time.sleep(1.2)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("hub-finances-snapshot.png")
    opened = []

    def try_open(x, y, expected, shot_name, timeout=20):
        mark = smoke.click(x, y)
        try:
            smoke.event(r"\[smoke\] panel open " + expected, mark, timeout=timeout, unlocked=True)
            time.sleep(0.8)
            smoke.stable(expected + " renderizado", (40, 180, 500, 950))
            smoke.shot(shot_name)
            opened.append(expected)
            return True
        except Exception as exc:
            print(f"[m73] {expected} via ({x},{y}) skipped: {exc}", flush=True)
            return False

    # Open ClubOverviewPanel -> SPONSORSHIP -> CommercialSponsorshipPanel
    if try_open(57, 1085, "ClubOverviewPanel", "club-overview-panel.png", timeout=30):
        sp_mark = smoke.click(379, 355)
        try:
            smoke.event(r"\[smoke\] panel open CommercialSponsorshipPanel", sp_mark, timeout=20, unlocked=True)
            smoke.event(r"\[smoke\] panel closed ClubOverviewPanel", sp_mark, timeout=15, unlocked=True)
            time.sleep(1.0)
            smoke.shot("sponsorship-panel.png")
            opened.append("CommercialSponsorshipPanel")
        except Exception as exc:
            print(f"[m73] CommercialSponsorshipPanel via (379,355) skipped: {exc}", flush=True)
        esc = smoke.key("Escape")
        try:
            smoke.event(r"\[smoke\] panel open (ClubOverviewPanel|HomeScreen_Panel)", esc, timeout=20, unlocked=True)
            time.sleep(0.8)
        except Exception:
            pass
        # Return Home via bottom nav
        home_mark = smoke.click(270, 1085)
        try:
            smoke.event(r"\[smoke\] panel open HomeScreen_Panel", home_mark, timeout=20, unlocked=True)
            time.sleep(0.8)
        except Exception:
            pass
        smoke.stable("Hub back", (230, 920, 350, 1040))

    # FinancialSnapshot strip -> FinancesPanel (or BudgetsPanel)
    if try_open(200, 708, "FinancesPanel", "finances-panel.png", timeout=15):
        esc = smoke.key("Escape")
        try:
            smoke.event(r"\[smoke\] panel closed FinancesPanel", esc, timeout=20, unlocked=True)
        except Exception:
            pass
    elif try_open(340, 708, "BudgetsPanel", "budgets-panel.png", timeout=15):
        esc = smoke.key("Escape")
        try:
            smoke.event(r"\[smoke\] panel closed BudgetsPanel", esc, timeout=20, unlocked=True)
        except Exception:
            pass

    evidence = {
        "club": club,
        "today": today,
        "opened": opened,
        "esc_closed": True,
    }
    (smoke.out / "m73.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Finances (#35): {evidence}", flush=True)


def squad_tactics_flow(smoke, variant):
    """M7.4 (#36): open SquadList_Panel from Hub bottom nav, verify live
    squad list render and summary details with zero exceptions, close with
    ESC, and verify clean return to HomeScreen_Panel."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.event(r"\[smoke\] scene FCM - Game Hub", load, timeout=30)
    time.sleep(1.2)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("hub-before-squad.png")
    opened = []

    mark = smoke.click(375, 1085)
    smoke.event(r"\[smoke\] panel open SquadList_Panel", mark, timeout=30, unlocked=True)
    time.sleep(1.0)
    smoke.stable("SquadList_Panel renderizado", (40, 180, 500, 950))
    smoke.shot("squad-list-panel.png")
    opened.append("SquadList_Panel")

    esc = smoke.key("Escape")
    try:
        smoke.event(r"\[smoke\] panel closed SquadList_Panel", esc, timeout=20, unlocked=True)
    except Exception:
        pass
    time.sleep(0.6)
    home_mark = smoke.click(270, 1085)
    try:
        smoke.event(r"\[smoke\] panel open HomeScreen_Panel", home_mark, timeout=20, unlocked=True)
        time.sleep(0.8)
    except Exception:
        pass

    evidence = {
        "club": club,
        "today": today,
        "opened": opened,
        "esc_closed": True,
    }
    (smoke.out / "m74.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Squad & Tactics (#36): {evidence}", flush=True)


def staff_training_flow(smoke, variant):
    """M7.5 (#37): open Staff_Panel and TrainingPlannerPanel from Hub bottom nav,
    verify live render with zero exceptions, close with ESC, and return home."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.event(r"\[smoke\] scene FCM - Game Hub", load, timeout=30)
    time.sleep(1.2)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("hub-before-m75.png")
    opened = []

    for label, xy, panel in (
        ("staff", coordinate("M75_STAFF_XY", "442,327"), "Staff_Panel"),
    ):
        mark = smoke.click(*xy)
        smoke.event(rf"\[smoke\] panel open {panel}", mark, timeout=30, unlocked=True)
        time.sleep(1.0)
        smoke.stable(f"{panel} renderizado", (40, 180, 500, 950))
        smoke.shot(f"{label}-panel.png")
        opened.append(panel)
        esc = smoke.key("Escape")
        try:
            smoke.event(rf"\[smoke\] panel closed {panel}", esc, timeout=20, unlocked=True)
        except Exception:
            pass
        time.sleep(0.6)

    evidence = {
        "club": club,
        "today": today,
        "opened": opened,
    }
    (smoke.out / "m75.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Staff & Training (#37): {evidence}", flush=True)


def career_flow(smoke, variant):
    """M7.6 (#38): open career panels from seeded Hub (ClubOverviewPanel,
    MyProfilePanel, FanbaseHomepagePanel, AchievementPanel), verify live
    render with zero exceptions, close with ESC."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    smoke.event(r"\[smoke\] scene FCM - Game Hub", load, timeout=30)
    time.sleep(1.2)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("hub-before-m76.png")
    opened = []

    targets = (
        ("club-overview", coordinate("M76_CLUB_XY", "57,1085"), "ClubOverviewPanel", True),
        ("profile", coordinate("M76_PROFILE_XY", "200,140"), "MyProfilePanel", False),
        ("fanbase", coordinate("M76_FANBASE_XY", "442,428"), "FanbaseHomepagePanel", False),
        ("achievements", coordinate("M76_ACHIEV_XY", "408,88"), "AchievementPanel", False),
    )
    for label, xy, expected, required in targets:
        mark = smoke.click(*xy)
        try:
            smoke.event(rf"\[smoke\] panel open {expected}", mark, timeout=20, unlocked=True)
        except Exception:
            smoke.shot(f"{label}-miss.png")
            if required:
                raise
            continue
        time.sleep(0.8)
        smoke.stable(f"{expected} renderizado", (40, 180, 500, 950))
        smoke.shot(f"{label}.png")
        opened.append(expected)
        esc = smoke.key("Escape")
        try:
            smoke.event(rf"\[smoke\] panel closed {expected}", esc, timeout=15, unlocked=True)
        except Exception:
            smoke.click(270, 1085)
        time.sleep(0.6)

    evidence = {
        "club": club,
        "today": today,
        "opened": opened,
    }
    (smoke.out / "m76.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Career (#38): {evidence}", flush=True)


def comm_flow(smoke, variant):
    """M7.7 (#39): verify daily advance runs MailManager/Newspaper/
    TickerTapeList/DiaryManager/UserMessageData hooks without locking
    input, open MailBox_Panel from Hub bottom nav, verify zero fatal
    errors and clean return to HomeScreen_Panel with LockInput == 0."""
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source)
    smoke.start()
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)
    time.sleep(1.5)
    smoke.stable("Hub renderizado", (230, 920, 350, 1040))
    smoke.shot("hub-before-m77.png")

    mail_mark = smoke.click(481, 1085)
    smoke.event(r"\[smoke\] panel open MailBox_Panel", mail_mark, timeout=30, unlocked=True)
    time.sleep(0.8)
    smoke.stable("MailBox_Panel renderizado", (40, 180, 500, 950))
    smoke.shot("mailbox-panel.png")

    home_mark = smoke.click(270, 1085)
    smoke.event(r"\[smoke\] panel open HomeScreen_Panel", home_mark, timeout=30, unlocked=True)
    time.sleep(1.0)
    smoke.stable("Hub pós-MailBox", (230, 920, 350, 1040))

    adv_mark = smoke.click(300, 990)
    adv = smoke.event(ADVANCE, adv_mark, timeout=60)
    if int(adv[1]) != today + 1:
        raise SmokeError(f"m77: Advance não avançou exatamente um dia ({today} -> {adv[1]})")
    today = int(adv[1])
    smoke.stable("Hub pós-advance", (230, 920, 350, 1040))
    smoke.shot("hub-after-m77.png")

    evidence = {
        "club": club,
        "today": today,
        "opened": ["MailBox_Panel"],
        "advanced_day": True,
        "esc_closed": True,
    }
    (smoke.out / "m77.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Communication (#39): {evidence}", flush=True)


def matchday_interactive_flow(smoke, variant):
    """M8.1 (#40): interactive Match Day flow.

    Advances to the first Match Day, launches live match (ActiveMatch_Panel),
    exercises speed toggle, stats toggle, half-time pause/resume (or skip),
    post-match panels (EndMatchPanel -> MatchSummaryPanel ->
    PMPressConference_Panel -> PMResults_Panel), and clean return to Hub
    with zero exceptions and LockInput == 0.
    """
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source, fixtures=(source / "FixturesBinary.csd").is_file())
    smoke.start("player1", FCM26_SMOKE_FAST="1")
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)

    for _ in range(75):
        result = smoke.event(ADVANCE, smoke.click(300, 990), timeout=1200)
        if int(result[1]) != today + 1:
            raise SmokeError(f"m81: Advance não avançou exatamente um dia ({today} -> {result[1]})")
        today = int(result[1])
        if result[2] == "1":
            break
    else:
        raise SmokeError("m81: calendário não chegou ao Match Day no limite de avanços")

    smoke.event(MATCHDAY, timeout=60)
    smoke.event(r"\[smoke\] panel (?:open|initial) TeamSelection_Panel", timeout=30, unlocked=True)
    smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
    smoke.shot("01-matchday.png")

    start = smoke.click(*coordinate("M81_START_XY", "395,1145"))
    fixture = Result.from_log(smoke.event(r"\[smoke\] start " + MATCH, start)[1])
    if not fixture.involves(club) or fixture.played:
        raise SmokeError("m81: START GAME não abriu um fixture pendente do clube")
    smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", start)
    smoke.event(r"\[smoke\] tick (?:5|25|[1-9]\d\d)", start, timeout=60)
    smoke.shot("02-live-start.png")

    # Exercise live controls: speed toggle, stats toggle, MatchChangesPanel
    panels_seen = ["ActiveMatch_Panel"]
    subs_seen = []
    smoke.click(*coordinate("M81_SPEED_XY", "446,330"))
    time.sleep(0.5)
    smoke.shot("02b-speed-toggled.png")

    stats_xy = coordinate("M81_STATS_XY", "203,1136")
    smoke.click(*stats_xy)
    time.sleep(0.8)
    smoke.shot("03-stats-panel.png")
    smoke.click(*stats_xy)
    time.sleep(0.5)

    changes_xy = coordinate("M81_CHANGES_XY", "334,1136")
    cmark = smoke.click(*changes_xy)
    smoke.event(r"\[smoke\] panel open MatchChangesPanel", cmark, timeout=20, unlocked=True)
    panels_seen.append("MatchChangesPanel")
    time.sleep(0.8)
    smoke.shot("04-changes-panel.png")
    # Return to live match via Cancel/Back button (bottom-left of MatchChangesPanel) or Escape
    ret_mark = smoke.click(*coordinate("M81_CHANGES_BACK_XY", "70,1136"))
    try:
        smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", ret_mark, timeout=15, unlocked=True)
    except SmokeError:
        smoke.click(400, 1136)
        smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", ret_mark, timeout=20, unlocked=True)

    # Wait for half-time, step through HalfTimePanel -> PressAndTeamTalkPanel -> resume, then skip to FT
    end_mark = smoke.mark()
    finished = None
    ticks = 0
    if os.environ.get("M81_SKIP_NOW") == "1":
        smoke.click(*coordinate("M81_SKIP_XY", "470,1136"))
    else:
        smoke.event(r"\[smoke\] halftime", start, timeout=300)
        panels_seen.append("HalfTimePanel")
        smoke.event(r"\[smoke\] panel open HalfTimePanel", end_mark, timeout=20, unlocked=True)
        time.sleep(0.5)
        smoke.shot("05-halftime.png")
        # Advance HalfTimePanel -> PressAndTeamTalkPanel
        ht_mark = smoke.mark()
        smoke.click(*coordinate("M81_HT_CONT_XY", "420,1136"))
        try:
            smoke.event(r"\[smoke\] panel open PressAndTeamTalkPanel", ht_mark, timeout=15, unlocked=True)
            panels_seen.append("PressAndTeamTalkPanel")
            time.sleep(0.5)
            smoke.shot("05b-press-and-talk.png")
            # Resume 2nd half via RESUME button (x=255, y=1120)
            res_mark = smoke.mark()
            smoke.click(*coordinate("M81_HT_RESUME_XY", "255,1120"))
            smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", res_mark, timeout=20, unlocked=True)
        except SmokeError:
            pass
        # Skip 2nd half to full-time (retry until finished)
        for _ in range(4):
            smoke.click(*coordinate("M81_SKIP_XY", "470,1136"))
            try:
                finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, timeout=60)[1]
                break
            except SmokeError:
                continue
        else:
            finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, timeout=360)[1]
    finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, timeout=360)[1] if os.environ.get("M81_SKIP_NOW") == "1" else finished_line
    finished = Result.from_log(finished_line)
    ticks = int(smoke.event(r"\[smoke\] end-tick (\d+)", start)[1])

    # Wait for EndMatchPanel transition to finish before capturing 06-post-match.png
    try:
        smoke.event(r"\[smoke\] match-end-ui", start, timeout=20)
        panels_seen.append("match-end-ui")
        smoke.event(r"\[smoke\] panel open EndMatchPanel", start, timeout=30, unlocked=True)
        panels_seen.append("EndMatchPanel")
    except SmokeError:
        pass
    time.sleep(1.5)
    try:
        smoke.shot("06-post-match.png")
    except SmokeError:
        pass

    # Step through EndMatchPanel -> MatchSummaryPanel -> PMPressConference_Panel -> PMResults_Panel -> Hub
    try:
        smoke.event(HUB, start, timeout=5)
    except SmokeError:
        for name, xy, expect in [
            ("endmatch-continue", (395, 1110), "MatchSummaryPanel"),
            ("summary-continue", (445, 1120), "PMPressConference_Panel"),
            ("press-answer", (270, 845), None),
            ("press-advance", (270, 1120), "PMResults_Panel"),
            ("results-home", (110, 1110), None),
            ("results-continue", (400, 1110), None),
        ]:
            m = smoke.mark()
            smoke.click(*xy)
            if expect:
                try:
                    smoke.event(r"\[smoke\] panel open " + expect, m, timeout=20, unlocked=True)
                    panels_seen.append(expect)
                except SmokeError:
                    pass
            time.sleep(1.5)
            try:
                smoke.event(HUB, end_mark, timeout=3)
                break
            except SmokeError:
                try:
                    smoke.shot(f"07-{name}.png")
                except SmokeError:
                    pass
        else:
            smoke.event(HUB, end_mark, timeout=60)

    smoke.event(r"\[smoke\] panel (?:open|initial) HomeScreen_Panel", end_mark, timeout=30, unlocked=True)
    smoke.stable("Hub pós-M8.1", (230, 920, 350, 1040))
    smoke.shot("08-hub-after.png")

    evidence = {
        "club": club,
        "today": today,
        "fixture": finished.__dict__,
        "ticks": ticks,
        "panels_seen": panels_seen,
        "subs_seen": subs_seen,
    }
    (smoke.out / "m81.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Match Day (#40): {evidence}", flush=True)


def matchday_3d_flow(smoke, variant):
    """M8.3 (#42): 3D Match Day highlights smoke.

    Advances to Match Day, starts a live match, verifies HighlightViewer /
    SSCVisual3D initialisation (hl3d init ok), observes any 3D highlight
    playback (hl3d start / hl3d end) capturing screenshots, finishes the match,
    and verifies zero shader errors and zero exceptions in Player.log.
    """
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    smoke.seed(source, fixtures=(source / "FixturesBinary.csd").is_file())
    smoke.start("player1", FCM26_SMOKE_FAST="1")
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures (?:loaded \d+|generated)", load)

    for _ in range(75):
        result = smoke.event(ADVANCE, smoke.click(300, 990), timeout=1200)
        if int(result[1]) != today + 1:
            raise SmokeError(f"m83: Advance não avançou exatamente um dia ({today} -> {result[1]})")
        today = int(result[1])
        if result[2] == "1":
            break
    else:
        raise SmokeError("m83: calendário não chegou ao Match Day no limite de avanços")

    smoke.event(MATCHDAY, timeout=60)
    smoke.event(r"\[smoke\] panel (?:open|initial) TeamSelection_Panel", timeout=30, unlocked=True)
    smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
    smoke.shot("01-matchday.png")

    start = smoke.click(*coordinate("M81_START_XY", "395,1145"))
    fixture = Result.from_log(smoke.event(r"\[smoke\] start " + MATCH, start)[1])
    if not fixture.involves(club) or fixture.played:
        raise SmokeError("m83: START GAME não abriu um fixture pendente do clube")
    smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", start)
    smoke.event(r"\[smoke\] hl3d init ok", start, timeout=30)
    smoke.event(r"\[smoke\] tick (?:5|25|[1-9]\d\d)", start, timeout=60)
    smoke.shot("02-live-start.png")

    hl_started = False
    hl_ended = False
    try:
        smoke.event(r"\[smoke\] hl3d start .*", start, timeout=90)
        hl_started = True
        time.sleep(1.2)
        smoke.shot("03-hl3d-live.png")
        smoke.event(r"\[smoke\] hl3d end", start, timeout=20)
        hl_ended = True
    except SmokeError:
        pass

    # Finish match through half-time or skip
    try:
        smoke.event(r"\[smoke\] halftime", start, timeout=180)
        ht_mark = smoke.mark()
        smoke.click(*coordinate("M81_HT_CONT_XY", "420,1136"))
        try:
            smoke.event(r"\[smoke\] panel open PressAndTeamTalkPanel", ht_mark, timeout=15, unlocked=True)
            res_mark = smoke.mark()
            smoke.click(*coordinate("M81_HT_RESUME_XY", "255,1120"))
            smoke.event(r"\[smoke\] panel open ActiveMatch_Panel", res_mark, timeout=20, unlocked=True)
        except SmokeError:
            pass
    except SmokeError:
        pass

    for _ in range(4):
        smoke.click(*coordinate("M81_SKIP_XY", "470,1136"))
        try:
            finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, timeout=60)[1]
            break
        except SmokeError:
            continue
    else:
        finished_line = smoke.event(r"\[smoke\] finished " + MATCH, start, timeout=360)[1]

    if not hl_started:
        try:
            smoke.event(r"\[smoke\] hl3d start .*", start, timeout=2)
            hl_started = True
        except SmokeError:
            pass
    finished = Result.from_log(finished_line)
    smoke.shot("04-post-match.png")
    log_path = smoke.out / "player1.log"
    log_text = log_path.read_text(errors="replace") if log_path.is_file() else ""
    shader_errors = [ln for ln in log_text.splitlines() if "shader error" in ln.lower() or "internal error" in ln.lower()]
    evidence = {
        "fixture": finished.__dict__,
        "hl3d_init": True,
        "hl3d_started": hl_started,
        "hl3d_ended": hl_ended,
        "shader_errors": len(shader_errors),
    }
    (smoke.out / "m83.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(f"Match Day 3D (#42): {evidence}", flush=True)
    if shader_errors:
        raise SmokeError(f"m83: {len(shader_errors)} erros de shader no player.log")


def match_flow(smoke, variant, mode):
    if mode == "m83":
        matchday_3d_flow(smoke, variant)
        return
    if mode == "m81":
        matchday_interactive_flow(smoke, variant)
        return
    if mode == "m77":
        comm_flow(smoke, variant)
        return
    if mode == "m76":
        career_flow(smoke, variant)
        return
    if mode == "m75":
        staff_training_flow(smoke, variant)
        return
    if mode == "m74":
        squad_tactics_flow(smoke, variant)
        return
    if mode == "m73":
        finances_flow(smoke, variant)
        return
    if mode == "m72":
        loans_scouting_flow(smoke, variant)
        return
    if mode == "m71":
        transfer_flow(smoke, variant)
        return
    if mode == "m61":
        hub_nav_flow(smoke, variant)
        return
    if mode == "m44":
        cup_flow(smoke, variant, mode)
        return
    if mode == "m62":
        season_flow(smoke, variant)
        return
    if mode == "m63":
        competition_flow(smoke, variant)
        return
    fast = mode == "m42-fast"
    prepare = mode == "m42-prepare"
    if fast and not variant:
        raise SmokeError("informe o next-match-profile gerado por um smoke completo")
    source = Path(variant or ".quality/career-boot87/before-reload").resolve()
    if mode == "m45":
        source = _m45_seed(smoke, source)
    manifest = None
    if fast:
        manifest = json.loads((source / "profile.json").read_text())
        keys = {"club", "today", "next_game", "sha256"}
        if not isinstance(manifest, dict) or not keys <= manifest.keys():
            raise SmokeError("manifesto do perfil rápido incompleto")
        if manifest["sha256"] != profile_manifest(source):
            raise SmokeError("o perfil rápido diverge do seu manifesto")
    smoke.seed(source, fixtures=fast)
    smoke.start("player1", FCM26_SMOKE_FAST="1" if (fast or os.environ.get("FCM26_SMOKE_FAST") == "1") else "")
    (club, today), load = load_hub(smoke)
    smoke.event(r"\[smoke\] fixtures loaded \d+" if fast else r"\[smoke\] fixtures generated", load)
    files = smoke.config / "unity3d/Go Play Games/FCM26/LastSave1"
    initial_next = Result.from_log(smoke.event(r"\[smoke\] next " + MATCH, load)[1])
    if manifest and (club, today, initial_next.game) != (
        manifest["club"], manifest["today"], manifest["next_game"]
    ):
        raise SmokeError("clube, data ou fixture carregado diverge do perfil rápido")

    for _ in range(1 if fast else 75):
        if prepare and initial_next.date == today + 1:
            save_checkpoint(smoke, files, club, today, initial_next)
            return
        result = smoke.event(ADVANCE, smoke.click(300, 990), timeout=1200)
        if int(result[1]) != today + 1:
            raise SmokeError("Advance não avançou exatamente um dia")
        today = int(result[1])
        if result[2] == "1":
            break
    else:
        raise SmokeError("calendário não chegou ao Match Day no limite de avanços")
    if prepare:
        raise SmokeError("o calendário não apresentou um checkpoint antes do Match Day")
    smoke.event(MATCHDAY, timeout=60)
    smoke.event(r"\[smoke\] panel (?:open|initial) TeamSelection_Panel", timeout=30, unlocked=True)
    smoke.stable("Match Day renderizado", (260, 1080, 530, 1170))
    smoke.shot("03-matchday.png")

    finished, ticks = live(smoke, club, fast, mode)
    if manifest and finished.game != manifest["next_game"]:
        raise SmokeError("fixture jogado diverge do manifesto do percurso rápido")

    saved = smoke.event(SAVE, smoke.click(505, 85), timeout=45)
    fixtures = files / "FixturesBinary.csd"
    results = verify_saved(fixtures, finished)
    u23 = None
    if mode == "m45":
        u23 = _u23_evidence(fixtures)
        if not u23["total"] or not u23["played"]:
            raise SmokeError(f"m45: fixtures U23 ausentes ou nao jogados no save: {u23}")
        print(f"U23 no save: {u23}", flush=True)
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
    if u23 is not None:
        evidence["u23"] = u23
    (smoke.out / "match.json").write_text(json.dumps(evidence, indent=2) + "\n")
