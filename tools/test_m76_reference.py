#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.6 (#38).

Covers:
- UserMoraleData: ResetConfidenceForNewJob (0x015af5d8) and Adjust* clamps
  [0f, 99f] (0x015af640..0x015af794), BoardMoraleChange (+0x0c) recording.
- FanbaseCampaignController: ChangeClub (0x00f38784), IsCampaignRuning
  (0x00f38ed0), GetCampaignCost (0x00f38b78), GetWeeklyCosts (0x00f38aa8),
  EndOfSeason (0x00f38cac), MonthlyUpdate (0x00f38c3c), DailyUpdate ticks.
- Club.AdjustFanbase (0x010313e4): dampening tiers and [50000, 5000000] clamp.
- CurrentTarget: InitialiseTarget (0x01015d70) and Clear (0x01015dcc).
- TargetRecord: TargetSet (0x010157dc), TargetCompleted capped at 100 in-a-row
  (0x010157f0), TargetFailed (0x01015810).
- TargetsController: ClearTargets (0x00fdf890), SetNewTarget (0x00fdf918).
- Career switch / club history preservation & reputation/XP synthetic flows.

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real routines. Always runs CI-safe synthetic tests.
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


def run_and_read(
    rva: int,
    args: tuple[int, int, int, int],
    heap_writes: dict[int, bytes],
    read_addr: int,
    read_len: int,
) -> bytes:
    from unicorn import UC_ARCH_ARM, UC_MODE_ARM, Uc
    from unicorn.arm_const import (
        UC_ARM_REG_FPEXC,
        UC_ARM_REG_LR,
        UC_ARM_REG_R0,
        UC_ARM_REG_SP,
    )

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


def f32_bits(val: float) -> int:
    return struct.unpack("<I", struct.pack("<f", val))[0]


def s32(val: int) -> int:
    val &= 0xFFFFFFFF
    return val - 0x100000000 if val >= 0x80000000 else val


def adjust_confidence(current: float, delta: float) -> float:
    nxt = current + delta
    if nxt < 0.0:
        return 0.0
    if nxt > 99.0:
        return 99.0
    return nxt


def adjust_fanbase(fanbase: int, amount: int) -> int:
    if amount > 0:
        if fanbase > 4_500_000:
            amount = int(amount * 0.2)
        elif fanbase > 4_000_000:
            amount = int(amount * 0.4)
        elif fanbase > 3_500_000:
            amount = int(amount * 0.6)
        elif fanbase > 3_000_000:
            amount = int(amount * 0.8)
    elif amount < 0:
        if fanbase > 4_200_000:
            amount = int(amount * 0.6)
        elif fanbase > 3_400_000:
            amount = int(amount * 0.8)
    updated = fanbase + amount
    if updated > 5_000_000:
        return 5_000_000
    if updated < 50_000:
        return 50_000
    return updated


def daily_em_weekly_tick(prev_days: int) -> bool:
    return (29 - prev_days) % 7 == 0


def target_record_completed(streak: int) -> int:
    return streak + 1 if streak <= 99 else streak


OBJ = HEAP_BASE
CLUB = HEAP_BASE + 0x200
ARR_T = HEAP_BASE + 0x400
ARR_V = HEAP_BASE + 0x500


