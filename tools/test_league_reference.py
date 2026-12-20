#!/usr/bin/env python3
"""Structural reference for League ctor/population bodies (#8).

League ctor decoded at 0x14ac164 (41 call sites in
InitialiseLeagues 0x1249f84..0x124c95c; field stores by
offset). Remaining methods are documented shape
reconstructions (labelled bodies permuted in codemap).
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class LeagueCtorTests(unittest.TestCase):
    def test_ctor_assignments(self) -> None:
        text = body("League..ctor.csbody")
        for token in (
            "_country = country;",
            "_compID = ID;",
            "_displayName = displayName;",
            "_displayNameShort = displayNameShort;",
            "_tier = tier;",
            "_teams = new List<Club>();",
            "_automaticPromotion = autoPromotion;",
            "_automaticRelegation = autoRelegation;",
            "_teamCount = teamCount;",
            "_bottomLeague = bottomLeague;",
            "_splitLeague = splitLeague;",
            "_playoffID = playoffID;",
            "_playoffs = playoffs;",
        ):
            self.assertIn(token, text)


class LeagueMethodTests(unittest.TestCase):
    def test_populate_assigns_by_country_tier(self) -> None:
        text = body("League.PopulateLeague.csbody")
        self.assertIn("club._countryID == _country", text)
        self.assertIn("club.GetTier(false) == _tier", text)

    def test_sort_and_ranks(self) -> None:
        self.assertIn("GetLeagueInfo().points", body("League.Sort.csbody"))
        self.assertIn("_leagueRank = (sbyte)(i + 1);", body("League.SetClubRanks.csbody"))
        table = body("League.GetLeagueTable.csbody")
        self.assertLess(table.index("Sort();"), table.index("SetClubRanks();"))
        self.assertIn("return _teamCount;" if False else "return _teams.Count;",
                      body("League.GetTeamCount.csbody"))

    def test_get_tier_returns_tier(self) -> None:
        text = body("Club.GetTier.csbody")
        self.assertIn("sbyte t = _tier;", text)
        self.assertIn("countSplitLeaguesAsOne && t > 6", text)
        self.assertIn("return t;", text)


class InitialiseLeaguesTests(unittest.TestCase):
    def test_forty_one_leagues(self) -> None:
        text = body("CompetitionManager.InitialiseLeagues.csbody")
        self.assertEqual(text.count("Add(CompetitionID."), 41)
        for token in (
            "CompetitionID.ArgentinaLeague1",
            "CompetitionID.EnglandLeague1",
            "CompetitionID.RoELeague2",
            "CompetitionID.USALeague2",
        ):
            self.assertIn(token, text)

    def test_getters_shape(self) -> None:
        self.assertIn("league._country == country", body("CompetitionManager.GetLeagueCountForCountry.csbody"))
        self.assertIn("league._tier == tier", body("CompetitionManager.GetLeague(Country,int).csbody"))
        self.assertIn("league._compID == id", body("CompetitionManager.GetLeagueByID.csbody"))

    def test_initialise_wiring(self) -> None:
        text = body("GameController.Initialise.csbody")
        self.assertLess(text.index("CompetitionManager.InitialiseLeagues();"),
                        text.index("league.PopulateLeague(false);"))


if __name__ == "__main__":
    unittest.main()
