#!/usr/bin/env bash
# Usage: tools/smoke_m61.sh <player-binary> [evidence-dir]
# M6.1 (#30) Hub navigation: primary nav panels open/return/ESC.
exec bash "$(dirname -- "$0")/smoke_run.sh" m61 "$@"
