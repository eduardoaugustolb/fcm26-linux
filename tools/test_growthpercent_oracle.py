"""Differential oracle: Player.GetGrowthPercent vs libil2cpp.so @0x10777b8.

Leaf routine (no calls): idx = year when year > -1, else
growthMonth/12 - 16 (signed div-by-12 smmul magic 0x2aaaaaab);
unsigned idx > 18 returns the -0.00417f literal at 0x1077800,
otherwise the 19-entry float table at 0x6cdfa8. Args are
(this, growthMonth, year); this is unused in the body.

Skipped when the extracted native library is absent (CI has no XAPK data).
"""

from __future__ import annotations

import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
GET_GROWTH_PERCENT_RVA = 0x10777B8
PLAYER = oracle.HEAP_BASE

TABLE = [
    0.003333, 0.005, 0.008333, 0.01, 0.0125, 0.0125, 0.01, 0.01,
    0.008333, 0.008333, 0.004167, 0.0025, 0.000833, 0.000417,
    0.000417, -0.00083, -0.00167, -0.0025, -0.00417,
]


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def reference(growth_month: int, year: int) -> float:
    # C-style truncating division (smmul magic is signed div by 12):
    if year > -1:
        idx = year
    else:
        q = abs(growth_month) // 12
        if growth_month < 0:
            q = -q
        idx = q - 16
    if idx < 0 or idx > 18:
        return f32(-0.00417)
    return f32(TABLE[idx])


def run_growth_percent(growth_month: int, year: int) -> int:
    return oracle.run_function(
        ELF, GET_GROWTH_PERCENT_RVA, args=(PLAYER, growth_month & 0xFFFFFFFF, year & 0xFFFFFFFF, 0),
    )


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class GrowthPercentOracleTests(unittest.TestCase):
    def assert_matches(self, growth_month: int, year: int) -> None:
        with self.subTest(growth_month=growth_month, year=year):
            expected = reference(growth_month, year)
            actual_bits = run_growth_percent(growth_month, year)
            actual = struct.unpack("<f", struct.pack("<I", actual_bits))[0]
            self.assertEqual(actual, expected)

    def test_table_indices_via_year(self) -> None:
        for idx in range(19):
            self.assert_matches(0, idx)

    def test_default_above_and_below_table_via_year(self) -> None:
        for year in (19, 20, 100, 1000):
            self.assert_matches(0, year)

    def test_month_derived_indices(self) -> None:
        for month in (0, 15, 47, 48, 49, 50, 51, 60, 90, 120, 191, 192, 200, 383, 384, 407, 408, 500, 1000):
            self.assert_matches(month, -1)


if __name__ == "__main__":
    unittest.main()
