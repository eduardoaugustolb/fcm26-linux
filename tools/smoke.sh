#!/usr/bin/env bash
# Usage: tools/smoke.sh <player-binary> [evidence-dir]
exec bash "$(dirname -- "$0")/smoke_run.sh" smoke "$@"
