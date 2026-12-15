#!/usr/bin/env python3
"""Set-piece reference (#19).

Pins the decoded set-piece shapes: Parry @0xee8ac4
(_reboundShot store +0x47, SwitchPossession tail), Corner
@0xedfc28 (_cornerGiven clear, _corners++ at stats+0x28,
ballY = 28), FreeKick @0xede670 (direct/cross fork),
Penalty @0xedeb24 (_penaltyGiven clear, best-finishing
non-injured taker, Shoot Penalty tail), KeeperSave
@0xee6248 (Save rating, ShotMade/KeeperSave events,
SwitchPossession tail).
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class SetPiecesReferenceTest(unittest.TestCase):
    def test_bodies(self) -> None:
        checks = {
            "MatchEngine.Parry.csbody": ("_reboundShot = true", "SwitchPossession(_currentPlayer"),
            "MatchEngine.Corner.csbody": ("_cornerGiven = false", "_corners++", "ShotType.Corner"),
            "MatchEngine.FreeKick.csbody": ("_freekickGiven = false", "ShotType.Freekick", "Cross(CrossType.Low)"),
            "MatchEngine.Penalty.csbody": ("_penaltyGiven = false", "IsInjured()", "ShotType.Penalty"),
            "MatchEngine.KeeperSave.csbody": ("MatchRatingEvent.Save", "KeeperSave_Event(keeper, true)", "SwitchPossession(keeper, 10, 28)"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
