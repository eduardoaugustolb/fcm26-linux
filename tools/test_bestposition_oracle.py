"""Differential oracle: Player.GetBestPosition vs libil2cpp.so @0x1078120.

The body is pure (no calls): it reads _baseLevel (byte @+0x2d),
_cumulativeGrowth (float @+0x40), the attribute bytes m_goalkeeping
@+0x38 / m_defending @+0x39 / m_midfielding @+0x3a / m_attacking
@+0x3b, _crossing (byte @+0x3e) and _dominantFoot (int @+0x7c). The
test seeds a synthetic Player in the heap and compares the returned
PlayingPosition against the decoded formula with float32 rounding at
every operation (bit-exact).

Skipped when the extracted native library is absent (CI has no XAPK data).
"""

from __future__ import annotations

import random
import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
GET_BEST_POSITION_RVA = 0x1078120
PLAYER = oracle.HEAP_BASE

# PlayingPosition: GK=0 CB=1 LB=2 RB=3 LWB=4 RWB=5 CDM=6 CM=7 LM=8 RM=9 CAM=10 LW=11 RW=12 CF=13
GK, CB, LB, RB, LWB, RWB, CDM, CM, LM, RM, CAM, LW, RW, CF = range(14)
LEFT, RIGHT, LEFT_PREFERS_RIGHT, RIGHT_PREFERS_LEFT = range(4)


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def reference(base_level, cum_growth, goalkeeping, defending, midfielding, attacking, crossing, foot):
    growth = f32(f32(f32(base_level) + f32(f32(cum_growth) * f32(100 - base_level))) / 100.0)
    gk = f32(f32(7.0 + f32(f32(goalkeeping) * f32(0.35))) * growth)
    atk = f32(f32(7.0 + f32(f32(attacking) * f32(0.35))) * growth)
    mid = f32(f32(7.0 + f32(f32(midfielding) * f32(0.35))) * growth)
    if gk > atk and gk > mid:
        defence = f32(f32(7.0 + f32(f32(defending) * f32(0.35))) * growth)
        if gk > defence:
            return GK
    defence = f32(f32(7.0 + f32(f32(defending) * f32(0.35))) * growth)
    left_side = foot in (LEFT, RIGHT_PREFERS_LEFT)
    if defence > atk and defence > mid:
        if crossing < 75:
            return CB
        if f32(f32(atk + mid) * f32(0.5)) > f32(defence * f32(0.92)):
            return LWB if left_side else RWB
        return LB if left_side else RB
    if mid > atk:
        if crossing >= 75:
            return LM if left_side else RM
        if atk > f32(defence * f32(1.06)):
            return CAM
        return CM if defence <= f32(atk * f32(1.06)) else CDM
    if crossing >= 75:
        return LW if left_side else RW
    return CF


def run_best_position(base_level, cum_growth, goalkeeping, defending, midfielding, attacking, crossing, foot):
    writes = {
        PLAYER + 0x2D: struct.pack("<B", base_level),
        PLAYER + 0x38: struct.pack("<B", goalkeeping),
        PLAYER + 0x39: struct.pack("<B", defending),
        PLAYER + 0x3A: struct.pack("<B", midfielding),
        PLAYER + 0x3B: struct.pack("<B", attacking),
        PLAYER + 0x3E: struct.pack("<B", crossing),
        PLAYER + 0x40: struct.pack("<f", cum_growth),
        PLAYER + 0x7C: struct.pack("<i", foot),
    }
    return oracle.run_function(
        ELF, GET_BEST_POSITION_RVA, args=(PLAYER, 0, 0, 0), heap_writes=writes,
    )


# (base_level, cum_growth, gk, def, mid, atk, crossing, foot)
DIRECTED = [
    (80, 0.5, 99, 10, 10, 10, 10, LEFT),      # GK
    (80, 0.5, 10, 99, 10, 10, 10, LEFT),      # CB
    (80, 0.5, 10, 99, 10, 10, 90, LEFT),      # LB
    (80, 0.5, 10, 99, 10, 10, 90, RIGHT),     # RB
    (80, 0.5, 10, 80, 75, 75, 90, LEFT),      # LWB
    (80, 0.5, 10, 80, 75, 75, 90, RIGHT),     # RWB
    (80, 0.5, 10, 70, 90, 60, 10, LEFT),      # CDM (def > atk*1.06, mid > def)
    (80, 0.5, 10, 70, 90, 80, 10, LEFT),      # CM
    (80, 0.5, 10, 10, 90, 80, 90, LEFT),      # LM
    (80, 0.5, 10, 10, 90, 80, 90, RIGHT),     # RM
    (80, 0.5, 10, 10, 90, 80, 10, LEFT),      # CAM
    (80, 0.5, 10, 10, 10, 90, 90, LEFT),      # LW
    (80, 0.5, 10, 10, 10, 90, 90, RIGHT),     # RW
    (80, 0.5, 10, 10, 10, 90, 10, LEFT),      # CF
    (80, 0.5, 50, 50, 50, 50, 75, LEFT_PREFERS_RIGHT),  # ties at the crossing gate
    (80, 0.5, 50, 50, 50, 50, 74, RIGHT_PREFERS_LEFT),
    (0, 0.0, 0, 0, 0, 0, 0, LEFT),            # zeroed player
    (100, 1.0, 255, 255, 255, 255, 255, RIGHT),  # saturated bytes
]


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class BestPositionOracleTests(unittest.TestCase):
    def assert_matches(self, case) -> None:
        with self.subTest(case=case):
            self.assertEqual(run_best_position(*case), reference(*case))

    def test_directed_positions(self) -> None:
        for case in DIRECTED:
            self.assert_matches(case)

    def test_seeded_random_cases(self) -> None:
        rng = random.Random(0x1078120)
        for _ in range(120):
            case = (
                rng.randint(0, 255),
                rng.uniform(-0.5, 2.0),
                rng.randint(0, 255),
                rng.randint(0, 255),
                rng.randint(0, 255),
                rng.randint(0, 255),
                rng.randint(0, 255),
                rng.randint(0, 3),
            )
            self.assert_matches(case)


if __name__ == "__main__":
    unittest.main()
