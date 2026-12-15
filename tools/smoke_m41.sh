#!/usr/bin/env bash
# Usage: tools/smoke_m41.sh <player-binary> [evidence-dir] [profile-source]
exec bash "$(dirname -- "$0")/smoke_run.sh" m41 "$@"
