#!/usr/bin/env python3
"""Substitution / speed-boost reference (#19).

Pins the decoded boost lifecycle (MatchSpeedBoost
@0xee1f44 sets timeScale 4 and start minute; UpdateMatch-
SpeedBoost @0xee1d14 ends it after 15 minutes via the
EndMatchSpeedBoost tail @0xee08c8) and the team-talk fitness
formula @0xee1da4 (28 / age * multiplier) against the
shipped bodies.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class SubstitutionReferenceTest(unittest.TestCase):
    def test_boost_lifecycle_pins(self) -> None:
        checks = {
            "MatchEngine.MatchSpeedBoost.csbody": ("Time.timeScale = 4f", "GetMatchTime() / 60"),
            "MatchEngine.EndMatchSpeedBoost.csbody": ("Time.timeScale = 1f", "matchSpeedBoostStartTime = -1"),
            "MatchEngine.UpdateMatchSpeedBoost.csbody": (">= 15", "EndMatchSpeedBoost()"),
            "MatchEngine.IsDoingMatchSpeedBoost.csbody": ("matchSpeedBoostStartTime != -1",),
            "MatchEngine.GetRemainingMatchDurationInMinutes.csbody": ("(MatchDur - _matchTicks) / 5",),
            "MatchEngine.InInjuryTime.csbody": ("return _inInjuryTime;",),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")

    def test_team_talk_formula(self) -> None:
        text = (BODIES / "MatchEngine.ApplyTeamTalkFitnessChanges.csbody").read_text(encoding="utf-8")
        self.assertIn("28f / age * multiplier", text)
        self.assertIn("IsInjured()", text)

    def test_process_substitution_shape(self) -> None:
        text = (BODIES / "MatchEngine.ProcessSubstitution.csbody").read_text(encoding="utf-8")
        for token in ("subCount >= 3", "GetActiveRating()", "SubstitutePlayer(worstIndex, on)", "_subsMade++"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
