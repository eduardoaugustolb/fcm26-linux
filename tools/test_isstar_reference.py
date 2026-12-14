#!/usr/bin/env python3
"""IsStarPlayer / GetRoundedOverallRating reference (decoded bodies).

@0x1071184: (int)floorf(_overall) with inf -> int.MinValue.
@0x1075acc: null club -> false; rounded > 84 -> true; else
rounded >= clubRating + 5. Binds the mirror to the shipped bodies.
"""

from __future__ import annotations

import math
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
ROUNDED_BODY = REPO / "tools" / "patches" / "bodies" / "Player.GetRoundedOverallRating.csbody"
STAR_BODY = REPO / "tools" / "patches" / "bodies" / "Player.IsStarPlayer.csbody"


def rounded_overall(overall: float) -> int:
    if math.isinf(overall) and overall > 0:
        return -(2**31)
    return math.floor(overall)


def is_star(overall: float, club: bool, club_rating: int) -> bool:
    if not club:
        return False
    r = rounded_overall(overall)
    if r > 84:
        return True
    return r >= club_rating + 5


class IsStarReferenceTest(unittest.TestCase):
    def test_rounded_is_floor(self) -> None:
        self.assertEqual(rounded_overall(84.9), 84)
        self.assertEqual(rounded_overall(85.0), 85)
        self.assertEqual(rounded_overall(-1.2), -2)

    def test_star_thresholds(self) -> None:
        self.assertFalse(is_star(90.0, False, 0))
        self.assertTrue(is_star(85.0, True, 99))
        self.assertTrue(is_star(84.0, True, 79))   # 84 >= 79+5
        self.assertFalse(is_star(84.0, True, 80))  # 84 < 80+5
        self.assertTrue(is_star(84.9, True, 79))   # floor 84 >= 84

    def test_bodies_match(self) -> None:
        self.assertIn("Math.Floor(_overall)", ROUNDED_BODY.read_text(encoding="utf-8"))
        star = STAR_BODY.read_text(encoding="utf-8")
        self.assertIn("> 84", star)
        self.assertIn("GetClubRating() + 5", star)


if __name__ == "__main__":
    unittest.main()
