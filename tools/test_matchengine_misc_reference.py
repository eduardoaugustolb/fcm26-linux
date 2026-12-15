#!/usr/bin/env python3
"""MatchEngine misc-accessor reference (#19).

Pins the reconstructed small accessors to the field
semantics anchored elsewhere in the binary: _matchPaused
gate in Update (@0xedc9a4), _delay countdown (@0xedc9c4),
_speed field, _isSkipping (+0x104) set by SkipToEnd and
cleared by MatchEnded, half boundary vs _halfTime from
MatchUpdate, and the MatchFrame heat-frame mirror
(20 - x, 28 - y) for GetBallPos.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def ball_pos(team_relative: bool, team_on_ball: int, x: int, y: int):
    if team_relative or team_on_ball == 0:
        return (x, y)
    return (20 - x, 28 - y)


class MatchEngineMiscReferenceTest(unittest.TestCase):
    def test_ball_pos_mirror(self) -> None:
        self.assertEqual(ball_pos(True, 1, 3, 25), (3, 25))
        self.assertEqual(ball_pos(False, 0, 3, 25), (3, 25))
        self.assertEqual(ball_pos(False, 1, 3, 25), (17, 3))

    def test_bodies(self) -> None:
        checks = {
            "MatchEngine.Pause.csbody": ("_matchPaused++;",),
            "MatchEngine.Resume.csbody": ("_matchPaused--;",),
            "MatchEngine.AddDelay.csbody": ("_delay += duration;",),
            "MatchEngine.SetSpeed.csbody": ("_speed = level;",),
            "MatchEngine.GetSpeed.csbody": ("return _speed;",),
            "MatchEngine.IsSkipping.csbody": ("return _isSkipping;",),
            "MatchEngine.GetCurrentHalf.csbody": ("_matchTicks < _halfTime ? 1 : 2",),
            "MatchEngine.GetMatchTicks.csbody": ("return _matchTicks;",),
            "MatchEngine.GetBallPos.csbody": ("20 - _ballLoc.x", "28 - _ballLoc.y"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
