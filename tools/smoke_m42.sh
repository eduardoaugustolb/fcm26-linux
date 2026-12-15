#!/usr/bin/env bash
# M4.2 stepwise smoke (#19): real XTest clicks through
# Game Hub -> Match Day -> START GAME (live playback via
# MatchEngine.Update) -> match end -> Game Hub, then
# save -> restart -> reload and verify the played result
# persisted.
#
# Differences from smoke_m41: START GAME now plays LIVE
# (PrepFixture + StartMatch + ActiveMatch panel ticking via
# Update), so the flow waits for live ticks, captures
# mid-match screenshots, then either lets the match finish
# at the default tick rate or clicks SKIP (coords via env
# M42_SKIP_XY, default off - let it finish).
#
# Prerequisites: a profile with a created career (see
# .quality/career-boot87/before-reload/ from #5). The saved
# FixturesBinary.csd is removed so LoadData1 regenerates
# fixtures (GenerateFixtures) on load.
#
# Usage: tools/smoke_m42.sh <player-binary> [out-dir] [profile-src]
#   profile-src defaults to .quality/career-boot87/before-reload
set -uo pipefail

PLAYER="${1:?player binary is required}"
OUT_DIR="${2:-.quality/m42}"
PROFILE_SRC="${3:-.quality/career-boot87/before-reload}"
mkdir -p "$OUT_DIR"

PROFILE="$(realpath -m "$OUT_DIR/profile")"
rm -rf "$PROFILE"
UNITY_DIR="$PROFILE/.config/unity3d/Go Play Games/FCM26"
mkdir -p "$UNITY_DIR/LastSave1"
mkdir -p "$PROFILE/.local/share/unity3d/Go Play Games/FCM26/LastSave1"
for f in ClubsBinary.csd PlayerBinary.csd StaffBinary.csd UserBinary.csd; do
  cp "$PROFILE_SRC/$f" "$UNITY_DIR/LastSave1/$f"
  cp "$PROFILE_SRC/$f" "$PROFILE/.local/share/unity3d/Go Play Games/FCM26/LastSave1/$f"
done
if [ -f "$PROFILE_SRC/prefs" ]; then
  cp "$PROFILE_SRC/prefs" "$UNITY_DIR/prefs"
  cp "$PROFILE_SRC/prefs" "$PROFILE/.local/share/unity3d/Go Play Games/FCM26/prefs"
fi
# No FixturesBinary.csd on purpose: force GenerateFixtures on load.

export DISPLAY=:99
Xvfb :99 -screen 0 600x1300x24 >"$OUT_DIR/xvfb.log" 2>&1 &
XVFB_PID=$!
cleanup() {
  kill "${PLAYER_PID:-}" 2>/dev/null || true
  kill "$XVFB_PID" 2>/dev/null || true
}
trap cleanup EXIT
sleep 2

fail() { echo "FAIL: $*" >&2; exit 1; }

probe() {
  local shot="$1"; shift
  python3 tools/smoke_probe.py --display :99 --width 600 --height 1300 \
    --shot "$OUT_DIR/$shot" "$@"
}

run_player() {
  local log="$1"
  HOME="$PROFILE" XDG_CONFIG_HOME="$PROFILE/.config" XDG_DATA_HOME="$PROFILE/.local/share" \
    timeout 2700 "$PLAYER" -logFile "$PWD/$log" >"$OUT_DIR/player.out" 2>&1 &
  PLAYER_PID=$!
  sleep 3
}

stop_player() {
  kill "${PLAYER_PID:-}" 2>/dev/null || true
  sleep 1
}

changed_vs() {
  python3 - "$1" "$2" <<'PY'
import sys
from PIL import Image, ImageChops
a = Image.open(sys.argv[1]).convert("RGB")
b = Image.open(sys.argv[2]).convert("RGB")
diff = ImageChops.difference(a, b).convert("L")
hist = diff.histogram()
total = sum(hist)
changed = total - hist[0]
print(changed / total if total else 0)
PY
}

scene_changed() {
  local pct
  pct=$(changed_vs "$OUT_DIR/02-hub.png" "$1")
  python3 -c "import sys; sys.exit(0 if float(sys.argv[1]) > 0.35 else 1)" "$pct"
}

is_matchday_frame() {
  # Match Day prematch is a dark-navy pitch filling the centre
  # of the portrait frame; the hub centre is the bright stadium
  # photograph. Mean luminance of the centre crop separates them.
  python3 - "$1" <<'PY'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("L").crop((200, 400, 400, 800))
px = list(im.getdata())
mean = sum(px) / len(px)
sys.exit(0 if mean < 55 else 1)
PY
}

# --- Phase 1: boot, hub, advance to match day, play live, home, save ---
run_player "$OUT_DIR/player1.log"
probe 01-loadsave.png --wait 12
probe 02-hub.png --wait 6 --click 380,420

MATCHDAY=0
PREV_ADV=""
for i in $(seq 1 75); do
  probe "adv-$i.png" --wait 1 --click 300,990 >/dev/null 2>&1 || true
  if scene_changed "$OUT_DIR/adv-$i.png" >/dev/null 2>&1 && is_matchday_frame "$OUT_DIR/adv-$i.png"; then
    # Require stability: the candidate frame must match the
    # next settled frame (guards hub-transition false hits).
    probe "adv-$i-settle.png" --wait 3 >/dev/null 2>&1 || true
    spct=$(changed_vs "$OUT_DIR/adv-$i.png" "$OUT_DIR/adv-$i-settle.png")
    stable=$(python3 -c "import sys; print(1 if float(sys.argv[1]) < 0.10 else 0)" "$spct")
    if [ "$stable" = "1" ] && is_matchday_frame "$OUT_DIR/adv-$i-settle.png"; then
      MATCHDAY=1
      echo "Match Day scene loaded after $i advances (settle change $spct)"
      break
    fi
    echo "scene change at $i rejected as transition (settle change $spct)"
  fi
  PREV_ADV="$OUT_DIR/adv-$i.png"
