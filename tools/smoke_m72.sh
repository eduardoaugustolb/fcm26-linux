#!/usr/bin/env bash
# Usage: tools/smoke_m72.sh <player-binary> [evidence-dir]
# M7.2 (#34) Loans & Scouting panels: Hub Transfers opens
# TransferMarketMain_Panel, drills into ScoutHubPanel and
# LoanOffersPanel, checks zero exceptions and ESC close.
exec bash "$(dirname -- "$0")/smoke_run.sh" m72 "$@"
