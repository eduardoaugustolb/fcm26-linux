#!/usr/bin/env python3
"""Shoot roll reference (#19).

Mirrors the decoded shot probability at 0xededdc: distance
factor min(0.85, 2.6 / (Pow(2.6, 29-y) + Pow(2.5, 10-x))),
atkPower = finishing*3 + attackRating*atkMod, defPower =
goalkeeping*3 + defensiveRating*defMod, catchup factor
1 - min(0.2, CatchupMod*0.04); goal iff prob*100 > roll, else
bands roll<=84 save / 85..95 corner / >95 parry. Structural
pins bind the C# body constants and branch thresholds.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def dist_factor(x: int, y: int) -> float:
    total = 2.6 ** (29 - y) + 2.5 ** (10 - x)
    return min(0.85, 2.6 / total)


def outcome(probability: float, roll: int) -> str:
    if probability > roll:
        return "goal"
    if roll <= 84:
        return "save"
    if roll <= 95:
        return "corner"
    return "parry"


class ShootReferenceTest(unittest.TestCase):
    def test_dist_factor(self) -> None:
        # point-blank central: 2.6 / (2.6^1 + 2.5^0) = 2.6/3.6
        self.assertAlmostEqual(dist_factor(10, 28), 2.6 / 3.6)
        # from halfway: much smaller
        self.assertLess(dist_factor(10, 14), dist_factor(10, 28))
        self.assertGreater(dist_factor(10, 28), dist_factor(0, 0))

    def test_outcome_bands(self) -> None:
        self.assertEqual(outcome(50.0, 49), "goal")
        self.assertEqual(outcome(50.0, 50), "save")
        self.assertEqual(outcome(0.0, 84), "save")
        self.assertEqual(outcome(0.0, 85), "corner")
        self.assertEqual(outcome(0.0, 95), "corner")
        self.assertEqual(outcome(0.0, 96), "parry")
        self.assertEqual(outcome(0.0, 99), "parry")

    def test_shoot_body_pins(self) -> None:
        text = (BODIES / "MatchEngine.Shoot.csbody").read_text(encoding="utf-8")
        for token in (
            "Mathf.Pow(2.6f, 29f - location.y)", "Mathf.Pow(2.5f, 10f - location.x)",
            "0.85f", "GetFinishing(true, 1f) * 3f", "GetGoalkeeping(true, 1f)",
            "Random.Range(0, 100)", "roll <= 84", "roll <= 95",
            "_shotsOnTarget++", "_shotsOffTarget++", "_cornerGiven = true",
            "Parry(new PitchCoord", "GoalScored(scorer, goalType)",
        ):
            self.assertIn(token, text)

    def test_squad_modifier_pins(self) -> None:
        text = (BODIES / "MatchEngine.GetSquadModifier.csbody").read_text(encoding="utf-8")
        for token in ("1.15f", "0.85f", "1.025f", "0.94f", "cachedTeamMods", "cachedStaffMods"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
