#!/usr/bin/env python3
"""Differential oracle + structural reference for MatchStats bodies (#8).

  Clear            0x10836b4  NEON zero-fill +8..+0x88, then ++[+0x48]
  GetShotAccuracy  0x1083ae0  on / (on + off), no guard
  GetPassAccuracy  0x1083aa0  succ < 1 -> 0 else succ/(succ+fail)*100f

Offsets: _shotsOnTarget +0xc, _shotsOffTarget +0x10,
_successfulPasses +0x14, _failedPasses +0x18, _matchesPlayed +0x48.
Oracle skipped without extracted/.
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


def run(rva: int, writes: dict[int, bytes]) -> int:
    return oracle.run_function(ELF, rva, args=(THIS,), heap_writes=writes)


def words(fields: dict[int, int]) -> dict[int, bytes]:
    return {THIS + off: struct.pack("<I", v & 0xFFFFFFFF) for off, v in fields.items()}


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class MatchStatsOracleTests(unittest.TestCase):
    def test_shot_accuracy_matches_binary(self) -> None:
        for on, off in [(0, 0), (1, 0), (0, 5), (3, 1), (7, 3)]:
            with self.subTest(on=on, off=off):
                got = run(0x1083AE0, words({0xC: on, 0x10: off}))
                # mirror IEEE: 0/0 -> nan; compare bit patterns with nan guard
                want = float("nan") if on + off == 0 else on / (on + off)
                if want != want:  # nan
                    self.assertEqual(got & 0x7FC00000, 0x7FC00000)
                else:
                    self.assertEqual(got, fbits(want))

    def test_pass_accuracy_guard_matches_binary(self) -> None:
        # The non-guard path tail-calls a PIC veneer at 0xec63b8
        # (runtime-resolved helper) that the Unicorn harness cannot
        # resolve, so only the early-return guard is oracle-checked;
        # the full formula is pinned structurally below.
        for succ, fail in [(0, 0), (0, 9)]:
            with self.subTest(succ=succ, fail=fail):
                got = run(0x1083AA0, words({0x14: succ, 0x18: fail}))
                self.assertEqual(got, fbits(0.0))


class MatchStatsBodyTests(unittest.TestCase):
    def test_clear_zeroes_then_increments(self) -> None:
        text = (REPO / "tools" / "patches" / "bodies" / "MatchStats.Clear.csbody").read_text(encoding="utf-8")
        self.assertIn("_matchesPlayed = 0;", text)
        self.assertLess(text.index("_possessionLostInFinalThird = 0;"),
                        text.index("_matchesPlayed++;"))
        for token in ("_expectedGoals = 0f;", "_conceeded = 0f;", "_possession = 0f;"):
            self.assertIn(token, text)

    def test_accuracy_formulas(self) -> None:
        shot = (REPO / "tools" / "patches" / "bodies" / "MatchStats.GetShotAccuracy.csbody").read_text(encoding="utf-8")
        self.assertIn("return (float)_shotsOnTarget / (_shotsOnTarget + _shotsOffTarget);", shot)
        passing = (REPO / "tools" / "patches" / "bodies" / "MatchStats.GetPassAccuracy.csbody").read_text(encoding="utf-8")
        self.assertIn("if (_successfulPasses < 1)", passing)
        self.assertIn("return (float)_successfulPasses / (_successfulPasses + _failedPasses) * 100f;", passing)


if __name__ == "__main__":
    unittest.main()
