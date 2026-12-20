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


# PlayoffType: None=0 Standard=1 OneUpOneDown=2 OneDownOneUp=3
# OneUpAndOneDown=4 SixTeam=5 ThreeFromBelowOneFromThis=6
# ThreeFromThisOneFromAbove=7 Both=8
PROMO_PLAYOFF = {1: 4, 2: 1, 3: 0, 4: 1, 5: 6, 6: 0, 7: 3, 8: 3}
RELEG_PLAYOFF = {3: 1, 4: 1, 5: 0, 6: 1, 7: 0, 8: 1}
PROMO_PLUS_ONE = {1, 2, 4, 5, 7, 8}
RELEG_PLUS_ONE = {3, 4, 6, 8}


class PlayoffCountTest(unittest.TestCase):
    def test_tables(self) -> None:
        for value, expected in PROMO_PLAYOFF.items():
            self.assertEqual(PROMO_PLAYOFF.get(value, 0), expected)
        self.assertEqual(PROMO_PLAYOFF.get(0, 0), 0)
        self.assertEqual(PROMO_PLAYOFF.get(9, 0), 0)
        for value, expected in RELEG_PLAYOFF.items():
            self.assertEqual(RELEG_PLAYOFF.get(value, 0), expected)

    def test_counts_plus_one_sets(self) -> None:
        self.assertEqual(PROMO_PLUS_ONE, {1, 2, 4, 5, 7, 8})
        self.assertEqual(RELEG_PLUS_ONE, {3, 4, 6, 8})

    def test_has_relegation_mask(self) -> None:
        for value in range(12):
            expected = value < 9 and (0x158 >> value & 1) != 0
            self.assertEqual(value in RELEG_PLUS_ONE, expected)

    def test_getter_bodies(self) -> None:
        promo = (BODIES / "League.GetPromotionCount.csbody").read_text(encoding="utf-8")
        self.assertIn("_automaticPromotion + 1", promo)
        releg = (BODIES / "League.GetRelegationCount.csbody").read_text(encoding="utf-8")
        self.assertIn("_automaticRelegation + 1", releg)
        has = (BODIES / "League.HasRelegationPlayoff.csbody").read_text(encoding="utf-8")
        self.assertIn("0x158", has)
        pp = (BODIES / "League.PromotionPlayoffCount.csbody").read_text(encoding="utf-8")
        self.assertIn("case PlayoffType.SixTeam: return 6;", pp)
        rp = (BODIES / "League.RelegationPlayoffCount.csbody").read_text(encoding="utf-8")
        self.assertIn("case PlayoffType.OneDownOneUp: return 1;", rp)


class PromotionBodyTest(unittest.TestCase):
    def test_handle_promotion_tokens(self) -> None:
        text = (BODIES / "League.HandlePromotionRelegation.csbody").read_text(encoding="utf-8")
        for token in (
            "club._lastSeasonRank = club._leagueRank;",
            "CompetitionManager.GetLeague(_country, _tier + 1)",
            "club.SetTier((sbyte)(_tier + 1));",
            "club.SetTier((sbyte)above._tier);",
        ):
            self.assertIn(token, text)

    def test_competition_manager_loop(self) -> None:
        text = (BODIES / "CompetitionManager.HandlePromotionRelegation.csbody").read_text(encoding="utf-8")
        self.assertIn("league.HandlePromotionRelegation();", text)
        self.assertIn("StoreCupWinners();", text)

    def test_prepare_new_season_calls_promotion_first(self) -> None:
        text = (BODIES / "GameController.PrepareNewSeason.csbody").read_text(encoding="utf-8")
        self.assertLess(text.index("CompetitionManager.HandlePromotionRelegation();"),
                        text.index("FixtureManager.GenerateFixtures(false);"))


def aggregate_winner(leg1_home, leg1_away, leg2_home, leg2_away, leg2_pens_home=0, leg2_pens_away=0):
    """Mirror of the decoded two-legged aggregate rule."""
    home_agg = leg1_home + leg2_away
    away_agg = leg1_away + leg2_home
    if home_agg > away_agg:
        return "home"
    if away_agg > home_agg:
        return "away"
    if leg2_home == leg2_away and leg2_pens_home == leg2_pens_away:
        return None
    # Second-leg winner mapped back to leg-1 perspective:
    # leg2 home is the leg1 away team and vice versa.
    if leg2_home > leg2_away or leg2_pens_home > leg2_pens_away:
        return "away"
    return "home"


