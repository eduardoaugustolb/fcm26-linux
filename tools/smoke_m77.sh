#!/usr/bin/env bash
# Usage: tools/smoke_m77.sh <player-binary> [evidence-dir]
# M7.7 (#39) Communication: advances 1 day running mail/news/ticker/diary
# hooks, opens MailBox_Panel from Hub, verifies zero exceptions & clean return.
exec bash "$(dirname -- "$0")/smoke_run.sh" m77 "$@"
