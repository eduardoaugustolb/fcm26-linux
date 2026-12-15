#!/usr/bin/env python3
"""Structural reference for FixtureManager load/save/query bodies (#8).

Bodies decoded from libil2cpp.so and anchored by call sites:
  LoadFixtures(byte[])            0xf4df3c (Clear, Deserialize loop,
                                  Initialise loop, nextFixtureID=Count)
  SaveFixtureListBinary           0xf4db68 (Serialize call at 0xf4dc38,
                                  FileStream Create + Write)
  SaveFixtureListBinaryMemoryEfficient 0xf4dd50 (Serialize call at
                                  0xf4de6c, per-fixture Write + Dispose)
  GetAllFixturesBetweenDates      0xf51ba0 (display-class capture of the
                                  two DateTimes + List.FindAll tail-call)

The binary bodies' deviation notes live in the .csbody files; this
test pins the shipped shapes so accidental edits fail loudly.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class FixtureManagerBodyTests(unittest.TestCase):
    def test_load_fixtures_shape(self) -> None:
        text = body("FixtureManager.LoadFixtures(byte[]).csbody")
        for token in (
            "AllFixtures.Clear();",
            "fixture.Deserialize(fixtureData, index)",
            "AllFixtures.Add(fixture);",
            "AllFixtures[i].Initialise();",
            "nextFixtureID = AllFixtures.Count;",
        ):
            self.assertIn(token, text)

    def test_save_list_binary_shape(self) -> None:
        text = body("FixtureManager.SaveFixtureListBinary.csbody")
        for token in (
            "bytes.AddRange(AllFixtures[i].Serialize());",
            "new System.IO.FileStream(filePath, System.IO.FileMode.Create)",
            "stream.Write(array, 0, array.Length);",
            "callback(true);",
        ):
            self.assertIn(token, text)

    def test_save_memory_efficient_shape(self) -> None:
        text = body("FixtureManager.SaveFixtureListBinaryMemoryEfficient.csbody")
        for token in (
            "byte[] bytes = AllFixtures[i].Serialize();",
            "stream.Write(bytes, 0, bytes.Length);",
            "stream.Dispose();",
        ):
            self.assertIn(token, text)

    def test_savegame_persists_fixtures(self) -> None:
        text = body("DataManager.SaveGame.csbody")
        self.assertIn(
            'FixtureManager.SaveFixtureListBinaryMemoryEfficient(GlobalFilePath + "FixturesBinary.csd"',
            text,
        )

    def test_all_for_competition_shape(self) -> None:
        text = body("FixtureManager.GetAllFixturesForCompetition.csbody")
        self.assertIn("AllFixtures.FindAll", text)
        self.assertIn("f._compID == compID", text)

    def test_all_for_club_shape(self) -> None:
        text = body("FixtureManager.GetAllFixturesForClub(Club).csbody")
        self.assertIn("if (club == null)", text)
        self.assertIn("AllFixtures.FindAll", text)
        self.assertIn("f._homeTeamID == club._clubID", text)
        self.assertIn("f._awayTeamID == club._clubID", text)

    def test_generate_fixtures_orchestration(self) -> None:
        text = body("FixtureManager.GenerateFixtures.csbody")
        order = [
            "Reset(firstSeason);",
            "GenerateSuperCups()",
            "GenerateCopaLiberatoresFixtures()",
            "GenerateChampionsLeagueFixtures()",
            "GenerateEuropaFixtures()",
            "GenerateEuropaConferenceFixtures()",
            "GenerateLeagueFixtures()",
            "GenerateWinnersCups()",
            "GenerateFriendlies(null, false, true);",
            "AllFixtures[i]._gameID <= -1",
            "SendFixtureEmails();",
        ]
        positions = [text.index(token) for token in order]
        self.assertEqual(positions, sorted(positions))

    def test_reset_shape(self) -> None:
        text = body("FixtureManager.Reset(bool).csbody")
        for token in (
            "new DateTime(DateManager.GetDate().Year, 7, 1)",
            "weekOne.DayOfWeek != DayOfWeek.Tuesday",
            "new List<CompetitionID>[49]",
            "nextFixtureID = 0;",
        ):
            self.assertIn(token, text)

    def test_generate_match_seeds_shape(self) -> None:
        text = body("FixtureManager.GenerateMatchSeeds.csbody")
        for token in (
            "if ((n & 1) != 0)",
            "int roundsMinus1 = n - 1;",
            "int totalRounds = roundsMinus1 * timesToPlayEachother;",
            "int half = n / 2;",
            "int a = (r + m) % roundsMinus1;",
            "if (m == 0)",
            "a = roundsMinus1;",
            "int b = down % roundsMinus1;",
        ):
            self.assertIn(token, text)

    def test_generate_league_fixtures_shape(self) -> None:
        text = body("FixtureManager.GenerateLeagueFixtures.csbody")
        for token in (
            "GenerateMatchSeeds(teams.Count, 4)",
            "GenerateMatchSeeds(teams.Count, 2)",
            "Country.Argentina && league._tier == 1 ? 25.0",
            "Country.England && league._tier == 1 ? 39.0 : 32.0",
            "DayOfWeek.Saturday",
            "new int[] { 45, 44, 44, 44, 43 }",
            "fixture._fixtureType = FixtureType.League;",
            "fixture._fixtureType = FixtureType.Playoffs;",
            "league.GetPlayoffDates()",
        ):
            self.assertIn(token, text)

    def test_between_dates_shape(self) -> None:
        text = body("FixtureManager.GetAllFixturesBetweenDates.csbody")
        self.assertIn("AllFixtures.FindAll", text)
        self.assertIn("f.GetMatchDate() >= fromInclusive", text)
        self.assertIn("f.GetMatchDate() <= toInclusive", text)


if __name__ == "__main__":
    unittest.main()
