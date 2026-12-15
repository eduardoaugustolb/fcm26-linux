#!/usr/bin/env python3
"""MatchSquad tactic getters reference (#27 follow-up).

Decoded by content in the shifted MatchSquad cluster:
GetPlayStyle @0xfb330c (field _playStyle +0x20, force
gate ForcePlayStyleForAllClubs), GetDefensiveTactic
@0xfb3564 (_defenseTactic +0x24), GetAgressionTactic
@0xfb3844 (_agressionTactic +0x28), GetMentality
@0xfb3b08 (_mentality +0x2c), GetBuildTactic @0xfb3f98
(_build +0x3c), GetCreateTactic @0xfb4038 (_create
+0x40). The bool getters share the template: stored
field on the common path, game-plan derivation only
when withGamePlan and the manager-role gate passes.
Structural pins bind the shipped bodies and the
CheckForChallenge/coverage call sites (Build band for
ballY<=10, Create for <=17, PlayStyle(false) above,
Mentality/DefensiveTactic in the coverage origins).
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class TacticGettersReferenceTest(unittest.TestCase):
    def test_bodies_return_stored_fields(self) -> None:
        checks = {
            "MatchSquad.GetPlayStyle(bool).csbody": ("return _playStyle;", "0xfb330c"),
            "MatchSquad.GetDefensiveTactic(bool).csbody": ("return _defenseTactic;", "0xfb3564"),
            "MatchSquad.GetMentality(bool).csbody": ("return _mentality;", "0xfb3b08"),
            "MatchSquad.GetAgressionTactic(bool).csbody": ("return _agressionTactic;", "0xfb3844"),
            "MatchSquad.GetBuildTactic().csbody": ("return _build;", "0xfb3f98"),
            "MatchSquad.GetCreateTactic().csbody": ("return _create;", "0xfb4038"),
            "MatchSquad.GetExploitTactic().csbody": ("return _exploit;", "0xfb3ef8"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")

    def test_call_sites_use_decoded_getters(self) -> None:
        challenge = (BODIES / "MatchEngine.CheckForChallenge.csbody").read_text(encoding="utf-8")
        self.assertIn("atkSquad.GetBuildTactic()", challenge)
        self.assertIn("atkSquad.GetCreateTactic()", challenge)
        self.assertIn("atkSquad.GetPlayStyle(false)", challenge)
        self.assertIn("atkSquad.GetExploitTactic()", challenge)
        coverage = (BODIES / "MatchEngine.GenerateReceiverCoverageValues.csbody").read_text(encoding="utf-8")
        self.assertIn("atkSquad.GetMentality(true)", coverage)
        self.assertIn("defSquad.GetDefensiveTactic(true)", coverage)


if __name__ == "__main__":
    unittest.main()
