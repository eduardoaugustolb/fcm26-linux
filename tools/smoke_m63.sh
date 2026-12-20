#!/usr/bin/env bash
# Usage: tools/smoke_m63.sh <player-binary> [evidence-dir]
# M6.3 (#32) Competitions panel: Hub trophy opens the
# competition display with the league table filled.
exec bash "$(dirname -- "$0")/smoke_run.sh" m63 "$@"
