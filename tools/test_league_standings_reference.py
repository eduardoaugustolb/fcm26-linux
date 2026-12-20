"""League standings reference (#32 M6.3).

Mirrors the decoded table rules:
- League.Sort @0x14b204c: points desc, goalDiff desc,
  goalsFor desc, club name desc (key selectors
  b__18_0..3 @0x158bd48/0x158bd74/0x158bda0/0x158bdcc).
- League.SetClubRanks @0x14b1b24: 1-based _leagueRank.
- League.ReportMatchResult @0x14acae4: compID gate, both
  clubs AddLeagueResult, re-rank, matchesRemaining--.
- Club.AddLeagueResult @0x1036d70: 3/1/0 points, GD recompute.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class ClubRow:
    def __init__(self, name, played=0, won=0, drawn=0, lost=0, gf=0, ga=0, points=0):
        self.name = name
        self.played = played
        self.won = won
        self.drawn = drawn
        self.lost = lost
        self.gf = gf
        self.ga = ga
        self.points = points
        self.rank = -1

    @property
    def gd(self):
        return self.gf - self.ga

    def add_result(self, goals_for, goals_against):
        self.played += 1
        self.gf += goals_for
        self.ga += goals_against
        if goals_for > goals_against:
            self.won += 1
            self.points += 3
        elif goals_for == goals_against:
            self.drawn += 1
            self.points += 1
        else:
            self.lost += 1


def sort_table(teams):
    return sorted(teams, key=lambda c: (-c.points, -c.gd, -c.gf, _desc(c.name)))


def _desc(text):
    # Descending string order expressed for ascending sort via
    # negated codepoints (mirror only).
    return tuple(-ord(ch) for ch in text)


def set_ranks(teams):
    for i, club in enumerate(teams):
        club.rank = i + 1


class StandingsTest(unittest.TestCase):
    def test_points_then_goal_diff_then_goals(self) -> None:
        a = ClubRow("Alpha", gf=10, ga=5, points=6)
        b = ClubRow("Bravo", gf=8, ga=2, points=6)
        c = ClubRow("Charlie", gf=20, ga=18, points=6)
        d = ClubRow("Delta", gf=1, ga=0, points=7)
        table = sort_table([a, b, c, d])
        self.assertEqual([t.name for t in table], ["Delta", "Bravo", "Alpha", "Charlie"])

    def test_name_descending_final_tiebreak(self) -> None:
        a = ClubRow("Alpha", gf=3, ga=1, points=3)
        b = ClubRow("Zulu", gf=3, ga=1, points=3)
        table = sort_table([a, b])
        self.assertEqual([t.name for t in table], ["Zulu", "Alpha"])

    def test_ranks_are_one_based(self) -> None:
        teams = [ClubRow("A"), ClubRow("B"), ClubRow("C")]
        set_ranks(teams)
        self.assertEqual([t.rank for t in teams], [1, 2, 3])

    def test_add_result_points_and_gd(self) -> None:
        club = ClubRow("X")
        club.add_result(3, 1)
        club.add_result(2, 2)
        club.add_result(0, 1)
        self.assertEqual((club.played, club.won, club.drawn, club.lost), (3, 1, 1, 1))
        self.assertEqual(club.points, 4)
        self.assertEqual(club.gd, 1)


class BodyTokenTest(unittest.TestCase):
    def test_sort_body(self) -> None:
        text = (BODIES / "League.Sort.csbody").read_text(encoding="utf-8")
        for token in ("points", "goalDiff", "goalsFor", "_clubName", "0x14b204c"):
            self.assertIn(token, text)

    def test_set_ranks_one_based(self) -> None:
        text = (BODIES / "League.SetClubRanks.csbody").read_text(encoding="utf-8")
        self.assertIn("(sbyte)(i + 1)", text)

    def test_report_gate_and_decrement(self) -> None:
        text = (BODIES / "League.ReportMatchResult.csbody").read_text(encoding="utf-8")
        self.assertIn("fixture._compID != _compID", text)
        self.assertIn("AddLeagueResult(fixture._homeScore, fixture._awayScore)", text)
        self.assertIn("AddLeagueResult(fixture._awayScore, fixture._homeScore)", text)
        self.assertIn("matchesRemaining--;", text)

    def test_add_league_result_decoded(self) -> None:
        text = (BODIES / "Club.AddLeagueResult.csbody").read_text(encoding="utf-8")
        self.assertIn("0x1036d70", text)
        self.assertIn("points += 3", text)
        self.assertIn("points += 1", text)


if __name__ == "__main__":
    unittest.main()
