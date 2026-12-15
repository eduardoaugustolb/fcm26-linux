#!/usr/bin/env python3
"""Live-match wiring reference (#19).

Pins the live flow shapes: Confirm preps + starts the engine
and brings in the active-match panel; BringIn wires display
panels and subscribes engine events once; MatchUpdated
refreshes score/time texts; pitch display repositions player
markers on each tick.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class LiveMatchReferenceTest(unittest.TestCase):
    def test_live_wiring_pins(self) -> None:
        checks = {
            "TeamSelection_Panel.Confirm.csbody": ("engine.PrepFixture(todays)", "engine.StartMatch()", "_matchPanel.BringIn(false)"),
            "ActiveMatch_Panel.BringIn.csbody": ("_displayPanels[i].SetEngine(eng)", "MatchUpdated_Event += MatchUpdated", "_initialised = true"),
            "ActiveMatch_Panel.GetEngine.csbody": ("FindObjectOfType<MatchEngine>()",),
            "ActiveMatch_Panel.MatchUpdated.csbody": ("GetHomeScore()", "GetMatchTimeString(false)"),
            "ActiveMatch_Panel.Skip_Pressed.csbody": ("eng.SkipToEnd()",),
            "MatchDisplayPanel_Pitch.SetEngine.csbody": ("MatchUpdated_Event += RefreshPlayers", "UpdateDisplay()"),
            "MatchPlayerDisplay.SetPlayer.csbody": ("_player = player",),
            "MatchPlayerDisplay.UpdateDisplay.csbody": ("GetLastActivePosition()", "GetScrenPosFromPitchCoord"),
            "MatchEngine.GetMatchTimeString.csbody": ("GetMatchTime()",),
            "ActiveMatch_Panel.MatchEnded.csbody": ("PMResults_Panel.GoGackHome()",),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
