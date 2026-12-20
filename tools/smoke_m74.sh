#!/usr/bin/env bash
# Usage: tools/smoke_m74.sh <player-binary> [evidence-dir]
# M7.4 (#36) Squad & Tactics: opens SquadList_Panel from Hub bottom nav,
# checks zero exceptions and ESC close.
exec bash "$(dirname -- "$0")/smoke_run.sh" m74 "$@"
