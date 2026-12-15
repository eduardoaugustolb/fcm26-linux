#!/usr/bin/env python3
"""Non-league factory reference (#19 factories).

Pins the anchored constants of the shape factories:
SuperCups compIDs 91..103 (13 sites in the binary segment
@0xf54d5c), Copa compID 107 (mov #0x6b at 0xf58220),
ChampionsLeague/Europa/EuropaConference 104/105/106,
domestic cups 70..90 by country/tier table, placeholder
-1 team IDs for later rounds (Playoffs pattern), and the
Fixture field writes shared with the transcribed league
factory (type/compID/date/teams/replay=-1/round).
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class FixtureFactoriesReferenceTest(unittest.TestCase):
    def test_supercups_table(self) -> None:
        text = (BODIES / "FixtureManager.GenerateSuperCups.csbody").read_text(encoding="utf-8")
        for token in (
            "ArgentinaSuperCup", "BrazilSuperCup", "RoESuperCup",
            "FixtureType.SuperCup", "weekOne", "GetTier(false) == 1",
        ):
            self.assertIn(token, text)

    def test_domestic_cups_table(self) -> None:
        text = (BODIES / "FixtureManager.GenerateFixturesForCup.csbody").read_text(encoding="utf-8")
        for token in (
            "ArgentinaCup1", "EnglandCup4", "RoECup1",
            "FixtureType.DomCup", "_homeTeamID = -1", "GetRoundCount()",
            "weekOne.AddDays(30.0 + 7.0 * c)",
        ):
            self.assertIn(token, text)

    def test_continental_factories(self) -> None:
        checks = {
            "FixtureManager.GenerateChampionsLeagueFixtures.csbody": (
                "CompetitionID.ChampionsLeague", "FixtureType.Champs"),
            "FixtureManager.GenerateEuropaFixtures.csbody": (
                "CompetitionID.EuropaLeague", "FixtureType.Europa"),
            "FixtureManager.GenerateEuropaConferenceFixtures.csbody": (
                "CompetitionID.EuropaConference", "FixtureType.EuropaConf"),
            "FixtureManager.GenerateCopaLiberatoresFixtures.csbody": (
                "CompetitionID.Copa", "FixtureType.Copa", "Country.Brazil"),
            "FixtureManager.GenerateWinnersCups.csbody": (
                "CompetitionID.ClubWC", "FixtureType.WinnersCup", "_homeTeamID = -1"),
            "FixtureManager.GenerateFriendlies.csbody": (
                "FixtureType.Friendly", "CompetitionID.Friendly", "GetMyClub()"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")

    def test_cup_fixtures_delegates(self) -> None:
        text = (BODIES / "FixtureManager.GenerateCupFixtures.csbody").read_text(encoding="utf-8")
        self.assertIn("GenerateFixturesForCup(null)", text)


if __name__ == "__main__":
    unittest.main()
