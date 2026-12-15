#!/usr/bin/env python3
"""CheckForChallenge roll reference (#19).

Mirrors the decoded progression roll at 0xee2574: distFactor
clamp(29 + |targetX-10| - targetY, 0, 20), width band tables
0.08/0.06 and 0.10/0.05, heightFactor min(1.6, 1+(12-y)*0.02),
s22 = max(0.2, 1+t1*(y-18)) + width/dist + t2*pd, complete-side
(1.4-0.08*pd)*tactic*height*(2*atk*atkMod), threshold =
complete + s22*(2*def*defMod); success iff Range(0,threshold)
<= complete-side. Structural pins bind the C# body.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "MatchEngine.CheckForChallenge.csbody"


def roll_parts(ball_x, target_x, target_y, pd, tactic, height_ignored=False):
    in_width = 4 <= ball_x <= 16
    dist = max(0.0, min(20.0, 29 + abs(target_x - 10) - target_y))
    t1 = 0.08 if in_width else 0.06
    t2 = 0.10 if in_width else 0.05
    height = min(1.6, 1 + (12 - target_y) * 0.02)
    s22 = max(0.2, 1 + t1 * (target_y - 18)) + (6.0 if in_width else 1.0) / max(dist, 0.0001) + t2 * pd
    complete = (1.4 - 0.08 * pd) * tactic * height
    return s22, complete


class CheckForChallengeReferenceTest(unittest.TestCase):
    def test_roll_parts(self) -> None:
        s22, complete = roll_parts(10, 10, 14, 4, 1.0)
        # dist = 29+0-14 = 15; width 6; t1 .08 -> 1+.08*(-4)=0.68; +6/15=.4; +.1*4=.4
        self.assertAlmostEqual(s22, 0.68 + 0.4 + 0.4)
        self.assertAlmostEqual(complete, (1.4 - 0.32) * 1.0 * 0.96)
        s22_wide, _ = roll_parts(0, 0, 28, 4, 1.0)
        # dist = 29+10-28 = 11; width 1; t1 .06 -> 1+.06*10=1.6; +1/11; +.05*4
        self.assertAlmostEqual(s22_wide, 1.6 + 1 / 11 + 0.2)

    def test_action_bodies_pin_bands(self) -> None:
        checks = {
            "MatchEngine.Action_Defense.csbody": ("Range(11, 16)", "Clearance", "target <= 5"),
            "MatchEngine.Action_Possession.csbody": ("Range(15, 19)", "Range(18, 23)", "CatchupMod(_teamOnBall) > 3f"),
            "MatchEngine.Action_Penetrate.csbody": ("CatchupMod(_teamOnBall) + 10f", "Range(-2, 4)"),
            "MatchEngine.Action_CrossMax.csbody": ("roll > 39", "CrossType.CutBack"),
            "MatchEngine.Cross.csbody": ("ShotType.Cross", "GetAttacking(true, GetSquadModifier(_teamOnBall))"),
            "MatchEngine.Action_AttackingLong.csbody": ("0.8f, ShotType.LongShot", "Range(1, 4)"),
            "MatchEngine.Action_AttackingMid.csbody": ("1f, ShotType.LongShot", "5 + mentality * 10"),
            "MatchEngine.Action_AttackingShort.csbody": ("1f, ShotType.LongShot",),
            "MatchEngine.Action_CrossLong.csbody": ("CrossType.Low", "Range(-2, 4)"),
            "MatchEngine.Action_CrossShort.csbody": ("shooting * 25 + 10", "CrossType.High"),
        }
        for name, tokens in checks.items():
            text = (BODY.parent / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")

    def test_body_pins(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for token in (
            "targetY = 28", "Random.Range(0, 10) <= 3", "29f + UnityEngine.Mathf.Abs(targetX - 10) - targetY",
            "0.08f : 0.06f", "0.10f : 0.05f", "1.4f - 0.08f * pd",
            "roll <= completeSide", "SwitchPossession(interceptor",
            "_attemptedChallenges++", "_successfulChallenges++",
            "MatchRatingEvent.Tackle", "MatchRatingEvent.UnSuccessfulDribble",
        ):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
