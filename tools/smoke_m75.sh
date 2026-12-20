#!/usr/bin/env bash
# Usage: tools/smoke_m75.sh <player-binary> [evidence-dir]
# M7.5 (#37) Staff, Training & Academy: opens Staff_Panel and TrainingPlannerPanel
# from Hub bottom nav, checks zero exceptions and clean ESC close.
exec bash "$(dirname -- "$0")/smoke_run.sh" m75 "$@"
