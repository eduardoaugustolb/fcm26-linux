#!/usr/bin/env python3
"""Cup progression + continental factory reference (#28).

Pins the minimal progression slice: CupData.RoundComplete
sweeps played fixtures in generation order, fills the
second leg (same round, next date block, swapped teams)
and writes winners into the first empty slot of the next
round group; CompetitionManager.ReportMatchResult falls
back to a transient CupData for cup fixtures because
InitialiseCups/GetCompetition never resolve cups. Also
pins the continental factories feeding it from the
decoded GetTargetDates tables with -1 placeholders.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class CupProgressionReferenceTest(unittest.TestCase):
    def test_roundcomplete_sweep_shape(self) -> None:
        text = body("CupData.RoundComplete.csbody")
        for token in (
            "GetAllFixturesForCompetition(_compID)",
            "fixture.GetWinner()",
            "target._homeTeamID == -1",
            "target._awayTeamID == -1",
            "_homeTeamID = winner._clubID",
            "_awayTeamID = winner._clubID",
            "nextDate",
        ):
            self.assertIn(token, text)

    def test_reportmatchresult_drives_sweep(self) -> None:
        text = body("CupData.ReportMatchResult.csbody")
        for token in (
            "_compID == CompetitionID.None",
            "_compID = fixture._compID",
            "RoundComplete(null, skipChecks)",
        ):
            self.assertIn(token, text)

    def test_competitionmanager_cup_fallback(self) -> None:
        text = body("CompetitionManager.ReportMatchResult.csbody")
        for token in (
            "GetCompetition(fixture._compID)",
            "fixture.IsCup()",
            "new CupData(fixture._compID, null, null, Country.SouthAmerica, 0)",
            "cup.ReportMatchResult(fixture, skipChecks)",
        ):
            self.assertIn(token, text)

    def test_continental_factories_use_tables(self) -> None:
        checks = {
            "FixtureManager.GenerateChampionsLeagueFixtures.csbody": (
                "GetTargetDates(CompetitionID.ChampionsLeague)",
                "FixtureType.Champs", "AssignRoundRobin(result, 3, Draw(36, countries))",
            ),
            "FixtureManager.GenerateEuropaFixtures.csbody": (
                "GetTargetDates(CompetitionID.EuropaLeague)",
                "FixtureType.Europa", "AssignRoundRobin(result, 2, Draw(36, countries))",
            ),
            "FixtureManager.GenerateEuropaConferenceFixtures.csbody": (
                "GetTargetDates(CompetitionID.EuropaConference)",
                "FixtureType.EuropaConf", "AssignRoundRobin(result, 1, Draw(32, countries))",
            ),
            "FixtureManager.GenerateCopaLiberatoresFixtures.csbody": (
                "GetTargetDates(CompetitionID.Copa)",
                "FixtureType.Copa", "Country.Brazil",
                "AssignRoundRobin(result, 1, Draw(32, countries))",
            ),
        }
        for name, tokens in checks.items():
            text = body(name)
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")
            # Binary factory shape: every fixture starts as
            # an unplayed -1/-1 placeholder with replay -1.
            for token in ("_homeTeamID = -1", "_awayTeamID = -1",
                          "_played = false", "_replay = -1", "_round = td.round"):
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
