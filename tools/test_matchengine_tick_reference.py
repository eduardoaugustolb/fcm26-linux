#!/usr/bin/env python3
"""MatchEngine tick-driver reference (#19).

Mirrors the decoded Update gate (@0xedc9a4), GetMatchTime
caps (@0xedc848), CatchupMod (@0xedc918) and the MatchUpdate
injury-time divisors (jump table @0xedcf4c), bound to the
shipped bodies with structural token pins.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def get_match_time(ticks: int, in_injury: bool) -> int:
    if not in_injury:
        return ticks * 6
    if ticks >= 1200:
        return 7200
    if ticks > 1049:
        return 6300
    if ticks > 900:
        return 5400
    if ticks > 449:
        return 2700
    return ticks * 6


def catchup_mod(team: int, home: int, away: int) -> float:
    diff = home - away if team == 0 else away - home
    if diff < 2:
        return 0.0
    return max(0.0, 2.0 * diff)


def injury_base(state_index: int, fouls: int):
    idx = state_index - 1
    if idx == 2:
        return fouls // 8 + 2
    if idx == 3:
        return fouls // 5 + 2
    if idx in (0, 1):
        return fouls // 3 + 3
    return None


class TickReferenceTest(unittest.TestCase):
    def test_get_match_time(self) -> None:
        self.assertEqual(get_match_time(450, False), 2700)
        self.assertEqual(get_match_time(449, True), 449 * 6)
        self.assertEqual(get_match_time(450, True), 2700)
        self.assertEqual(get_match_time(900, True), 2700)
        self.assertEqual(get_match_time(901, True), 5400)
        self.assertEqual(get_match_time(1049, True), 5400)
        self.assertEqual(get_match_time(1050, True), 6300)
        self.assertEqual(get_match_time(1200, True), 7200)

    def test_catchup_mod(self) -> None:
        self.assertEqual(catchup_mod(0, 2, 0), 4.0)
        self.assertEqual(catchup_mod(0, 1, 0), 0.0)
        self.assertEqual(catchup_mod(1, 0, 3), 6.0)
        self.assertEqual(catchup_mod(1, 3, 0), 0.0)

    def test_injury_base(self) -> None:
        self.assertEqual(injury_base(1, 9), 6)   # div3 + 3
        self.assertEqual(injury_base(2, 9), 6)   # div3 + 3
        self.assertEqual(injury_base(3, 16), 4)  # div8 + 2
        self.assertEqual(injury_base(4, 15), 5)  # div5 + 2
        self.assertIsNone(injury_base(5, 9))

    def test_bodies_pin_decoded_shape(self) -> None:
        checks = {
            "MatchEngine.Update.csbody": ("_matchPaused > 0", "_delay", "MatchUpdate()"),
            "MatchEngine.MatchUpdate.csbody": ("_isShootOut", "ShootoutPenalty()", "_foulsInHalf / 8 + 2", "UpdateMatchSpeedBoost()"),
            "MatchEngine.SkipToEnd.csbody": ("_isSkipping = true", "SkipMatch_Event()"),
            "MatchEngine.StartMatch.csbody": ("_matchPrepped", "MatchTouch.StartMatch(_liveMatch)"),
            "MatchEngine.IsPaused.csbody": ("_matchPaused > 0",),
            "MatchEngine.GetMatchTime.csbody": ("7200", "6300", "5400", "2700"),
            "MatchEngine.CatchupMod.csbody": ("diff < 2", "2f * diff"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
