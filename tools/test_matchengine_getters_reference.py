#!/usr/bin/env python3
"""MatchEngine small-getter reference (#19).

Structural pins for one/two-instruction bodies decoded from
libil2cpp.so: SetState @0xedbd6c (str +0x40), IncrementState
@0xedbd5c, GetTeam @0xed1498 (bounds-checked element load),
GetTeamStats @0xed14cc (home ? elem0 : elem1, +0x70 stats),
GetManagerMatchAdviceManager @0xed1530 (ldr +0xcc),
GetSubCount @0xed1e2c (ldr +0x50), IsShootout @0xee8abc
(ldrb +0x4d), KickOff @0xed8c78 (scan 14..6, SwitchPossession
(player, 10, 14), Kickoff_Event).
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


class MatchEngineGettersReferenceTest(unittest.TestCase):
    def test_getter_bodies(self) -> None:
        checks = {
            "MatchEngine.SetState.csbody": ("_stateIndex = newState;",),
            "MatchEngine.IncrementState.csbody": ("_stateIndex++;",),
            "MatchEngine.GetStateIndex.csbody": ("return _stateIndex;",),
            "MatchEngine.GetTeam.csbody": ("return _teams[index];",),
            "MatchEngine.GetTeamStats.csbody": ("homeTeam ? 0 : 1", "squad._stats"),
            "MatchEngine.GetManagerMatchAdviceManager.csbody": ("return managerMatchAdviceManager;",),
            "MatchEngine.GetSubCount.csbody": ("return subCount;",),
            "MatchEngine.IsShootout.csbody": ("return _isShootOut;",),
            "MatchEngine.KickOff.csbody": ("SwitchPossession(found, 10, 14)", "Kickoff_Event()"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
