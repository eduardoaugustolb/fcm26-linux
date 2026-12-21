#!/usr/bin/env bash
# Usage: tools/smoke_m81.sh <player-binary> [evidence-dir] [profile-source]
# M8.1 (#40) Match Day interactivity: boots career, advances to Match Day,
# starts live match, toggles speed/stats, opens MatchChangesPanel and performs
# a substitution, finishes match through EndMatch -> MatchSummary ->
# PMPressConference -> PMResults -> Hub with zero exceptions.
exec bash "$(dirname -- "$0")/smoke_run.sh" m81 "$@"