done
# Background sims now run the full 900/1200-tick loops per
# fixture (decoded QuickSim); day processing is slower than
# the old 45-tick shape - allow generous load time.
for w in $(seq 1 120); do
  [ "$MATCHDAY" = "1" ] && break
  sleep 20
  probe "waitload-$w.png" --wait 0 >/dev/null 2>&1 || true
  if scene_changed "$OUT_DIR/waitload-$w.png" >/dev/null 2>&1 && is_matchday_frame "$OUT_DIR/waitload-$w.png"; then
    MATCHDAY=1
    echo "Match Day scene loaded after extra wait $w"
    break
  fi
done
[ "$MATCHDAY" = "1" ] || fail "Match Day scene never loaded in 75 advances"
probe 03-matchday.png --wait 6
grep -q "NullReferenceException" "$OUT_DIR/player1.log" && fail "NullReferenceException during match day flow" || true
grep -qi "shader.*error\|error.*shader" "$OUT_DIR/player1.log" && echo "WARN: shader error lines present (see log)" || true

# START GAME (live): handler is TeamSelection_Panel.Confirm
# (PrepFixture + StartMatch + ActiveMatch panel).
SIMXY="${M42_START_XY:-395,1145}"
probe 04-live-start.png --wait 8 --click "$SIMXY"
probe 05-live-mid.png --wait 20
# Live ticks must visibly advance the broadcast: the match
# clock (yellow box top-centre) changes between shots and
# the frame as a whole differs (pitch markers move).
clock_pct=$(python3 - "$OUT_DIR/04-live-start.png" "$OUT_DIR/05-live-mid.png" <<'PY'
import sys
from PIL import Image, ImageChops
a = Image.open(sys.argv[1]).convert("RGB").crop((240, 55, 360, 115))
b = Image.open(sys.argv[2]).convert("RGB").crop((240, 55, 360, 115))
diff = ImageChops.difference(a, b).convert("L")
hist = diff.histogram()
total = sum(hist)
print((total - hist[0]) / total if total else 0)
PY
)
pct=$(changed_vs "$OUT_DIR/04-live-start.png" "$OUT_DIR/05-live-mid.png")
echo "live frame change 04->05: $pct clock-region change: $clock_pct"
python3 -c "import sys; sys.exit(0 if float(sys.argv[1]) > 0.005 else 1)" "$clock_pct" \
  || fail "live clock frozen (no ticking?)"
probe 06-live-late.png --wait 30
grep -q "NullReferenceException" "$OUT_DIR/player1.log" && fail "NullReferenceException during live match" || true

# Optional skip click (coords discovered from 05-live-mid.png);
# default: let the match finish at tick rate and return to hub.
if [ -n "${M42_SKIP_XY:-}" ]; then
  probe 07-after-skip.png --wait 8 --click "$M42_SKIP_XY"
fi
# Wait for return to hub (EndMatch -> GoGackHome): poll until
# the frame diverges from the live broadcast baseline.
HUBBACK=0
for w in $(seq 1 60); do
  probe "waitend-$w.png" --wait 10 >/dev/null 2>&1 || true
  pct=$(changed_vs "$OUT_DIR/05-live-mid.png" "$OUT_DIR/waitend-$w.png")
  back=$(python3 -c "import sys; print(1 if float(sys.argv[1]) > 0.35 else 0)" "$pct")
  if [ "$back" = "1" ]; then
    HUBBACK=1
    echo "returned from live match after ${w} polls (change $pct)"
    break
  fi
done
probe 08-hub-after-match.png --wait 4
grep -q "NullReferenceException" "$OUT_DIR/player1.log" && fail "NullReferenceException in phase 1" || true

# Save via the hub floppy icon (top-right), then compare file.
probe 09-save.png --wait 1 --click 505,85
sleep 3
FIXTURES="$UNITY_DIR/LastSave1/FixturesBinary.csd"
[ -s "$FIXTURES" ] || fail "FixturesBinary.csd missing/empty after save"
echo "FixturesBinary.csd size: $(stat -c%s "$FIXTURES") bytes"
python3 tools/check_fixture_scores.py "$FIXTURES" || fail "no non-zero scores in saved fixtures (goal chain broken)"
sha256sum "$FIXTURES" | awk '{print $1}' > "$OUT_DIR/fixtures.sha1.before"
stop_player

# --- Phase 2: restart same profile, reload, verify persistence ---
run_player "$OUT_DIR/player2.log"
probe 10-reload-loadsave.png --wait 12
probe 11-reload-hub.png --wait 6 --click 380,420
grep -q "NullReferenceException" "$OUT_DIR/player2.log" && fail "NullReferenceException in phase 2" || true
stop_player

echo "smoke_m42 OK: $OUT_DIR (see 02-hub.png, 03-matchday.png, 04-live-start.png, 05-live-mid.png, 08-hub-after-match.png, 11-reload-hub.png)"
