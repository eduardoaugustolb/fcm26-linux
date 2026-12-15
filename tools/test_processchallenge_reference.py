#!/usr/bin/env python3
"""ProcessChallenge dispatcher reference (#27).

Decoded at 0xee4944: value = (receiverValue +
possession) * (factor(passDist) + dist*0.01), outer =
value + aggressionEffect*(referee+0.08)*(value+
aggression)*0.2, total = defense +
(aggressionEffect+0.2)*aggression + outer; roll in
[0,total): roll<value -> 0, roll<outer -> 2, else 1.
GetAgressionTacticEffect @0xfb3814 is 0.2+0.1*enum.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def factor(pass_dist: int) -> float:
    if pass_dist < 1:
        return 5.0
    if pass_dist < 3:
        return 2.0
    if pass_dist < 5:
        return 1.0
    if pass_dist > 6:
        return 0.25
    return 0.5


def outcome(roll: float, recv: float, poss: float, pass_dist: int, dist: float,
            aggression_effect: float, aggression: float, referee: float,
            defense: float) -> int:
    value = (recv + poss) * (factor(pass_dist) + dist * 0.01)
    outer = value + aggression_effect * (referee + 0.08) * ((value + aggression) * 0.2)
    if roll < value:
        return 0
    if roll < outer:
        return 2
    return 1


class ProcessChallengeReferenceTest(unittest.TestCase):
    def test_factor_bands(self) -> None:
        self.assertEqual([factor(p) for p in (-2, 0, 1, 2, 3, 4, 5, 6, 7, 12)],
                         [5.0, 5.0, 2.0, 2.0, 1.0, 1.0, 0.5, 0.5, 0.25, 0.25])

    def test_outcome_bands(self) -> None:
        kw = dict(recv=10.0, poss=20.0, pass_dist=3, dist=10.0,
                  aggression_effect=0.3, aggression=50.0, referee=0.5,
                  defense=25.0)
        # value = 30 * (1 + 0.1) = 33; outer = 33 + 0.3*0.58*83*0.2 = 35.89...
        self.assertEqual(outcome(10.0, **kw), 0)
        self.assertEqual(outcome(34.0, **kw), 2)
        self.assertEqual(outcome(1000.0, **kw), 1)

    def test_bodies_pin(self) -> None:
        text = (BODIES / "MatchEngine.ProcessChallenge.csbody").read_text(encoding="utf-8")
        for token in (
            "GetReceiverValue(targetLoc.y, atkMod)", "GetPossession(true, atkMod)",
            "GetAgressionTacticEffect()", "refereePersonality + 0.08f",
            "0.01f", "0.2f", "_aggression", "GetDefense(true, GetSquadModifier(1 - _teamOnBall))",
            "if (roll < value)", "return 2;", "return 0;", "return 1;",
        ):
            self.assertIn(token, text)
        agg = (BODIES / "MatchSquad.GetAgressionTacticEffect.csbody").read_text(encoding="utf-8")
        self.assertIn("0.2f + 0.1f * (int)GetAgressionTactic(true)", agg)
        foul = (BODIES / "MatchEngine.Foul.csbody").read_text(encoding="utf-8")
        for token in ("_foulsInHalf++", "_foulsMade++", "MatchRatingEvent.Foul",
                      "_penaltyGiven = true", "_freekickGiven = true",
                      "PlayingPosition.GK"):
            self.assertIn(token, foul)


if __name__ == "__main__":
    unittest.main()