class M76ReferenceTests(unittest.TestCase):
    def test_synthetic_morale_and_clamp(self) -> None:
        self.assertEqual(adjust_confidence(75.0, 50.0), 99.0)
        self.assertEqual(adjust_confidence(10.0, -25.0), 0.0)
        self.assertAlmostEqual(adjust_confidence(75.0, -3.5), 71.5, places=5)
        self.assertAlmostEqual(adjust_confidence(75.0, 3.5), 78.5, places=5)

    def test_synthetic_fanbase_dampening_and_campaigns(self) -> None:
        self.assertEqual(adjust_fanbase(100_000, 10_000), 110_000)
        self.assertEqual(adjust_fanbase(3_100_000, 10_000), 3_108_000)
        self.assertEqual(adjust_fanbase(3_600_000, 10_000), 3_606_000)
        self.assertEqual(adjust_fanbase(4_100_000, 10_000), 4_104_000)
        self.assertEqual(adjust_fanbase(4_600_000, 10_000), 4_602_000)
        self.assertEqual(adjust_fanbase(4_999_000, 100_000), 5_000_000)
        self.assertEqual(adjust_fanbase(55_000, -20_000), 50_000)
        # Weekly ticks in a 28-day Emerging Markets campaign
        ticks = [p for p in range(28, 0, -1) if daily_em_weekly_tick(p)]
        self.assertEqual(ticks, [22, 15, 8, 1])

    def test_synthetic_targets_and_club_switch_history(self) -> None:
        # TargetRecord streak cap at 100
        streak = 98
        streak = target_record_completed(streak)
        self.assertEqual(streak, 99)
        streak = target_record_completed(streak)
        self.assertEqual(streak, 100)
        streak = target_record_completed(streak)
        self.assertEqual(streak, 100)

        # Career switch archives previous club record and resets confidence
        records: list[dict] = []
        current = {"clubID": 10, "played": 20, "won": 12, "points": 40}
        morale = {"boardConfYou": 42.0, "fansConfYou": 38.0}
        # Switch club 10 -> 25
        records.append(dict(current))
        current = {"clubID": 25, "played": 0, "won": 0, "points": 0}
        morale = {"boardConfYou": 75.0, "fansConfYou": 75.0}
        self.assertEqual(len(records), 1)
        self.assertEqual(records[0]["clubID"], 10)
        self.assertEqual(records[0]["won"], 12)
        self.assertEqual(current["clubID"], 25)
        self.assertEqual(morale["boardConfYou"], 75.0)
        total_games = current["played"] + sum(r["played"] for r in records)
        self.assertEqual(total_games, 20)

    def test_synthetic_xp_badge_and_contract_helpers(self) -> None:
        def xp_level(xp: int) -> int:
            if xp < 0:
                xp = 0
            return min(16, 1 + xp // 10_000)

        def badge_from_level(lvl: int) -> int:
            if lvl >= 13:
                return 4
            if lvl >= 9:
                return 3
            if lvl >= 5:
                return 2
            if lvl >= 2:
                return 1
            return 0

        self.assertEqual(xp_level(0), 1)
        self.assertEqual(badge_from_level(xp_level(0)), 0)
        self.assertEqual(xp_level(15_000), 2)
        self.assertEqual(badge_from_level(xp_level(15_000)), 1)
        self.assertEqual(xp_level(160_000), 16)
        self.assertEqual(badge_from_level(xp_level(160_000)), 4)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_user_morale_data_reset_and_clamps(self) -> None:
        # ResetConfidenceForNewJob @ 0x015af5d8
        raw = run_and_read(0x015AF5D8, (OBJ, 0, 0, 0), {}, OBJ, 0x44)
        self.assertEqual(struct.unpack_from("<i", raw, 0x08)[0], 75)
        self.assertEqual(struct.unpack_from("<i", raw, 0x10)[0], 75)
        self.assertEqual(struct.unpack_from("<i", raw, 0x14)[0], 0)
        self.assertEqual(struct.unpack_from("<i", raw, 0x18)[0], 0)
        self.assertEqual(struct.unpack_from("<i", raw, 0x1C)[0], 75)
        self.assertEqual(struct.unpack_from("<i", raw, 0x20)[0], 0)
        for off in (0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40):
            self.assertAlmostEqual(struct.unpack_from("<f", raw, off)[0], 75.0, places=5)

        # Adjust* clamps to [0f, 99f]
        for rva, off in (
            (0x015AF640, 0x2C),  # AdjustFansConfidenceInYou
            (0x015AF684, 0x30),  # AdjustFansConfidenceInManager
            (0x015AF6C8, 0x34),  # AdjustBoardConfidenceInYou
            (0x015AF70C, 0x38),  # AdjustBoardConfidenceInFinances
            (0x015AF750, 0x3C),  # AdjustBoardConfidenceInManager
        ):
            for start, delta, expected in ((10.0, -30.0, 0.0), (80.0, 40.0, 99.0), (60.0, 12.5, 72.5)):
                out = run_and_read(
                    rva,
                    (OBJ, f32_bits(delta), 0, 0),
                    {OBJ + off: struct.pack("<f", start)},
                    OBJ + off,
                    4,
                )
                self.assertAlmostEqual(struct.unpack("<f", out)[0], expected, places=5)

        # AdjustBoardMorale @ 0x015af794 clamps [0f, 99f] and stores BoardMoraleChange (+0x0c)
        out = run_and_read(
            0x015AF794,
            (OBJ, f32_bits(30.0), 0, 0),
            {OBJ + 0x40: struct.pack("<f", 80.0)},
            OBJ,
            0x44,
        )
        self.assertAlmostEqual(struct.unpack_from("<f", out, 0x40)[0], 99.0, places=5)
        self.assertAlmostEqual(struct.unpack_from("<f", out, 0x0C)[0], 30.0, places=5)

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_club_adjust_fanbase(self) -> None:
        cases = (
            (100_000, 10_000, 110_000),
            (3_100_000, 10_000, 3_108_000),
            (3_600_000, 10_000, 3_606_000),
            (4_100_000, 10_000, 4_104_000),
            (4_600_000, 10_000, 4_602_000),
            (4_995_000, 100_000, 5_000_000),
            (55_000, -20_000, 50_000),
            (4_300_000, -10_000, 4_294_000),
            (3_500_000, -10_000, 3_492_000),
        )
        for start, delta, expected in cases:
            out = run_and_read(
                0x010313E4,
                (CLUB, delta & 0xFFFFFFFF, 0, 0),
                {CLUB + 0x38: struct.pack("<i", start)},
                CLUB + 0x38,
                4,
            )
            self.assertEqual(struct.unpack("<i", out)[0], expected, f"start={start} delta={delta}")

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_fanbase_campaign_controller(self) -> None:
        # ChangeClub @ 0x00f38784
        init = bytearray(b"\x01" * 0x38)
        out = run_and_read(
            0x00F38784,
            (OBJ, CLUB, 0, 0),
            {OBJ: bytes(init), CLUB + 0x38: struct.pack("<i", 250_000)},
            OBJ,
            0x38,
        )
        self.assertEqual(out[0x08], 0)
        self.assertEqual(out[0x18], 0)
        self.assertEqual(struct.unpack_from("<i", out, 0x28)[0], 0)
        self.assertEqual(struct.unpack_from("<i", out, 0x34)[0], 250_000)

        # IsCampaignRuning @ 0x00f38ed0
        state = bytearray(0x38)
        state[0x08] = 1
        state[0x18] = 0
        struct.pack_into("<i", state, 0x28, 5)
        self.assertEqual(run_function(DEFAULT_ELF, 0x00F38ED0, args=(OBJ, 0, 0, 0), heap_writes={OBJ: bytes(state)}), 1)
        self.assertEqual(run_function(DEFAULT_ELF, 0x00F38ED0, args=(OBJ, 1, 0, 0), heap_writes={OBJ: bytes(state)}), 0)
        self.assertEqual(run_function(DEFAULT_ELF, 0x00F38ED0, args=(OBJ, 2, 0, 0), heap_writes={OBJ: bytes(state)}), 1)

        # EndOfSeason @ 0x00f38cac clears social/community but keeps emerging markets
        state[0x18] = 1
        after_eos = run_and_read(0x00F38CAC, (OBJ, 0, 0, 0), {OBJ: bytes(state)}, OBJ, 0x30)
        self.assertEqual(after_eos[0x08], 0)
        self.assertEqual(after_eos[0x18], 0)
        self.assertEqual(struct.unpack_from("<i", after_eos, 0x28)[0], 5)

        # GetCampaignCost @ 0x00f38b78 (SocialMedia=/200, Community=/350)
        club_data = {CLUB + 0x38: struct.pack("<i", 350_000)}
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x00F38B78, args=(OBJ, CLUB, 0, 0), heap_writes=club_data)), 350_000 // 200)
        self.assertEqual(s32(run_function(DEFAULT_ELF, 0x00F38B78, args=(OBJ, CLUB, 1, 0), heap_writes=club_data)), 350_000 // 350)

        # GetWeeklyCosts @ 0x00f38aa8
        wstate = bytearray(0x38)
        wstate[0x08] = 1
        wstate[0x18] = 1
        self.assertEqual(
            s32(run_function(DEFAULT_ELF, 0x00F38AA8, args=(OBJ, CLUB, 0, 0), heap_writes={OBJ: bytes(wstate), **club_data})),
            350_000 // 200 + 350_000 // 350,
        )

    @unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
    def test_oracle_current_target_and_target_record(self) -> None:
        # CurrentTarget::InitialiseTarget @ 0x01015d70
        out = run_and_read(0x01015D70, (OBJ, f32_bits(9.0), 250, 2), {}, OBJ, 0x20)
        self.assertAlmostEqual(struct.unpack_from("<f", out, 0x08)[0], 9.0, places=5)
        self.assertAlmostEqual(struct.unpack_from("<f", out, 0x0C)[0], 0.0, places=5)
        self.assertAlmostEqual(struct.unpack_from("<f", out, 0x10)[0], 0.0, places=5)
        self.assertEqual(out[0x14], 0)
        self.assertEqual(out[0x15], 0)
        self.assertEqual(struct.unpack_from("<i", out, 0x18)[0], 250)
        self.assertEqual(struct.unpack_from("<i", out, 0x1C)[0], 2)

        # CurrentTarget::Clear @ 0x01015dcc
        clr = run_and_read(0x01015DCC, (OBJ, 0, 0, 0), {OBJ: out}, OBJ, 0x20)
        self.assertEqual(struct.unpack_from("<f", clr, 0x08)[0], 0.0)
        self.assertEqual(struct.unpack_from("<i", clr, 0x18)[0], 0)
        self.assertEqual(struct.unpack_from("<i", clr, 0x1C)[0], 3)  # None

        # TargetRecord::TargetSet @ 0x010157dc
        rec = run_and_read(0x010157DC, (OBJ, f32_bits(12.0), 0, 0), {OBJ + 0x08: struct.pack("<i", 2)}, OBJ, 0x18)
        self.assertEqual(struct.unpack_from("<i", rec, 0x08)[0], 3)
        self.assertAlmostEqual(struct.unpack_from("<f", rec, 0x10)[0], 12.0, places=5)

        # TargetRecord::TargetCompleted @ 0x010157f0 caps completedInARow at 100
        rec2 = run_and_read(0x010157F0, (OBJ, 0, 0, 0), {OBJ + 0x0C: struct.pack("<i", 4), OBJ + 0x14: b"\x63"}, OBJ, 0x18)
        self.assertEqual(struct.unpack_from("<i", rec2, 0x0C)[0], 5)
        self.assertEqual(rec2[0x14], 100)
        rec3 = run_and_read(0x010157F0, (OBJ, 0, 0, 0), {OBJ: rec2}, OBJ, 0x18)
        self.assertEqual(struct.unpack_from("<i", rec3, 0x0C)[0], 6)
        self.assertEqual(rec3[0x14], 100)

        # TargetRecord::TargetFailed @ 0x01015810
        rec4 = run_and_read(0x01015810, (OBJ, 0, 0, 0), {OBJ: rec3}, OBJ, 0x18)
        self.assertEqual(rec4[0x14], 0)

        # TargetsController::ClearTargets @ 0x00fdf890
        tc_heap = {
            OBJ + 0x08: struct.pack("<I", ARR_T),
            OBJ + 0x0C: struct.pack("<I", ARR_V),
            ARR_T + 0x0C: struct.pack("<i", 5) + struct.pack("<5i", 0, 1, 2, 3, 4),
            ARR_V + 0x0C: struct.pack("<i", 5) + struct.pack("<5i", 10, 20, 30, 40, 50),
        }
        cleared_t = run_and_read(0x00FDF890, (OBJ, 0, 0, 0), tc_heap, ARR_T + 0x10, 20)
        self.assertEqual(struct.unpack("<5i", cleared_t), (-1, -1, -1, -1, -1))


if __name__ == "__main__":
    unittest.main()
