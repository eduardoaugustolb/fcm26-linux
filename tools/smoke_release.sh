#!/usr/bin/env bash
# Usage: tools/smoke_release.sh <player> [evidence-dir]
# Percurso completo do release M5.1 (#9): boot, hub da carreira, Match
# Day ao vivo, save e reload com o mesmo placar (mode m42).
set -euo pipefail
exec bash "$(dirname -- "$0")/smoke_run.sh" m42 "${@:1:2}"
