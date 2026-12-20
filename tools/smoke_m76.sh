#!/usr/bin/env bash
# Usage: tools/smoke_m76.sh <player-binary> [evidence-dir]
# M7.6 (#38) Career, Board, Morale, Fanbase & Jobs: opens ClubOverviewPanel
# and career panels from Hub, checks zero exceptions and clean ESC close.
exec bash "$(dirname -- "$0")/smoke_run.sh" m76 "$@"
