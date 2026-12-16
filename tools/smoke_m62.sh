#!/usr/bin/env bash
# Usage: tools/smoke_m62.sh <player-binary> [evidence-dir]
# M6.2 (#31) full-season advance: continuous daily advance across
# the June/July season turn with monthly ApplyGrowth processing.
exec bash "$(dirname -- "$0")/smoke_run.sh" m62 "$@"
