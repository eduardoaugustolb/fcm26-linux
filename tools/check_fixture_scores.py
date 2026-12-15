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

if __package__:
    from .smoke_fixtures import read_results
else:
    from smoke_fixtures import read_results


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__)
        return 2
    try:
        records = read_results(Path(argv[1]))
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    played = [r for r in records if r.played]
    scored = [r for r in played if r.home_score or r.away_score]
    totals = [r.home_score + r.away_score for r in played]
    print(f"records={len(records)} played={len(played)} with_goals={len(scored)}")
    if played:
        print(f"scoreless={len(played) - len(scored)}/{len(played)} "
              f"mean_total={statistics.mean(totals):.2f} max_total={max(totals)}")
        sample = [(r.home_score, r.away_score) for r in played[:12]]
        print(f"first_played_scores={sample}")
    if not scored:
        print("FAIL: no played fixture has a non-zero score")
        return 1
    print("OK: played fixtures carry non-zero scores")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
