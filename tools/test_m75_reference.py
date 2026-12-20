#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.5 (#37).

Covers Staff (role type, role rank, wage modifier, assistant/major/minor checks,
AdjustMorale, contract/severance/club), StaffController (IsKeyRole, IsSupportRole,
GetAllStaff, facility gates, GetScoutMod), Club (U23/scout thresholds,
GetAcademyRating, GetHealingModifier), YouthManager (squad size, intake count,
year-1/-2 scholar codes), Player (AdjustMatchSharpness, GetTrainingFocusMultiplier),
and PlayerRetraining_Popup (GetTrainingDuration, GetRetrainingModifier).

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real RID-resolved routines. Always runs CI-safe synthetic tests.
"""

from __future__ import annotations

import struct
import unittest

from il2cpp_oracle import (
    DEFAULT_ELF,
    HEAP_BASE,
    HEAP_SIZE,
    LR_SENTINEL,
    STACK_BASE,
    STACK_SIZE,
    load_segments,
    map_elf,
    run_function,
)


def run_and_read(rva: int, args: tuple[int, int, int, int], heap_writes: dict[int, bytes], read_addr: int, read_len: int) -> bytes:
    from unicorn import UC_ARCH_ARM, UC_MODE_ARM, Uc
    from unicorn.arm_const import UC_ARM_REG_FPEXC, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_SP

    data = DEFAULT_ELF.read_bytes()
    segments = load_segments(data)
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    map_elf(uc, data, segments)
    uc.mem_map(STACK_BASE - STACK_SIZE, STACK_SIZE)
    uc.mem_map(HEAP_BASE, HEAP_SIZE)
    uc.mem_map(LR_SENTINEL & ~0xFFF, 0x1000)
    for addr, payload in heap_writes.items():
        uc.mem_write(addr, payload)
    uc.reg_write(UC_ARM_REG_SP, STACK_BASE - 0x1000)
    uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
    for i, value in enumerate(args):
        uc.reg_write(UC_ARM_REG_R0 + i, value)
    uc.reg_write(UC_ARM_REG_LR, LR_SENTINEL)
    uc.emu_start(rva, LR_SENTINEL, count=100_000)
    return bytes(uc.mem_read(read_addr, read_len))

STAFF = HEAP_BASE
SC = HEAP_BASE + 0x200
PLAYER = HEAP_BASE + 0x400


def s32(val: int) -> int:
    val &= 0xFFFFFFFF
    return val - 0x100000000 if val >= 0x80000000 else val


def f32(val: float) -> float:
    return struct.unpack("<f", struct.pack("<f", val))[0]


def f32_bits(val: float) -> int:
    return struct.unpack("<I", struct.pack("<f", val))[0]


def f32_from_bits(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits & 0xFFFFFFFF))[0]


ROLE_TYPE_TABLE = [0, 0, 0, 3, 0, 5, 6, 7, 5, 0, 0, 2, 2, 2, 2, 2, 5]
ROLE_RANK_TABLE = [6.0, 3.5, 3.5, 0.0, 2.5, 4.0, 0.0, 0.0, 2.0, 2.5, 2.5, 1.0, 2.5, 2.5, 2.5, 1.5, 1.0, 0.0]
WAGE_MOD_TABLE = [1.25, 0.35, 0.30, 0.06, 0.25, 0.15, 0.45, 0.08, 0.10, 0.25, 0.35]


def is_key_role(role: int) -> bool:
    return 0 <= role < 11 and ((0x617 >> role) & 1) != 0


def is_support_role(role: int) -> bool:
    return 0 <= role < 17 and ((0x109E8 >> role) & 1) != 0


def max_youth_squad_size(youth_level: int) -> int:
    return 10 + youth_level * 2


def youth_generated_per_season(youth_level: int) -> int:
    return youth_level + 3


def academy_rating(youth_level: int, manager_rating: int | None) -> int:
    base = youth_level * 8
    total = (base + 52 + 2 * manager_rating) if manager_rating is not None else (base + 152)
    return int(total / 3.0)


def healing_modifier(rating: int, medical_level: int) -> float:
    return (1.0 + (rating - 60) / 200.0) * (0.9 + medical_level * 0.04)


def training_focus_multiplier(head_coach_rating: int | None, club_rating: int) -> float:
    if head_coach_rating is None:
        return 1.03
    return 1.03 + (head_coach_rating - club_rating) * 0.00025


def retraining_modifier(age: int) -> float:
    return 1.1 + (26.0 - age) * -0.1


class M75ReferenceTests(unittest.TestCase):
    def test_synthetic_staff_role_tables(self) -> None:
        self.assertEqual(len(ROLE_TYPE_TABLE), 17)
        self.assertEqual(len(ROLE_RANK_TABLE), 18)
        self.assertEqual(len(WAGE_MOD_TABLE), 11)
        self.assertTrue(is_key_role(0))   # Manager
        self.assertTrue(is_key_role(1))   # AssistantManager1
        self.assertTrue(is_key_role(2))   # HeadCoach
        self.assertTrue(is_key_role(4))   # AcademyManager
        self.assertTrue(is_key_role(9))   # U23Manager
        self.assertTrue(is_key_role(10))  # AssistantManager2
        self.assertFalse(is_key_role(3))  # Physiotherapist
        self.assertTrue(is_support_role(3))
        self.assertTrue(is_support_role(16))
        self.assertFalse(is_support_role(0))
        self.assertFalse(is_support_role(9))

    def test_synthetic_youth_and_academy_formulas(self) -> None:
        for lvl in range(1, 6):
            self.assertEqual(max_youth_squad_size(lvl), 10 + lvl * 2)
            self.assertEqual(youth_generated_per_season(lvl), lvl + 3)
            self.assertEqual(academy_rating(lvl, 50), academy_rating(lvl, None))
            self.assertGreater(academy_rating(lvl, 80), academy_rating(lvl, 50))
        # Year 1 -> -20, Year 2 -> -10 (both satisfy Player.IsAcademyPlayer: _clubID < -9)
        self.assertLess(-20, -9)
        self.assertLess(-10, -9)

    def test_synthetic_training_and_retraining_formulas(self) -> None:
        self.assertAlmostEqual(training_focus_multiplier(None, 70), 1.03, places=6)
        self.assertGreater(training_focus_multiplier(80, 70), 1.03)
        self.assertLess(training_focus_multiplier(60, 70), 1.03)
        self.assertLess(retraining_modifier(18), retraining_modifier(26))
        self.assertGreater(retraining_modifier(32), retraining_modifier(26))
        self.assertGreater(healing_modifier(80, 4), healing_modifier(50, 1))

    def test_synthetic_staff_hire_fire_promote_flow(self) -> None:
        # Mirror StaffController.Hire -> GetTotalStaffWage -> Fire -> Youth promotion
        all_staff: list[dict | None] = [None] * 17
        mgr = {"id": 1, "role": 0, "wage": 10000, "club": 1, "morale": 80.0}
        all_staff[0] = mgr
        self.assertEqual(sum(s["wage"] for s in all_staff if s), 10000)
        coach = {"id": 2, "role": 2, "wage": 3000, "club": 1, "morale": 75.0}
        all_staff[2] = coach
        self.assertEqual(sum(s["wage"] for s in all_staff if s), 13000)
        # Fire coach
        all_staff[2] = None
        coach["club"] = 5000
        coach["wage"] = 0
        self.assertEqual(sum(s["wage"] for s in all_staff if s), 10000)
        # Promote scholar (-20 -> 1)
        youth = {"id": 99, "club": -20}
        youth["club"] = 1
        self.assertFalse(youth["club"] < -9)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_staff_and_controller_bitmasks_and_tables(self) -> None:
        for role in range(18):
            # StaffController::IsKeyRole @ 0x00fba07c
            self.assertEqual(
                run_function(DEFAULT_ELF, 0x00FBA07C, args=(role, 0, 0, 0)),
                1 if is_key_role(role) else 0,
                f"IsKeyRole({role})",
            )
            # StaffController::IsSupportRole @ 0x00fbf6e0
            self.assertEqual(
                run_function(DEFAULT_ELF, 0x00FBF6E0, args=(role, 0, 0, 0)),
                1 if is_support_role(role) else 0,
                f"IsSupportRole({role})",
            )
            # Staff::IsAssistantRole @ 0x0108bfb8
            self.assertEqual(
                run_function(DEFAULT_ELF, 0x0108BFB8, args=(role, 0, 0, 0)),
                1 if role in (1, 10) else 0,
                f"IsAssistantRole({role})",
            )
            # Staff::GetRoleType @ 0x0108b7ec
            expected_type = ROLE_TYPE_TABLE[role] if role <= 16 else 17
            self.assertEqual(
                s32(run_function(DEFAULT_ELF, 0x0108B7EC, args=(role, 0, 0, 0))),
                expected_type,
                f"GetRoleType({role})",
            )
            # Staff::GetRoleRank @ 0x0108b80c
            got_rank = f32_from_bits(run_function(DEFAULT_ELF, 0x0108B80C, args=(STAFF, role, 0, 0)))
            self.assertAlmostEqual(got_rank, ROLE_RANK_TABLE[role], places=5, msg=f"GetRoleRank({role})")
            # Staff::GetWageModifier @ 0x01089868
            got_mod = f32_from_bits(run_function(DEFAULT_ELF, 0x01089868, args=(role, 0, 0, 0)))
            expected_mod = WAGE_MOD_TABLE[role] if role <= 10 else 0.1
            self.assertAlmostEqual(got_mod, expected_mod, places=5, msg=f"GetWageModifier({role})")

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_facility_thresholds_and_retraining_duration(self) -> None:
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x01041E64, args=(0, 0, 0, 0))), 3)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x01041E6C, args=(0, 0, 0, 0))), 3)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x01041E74, args=(0, 0, 0, 0))), 4)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x01215D80, args=(0, 0, 0, 0))), 90)
        # StaffController::GetAllStaff @ 0x00fb8e44 -> returns field +0x10
        arr_ptr = HEAP_BASE + 0x800
        got_ptr = run_function(DEFAULT_ELF, 0x00FB8E44, args=(SC, 0, 0, 0), heap_writes={SC + 0x10: struct.pack("<I", arr_ptr)})
        self.assertEqual(got_ptr, arr_ptr)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_sharpness_and_staff_morale_clamps(self) -> None:
        # Player::AdjustMatchSharpness @ 0x01071444 clamps [50f, 99f]
        for start, delta, expected in ((60.0, -30.0, 50.0), (80.0, 40.0, 99.0), (70.0, 5.5, 75.5)):
            raw = run_and_read(
                0x01071444,
                (PLAYER, f32_bits(delta), 0, 0),
                {PLAYER + 0x34: struct.pack("<f", start)},
                PLAYER + 0x34,
                4,
            )
            got = struct.unpack("<f", raw)[0]
            self.assertAlmostEqual(got, expected, places=5, msg=f"start={start} delta={delta}")

        # Staff::AdjustMorale @ 0x010886e0 clamps [0f, 100f] and records _moraleChange (+0x70)
        for start, delta, expected in ((10.0, -25.0, 0.0), (85.0, 30.0, 100.0), (60.0, 12.5, 72.5)):
            raw = run_and_read(
                0x010886E0,
                (STAFF, f32_bits(delta), 0, 0),
                {STAFF + 0x90: struct.pack("<f", start)},
                STAFF + 0x70,
                0x24,
            )
            got_change = struct.unpack_from("<f", raw, 0)[0]
            got_morale = struct.unpack_from("<f", raw, 0x20)[0]
            self.assertAlmostEqual(got_morale, expected, places=5)
            self.assertAlmostEqual(got_change, delta, places=5)

        # Staff::GetWontRenewContract @ 0x01088cd8 & IsRetiring @ 0x01088ce8
        self.assertEqual(
            s32(run_function(DEFAULT_ELF, 0x01088CD8, args=(STAFF, 0, 0, 0), heap_writes={STAFF + 0x48: b"\x01"})),
            1,
        )
        self.assertEqual(
            s32(run_function(DEFAULT_ELF, 0x01088CE8, args=(STAFF, 0, 0, 0), heap_writes={STAFF + 0x49: b"\x01"})),
            1,
        )


if __name__ == "__main__":
    unittest.main()
