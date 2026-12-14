#!/usr/bin/env python3
"""GoalScored structural reference against the decoded IL2CPP body.

The body at 0xedabc8 cannot run in the Unicorn oracle (type-init
guards, delegates, GameController statics), so this pins the decoded
score/penalty increments, assist conditions, behind-flag checks and
kickoff flip with a Python mirror, bound to the shipped C# body.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "MatchEngine.GoalScored.csbody"


def score_effect(team_on_ball: int, shootout: bool):
    """(homeGoals, awayGoals, homePens, awayPens) deltas."""
    if team_on_ball != 0:
        return (0, 1, 0, 1 if shootout else 0)
    return (1, 0, 1 if shootout else 0, 0)


def assist_applies(last_club, scorer_club, shot_type, last_pid, scorer_pid) -> bool:
    return (
        last_club is not None
        and last_club == scorer_club
        and 0 <= shot_type <= 3
        and last_pid != scorer_pid
    )


def behind_after_goal(home_goals, away_goals, my_is_home, fixture_type_u23=False, already=False) -> bool:
    if already or fixture_type_u23:
        return already
    if my_is_home:
        return away_goals > home_goals
    # Binary quirk: the away branch sets the flag when home < away
    # (inverted compared with the home branch) — reproduced literally.
    return home_goals < away_goals


class GoalScoredReferenceTest(unittest.TestCase):
    def test_score_increments(self) -> None:
        self.assertEqual(score_effect(0, False), (1, 0, 0, 0))
        self.assertEqual(score_effect(1, False), (0, 1, 0, 0))
        self.assertEqual(score_effect(0, True), (1, 0, 1, 0))
        self.assertEqual(score_effect(1, True), (0, 1, 0, 1))

    def test_assist_conditions(self) -> None:
        self.assertTrue(assist_applies(7, 7, 2, 10, 20))
        self.assertFalse(assist_applies(7, 8, 2, 10, 20))
        self.assertFalse(assist_applies(7, 7, 4, 10, 20))
        self.assertFalse(assist_applies(7, 7, 2, 10, 10))
        self.assertFalse(assist_applies(None, 7, 2, 10, 20))

    def test_behind_flag(self) -> None:
        self.assertTrue(behind_after_goal(1, 2, True))
        self.assertFalse(behind_after_goal(2, 1, True))
        self.assertFalse(behind_after_goal(2, 1, False))
        self.assertTrue(behind_after_goal(1, 2, False))  # inverted away branch (binary quirk)
        self.assertFalse(behind_after_goal(1, 1, True, fixture_type_u23=True))

    def test_csbody_matches(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for token in (
            "_awayPenalties++", "_homePenalties++", "_aGoals++", "_hGoals++",
            "MatchRatingEvent.Assist", "MatchRatingEvent.Goal",
            "MatchRatingEvent.TeamGoal", "MatchRatingEvent.TeamConceded",
            "MatchRatingEvent.Conceded", "GoalScored_Event", "playerClubWasBehind",
            "_kickoff = 1 - _teamOnBall",
        ):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
