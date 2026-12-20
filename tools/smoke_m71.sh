#!/usr/bin/env bash
# Usage: tools/smoke_m71.sh <player-binary> [evidence-dir]
# M7.1 (#33) TransferMarket panel: Hub Transfers opens
# TransferMarketMain_Panel, drills into TransferMarket_Panel
# with populated player list & budgets, and closes cleanly.
exec bash "$(dirname -- "$0")/smoke_run.sh" m71 "$@"
