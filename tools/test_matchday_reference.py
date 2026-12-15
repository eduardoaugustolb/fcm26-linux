#!/usr/bin/env python3
"""Structural reference for MatchDay_Controller / GameController accessors (#8).

Anchors:
  MatchDay_Controller.Awake  0x15a40bc (fixture from [+0x20], null -> LoadScene icall)
  MatchDay_Controller.Start  0x15a44f4 (TeamVTeam gate 11, else PrematchPanel.BringIn(false))
  GameController accessors   offsets +0x1c (_matchDay) / +0x20 (_todaysFixture)
                             from the AdvancementProcess decode notes.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class MatchDayControllerTests(unittest.TestCase):
    def test_awake_loads_todays_fixture_and_bounces(self) -> None:
        text = body("MatchDay_Controller.Awake.csbody")
        self.assertIn("GameController.Instance.GetTodaysFixture()", text)
        self.assertIn('SceneManager.LoadScene("FCM - Game Hub")', text)

    def test_start_routes_by_fixture_type(self) -> None:
        text = body("MatchDay_Controller.Start.csbody")
        self.assertIn("_fixtureType == FixtureType.TeamVTeam", text)
        self.assertIn("PrepAndStartTeamVTeamMatch();", text)
        self.assertIn("PrematchPanel.BringIn(true);", text)


class GameControllerAccessorTests(unittest.TestCase):
    def test_accessors(self) -> None:
        self.assertIn("return _matchDay;", body("GameController.IsMatchDay.csbody"))
        self.assertIn("return _todaysFixture;", body("GameController.GetTodaysFixture.csbody"))
        self.assertIn("_todaysFixture = u23Fixture;",
                      body("GameController.SetTodaysU23Fixture.csbody"))
        self.assertIn("_todaysFixture = debugFixture;",
                      body("GameController.SetTodaysDebugFixture.csbody"))


class SelectionPolicyTests(unittest.TestCase):
    def test_selection_policy_shape(self) -> None:
        text = body("MatchEngine.GetSelectionPolicy.csbody")
        for token in (
            "type == FixtureType.Friendly",
            "RaiseSharpness",
            "(0x2d0 >> (int)type) & 1",
            "CompetitionManager.GetCompetition(fixture._compID)",
            "competition._tier == 1",
            "GetDefaultSelectionPrefence()",
            "SelectionPreference.RestPlayers",
        ):
            self.assertIn(token, text)

    def test_default_pref_shape(self) -> None:
        text = body("Club.GetDefaultSelectionPrefence.csbody")
        self.assertIn("_staffController.GetStaffMember(StaffType.Manager)", text)
        self.assertIn("manager._selection", text)
        self.assertIn("pref <= 1 ? 1 : pref", text)


class QuickSimPrepTests(unittest.TestCase):
    def test_prep_shape(self) -> None:
        text = body("MatchEngine.QuickSimFixture.csbody")
        for token in (
            "_activeFixture = fixture;",
            "GetSelectionPolicy(fixture, out homePreference, out awayPreference)",
            "AutoSelectSquad(homePreference, fixture._compID, true)",
            "ClearLastMatchStats()",
            "_stats.Clear()",
            "NewMatchRating()",
            "AddFixtureRevenue(fixture)",
            "DebugManager.IsSkippingMatches()",
            "KickOff(0);",
            "for (int tick = 0; tick < MatchDur; tick++)",
            "MatchFrame();",
            "fixture._homeScore = _hGoals;",
            "fixture._awayScore = _aGoals;",
            "return true;",
        ):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
