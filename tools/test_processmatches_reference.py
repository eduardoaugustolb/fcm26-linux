#!/usr/bin/env python3
"""Structural reference for ProcessMatches + IsSkippingMatches (#8).

Anchors:
  ProcessMatches      0xfacba0 (<ProcessMatches>d__40::MoveNext real body;
                       locals +0x10 date, +0x1c list, +0x20 matchesSimmed,
                       +0x24 engine, +0x28 idx; _matchDay store 0xfad1fc,
                       _todaysFixture stores 0xfad164/0xfad218/0xfad254)
  IsSkippingMatches   0xf25428 (FindFirstObjectByType gate, [inst+0x14]==3)
  GetFixturesForDate  0xf51910 (FindAll tail, date capture [disp+8]/[disp+0xc])
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def body(name: str) -> str:
    return (BODIES / name).read_text(encoding="utf-8")


class ProcessMatchesTests(unittest.TestCase):
    def test_process_matches_shape(self) -> None:
        text = body("GameController.ProcessMatches.csbody")
        for token in (
            "FixtureManager.GetFixturesForDate(date)",
            "AddComponent<MatchEngine>()",
            "fixture._played",
            "fixture._homeTeam == _myClub",
            "fixture._awayTeam == _myClub",
            "DebugManager.IsSkippingMatches()",
            "leaveFriendliesToAssistant",
            "_matchDay = true;",
            "_todaysFixture = fixture;",
            "matchesSimmed >= 50",
            "yield return null;",
        ):
            self.assertIn(token, text)

    def test_live_matchday_branch_order(self) -> None:
        text = body("GameController.ProcessMatches.csbody")
        # live branch is the else of the friendly-assistant check
        self.assertLess(text.index("leaveFriendliesToAssistant"), text.index("_matchDay = true;"))


class AdvancementWiringTests(unittest.TestCase):
    def test_process_matches_wired_after_advance_date(self) -> None:
        text = body("GameController.AdvancementProcess.csbody")
        self.assertLess(text.index("StartCoroutine(AdvanceDate())"),
                        text.index("StartCoroutine(ProcessMatches(DateManager.GetDate()))"))
        self.assertIn('LoadScene(matchDayScene)', text)
        self.assertIn('"FTM - Match Day"', text)
        self.assertIn('"FCM - Match Day"', text)


class DebugGateTests(unittest.TestCase):
    def test_is_skipping_matches_shape(self) -> None:
        text = body("DebugManager.IsSkippingMatches.csbody")
        self.assertIn("FindFirstObjectByType<DebugManager>()", text)
        self.assertIn("skipMatches == SkipType.skipAlwaysAndSkipSim", text)

    def test_get_fixtures_for_date_shape(self) -> None:
        text = body("FixtureManager.GetFixturesForDate.csbody")
        self.assertIn("AllFixtures.FindAll", text)
        self.assertIn("f.GetMatchDate() == date", text)


if __name__ == "__main__":
    unittest.main()
