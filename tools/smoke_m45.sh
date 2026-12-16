#!/usr/bin/env bash
# Usage: tools/smoke_m45.sh <player> [evidence-dir]
set -euo pipefail
exec bash "$(dirname -- "$0")/smoke_run.sh" m45 "${@:1:2}"
