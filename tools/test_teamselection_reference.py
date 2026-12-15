#!/usr/bin/env python3
"""Prematch markers reference (#19).

Pins the marker-population shapes decoded at
TeamSelection_Panel.BringInCompleteEvent @0x135d334
(formation origins, CreateOppMarkers call), CreateOppMarkers
@0x135bd78 (rating texts via the three raters) and
MatchPreparationPanel.SetupLists @0x11d9930 (per-item state
binding), bound to the shipped bodies.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class TeamSelectionReferenceTest(unittest.TestCase):
    def test_marker_population_pins(self) -> None:
        checks = {
            "TeamSelection_Panel.BringInCompleteEvent.csbody": (
                "CreateYourMarkers()", "CreateOppMarkers(_oppMatchSquad)", "GetTodaysFixture()"),
            "TeamSelection_Panel.CreateYourMarkers.csbody": (
                "Instantiate(_playerPrefab, _pitchDisplay)", "SetPlayer(player, club, this)",
                "GetPositionOrigin(formation, i)", "_startingEleven[i] = marker"),
            "TeamSelection_Panel.CreateOppMarkers.csbody": (
                "GetDefensiveRating(true, false)", "GetMidRating(true, false)",
                "GetAttackRating(true, false)", "_oppStartingEleven[i] = marker"),
            "MatchPreparationPanel.SetupLists.csbody": (
                "SetupMatchPrepItem((MatchPrepItem)i, itemStates[i])",),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
