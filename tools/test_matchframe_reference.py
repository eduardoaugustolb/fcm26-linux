#!/usr/bin/env python3
"""MatchFrame + GetAreaForZone reference (#19).

Mirrors the decoded zone table at 0xee0914 (jump table at
0xee096c over _ballLoc.y) and pins the MatchFrame tick shape
(head dispatches, Pow injury roll, ActionArea switch) decoded
at 0xed8d9c.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def area(x: int, y: int) -> str:
    if y > 28:
        return "Possession"
    if y <= 10:
        return "Defense"
    if y <= 17:
        return "Possession"
    if y <= 20:
        return "Penetrate" if 4 <= x < 17 else "CrossLong"
    if y <= 22:
        return "AttackingLong" if 4 <= x < 17 else "CrossLong"
    if y <= 24:
        return "AttackingMid" if 4 <= x < 17 else "CrossLong"
    if y == 25:
        return "AttackingShort" if 4 <= x < 17 else "CrossShort"
    if y == 26:
        if x < 4 or x > 16:
            return "CrossShort"
        return "CrossMax" if x in (4, 16) else "Shooting"
    if y == 27:
        if x < 4 or x > 16:
            return "CrossShort"
        return "CrossMax" if x < 6 or x >= 15 else "Shooting"
    if x < 4 or x > 16:
        return "CrossShort"
    return "CrossMax" if x < 8 or x >= 13 else "Shooting"


class MatchFrameReferenceTest(unittest.TestCase):
    def test_zone_table(self) -> None:
        self.assertEqual(area(10, 0), "Defense")
        self.assertEqual(area(10, 14), "Possession")
        self.assertEqual(area(10, 19), "Penetrate")
        self.assertEqual(area(1, 19), "CrossLong")
        self.assertEqual(area(10, 21), "AttackingLong")
        self.assertEqual(area(10, 23), "AttackingMid")
        self.assertEqual(area(10, 25), "AttackingShort")
        self.assertEqual(area(17, 25), "CrossShort")
        self.assertEqual(area(10, 26), "Shooting")
        self.assertEqual(area(4, 26), "CrossMax")
        self.assertEqual(area(16, 26), "CrossMax")
        self.assertEqual(area(3, 27), "CrossShort")
        self.assertEqual(area(5, 27), "CrossMax")
        self.assertEqual(area(10, 27), "Shooting")
        self.assertEqual(area(10, 28), "Shooting")
        self.assertEqual(area(15, 28), "CrossMax")
        self.assertEqual(area(10, 99), "Possession")

    def test_matchframe_pins(self) -> None:
        text = (BODIES / "MatchEngine.MatchFrame.csbody").read_text(encoding="utf-8")
        for token in (
            "KickOff(_kickoff)", "_kickoff = -1", "FreeKick()", "Penalty()",
            "Shoot(_ballLoc, 1f, ShotType.ShortShot)", "Shoot(_ballLoc, 0.8f, ShotType.LongShot)",
            "CornerGiven_Event(_teamOnBall)", "Corner()",
            "Mathf.Pow(100f - player._matchSharpness, 0.7f)",
            "case ActionArea.Shooting:", "Shoot(_ballLoc, 0.6f, ShotType.ShortShot)",
            "ProcessSubstitution(team, false)",
        ):
            self.assertIn(token, text)

    def test_getarea_pins(self) -> None:
        text = (BODIES / "MatchEngine.GetAreaForZone.csbody").read_text(encoding="utf-8")
        for token in (
            "ActionArea.Defense", "ActionArea.Penetrate", "ActionArea.AttackingLong",
            "ActionArea.AttackingMid", "ActionArea.AttackingShort", "ActionArea.CrossShort",
            "ActionArea.CrossMax", "ActionArea.Shooting",
        ):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
