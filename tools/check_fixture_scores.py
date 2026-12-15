#!/usr/bin/env python3
"""Score evidence from a saved FixturesBinary.csd (#19).

Record layout (28 bytes, Fixture.Serialize @0x10815e8):
compID(1) gameID(4) OADate(4) round(1) replay(4)
played(1) homeScore(1) awayScore(1) homePens(1) awayPens(1)
homeTeamID(4) awayTeamID(4) fixtureType(1) at offsets
0/1/5/9/10/14/15/16/17/18/19/23/27.

Usage: check_fixture_scores.py <FixturesBinary.csd>
Prints played/scoreless counts and exits 1 when no played
fixture carries a non-zero score (the collapsed 0-0 bug).
"""

from __future__ import annotations

import statistics
import sys
from pathlib import Path

RECORD = 28


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__)
        return 2
    data = Path(argv[1]).read_bytes()
    if len(data) % RECORD != 0:
        print(f"WARN: size {len(data)} is not a multiple of {RECORD}")
    records = [data[i:i + RECORD] for i in range(0, len(data) - RECORD + 1, RECORD)]
    played = [r for r in records if r[14]]
    scored = [r for r in played if r[15] or r[16]]
    totals = [r[15] + r[16] for r in played]
    print(f"records={len(records)} played={len(played)} with_goals={len(scored)}")
    if played:
        print(f"scoreless={len(played) - len(scored)}/{len(played)} "
              f"mean_total={statistics.mean(totals):.2f} max_total={max(totals)}")
        sample = [(r[15], r[16]) for r in played[:12]]
        print(f"first_played_scores={sample}")
    if not scored:
        print("FAIL: no played fixture has a non-zero score")
        return 1
    print("OK: played fixtures carry non-zero scores")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
