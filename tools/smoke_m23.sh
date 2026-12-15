#!/usr/bin/env bash
# Usage: tools/smoke_m23.sh <player-binary> [evidence-dir] [--landscape]
exec bash "$(dirname -- "$0")/smoke_run.sh" m23 "$@"
