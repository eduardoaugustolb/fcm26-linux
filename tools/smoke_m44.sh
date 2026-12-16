#!/usr/bin/env bash
# Usage: tools/smoke_m44.sh <player> [evidence-dir]
set -euo pipefail
exec bash "$(dirname -- "$0")/smoke_run.sh" m44 "${@:1:2}"
