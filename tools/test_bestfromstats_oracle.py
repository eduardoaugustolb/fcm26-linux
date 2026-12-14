"""Differential oracle: Player.GetBestPositionFromStats vs libil2cpp.so.

Static pure body at 0x10785c0 (finish/pace args unused). Args follow
ARM softfp: def/mid/atk/finish in r0..r3 as float bits, pace and
crossing on the stack, side last. Compared bit-exactly (returned
PlayingPosition) against the decoded branch logic with float32
rounding, over directed and seeded-random cases.

Skipped when the extracted native library is absent (CI has no XAPK data).
"""

from __future__ import annotations

import random
import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
RVA = 0x10785C0

GK, CB, LB, RB, LWB, RWB, CDM, CM, LM, RM, CAM, LW, RW, CF = range(14)


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def fbits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def reference(def_, mid, atk, crossing, side) -> int:
    def_, mid, atk, crossing = f32(def_), f32(mid), f32(atk), f32(crossing)
    left = side in (0, 3)
    if def_ > mid and def_ > atk:
        if crossing < 75.0:
            return CB
        if f32(f32(mid + atk) * f32(0.5)) > f32(def_ * f32(0.92)):
            return LWB if left else RWB
        return LB if left else RB
    if mid <= atk:
        if crossing < 75.0:
            return CF
        return LW if left else RW
    if crossing >= 75.0:
        return LM if left else RM
    if f32(def_ * f32(1.06)) < atk:
        return CAM
    return CM if f32(atk * f32(1.06)) >= def_ else CDM


def run_best_from_stats(def_, mid, atk, crossing, side) -> int:
    return oracle.run_function(
        ELF, RVA,
        args=(fbits(def_), fbits(mid), fbits(atk), fbits(0.0)),
        stack_args=(fbits(0.0), fbits(crossing), side),
    )


DIRECTED = [
    (90, 50, 30, 10, 0),    # CB
    (90, 50, 30, 90, 0),    # LB
    (90, 50, 30, 90, 1),    # RB
    (80, 75, 75, 90, 3),    # LWB (RightPrefersLeft counts as left)
    (80, 75, 75, 90, 2),    # RWB
    (10, 90, 80, 90, 0),    # LM
    (10, 90, 80, 90, 1),    # RM
    (10, 90, 80, 10, 0),    # CAM
    (70, 60, 80, 10, 0),    # CM (atk*1.06 >= def)
    (90, 60, 80, 10, 0),    # CDM (def dominant but mid > atk)
    (10, 10, 90, 90, 0),    # LW
    (10, 10, 90, 90, 1),    # RW
    (10, 10, 90, 10, 0),    # CF
    (50, 50, 50, 75, 0),    # ties: def not > mid, mid <= atk, crossing = gate
    (50, 50, 50, 74, 3),    # ties below the gate
]


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class BestFromStatsOracleTests(unittest.TestCase):
    def assert_matches(self, case) -> None:
        def_, mid, atk, crossing, side = case
        with self.subTest(case=case):
            self.assertEqual(
                run_best_from_stats(def_, mid, atk, crossing, side),
                reference(def_, mid, atk, crossing, side),
            )

    def test_directed(self) -> None:
        for case in DIRECTED:
            self.assert_matches(case)

    def test_seeded_random(self) -> None:
        rng = random.Random(0x10785C0)
        for _ in range(100):
            self.assert_matches((
                rng.uniform(0, 100), rng.uniform(0, 100), rng.uniform(0, 100),
                rng.uniform(0, 100), rng.randint(0, 3),
            ))


if __name__ == "__main__":
    unittest.main()
