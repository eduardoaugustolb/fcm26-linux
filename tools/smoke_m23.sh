#!/usr/bin/env bash
# M2.3 stepwise smoke (#15): real XTest clicks/keys through the boot/saves
# flow (Login -> LoadSave -> START NEW GAME -> dataset panel), one
# screenshot per step plus assertions on the player log ([ui] handler
# lines and the [ui-lock] counter returning to 0).
#
# Portrait coordinates were measured on the 600x1300 Xvfb capture of the
# 540x1170 player window (orange/blue button bounding boxes).
#
# Usage: tools/smoke_m23.sh <player-binary> [out-dir] [--landscape]
set -euo pipefail

PLAYER="${1:?player binary is required}"
OUT_DIR="${2:-.quality/m23}"
MODE="${3:-portrait}"
mkdir -p "$OUT_DIR"

PROFILE="$OUT_DIR/profile"
rm -rf "$PROFILE"
mkdir -p "$PROFILE"

export DISPLAY=:99
if [ "$MODE" = "--landscape" ]; then
  SCREEN_W=1280; SCREEN_H=720
  PLAYER_ARGS=(-screen-width 1280 -screen-height 720 -screen-fullscreen 0)
else
  SCREEN_W=600; SCREEN_H=1300
  PLAYER_ARGS=()
fi

Xvfb :99 -screen 0 "${SCREEN_W}x${SCREEN_H}x24" >"$OUT_DIR/xvfb.log" 2>&1 &
XVFB_PID=$!
cleanup() {
  kill "$XVFB_PID" 2>/dev/null || true
  kill "${PLAYER_PID:-}" 2>/dev/null || true
}
trap cleanup EXIT
sleep 2

XDG_CONFIG_HOME="$PWD/$PROFILE" timeout 300 "$PLAYER" "${PLAYER_ARGS[@]}" \
  -logFile "$PWD/$OUT_DIR/player.log" >"$OUT_DIR/player.out" 2>&1 &
PLAYER_PID=$!
sleep 3

probe() {
  local shot="$1"; shift
  python3 tools/smoke_probe.py --display :99 --width "$SCREEN_W" --height "$SCREEN_H" \
    --shot "$OUT_DIR/$shot" "$@"
}

fail() {
  echo "FAIL: $*" >&2
  exit 1
}

if [ "$MODE" = "--landscape" ]; then
  # Landscape is a validated fallback, not the default framing (M2.3
  # decision): primary buttons stay visible in the centered portrait
  # column; portrait hitboxes do not map reliably (grid probe 2026-12-14).
  probe 01-landscape-boot.png --wait 14
  probe 02-landscape-settings.png --wait 0 --click 1188,622
  probe 03-landscape-esc.png --wait 0 --key Escape
else
  probe 01-boot.png --wait 14

  # Settings gear on the LoadSave bottom bar must open the settings panel.
  probe 02-settings.png --wait 0 --click 502,1017
  # ESC leaves settings (m_allowBackOnEsc=1 via BasePanel.Update).
  probe 03-settings-esc.png --wait 0 --key Escape

  # Social icons fire their handlers (log evidence; browser launch is a no-op headless).
  probe 04-social.png --wait 0 --click 90,915
  probe 04b-social-fb.png --wait 0 --click 253,915
  probe 04c-social-forum.png --wait 0 --click 445,915

  # START NEW GAME opens the Select DataSet overlay above LoadSave.
  probe 05-dataset.png --wait 0 --click 300,445
  # ESC mirrors BACK on the dataset panel (M2.3 desktop addition).
  probe 06-dataset-esc.png --wait 0 --key Escape

  probe 07-dataset.png --wait 0 --click 300,445
  # BACK button returns from the dataset panel.
  probe 08-after-back.png --wait 0 --click 269,1081

  probe 09-dataset.png --wait 0 --click 300,445
  # LATEST TRANSFER DATA proceeds into the new-game flow.
  probe 10-post-dataset.png --wait 0 --click 269,686

  grep -q "\[ui\] OnTwitter" "$OUT_DIR/player.log" \
    || fail "OnTwitter handler did not fire (no [ui] OnTwitter in player.log)"
  grep -q "\[ui\] OnFaceBook" "$OUT_DIR/player.log" \
    || fail "OnFaceBook handler did not fire (no [ui] OnFaceBook in player.log)"
  grep -q "\[ui\] OnForum" "$OUT_DIR/player.log" \
    || fail "OnForum handler did not fire (no [ui] OnForum in player.log)"
  grep -q "\[ui-lock\] UnlockInput count=0" "$OUT_DIR/player.log" \
    || fail "lock counter never returned to 0"
  last_lock=$(grep "\[ui-lock\]" "$OUT_DIR/player.log" | tail -1)
  case "$last_lock" in
    *"count=0") ;;
    *) fail "last lock state is not 0: $last_lock" ;;
  esac
fi

if grep -q "NullReferenceException" "$OUT_DIR/player.log"; then
  grep -m3 -A5 "NullReferenceException" "$OUT_DIR/player.log" >&2 || true
  fail "NullReferenceException in player.log"
fi

echo "smoke-m23 OK ($MODE): evidence in $OUT_DIR"
