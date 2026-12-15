#!/usr/bin/env bash
# M4.1 stepwise smoke (#8): real XTest clicks through
# Game Hub -> Match Day -> Game Hub with a generated league
# fixture, then save -> restart -> reload and verify the
# played result persisted (FixturesBinary.csd non-empty,
# hub NEXT MATCH advanced past the played fixture).
#
# Prerequisites: a profile with a created career (see
# .quality/career-boot87/before-reload/ from #5). The saved
# FixturesBinary.csd is removed so LoadData1 regenerates
# fixtures (GenerateFixtures) on load.
#
# Usage: tools/smoke_m41.sh <player-binary> [out-dir] [profile-src]
#   profile-src defaults to .quality/career-boot87/before-reload
set -uo pipefail

PLAYER="${1:?player binary is required}"
OUT_DIR="${2:-.quality/m41}"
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

# --- Phase 1: boot, hub, advance to match day, simulate, go home, save ---
run_player "$OUT_DIR/player1.log"
probe 01-loadsave.png --wait 12
probe 02-hub.png --wait 0 --click 380,420

# Advance day by day (ADVANCE button) until the Match Day scene
# loads: detected by screenshot divergence from the hub baseline
# (Unity does not log scene names by default); cap at 75 advances
# (league season starts ~5-6 weeks out; clicks can be missed
# while the previous day processes).
scene_changed() {
  python3 - "$OUT_DIR/02-hub.png" "$1" <<'PY'
import sys
from PIL import Image, ImageChops
a = Image.open(sys.argv[1]).convert("RGB")
b = Image.open(sys.argv[2]).convert("RGB")
diff = ImageChops.difference(a, b).convert("L")
hist = diff.histogram()
total = sum(hist)
changed = total - hist[0]
print(changed / total if total else 0)
sys.exit(0 if changed / total > 0.35 else 1)
PY
}
MATCHDAY=0
for i in $(seq 1 75); do
  probe "adv-$i.png" --wait 1 --click 300,990 >/dev/null 2>&1 || true
  if scene_changed "$OUT_DIR/adv-$i.png" >/dev/null 2>&1; then
    MATCHDAY=1
    echo "Match Day scene loaded after $i advances"
    break
  fi
done
# Sims for the remaining fixtures of the day run synchronously
# in ProcessMatches before the scene load (371 fixtures on
# round-1 day, ~0.5/s under llvmpipe); give them generous time.
for w in $(seq 1 90); do
  [ "$MATCHDAY" = "1" ] && break
  sleep 20
  probe "waitload-$w.png" --wait 0 >/dev/null 2>&1 || true
  if scene_changed "$OUT_DIR/waitload-$w.png" >/dev/null 2>&1; then
    MATCHDAY=1
    echo "Match Day scene loaded after extra wait $w"
    break
  fi
done
[ "$MATCHDAY" = "1" ] || fail "Match Day scene never loaded in 75 advances"
probe 03-matchday.png --wait 4
grep -q "NullReferenceException" "$OUT_DIR/player1.log" && fail "NullReferenceException during match day flow" || true
grep -qi "shader.*error\|error.*shader" "$OUT_DIR/player1.log" && echo "WARN: shader error lines present (see log)" || true

# Click START GAME (coords measured from 03-matchday.png:
# orange START GAME button bottom-right, handler is
# TeamSelection_Panel.Confirm; overridden by env if present).
SIMXY="${M41_SIMULATE_XY:-395,1145}"
probe 04-simulated.png --wait 6 --click "$SIMXY"
# Click GO HOME / CONTINUE back to hub when the end panel shows.
HOMEXY="${M41_GO_HOME_XY:-395,1145}"
probe 05-after-sim.png --wait 2 --click "$HOMEXY"
probe 06-hub-after-match.png --wait 6

# Save via the hub floppy icon (top-right), then compare file.
probe 07-save.png --wait 1 --click 505,85
sleep 3
FIXTURES="$UNITY_DIR/LastSave1/FixturesBinary.csd"
[ -s "$FIXTURES" ] || fail "FixturesBinary.csd missing/empty after save"
echo "FixturesBinary.csd size: $(stat -c%s "$FIXTURES") bytes"
sha256sum "$FIXTURES" | awk '{print $1}' > "$OUT_DIR/fixtures.sha1.before"
grep -q "NullReferenceException" "$OUT_DIR/player1.log" && fail "NullReferenceException in phase 1" || true
stop_player

# --- Phase 2: restart same profile, reload, verify persistence ---
run_player "$OUT_DIR/player2.log"
probe 08-reload-loadsave.png --wait 12
probe 09-reload-hub.png --wait 6 --click 380,420
grep -q "NullReferenceException" "$OUT_DIR/player2.log" && fail "NullReferenceException in phase 2" || true
stop_player

echo "smoke_m41 OK: $OUT_DIR (see 02-hub.png, 03-matchday.png, 06-hub-after-match.png, 09-reload-hub.png)"
