"""AdvancementProcess reference (#31 M6.2).

Pins the decoded state flow of GameController.AdvancementProcess
(@0xf75f18) in the transcribed body: state-1 June gate
(Month!=6 also runs CheckAllLastMonths), shared June block
(Day30 ticket finalise, Day8 promote, Jun7/2026+ winners gate),
state-7 flags and ProcessStaffActions loops, state-8 monthly
ApplyGrowth + dictionary clear, weekly Thursday halt window,
state-9 retrain loop, season-finish window PrepareNewSeason
yield, state-12/13 staff-editor poll, and the M4.1 shape
AdvanceDate/ProcessMatches wiring.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class StateOneGateTest(unittest.TestCase):
    def test_month_not_june_runs_checks(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        self.assertIn("if (date.Month != 6 || date.Day >= 24)", text)
        months = text.index("CheckAllLastMonthsFixturesArePlayed(date)")
        seasons = text.index("CheckAllSeasonsFixturesArePlayed()")
        shared = text.index("if (date.Month == 6)")
        self.assertLess(months, seasons)
        self.assertLess(seasons, shared)

    def test_june_block_tokens(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        for token in (
            "date.Day == 8",
            "PromoteAssistantManagerToManager(",
            "date.Day == 7 && date.Year >= 2026",
            "FixtureManager.GetFixturesForDate(DateManager.GetDate())",
            "_haltAdvancement = true;",
            "club._financeController.FinaliseSeasonTicketSales()",
            "club.GetCurrentLeague() != null",
        ):
            self.assertIn(token, text)


class StateSevenAndShapeTest(unittest.TestCase):
    def test_flags_and_staff_loops(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        self.assertIn("bool monthlyProcessingDay = date.Day == System.DateTime.DaysInMonth(date.Year, date.Month);", text)
        self.assertIn("bool weeklyProcessingDay = DateManager.IsWeeklyProcessDay();", text)
        self.assertIn("club._staffController.ProcessStaffActions(club == _myClub);", text)

    def test_shape_advance_before_process_matches(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        advance = text.index("yield return StartCoroutine(AdvanceDate());")
        process = text.index("yield return StartCoroutine(ProcessMatches(DateManager.GetDate()));")
        weeks = text.index("yield return StartCoroutine(CheckAllLastWeeksFixturesArePlayed(date));")
        self.assertLess(advance, process)
        self.assertLess(process, weeks)


class MonthlyWeeklyTest(unittest.TestCase):
    def test_monthly_apply_growth_and_clear(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        self.assertIn("if (monthlyProcessingDay && DataManager.Instance != null)", text)
        self.assertIn("player.ApplyGrowth();", text)
        self.assertIn("umd.monthlyPlayerGrowth.Clear();", text)
        self.assertIn("club._squadController.UpdateSquadStatuses(false);", text)
        self.assertIn("MoraleManager.UpdateMoraleBiWeekly();", text)
        self.assertIn("_myClub._squadController.CheckOnYouthContracts(date.Month);", text)
        self.assertIn("_myClub._financeController.UpdateMonthlyFinances();", text)
        self.assertIn("campaignController.MonthlyUpdate(_myClub);", text)

    def test_weekly_thursday_halt_window(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        self.assertIn("date.DayOfWeek == System.DayOfWeek.Thursday", text)
        self.assertIn("tomorrowCheck.Month == 6 && tomorrowCheck.Day >= 7", text)
        self.assertIn("tomorrowCheck.Month == 5 && tomorrowCheck.Day == 31", text)

    def test_season_windows_and_polls(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        for token in (
            "new System.DateTime(date.Year, 5, 31)",
            "new System.DateTime(date.Year, 6, 7)",
            "numberRetrained += club._staffController.RefreshStaffInLongTermRoleDifferentThanPreffered();",
            "yield return StartCoroutine(PrepareNewSeason());",
            "PanelManager.Instance.ShowStaffEditorPanel(_myClub);",
            "PanelManager.Instance.GetManagersAdvicePanel()",
            "_myClub.FinalWeeklyUpdate();",
            "_myClub.CheckTrainingFocus(nextMatchFixture);",
            "campaignController.DailyUpdate(_myClub);",
            "tomorrow.Day == 1 && tomorrow.Month == 7",
        ):
            self.assertIn(token, text)


class PrepareNewSeasonTest(unittest.TestCase):
    def test_generates_next_season_fixtures(self) -> None:
        text = body("GameController.PrepareNewSeason.csbody")
        self.assertIn("FixtureManager.GenerateFixtures(false);", text)


if __name__ == "__main__":
    unittest.main()
