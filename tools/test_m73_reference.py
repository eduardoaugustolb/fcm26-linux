#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.3 (#35).

Covers FinanceController (wage/transfer budgets, reallocation, cashflow sums,
operating costs, overdraft interest, ticket prices, merch, tier & health
modifiers), SponsorshipManager lookup tables, and Club stadium/tier helpers.

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real RID-resolved routines. Always runs CI-safe synthetic tests.
"""

from __future__ import annotations

import struct
import unittest

from il2cpp_oracle import DEFAULT_ELF, HEAP_BASE, HEAP_SIZE, LR_SENTINEL, STACK_BASE, STACK_SIZE, load_segments, map_elf, run_function

FC = HEAP_BASE
CLUB = HEAP_BASE + 0x300
CLUB2 = HEAP_BASE + 0x400


def run_mutator(rva: int, args: tuple[int, int, int, int], heap_writes: dict[int, bytes]) -> bytes:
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
    for i, val in enumerate(args[:4]):
        uc.reg_write(UC_ARM_REG_R0 + i, val & 0xFFFFFFFF)
    uc.reg_write(UC_ARM_REG_LR, LR_SENTINEL)
    uc.emu_start(rva, LR_SENTINEL, count=100_000)
    return bytes(uc.mem_read(HEAP_BASE, 0x500))


def s32(val: int) -> int:
    val &= 0xFFFFFFFF
    return val - 0x100000000 if val >= 0x80000000 else val


def f32(val: float) -> float:
    return struct.unpack("<f", struct.pack("<f", val))[0]


def f32_bits(val: float) -> int:
    return struct.unpack("<I", struct.pack("<f", val))[0]


def f32_from_bits(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits & 0xFFFFFFFF))[0]


def c_div_trunc(a: int, b: int) -> int:
    q = abs(a) // abs(b)
    return -q if (a < 0) != (b < 0) else q


class M73ReferenceTests(unittest.TestCase):
    def test_synthetic_budget_reallocation_and_cashflow(self) -> None:
        wage_budget = 520_000
        net_wage_changes = 0
        transfer_budget = 200_000
        spent = 50_000
        witheld = 25_000
        remaining = transfer_budget - (spent + witheld)
        self.assertEqual(remaining, 125_000)

        move = 52_000
        self.assertGreater(remaining, move)
        transfer_budget -= move
        net_wage_changes += move
        self.assertEqual(transfer_budget, 148_000)
        self.assertEqual(wage_budget + net_wage_changes, 572_000)
        self.assertEqual((wage_budget + net_wage_changes) // 52, 11_000)

        # Back to transfer budget
        net_wage_changes -= 26_000
        transfer_budget += 26_000
        self.assertEqual(transfer_budget, 174_000)
        self.assertEqual((wage_budget + net_wage_changes) // 52, 10_500)

    def test_synthetic_financial_health_thresholds(self) -> None:
        def health(balance: int, fanbase: int, tier: int) -> int:
            t = fanbase * (20 if tier == 1 else 5)
            if balance > t * 3:
                return 1
            if balance > t * 1.5:
                return 2
            if balance > -t * 1.5:
                return 3
            if balance <= -t * 3:
                return 5
            return 4

        self.assertEqual(health(700_000, 10_000, 1), 1)
        self.assertEqual(health(400_000, 10_000, 1), 2)
        self.assertEqual(health(0, 10_000, 1), 3)
        self.assertEqual(health(-400_000, 10_000, 1), 4)
        self.assertEqual(health(-600_000, 10_000, 1), 5)
        self.assertEqual(health(160_000, 10_000, 2), 1)

    def test_synthetic_sponsorship_tables(self) -> None:
        fac_req = [1, 6, 10, 14, 18, 22, 28]
        reward_type = [0, 0, 0, 0, 1, 0, 1, 4]
        base_reward = [4000, 2000, 1000, 3000, 2, 6000, 4, 0]
        self.assertEqual(fac_req[0], 1)
        self.assertEqual(fac_req[-1], 28)
        self.assertEqual(reward_type[4], 1)
        self.assertEqual(base_reward[5], 6000)

    def test_synthetic_matchday_gate_and_merch(self) -> None:
        fanbase = 50_000
        ticket = int((fanbase / 50000.0) + 18.0)
        self.assertEqual(ticket, 19)
        attendance = 20_000
        season_tickets = 5_000
        gate_league = int(ticket * 0.45 * (attendance - season_tickets))
        self.assertEqual(gate_league, int(19 * 0.45 * 15_000))
        merch_per_fan = 2.0 + 10 * 0.5 + 15
        self.assertAlmostEqual(merch_per_fan, 22.0)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_wage_budgets_and_annual_budget(self) -> None:
        writes = {
            FC + 0x14: struct.pack("<i", 520_000),
            FC + 0x114: struct.pack("<i", 104_000),
            FC + 0x20: struct.pack("<i", 3_000_000),
        }
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3B0B4, args=(FC, 0, 0, 0), heap_writes=writes)), 12_000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3B0D8, args=(FC, 0, 0, 0), heap_writes=writes)), 624_000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3B0E8, args=(FC, 0, 0, 0), heap_writes=writes)), 520_000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3B0F0, args=(FC, 0, 0, 0), heap_writes=writes)), 10_000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3BA48, args=(FC, 0, 0, 0), heap_writes=writes)), 3_624_000)

        # Annual budget cap at 800,000,000
        writes_cap = {
            FC + 0x14: struct.pack("<i", 300_000_000),
            FC + 0x114: struct.pack("<i", 200_000_000),
            FC + 0x20: struct.pack("<i", 400_000_000),
        }
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3BA48, args=(FC, 0, 0, 0), heap_writes=writes_cap)), 800_000_000)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_budget_reallocation_mutators(self) -> None:
        # TransferToWageBudget (ignoreBudgetLimit=0): succeeds when remaining > amount
        writes = {
            FC + 0x20: struct.pack("<i", 500_000),
            FC + 0x114: struct.pack("<i", 10_000),
            FC + 0xD8: struct.pack("<i", 100_000),
        }
        heap = run_mutator(0xF43A74, (FC, 200_000, 0, 0), writes)
        self.assertEqual(struct.unpack_from("<i", heap, 0x20)[0], 300_000)
        self.assertEqual(struct.unpack_from("<i", heap, 0x114)[0], 210_000)

        # TransferToWageBudget (ignoreBudgetLimit=0): blocks when remaining <= amount
        heap_blk = run_mutator(0xF43A74, (FC, 400_000, 0, 0), writes)
        self.assertEqual(struct.unpack_from("<i", heap_blk, 0x20)[0], 500_000)
        self.assertEqual(struct.unpack_from("<i", heap_blk, 0x114)[0], 10_000)

        # WageToTransferBudget
        heap_back = run_mutator(0xF43AD4, (FC, 50_000, 0, 0), writes)
        self.assertEqual(struct.unpack_from("<i", heap_back, 0x20)[0], 550_000)
        self.assertEqual(struct.unpack_from("<i", heap_back, 0x114)[0], -40_000)

        # AdjustWageBudget (1.25f -> +25% of _wageBudget)
        writes_adj = {FC + 0x14: struct.pack("<i", 400_000), FC + 0x114: struct.pack("<i", 20_000)}
        heap_adj = run_mutator(0xF43A30, (FC, f32_bits(1.25), 0, 0), writes_adj)
        self.assertEqual(struct.unpack_from("<i", heap_adj, 0x114)[0], 120_000)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_annual_net_and_operating_and_overdraft(self) -> None:
        writes = {
            FC + 0x0C: struct.pack("<b", 3),
            FC + 0x10: struct.pack("<i", -100_000),
            FC + 0x80: struct.pack("<i", 10_000),
            FC + 0x84: struct.pack("<i", 20_000),
            FC + 0x88: struct.pack("<i", 30_000),
            FC + 0x8C: struct.pack("<i", 40_000),
            FC + 0x90: struct.pack("<i", 50_000),
            FC + 0x94: struct.pack("<i", 60_000),
            FC + 0xA0: struct.pack("<i", 70_000),
            FC + 0xA4: struct.pack("<i", 80_000),
            FC + 0xE4: struct.pack("<i", 1_000),
            FC + 0xE8: struct.pack("<i", 2_000),
            FC + 0xEC: struct.pack("<i", 3_000),
            FC + 0xF0: struct.pack("<i", 4_000),
            FC + 0xF4: struct.pack("<i", 5_000),
            FC + 0xF8: struct.pack("<i", 6_000),
            FC + 0xFC: struct.pack("<i", 7_000),
            FC + 0x100: struct.pack("<i", 8_000),
            FC + 0x104: struct.pack("<i", 9_000),
            FC + 0x108: struct.pack("<i", 10_000),
            FC + 0x17C: struct.pack("<i", 11_000),
        }
        # Revenue = 360,000; Costs = 66,000; Net = 294,000
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3ECF4, args=(FC, 0, 0, 0), heap_writes=writes)), 294_000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF407FC, args=(FC, 0, 0, 0), heap_writes=writes)), 8)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF40898, args=(FC, 0, 0, 0), heap_writes=writes)), int(abs(f32(f32(-100_000) * f32(0.0026)))))

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_tickets_merch_and_per_game(self) -> None:
        writes = {
            CLUB + 0x38: struct.pack("<i", 150_000),
            CLUB + 0x20: struct.pack("<b", 7),
            CLUB2 + 0x38: struct.pack("<i", 50_000),
            FC + 0x08: struct.pack("<I", CLUB),
            FC + 0x68: struct.pack("<i", 4),
            FC + 0x6C: struct.pack("<i", 3),
            FC + 0x70: struct.pack("<i", 3),
            FC + 0x84: struct.pack("<i", 50_000),
            FC + 0x94: struct.pack("<i", 200_000),
            FC + 0x9C: struct.pack("<i", 250),
        }
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3ED90, args=(CLUB, 0, 0, 0), heap_writes=writes)), 21)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0xF3EEAC, args=(CLUB, CLUB2, 0, 0), heap_writes=writes)), 34)
        self.assertEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF3F434, args=(FC, 0, 0, 0), heap_writes=writes)), 14.0)
        self.assertEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF4397C, args=(FC, 0, 0, 0), heap_writes=writes)), 20000.0)
        self.assertEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF439B8, args=(FC, 0, 0, 0), heap_writes=writes)), 5000.0)
        self.assertEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF439F4, args=(FC, 0, 0, 0), heap_writes=writes)), 25.0)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_modifiers_and_sponsorship_tables(self) -> None:
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF44798, args=(1, 0, 0, 0))), 0.6, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF44798, args=(2, 0, 0, 0))), 0.35, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF447CC, args=(1, 0, 0, 0))), 2.0, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF447CC, args=(3, 0, 0, 0))), 0.16, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF44800, args=(1, 0, 0, 0))), 30.0, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF44800, args=(2, 0, 0, 0))), 3.0, places=6)

        writes = {CLUB + 0x44: struct.pack("<I", FC), FC + 0x0C: struct.pack("<b", 2)}
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF3C930, args=(0, CLUB, 0, 0), heap_writes=writes)), 1.3, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF3C930, args=(1, CLUB, 0, 0), heap_writes=writes)), 1.2, places=6)
        self.assertAlmostEqual(f32_from_bits(run_function(DEFAULT_ELF, 0xF3C930, args=(2, CLUB, 0, 0), heap_writes=writes)), 0.6, places=6)

        expected_fac = [1, 6, 10, 14, 18, 22, 28]
        for idx, req in enumerate(expected_fac):
            self.assertEqual(s32(run_function(DEFAULT_ELF, 0x15B9B48, args=(idx, 0, 0, 0))), req)
        expected_rt = [0, 0, 0, 0, 1, 0, 1, 4]
        for idx, rt in enumerate(expected_rt):
            self.assertEqual(s32(run_function(DEFAULT_ELF, 0x15B9E68, args=(idx, 0, 0, 0))), rt)
        expected_amt = [4000, 2000, 1000, 3000, 2, 6000, 4, 0]
        for idx, amt in enumerate(expected_amt):
            self.assertEqual(s32(run_function(DEFAULT_ELF, 0x15B9E88, args=(0, idx, 0, 0))), amt)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_club_tier_and_stadium_helpers(self) -> None:
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x10365A4, args=(CLUB, 0, 0, 0), heap_writes={CLUB + 0x14: struct.pack("<b", 1)})), 1)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x10365A4, args=(CLUB, 0, 0, 0), heap_writes={CLUB + 0x14: struct.pack("<b", 8)})), 5)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x1039898, args=(CLUB, 0, 0, 0), heap_writes={CLUB + 0x1F: struct.pack("<b", 1)})), 1)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x1039898, args=(CLUB, 0, 0, 0), heap_writes={CLUB + 0x1F: struct.pack("<b", 11)})), 3)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x1039898, args=(CLUB, 0, 0, 0), heap_writes={CLUB + 0x1F: struct.pack("<b", 35)})), 7)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x1041E7C, args=(1, 0, 0, 0))), 1000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x1041E7C, args=(15, 0, 0, 0))), 23000)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x1041E7C, args=(31, 0, 0, 0))), 120000)


if __name__ == "__main__":
    unittest.main()
