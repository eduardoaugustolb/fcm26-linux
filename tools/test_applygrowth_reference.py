"""ApplyGrowth reference (#31 M6.2).

Mirrors the decoded monthly-growth formulas from libil2cpp.so
(Player.ApplyGrowth @0x1077808, ApplyGrowth(int) @0x1078324):
decline branch for growthMonth >= 384, growth tail with the
training/potential ratio, clamp at 1.05 and revert at rounded
overall >= 94. Also pins the C# body tokens.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def decline(cum: float, behaviour: int, growth_month: int) -> float:
    rate = 0.0002 + (50 - behaviour) * 1e-06
    capped = min(36.0, float(growth_month - 384))
    factor = 1.0 - rate * capped
    return f32(f32(cum) * f32(factor))


def growth_tail(old: float, pct: float, training: float, potential: float,
                behaviour: int, factor: float = 1.0) -> float:
    ratio = f32(f32(training) / f32(f32(potential) - f32(10.0)))
    a = f32(1.0 + f32(f32(ratio - 1.0) * f32(0.4)))
    b = f32(1.0 + f32(f32(behaviour - 70) * f32(0.0005)))
    new = f32(f32(old) + f32(f32(factor) * f32(f32(pct) * f32(a) * f32(b))))
    return min(new, 1.05)


class DeclineReferenceTest(unittest.TestCase):
    def test_decline_shrinks_cumulative_growth(self) -> None:
        start = f32(0.8)
        after = decline(start, 50, 400)
        self.assertLess(after, start)

    def test_decline_cap_at_36_months(self) -> None:
        self.assertEqual(decline(0.8, 50, 420), decline(0.8, 50, 900))


class GrowthTailReferenceTest(unittest.TestCase):
    def test_ratio_one_is_neutral(self) -> None:
        pct = f32(0.0125)
        result = growth_tail(0.5, pct, 80.0, 90.0, 70)
        self.assertAlmostEqual(result, 0.5 + pct, places=6)

    def test_clamp_at_max_allowed_growth(self) -> None:
        result = growth_tail(1.04, 0.05, 200.0, 90.0, 100, factor=3.0)
        self.assertEqual(result, 1.05)


class BodyTokenTest(unittest.TestCase):
    def test_apply_growth_tokens(self) -> None:
        text = (BODIES / "Player.ApplyGrowth.csbody").read_text(encoding="utf-8")
        for token in (
            "(ushort)(_clubID - 1) > 0xFFFA",
            "growthMonth >= monthGrowthDeclineStarts",
            "(50 - _behaviour) * 1e-06",
            "_overall > 93f",
            "_currentClub.GetClubRating()",
            "GetCoachingLevel(GetRole())",
            "playersGivenGrowthBoost.Contains((sbyte)_pID)",
            "monthlyPlayerGrowth.ContainsKey((short)(sbyte)_pID)",
            "ResetMonthlyPlayerGrowth((short)(sbyte)_pID)",
            "GetGrowthPercent(growthMonth, -1)",
            "GetRoundedOverallRating() >= 94",
            "user._club != (sbyte)_currentClub._clubID",
        ):
            self.assertIn(token, text)

    def test_apply_growth_month_tokens(self) -> None:
        text = (BODIES / "Player.ApplyGrowth(int).csbody").read_text(encoding="utf-8")
        for token in (
            "_cumulativeGrowth >= 1.05f",
            "GetCoachingLevel(GetRole())",
            "GetPotential() - 10f",
            "GetGrowthPercent(month, -1)",
            "trainingLevel / (potential - 10f)",
        ):
            self.assertIn(token, text)

    def test_growth_percent_body_exists(self) -> None:
        text = (BODIES / "Player.GetGrowthPercent(int,int).csbody").read_text(encoding="utf-8")
        self.assertIn("growthMonth / 12 - 16", text)
        self.assertIn("case 17: return -0.0025f;", text)
        self.assertIn("default: return -0.00417f;", text)


if __name__ == "__main__":
    unittest.main()
