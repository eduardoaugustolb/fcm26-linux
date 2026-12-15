#!/usr/bin/env python3
"""Oracle + structural reference for Player match-rating bodies (#8).

  NewMatchRating        0x106dea8  [2]=[1]; [1]=[0]; [0]=650
  GetAverageMatchRating 0x106df78  (([0]+[1]+[2]) / 3 int) / 100f

_matchRating is short[] at this+0x64 (data at +0x10, +0x12, +0x14).
NewMatchRating writes heap, so it is pinned structurally (the oracle
harness returns r0 only); GetAverageMatchRating returns float bits
in r0 and is oracle-checked when extracted/ is present.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

from tools import il2cpp_oracle as oracle

REPO = Path(__file__).resolve().parents[1]
ELF = oracle.DEFAULT_ELF
THIS = oracle.HEAP_BASE


def fbits(x: float) -> int:
    return struct.unpack("<I", struct.pack("<f", x))[0]


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class AverageRatingOracleTests(unittest.TestCase):
    def test_average_matches_binary(self) -> None:
        ratings = THIS + 0x1000
        writes = {THIS + 0x64: struct.pack("<I", ratings)}
        for r0, r1, r2 in [(650, 650, 650), (900, 300, 600), (0, 0, 0), (1000, 999, 1), (650, 0, 0)]:
            with self.subTest(ratings=(r0, r1, r2)):
                w = dict(writes)
                # array: header 0x10, length at +0xc, data at +0x10
                w[ratings + 0xC] = struct.pack("<I", 3)
                for i, v in enumerate((r0, r1, r2)):
                    w[ratings + 0x10 + 2 * i] = struct.pack("<h", v)
                got = oracle.run_function(ELF, 0x106DF78, args=(THIS,), heap_writes=w)
                want = fbits(((r0 + r1 + r2) // 3) / 100.0)
                self.assertEqual(got, want)


class MatchRatingBodyTests(unittest.TestCase):
    def body(self, name: str) -> str:
        return (REPO / "tools" / "patches" / "bodies" / name).read_text(encoding="utf-8")

    def test_new_match_rating_shift(self) -> None:
        text = self.body("Player.NewMatchRating.csbody")
        self.assertLess(text.index("_matchRating[2] = _matchRating[1];"),
                        text.index("_matchRating[1] = _matchRating[0];"))
        self.assertLess(text.index("_matchRating[1] = _matchRating[0];"),
                        text.index("_matchRating[0] = 650;"))

    def test_average_formula(self) -> None:
        text = self.body("Player.GetAverageMatchRating.csbody")
        self.assertIn("(_matchRating[0] + _matchRating[1] + _matchRating[2]) / 3 / 100f;", text)


class AdjustMatchRatingBodyTests(unittest.TestCase):
    # Delta table extracted from the jump tables at 0x1071480
    # (role switch on _lastActiveRole @+0x98, event switch per
    # role; immediates evaluated through mov/mvn/add/orr blocks).
    EXPECTED = {
        "GoalKeeper": {
            "SuccessfulPass": 5, "FailedPass": -5, "Assist": 40, "Goal": 200,
            "Conceded": -80, "Save": 40, "RedCard": -200, "TeamGoal": 35,
            "CrossUnsuccessful": -15, "UnSuccessfulDribble": -15,
            "SuccessfulDribble": 15, "Foul": -100,
        },
        "Defender": {
            "SuccessfulPass": 2, "FailedPass": -2, "Assist": 75, "Goal": 100,
            "OnTargetShot": 25, "MissedShot": -10, "Tackle": 15, "RedCard": -200,
            "TeamGoal": 25, "TeamConceded": -35, "Clearance": 10,
            "CrossSuccess": 25, "CrossUnsuccessful": -15,
            "UnSuccessfulDribble": -20, "SuccessfulDribble": 15, "Foul": -20,
        },
        "Midfielder": {
            "SuccessfulPass": 2, "FailedPass": -2, "Assist": 50, "Goal": 100,
            "OnTargetShot": 20, "MissedShot": -10, "Tackle": 10, "RedCard": -200,
            "TeamGoal": 30, "TeamConceded": -30, "Clearance": 10,
            "CrossSuccess": 20, "CrossUnsuccessful": -15,
            "UnSuccessfulDribble": -15, "SuccessfulDribble": 15, "Foul": -25,
        },
        "Forward": {
            "SuccessfulPass": 2, "FailedPass": -2, "Assist": 50, "Goal": 100,
            "OnTargetShot": 20, "MissedShot": -15, "Tackle": 15, "RedCard": -200,
            "TeamGoal": 35, "TeamConceded": -25, "Clearance": 10,
            "CrossSuccess": 20, "CrossUnsuccessful": -10,
            "UnSuccessfulDribble": -15, "SuccessfulDribble": 20, "Foul": -10,
        },
    }

    def test_delta_table_matches_extraction(self) -> None:
        import re

        text = (REPO / "tools" / "patches" / "bodies" / "Player.AdjustMatchRating.csbody").read_text(encoding="utf-8")
        sections = re.split(r"case PlayerRole\.(\w+):", text)
        # sections: [pre, role1, body1, role2, body2, ...]
        seen = {}
        for i in range(1, len(sections), 2):
            role, body = sections[i], sections[i + 1]
            deltas = dict(
                (ev, int(d))
                for ev, d in re.findall(r"case MatchRatingEvent\.(\w+): delta = (-?\d+);", body)
            )
            seen[role] = deltas
        self.assertEqual(seen, self.EXPECTED)

    def test_head_and_clamp(self) -> None:
        text = (REPO / "tools" / "patches" / "bodies" / "Player.AdjustMatchRating.csbody").read_text(encoding="utf-8")
        self.assertIn("if (_matchRating[0] <= 449)", text)
        self.assertIn("else if (_matchRating[0] > 900)", text)
        self.assertIn("if (rating > 950)", text)
        self.assertIn("if (rating <= 400)", text)


class ClearLastMatchStatsTests(unittest.TestCase):
    def test_clear_shape(self) -> None:
        text = (REPO / "tools" / "patches" / "bodies" / "Player.ClearLastMatchStats.csbody").read_text(encoding="utf-8")
        for token in (
            "_lastMatchStats._shots = 0;",
            "_lastMatchStats._assists = 0;",
            "_lastMatchStats._endTime = -1;",
            "_lastClubMatchStartTime = -1;",
            "cachedDefending = -1f;",
            "cachedAttacking = -1f;",
        ):
            self.assertIn(token, text)
        self.assertNotIn("_fouls = 0;", text)


if __name__ == "__main__":
    unittest.main()
