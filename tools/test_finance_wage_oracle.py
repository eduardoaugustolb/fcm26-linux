"""Differential oracle: FinanceController wage averages vs libil2cpp.so.

GetAverageWage (@0xf3bd50) and GetAverageWageForValuations (@0xf3bd9c)
read _wageBudget (int @+0x14) and a health byte reached through
FinanceController._parentClub (+0x8) -> Club._squadController (+0x54)
-> SquadController._parentClub (+0x8) -> Club._financeController
(+0x44) -> _financialHealth (sbyte @+0xc); the shared callee at
0xf98870 returns 29 - health. The test seeds that object chain in the
synthetic heap and compares r0 bit-exactly against the decoded
formulas (including divisor-zero, cap and saturation edges).

Skipped when the extracted native library is absent (CI has no XAPK data).
"""

from __future__ import annotations

import math
import random
import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
GET_AVERAGE_WAGE_RVA = 0xF3BD50
GET_AVERAGE_WAGE_FOR_VALUATIONS_RVA = 0xF3BD9C

FINANCE = oracle.HEAP_BASE
CLUB = oracle.HEAP_BASE + 0x100
SQUAD = oracle.HEAP_BASE + 0x200


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def run_wage(rva: int, health: int, wage: int) -> int:
    writes = {
        FINANCE + 0x08: struct.pack("<I", CLUB),
        FINANCE + 0x0C: struct.pack("<b", health),
        FINANCE + 0x14: struct.pack("<i", wage),
        CLUB + 0x54: struct.pack("<I", SQUAD),
        SQUAD + 0x08: struct.pack("<I", CLUB),
        CLUB + 0x44: struct.pack("<I", FINANCE),
    }
    result = oracle.run_function(ELF, rva, args=(FINANCE, 0, 0, 0), heap_writes=writes)
    return result - 2**32 if result >= 2**31 else result


def reference_average_wage(health: int, wage: int) -> int:
    divisor = (29 - health) * 52 + 364
    if divisor == 0:
        return 0  # __aeabi_idiv returns 0 on division by zero
    quotient = abs(wage) // abs(divisor)
    return -quotient if (wage < 0) != (divisor < 0) else quotient


def reference_average_wage_for_valuations(health: int, wage: int) -> int:
    divisor = f32(f32(f32(29 - health) + 20.0) * 52.0)
    if divisor == 0.0:
        value = math.nan if wage == 0 else math.copysign(math.inf, wage)
    else:
        value = f32(f32(wage) / divisor)
    if math.isnan(value):
        return 200000  # unordered compare keeps the cap in the binary
    if value > 200000.0:
        value = 200000.0
    if value == -math.inf:
        return -(2**31)  # vcvt.s32.f32 saturates
    return int(value)


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class FinanceWageOracleTests(unittest.TestCase):
    def test_average_wage_matches_binary(self) -> None:
        cases = [
            (0, 1_000_000), (5, 5_200_000), (10, 999_999), (28, 104_000),
            (-3, 1_234_567), (36, 1_000_000), (36, 0), (49, 1000),
            (49, -1000), (0, -500_000), (127, 100_000_000), (-128, 777_777),
        ]
        rng = random.Random(20261213)
        cases += [(rng.randint(-128, 127), rng.randint(-2**31, 2**31 - 1)) for _ in range(24)]
        for health, wage in cases:
            with self.subTest(health=health, wage=wage):
                self.assertEqual(
                    run_wage(GET_AVERAGE_WAGE_RVA, health, wage),
                    reference_average_wage(health, wage),
                )

    def test_average_wage_for_valuations_matches_binary(self) -> None:
        cases = [
            (0, 1_000_000), (5, 5_200_000), (28, 104_000), (28, 10**9),
            (28, 2**31 - 1), (36, 1_000_000), (49, 1000), (49, 0),
            (49, -1000), (0, -500_000), (127, 100_000_000), (-128, 777_777),
        ]
        rng = random.Random(20261213)
        cases += [(rng.randint(-128, 127), rng.randint(-2**31, 2**31 - 1)) for _ in range(24)]
        for health, wage in cases:
            with self.subTest(health=health, wage=wage):
                self.assertEqual(
                    run_wage(GET_AVERAGE_WAGE_FOR_VALUATIONS_RVA, health, wage),
                    reference_average_wage_for_valuations(health, wage),
                )


if __name__ == "__main__":
    unittest.main()
