#!/usr/bin/env bash
# Usage: tools/smoke_m42.sh <player> [evidence-dir] [profile-source] [--fast|--prepare-fast]
set -euo pipefail
mode=m42
count=$#
case "${4:-}" in
  --fast) mode=m42-fast; count=3 ;;
  --prepare-fast) mode=m42-prepare; count=3 ;;
  '') ;;
  *) echo "Opção desconhecida: $4" >&2; exit 2 ;;
esac
exec bash "$(dirname -- "$0")/smoke_run.sh" "$mode" "${@:1:count}"
