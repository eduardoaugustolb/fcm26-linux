#!/usr/bin/env python3
"""SwitchPossession momentum reference against the decoded IL2CPP body.

The body at 0xee5f88 (codemap label GoalScored is shifted) cannot run
in the Unicorn oracle: it calls MatchSquad.GetPlayStyle /
GetAgressionTactic and touches the _teams array. This test pins the
decoded arithmetic with a Python reference (same precedent as the
Tweener transcendental reference):

- early return when the new player's squad is the team on the ball;
- counterattack path: _activeCounter preset {1,1,1,2}[(int)PlayStyle-1]
  (table at 0x69bf30), then aggression delta (-1 Less / +1 More),
  then ball mirror (20-x, 28-y) and tiers on mirrored y:
  <=4 -> +2, <=10 -> +1, <=15 -> unchanged, else reset to 0;
- clamp to [0, 5].
Source assertions bind the reference to the shipped C# body.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "MatchEngine.SwitchPossession.csbody"

PLAY_STYLE_TABLE = {1: 1, 2: 1, 3: 1, 4: 2}


def switch_possession_momentum(counter, play_style, aggression, y, counterattack=True):
    if not counterattack:
        return counter, (28 - y)
    if play_style in PLAY_STYLE_TABLE:
        counter = PLAY_STYLE_TABLE[play_style]
    if aggression == 0:
        counter -= 1
    elif aggression == 2:
        counter += 1
    mirrored_y = (28 - y) & 0xFF
    if mirrored_y <= 4:
        counter += 2
    elif mirrored_y <= 10:
        counter += 1
    elif mirrored_y > 15:
        counter = 0
    return max(0, min(5, counter)), mirrored_y


class SwitchPossessionReferenceTest(unittest.TestCase):
    def test_counterattack_tiers(self) -> None:
        # y=25 -> mirrored 3 (<=4): +2 after preset/adds
        self.assertEqual(switch_possession_momentum(0, 4, 2, 25), (5, 3))
        # y=20 -> mirrored 8 (<=10): +1
        self.assertEqual(switch_possession_momentum(3, 1, 1, 20), (2, 8))
        # y=15 -> mirrored 13 (<=15): unchanged after preset
        self.assertEqual(switch_possession_momentum(4, 2, 1, 15), (1, 13))
        # y=5 -> mirrored 23 (>15): reset to 0
        self.assertEqual(switch_possession_momentum(4, 4, 2, 5), (0, 23))

    def test_aggression_delta_and_clamp(self) -> None:
        # LessAgressive: preset 2 (Counter=4) -1 = 1, tier +2 => 3
        self.assertEqual(switch_possession_momentum(0, 4, 0, 26), (3, 2))
        # clamp high: preset 2 +1 (More) +2 (tier) = 5 already at cap
        self.assertEqual(switch_possession_momentum(5, 4, 2, 27), (5, 1))
        # clamp low: preset 1 -1 (Less) +0, tier reset path-independent
        self.assertEqual(switch_possession_momentum(2, 1, 0, 10), (0, 18))

    def test_non_counterattack_only_mirrors(self) -> None:
        self.assertEqual(
            switch_possession_momentum(3, 4, 2, 14, counterattack=False), (3, 14)
        )

    def test_csbody_matches_reference_constants(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        self.assertIn("{ 1, 1, 1, 2 }", text)
        self.assertIn("20 - _ballLoc.x", text)
        self.assertIn("28 - _ballLoc.y", text)
        self.assertIn("mirroredY <= 4", text)
        self.assertIn("mirroredY <= 10", text)
        self.assertIn("mirroredY > 15", text)
        self.assertIn("_teams[_teamOnBall] == newPlayer._squadRef", text)


if __name__ == "__main__":
    unittest.main()
