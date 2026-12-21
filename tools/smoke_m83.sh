#!/usr/bin/env bash
# Usage: tools/smoke_m83.sh <player-binary> [evidence-dir] [profile-source]
# M8.3 (#42) 3D Match Day smoke: boots career, advances to Match Day,
# verifies HighlightViewer / SSCVisual3D initialisation, runs a live match
# capturing screenshots of active Match Day and 3D highlights, and asserts
# zero shader errors and zero exceptions in Player.log.
exec bash "$(dirname -- "$0")/smoke_run.sh" m83 "$@"
