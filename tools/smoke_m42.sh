#!/usr/bin/env bash
# Usage: tools/smoke_m42.sh <player-binary> [evidence-dir] [profile-source]
exec bash "$(dirname -- "$0")/smoke_run.sh" m42 "$@"