class AggregateTest(unittest.TestCase):
    def test_aggregate_decides_despite_second_leg_loss(self) -> None:
        # Home wins 3-0 at home, loses 0-1 away -> through 3-1 agg.
        self.assertEqual(aggregate_winner(3, 0, 1, 0), "home")

    def test_away_aggregate(self) -> None:
        self.assertEqual(aggregate_winner(0, 2, 0, 0), "away")

    def test_tied_aggregate_falls_to_second_leg(self) -> None:
        self.assertEqual(aggregate_winner(1, 0, 0, 1), "home")
        # Agg 3-3 (leg1 H2-A1, leg2 A2-H1): second-leg winner
        # (away team from leg1 perspective) advances.
        self.assertEqual(aggregate_winner(2, 1, 2, 1), "away")

    def test_tied_everything_is_none(self) -> None:
        self.assertIsNone(aggregate_winner(1, 1, 1, 1))

    def test_body_tokens(self) -> None:
        text = (BODIES / "CupData.RoundComplete.csbody").read_text(encoding="utf-8")
        self.assertIn("homeAgg", text)
        self.assertIn("secondLeg.GetWinner()", text)
        champ = (BODIES / "ChampionsLeague.ReportMatchResult.csbody").read_text(encoding="utf-8")
        self.assertIn("_leagueData.TryGetValue", champ)
        data = (BODIES / "ChampionsLeague.GetLeagueData.csbody").read_text(encoding="utf-8")
        self.assertIn("new List<CupEntry>(_leagueData.Values)", data)


class CompetitionPanelWiringTest(unittest.TestCase):
    def test_league_table_display_setters_and_loop_safety(self) -> None:
        set_comp = (BODIES / "LeagueTable_Display.SetCompetition.csbody").read_text(encoding="utf-8")
        self.assertIn("_country = Country.Count", set_comp)
        self.assertIn("_updateDue = true", set_comp)
        on_enable = (BODIES / "LeagueTable_Display.OnEnable.csbody").read_text(encoding="utf-8")
        self.assertIn("UpdateTableDisplay();", on_enable)
        self.assertNotIn("leagueTableUpdated += ScheduleUpdate", on_enable)
        late = (BODIES / "LeagueTable_Display.LateUpdate.csbody").read_text(encoding="utf-8")
        self.assertIn("UpdateTableDisplay();", late)
        self.assertIn("_updateDue = false;", late)

    def test_update_table_display_continental_before_sentinel_and_instantiates_rows(self) -> None:
        text = (BODIES / "LeagueTable_Display.UpdateTableDisplay.csbody").read_text(encoding="utf-8")
        self.assertLess(text.index("switch (_comp)"), text.index("if (_country == Country.Count)"))
        self.assertIn("EnsureRows(clubs.Count)", text)
        self.assertIn("EnsureRows(entries.Count)", text)
        self.assertIn("Instantiate(_entryPrefab, transform)", text)

    def test_competition_display_panel_bring_in_populates_options(self) -> None:
        bring_in = (BODIES / "CompetitionDisplay_Panel.BringIn.csbody").read_text(encoding="utf-8")
        self.assertIn("SetupCountryOptions();", bring_in)
        self.assertIn("SetupOptionsStrings();", bring_in)
        self.assertIn("CountryChanged(club);", bring_in)
        self.assertIn("initialised = true;", bring_in)
        setup = (BODIES / "CompetitionDisplay_Panel.SetupCountryOptions.csbody").read_text(encoding="utf-8")
        self.assertIn("myClub._countryID", setup)
        self.assertIn("CompetitionManager.Leagues", setup)
        opts = (BODIES / "CompetitionDisplay_Panel.SetupOptionsStrings.csbody").read_text(encoding="utf-8")
        self.assertIn("league._displayName", opts)
        self.assertIn("SetValueWithoutNotify", opts)
