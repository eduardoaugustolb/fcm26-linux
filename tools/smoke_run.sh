#!/usr/bin/env bash
set -euo pipefail

mode="${1:?cenário obrigatório}"
player="$(realpath -e -- "${2:?player obrigatório}")"
if [[ ! -x "$player" || ! -f "$player" ]]; then
  echo "Player inválido: $player" >&2
  exit 1
fi
out="${3:-.quality/$mode}"
mkdir -p -- "$out"
run="$(mktemp -d -- "$(realpath -- "$out")/run-XXXXXX")"
echo "Evidências do smoke: $run"
case "$player" in
  */unity-build/incremental/*/linux/FCM26.x86_64)
    workspace="$(dirname -- "$(dirname -- "$player")")"
    exec 9<"$workspace/../../incremental.lock"
    flock -sn 9 || { echo "Rebuild incremental em execução" >&2; exit 1; }
    if [[ ! -s "$workspace/latest.json" ]]; then
      echo "O workspace incremental não publicou um build válido" >&2
      exit 1
    fi
    ;;
esac
exec python3 "$(dirname -- "$0")/smoke_player.py" "$mode" "$player" "$run" "${4:-}"
