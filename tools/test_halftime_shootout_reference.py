#!/usr/bin/env python3
"""HalfTime / shootout reference (#19).

Pins the decoded period transitions (@0xee1794: ticks
450/900/1050/1200 with _halfTime targets 900/1050/1200) and
the ShootoutPenalty taker/outcome rules (@0xedb814:
highest GetFinishing without _tookPenalty, forceEndShootout
branches, roll <= 59 fallback) to the shipped bodies.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class HalfTimeShootoutReferenceTest(unittest.TestCase):
    def test_halftime_periods(self) -> None:
        text = (BODIES / "MatchEngine.HalfTime.csbody").read_text(encoding="utf-8")
        for token in (
            "_halfTime = 900;", "_matchTicks = 450;", "EndOfHalf_Event(1)",
            "_halfTime = 1050;", "_matchTicks = 900;", "MatchDur += ExtraTimeDur;",
            "_halfTime = 1200;", "_matchTicks = 1050;", "EndOfHalf_Event(3)",
            "_matchTicks = 1200;", "EndOfHalf_Event(4)", "_isShootOut = true;",
            "PenaltyShootout_Event()", "ApplyTeamTalkFitnessChanges(_teams[0], 4f)",
        ):
            self.assertIn(token, text)

    def test_shootout_penalty_rules(self) -> None:
        text = (BODIES / "MatchEngine.ShootoutPenalty.csbody").read_text(encoding="utf-8")
        for token in (
            "new PitchCoord(10, 25)", "_tookPenalty", "GetFinishing()",
            "forceEndShootout == 1", "forceEndShootout == 0", "roll <= 59",
            "KeeperSave(true, ShotType.Penalty, taker)",
            "GoalScored(taker, ShotType.Penalty)",
        ):
            self.assertIn(token, text)

    def test_penalty_shootout_loop(self) -> None:
        text = (BODIES / "MatchEngine.PenaltyShootout.csbody").read_text(encoding="utf-8")
        for token in (
            "PenaltyShootout_Event()", "_stateIndex = 1;", "_teamOnBall = 1;",
            "forceEndShootout = -1;", "ShootoutPenalty();", "shootoutOver = true;",
        ):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
