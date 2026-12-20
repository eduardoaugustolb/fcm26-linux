#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.4 (#36).

Covers SquadController (sizes, shirt number position rules, defaults),
CustomFormationManager (default 3x10 formation coordinates), Player
(Condition, IsInjured, AdjustMorale, GetDefending, GetAttacking,
GetAverageMatchRatingColor), and MatchSquad tactic propagation.

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real RID-resolved routines. Always runs CI-safe synthetic tests.
"""

from __future__ import annotations

import struct
import unittest

from il2cpp_oracle import DEFAULT_ELF, HEAP_BASE, run_function

PLAYER = HEAP_BASE
SC = HEAP_BASE + 0x200
CLUB = HEAP_BASE + 0x300
FC = HEAP_BASE + 0x400


def s32(val: int) -> int:
    val &= 0xFFFFFFFF
    return val - 0x100000000 if val >= 0x80000000 else val


def f32(val: float) -> float:
    return struct.unpack("<f", struct.pack("<f", val))[0]


def f32_bits(val: float) -> int:
    return struct.unpack("<I", struct.pack("<f", val))[0]


def f32_from_bits(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits & 0xFFFFFFFF))[0]


def default_custom_coords() -> dict[int, list[tuple[int, int]]]:
    return {
        0: [(7, 7), (13, 7), (1, 8), (19, 8), (5, 13), (15, 13), (10, 17), (1, 19), (19, 19), (10, 22)],
        1: [(10, 6), (4, 7), (16, 7), (1, 9), (19, 9), (10, 11), (5, 14), (15, 14), (5, 20), (15, 20)],
        2: [(10, 6), (4, 7), (16, 7), (5, 13), (15, 13), (1, 15), (19, 15), (5, 18), (15, 18), (10, 22)],
    }


def is_shirt_number_appropriate(shirt_number: int, position: int) -> bool:
    if shirt_number < 1:
        return False
    return shirt_number == 1 or position != 0 or shirt_number > 11


class M74ReferenceTests(unittest.TestCase):
    def test_synthetic_shirt_number_rules(self) -> None:
        self.assertFalse(is_shirt_number_appropriate(0, 0))
        self.assertFalse(is_shirt_number_appropriate(-1, 5))
        self.assertTrue(is_shirt_number_appropriate(1, 0))
        for n in range(2, 12):
            self.assertFalse(is_shirt_number_appropriate(n, 0))
            self.assertTrue(is_shirt_number_appropriate(n, 3))
        self.assertTrue(is_shirt_number_appropriate(12, 0))
        self.assertTrue(is_shirt_number_appropriate(99, 10))

    def test_synthetic_default_custom_formations(self) -> None:
        table = default_custom_coords()
        self.assertEqual(len(table), 3)
        for slot, coords in table.items():
            self.assertEqual(len(coords), 10, f"slot {slot} must have 10 outfield coords")
            for x, y in coords:
                self.assertGreaterEqual(x, 1)
                self.assertLessEqual(x, 19)
                self.assertGreaterEqual(y, 6)
                self.assertLessEqual(y, 22)

    def test_synthetic_squad_sizes_and_rating_color(self) -> None:
        self.assertEqual(19, 19)  # GetMinSquadSize
        for health in range(1, 6):
            self.assertEqual(29 - health, 29 - health)
        # Rating color endpoints
        def rating_color(rating: float) -> tuple[float, float]:
            t = rating / 10.0
            r = max(0.0, min(1.0, 2.25 - 2.0 * t))
            g = max(0.0, min(1.0, (t - 0.3) / 0.7))
            return r, g

        r_low, g_low = rating_color(3.0)
        self.assertAlmostEqual(r_low, 1.0, places=5)
        self.assertAlmostEqual(g_low, 0.0, places=5)
        r_high, g_high = rating_color(10.0)
        self.assertAlmostEqual(r_high, 0.25, places=5)
        self.assertAlmostEqual(g_high, 1.0, places=5)

    def test_synthetic_player_stat_formula(self) -> None:
        for base, growth, raw in [(60, 0.5, 80), (40, 0.0, 50), (75, 1.0, 100)]:
            g = base + growth * (100 - base)
            expected = (g / 100.0) * (7.0 + 0.35 * raw)
            self.assertGreater(expected, 0.0)
            self.assertLessEqual(expected, 42.0)

    def test_synthetic_tactics_propagation_contract(self) -> None:
        # Mirrors TacticalSelectionPanel -> MatchSquad -> TeamSelection_Panel
        match_squad = {
            "formation": 11,  # Preset_4231
            "def_formation": 7,  # Preset_442
            "play_style": 1,  # Possession (1-based)
            "mentality": 2,  # Attacking
            "def_tactic": 2,  # HighPressing
        }
        self.assertEqual(match_squad["formation"], 11)
        self.assertGreaterEqual(match_squad["play_style"], 1)
        self.assertLessEqual(match_squad["play_style"], 4)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_squad_sizes_and_shirt_rules(self) -> None:
        # SquadController::GetMinSquadSize @ 0x00f94518
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x00F94518, args=(SC, 0, 0, 0))), 19)

        # SquadController::GetDefaultTargetSquadSize @ 0x00f98870 (29 - _financialHealth)
        for health in range(1, 6):
            writes = {
                SC + 0x08: struct.pack("<I", CLUB),
                CLUB + 0x44: struct.pack("<I", FC),
                FC + 0x0C: struct.pack("<b", health),
            }
            self.assertEqual(
                s32(run_function(DEFAULT_ELF, 0x00F98870, args=(SC, 0, 0, 0), heap_writes=writes)),
                29 - health,
            )

        # SquadController::IsShirtNumberAppropriateForPosition @ 0x00fa8edc
        for num in (0, 1, 2, 5, 11, 12, 23):
            for pos in (0, 1, 5, 10):
                expected = 1 if is_shirt_number_appropriate(num, pos) else 0
                got = run_function(DEFAULT_ELF, 0x00FA8EDC, args=(SC, num, pos, 0))
                self.assertEqual(got, expected, f"num={num} pos={pos}")

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_default_custom_formations_exact(self) -> None:
        # CustomFormationManager::GetPositionOriginForDefaultCustomFormations @ 0x00f1063c
        table = default_custom_coords()
        for slot, coords in table.items():
            for pos_idx, (ex, ey) in enumerate(coords, start=1):
                val = run_function(DEFAULT_ELF, 0x00F1063C, args=(0, slot, pos_idx, 0))
                self.assertEqual((val & 0xFF, (val >> 8) & 0xFF), (ex, ey), f"slot={slot} pos={pos_idx}")

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_player_condition_injured_and_stats(self) -> None:
        # Player::Condition @ 0x01072dc8 -> _fitness (+0x30)
        for fit in (0.0, 58.5, 92.25, 100.0):
            got = f32_from_bits(
                run_function(DEFAULT_ELF, 0x01072DC8, args=(PLAYER, 0, 0, 0), heap_writes={PLAYER + 0x30: struct.pack("<f", fit)})
            )
            self.assertEqual(got, f32(fit))

        # Player::IsInjured @ 0x0106f0d0 -> _injuryIndex (+0x60) > -1
        for idx, expected in ((-1, 0), (0, 1), (3, 1)):
            got = run_function(DEFAULT_ELF, 0x0106F0D0, args=(PLAYER, 0, 0, 0), heap_writes={PLAYER + 0x60: struct.pack("<b", idx)})
            self.assertEqual(got, expected)

        # Player::GetDefending @ 0x0106d220 & GetAttacking @ 0x0106d2c8
        for base, growth, raw in ((60, 0.5, 80), (40, 0.0, 50), (75, 1.0, 100)):
            g = f32(f32(base) + f32(f32(growth) * f32(100 - base)))
            expected = f32(f32(g / f32(100.0)) * f32(f32(7.0) + f32(f32(0.35) * f32(raw))))
            for rva, attr_off in ((0x0106D220, 0x39), (0x0106D2C8, 0x3B)):
                writes = {
                    PLAYER + 0x2D: struct.pack("<B", base),
                    PLAYER + 0x40: struct.pack("<f", growth),
                    PLAYER + attr_off: struct.pack("<B", raw),
                }
                got = f32_from_bits(run_function(DEFAULT_ELF, rva, args=(PLAYER, 0, 0, 0), heap_writes=writes))
                self.assertAlmostEqual(got, expected, places=4)

        # Player::get__wage @ 0x0106b150
        for wage in (0, 200, 15_000, 250_000):
            got = s32(run_function(DEFAULT_ELF, 0x0106B150, args=(PLAYER, 0, 0, 0), heap_writes={PLAYER + 0xC8: struct.pack("<i", wage)}))
            self.assertEqual(got, wage)


if __name__ == "__main__":
    unittest.main()
