#!/usr/bin/env python3
"""U23 fixture reference (#29 M4.5).

Pins the on-demand U23 mechanism decoded from libil2cpp.so:
the creator at 0x10444b8 (sole mov #10 -> [fixture+0x28] site
@0x1044730 in a whole-binary encoding scan) with compID=2,
played=false, replay=-1, DateManager date and the <51 home
roll; QuickSimU23Match at 0x1045164 (engine build, U23 squads,
QuickSimU23Fixture call @0xed8700); the role-9 staff gate via
GetStaffMember (0xfb892c, identity slots, role-9 case
@0xfb8a84); and the weekly AdvancementProcess wiring.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class CreatorReferenceTest(unittest.TestCase):
    def test_fixture_stores(self) -> None:
        text = body("Club.GetU23MatchFixture.csbody")
        for token in (
            "FixtureType.U23",
            "CompetitionID.Under23",
            "_played = false",
            "_replay = -1",
            "SetMatchDate(DateManager.GetDate())",
            "Random.Range(0, 100)",
            "roll < 51",
            "_homeTeamID = homeTeam._clubID",
            "_awayTeamID = awayTeam._clubID",
        ):
            self.assertIn(token, text)

    def test_gates(self) -> None:
        text = body("Club.GetU23MatchFixture.csbody")
        for token in (
            "GetStaffMember(StaffType.U23Manager)",
            "CurrentUser.U23OpponentClubID",
            "opponentID == -1",
            "opponent == this",
        ):
            self.assertIn(token, text)


class QuickSimReferenceTest(unittest.TestCase):
    def test_flow(self) -> None:
        text = body("Club.QuickSimU23Match.csbody")
        for token in (
            "GetStaffMember(StaffType.U23Manager)",
            "GetU23MatchFixture()",
            "FixtureManager.AddFixture(fixture)",
            "GetU23MatchDaySquad(true, freeAgentsUsed)",
            "QuickSimU23Fixture(fixture, homeSquad, awaySquad)",
            "AddComponent<MatchEngine>()",
        ):
            self.assertIn(token, text)
        self.assertLess(text.index("GetU23MatchFixture()"),
                        text.index("QuickSimU23Fixture(fixture, homeSquad, awaySquad)"))

    def test_select_and_check_shapes(self) -> None:
        select = body("Club.SelectU23OpponentAndSendMail.csbody")
        self.assertIn("U23OpponentClubID = opponent._clubID", select)
        self.assertIn("candidates[UnityEngine.Random.Range(0, candidates.Count)]", select)
        check = body("Club.CheckForU23Game.csbody")
        self.assertIn("CanPlayU23GameThisWeek()", check)
        self.assertIn("SelectU23OpponentAndSendMail()", check)
        self.assertIn("QuickSimU23Match();", check)
        can_play = body("Club.CanPlayU23GameThisWeek.csbody")
        for token in (
            "GetStaffMember(StaffType.U23Manager) == null",
            "FixtureManager.GetAllFixturesForClub(this)",
            "fixture._fixtureType != FixtureType.U23",
            "(today - fixtureDate).Days < 7",
        ):
            self.assertIn(token, can_play)


class StaffAndRegistrationReferenceTest(unittest.TestCase):
    def test_get_staff_member(self) -> None:
        text = body("StaffController.GetStaffMember(StaffType).csbody")
        for token in (
            "_allStaff[(int)role]",
            "staff.GetStaffType() == role",
            "staff._clubID == _parentClub._clubID",
        ):
            self.assertIn(token, text)

    def test_get_staff_type(self) -> None:
        self.assertIn("return _position;", body("Staff.GetStaffType.csbody"))

    def test_add_fixture(self) -> None:
        text = body("FixtureManager.AddFixture.csbody")
        for token in (
            "AllFixtures.Add(newFixture)",
            "newFixture._gameID <= -1",
            "newFixture._gameID = nextFixtureID++",
            "return newFixture._gameID;",
        ):
            self.assertIn(token, text)


class WiringReferenceTest(unittest.TestCase):
    def test_weekly_check_after_process_matches(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        process = text.index("ProcessMatches(DateManager.GetDate())")
        check = text.index("_myClub.CheckForU23Game()")
        matchday = text.index("SceneManager.LoadScene(matchDayScene)")
        self.assertLess(process, check)
        self.assertLess(check, matchday)
        self.assertIn("!_matchDay && _myClub != null", text)


if __name__ == "__main__":
    unittest.main()
