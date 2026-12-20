#!/usr/bin/env bash
# Usage: tools/smoke_m73.sh <player-binary> [evidence-dir]
# M7.3 (#35) Finances panels: opens FinancesPanel, FinancialBreakdown_Panel,
# BudgetsPanel and CommercialSponsorshipPanel from Hub, checks zero exceptions
# and ESC close.
exec bash "$(dirname -- "$0")/smoke_run.sh" m73 "$@"
