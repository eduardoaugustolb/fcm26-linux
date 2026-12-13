#!/usr/bin/env bash
# Reproducible Linux smoke test for a pipeline-built player:
# boots under Xvfb, waits for the StartUp flow, screenshots, and clicks
# through Login -> LoadSave (CONTINUE slot 1, START NEW GAME slot 1).
#
# Usage: tools/smoke.sh <player-binary> [screenshot-dir]
set -euo pipefail

PLAYER="${1:?player binary is required}"
OUT_DIR="${2:-.quality/smoke}"
mkdir -p "$OUT_DIR"

export DISPLAY=:99
Xvfb :99 -screen 0 600x1300x24 >"$OUT_DIR/xvfb.log" 2>&1 &
XVFB_PID=$!
trap 'kill "$XVFB_PID" 2>/dev/null || true' EXIT
sleep 2

timeout 60 "$PLAYER" -logFile "$PWD/$OUT_DIR/player.log" >"$OUT_DIR/player.out" 2>&1 &
PLAYER_PID=$!
sleep 3

python3 tools/smoke_probe.py --wait 10 --shot "$OUT_DIR/01-loadsave.png" \
  --click 380,420 --click 440,486

if grep -q "NullReferenceException" "$OUT_DIR/player.log"; then
  echo "FAIL: NullReferenceException in $OUT_DIR/player.log" >&2
  grep -m3 -A5 "NullReferenceException" "$OUT_DIR/player.log" >&2 || true
  exit 1
fi
echo "smoke OK: $OUT_DIR/01-loadsave.png (player pid $PLAYER_PID terminated by timeout)"
