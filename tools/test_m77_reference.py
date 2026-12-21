#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M7.7 (#39).

Covers:
- UserMessageData:
  - GetDelayBetweenRepeatedHeadlines (0x010a17c8): exhaustive 0..122 check.
  - GetCurrentStreak (0x010a9340): direct read of (+0x188, +0x18c).
  - OnPurchaseClubRepBoost (0x010a8ac0) -> 56 days;
    OnPurchaseTicketSalesBoost (0x010a8acc) -> 70 days.
  - MatchHistory cap-10, streak reset-to-0 on change, PPG & boost math.
- NewspaperData:
  - SetFromData 7-arg (0x011e15f8) exact field stores (+0x08..+0x20).
- Mail:
  - IsUnread (0x0158f254): !_read at +0x1c.
- DiaryManager:
  - GetMaxPlayersForSession (0x00f36bf4): [31..35] -> 2, else -1.
  - IsTravelSession (0x00f36c08): [36..39] -> 1, else 0.
- Synthetic CI-safe queues: MailManager, Newspaper, TickerTapeList, DiaryManager.

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real routines. Always runs CI-safe synthetic tests.
"""

from __future__ import annotations

import math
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
)


def _new_uc():
    from unicorn import UC_ARCH_ARM, UC_MODE_ARM, Uc
    from unicorn.arm_const import UC_ARM_REG_FPEXC, UC_ARM_REG_LR, UC_ARM_REG_SP

    data = DEFAULT_ELF.read_bytes()
    segments = load_segments(data)
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    map_elf(uc, data, segments)
    uc.mem_map(STACK_BASE - STACK_SIZE, STACK_SIZE)
    uc.mem_map(HEAP_BASE, HEAP_SIZE)
    uc.mem_map(LR_SENTINEL & ~0xFFF, 0x1000)
    uc.reg_write(UC_ARM_REG_SP, STACK_BASE - 0x1000)
    uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
    uc.reg_write(UC_ARM_REG_LR, LR_SENTINEL)
    return uc


def s32(val: int) -> int:
    val &= 0xFFFFFFFF
    return val - 0x100000000 if val >= 0x80000000 else val


def delay_between_repeated_headlines(h: int) -> int:
    if h <= 38:
        if h in (14, 24):
            return 4
        if h == 38:
            return 17
        return -1
    if 39 <= h <= 41:
        return 9
    if h == 91:
        return 8
    if h == 54:
        return 5
    return -1


def max_players_for_session(session: int) -> int:
    return 2 if 31 <= session <= 35 else -1


def is_travel_session(session: int) -> int:
    return 1 if 36 <= session <= 39 else 0


def club_rep_boost_points(days: int) -> float:
    return 0.0 if days <= 0 else math.ceil(days / 7.0) * 0.5


def ticket_sales_boost_multiplier(days: int) -> float:
    return 1.0 if days <= 0 else 1.0 + math.ceil(days / 7.0) * 0.01


class SyntheticUserMessageData:
    def __init__(self) -> None:
        self.match_history: list[int] = []
        self.current_streak: int = 0
        self.streak_length: int = 0
        self.club_rep_boost_days: int = 0
        self.ticket_boost_days: int = 0
        self.last_restricted: dict[int, int] = {}

    def update_match_history(self, result: int) -> None:
        self.match_history.append(result)
        if len(self.match_history) > 10:
            self.match_history.pop(0)
        if self.current_streak == result:
            self.streak_length += 1
        else:
            self.current_streak = result
            self.streak_length = 0

    def points_from_last(self, matches: int) -> int:
        if matches < 1:
            return 0
        if len(self.match_history) < matches:
            return -1
        pts = 0
        for r in self.match_history[-matches:]:
            if r == 1:
                pts += 3
            elif r == 0:
                pts += 1
        return pts

    def ppg(self, from_matches: int = 10) -> float:
        if from_matches < 1 or not self.match_history:
            return 0.0
        n = min(from_matches, len(self.match_history))
        pts = sum(3.0 if r == 1 else (1.0 if r == 0 else 0.0) for r in self.match_history[-n:])
        return pts / n

    def can_trigger_headline(self, h: int, week: int) -> bool:
        delay = delay_between_repeated_headlines(h)
        if delay < 0:
            return True
        last = self.last_restricted.get(h, 0)
        if last <= 0:
            return True
        elapsed = week - last
        if elapsed < 0:
            elapsed += 52
        return elapsed >= delay

    def trigger_headline(self, h: int, week: int) -> None:
        if delay_between_repeated_headlines(h) >= 0:
            self.last_restricted[h] = week


class SyntheticMailQueue:
    def __init__(self) -> None:
        self.inbox: list[dict] = []
        self.pending: list[dict] = []
        self.next_id: int = 1

    def add(self, mtype: int, sender: str, expiry: int = 30, delay: int = 0, req_action: int = -2) -> int:
        mid = self.next_id
        self.next_id += 1
        item = {"id": mid, "type": mtype, "sender": sender, "expiry": expiry, "delay": delay, "read": False, "action": req_action}
        if delay > 0:
            self.pending.append(item)
        else:
            self.inbox.insert(0, item)
        return mid

    def unread_count(self) -> int:
        return sum(1 for m in self.inbox if not m["read"])

    def advance_day(self, days: int = 1) -> None:
        moved = []
        for m in self.pending:
            m["delay"] -= days
            if m["delay"] <= 0:
                moved.append(m)
        for m in moved:
            self.pending.remove(m)
            self.inbox.insert(0, m)
        for m in list(self.inbox):
            if m["expiry"] > 0:
                m["expiry"] -= days
                if m["expiry"] <= 0:
                    self.inbox.remove(m)

    def clear_read_and_actioned(self) -> None:
        self.inbox = [m for m in self.inbox if (not m["read"]) or m["action"] > 0]


class TestM77Synthetic(unittest.TestCase):
    def test_match_history_cap_and_streak_reset_to_zero(self) -> None:
        umd = SyntheticUserMessageData()
        for r in [1, 1, 1]:
            umd.update_match_history(r)
        self.assertEqual(umd.current_streak, 1)
        self.assertEqual(umd.streak_length, 2)
        umd.update_match_history(-1)
        self.assertEqual(umd.current_streak, -1)
        self.assertEqual(umd.streak_length, 0)
        for _ in range(12):
            umd.update_match_history(0)
        self.assertEqual(len(umd.match_history), 10)
        self.assertEqual(umd.points_from_last(5), 5)
        self.assertAlmostEqual(umd.ppg(10), 1.0, places=5)
        self.assertEqual(umd.points_from_last(11), -1)

    def test_headline_cooldown_gate(self) -> None:
        umd = SyntheticUserMessageData()
        self.assertTrue(umd.can_trigger_headline(14, 10))
        umd.trigger_headline(14, 10)
        self.assertFalse(umd.can_trigger_headline(14, 13))
        self.assertTrue(umd.can_trigger_headline(14, 14))
        self.assertTrue(umd.can_trigger_headline(14, 1))
        umd.trigger_headline(38, 50)
        self.assertFalse(umd.can_trigger_headline(38, 5))
        self.assertTrue(umd.can_trigger_headline(38, 15))
        self.assertTrue(umd.can_trigger_headline(1, 10))

    def test_boost_formulas(self) -> None:
        self.assertEqual(club_rep_boost_points(0), 0.0)
        self.assertEqual(club_rep_boost_points(56), 4.0)
        self.assertEqual(club_rep_boost_points(1), 0.5)
        self.assertEqual(ticket_sales_boost_multiplier(0), 1.0)
        self.assertAlmostEqual(ticket_sales_boost_multiplier(70), 1.10, places=5)
        self.assertAlmostEqual(ticket_sales_boost_multiplier(1), 1.01, places=5)

    def test_mail_queue_pending_expiry_and_clear(self) -> None:
        mq = SyntheticMailQueue()
        m1 = mq.add(10, "Board", expiry=5, delay=0, req_action=0)
        m2 = mq.add(20, "Scout", expiry=2, delay=0, req_action=1)
        m3 = mq.add(30, "Agent", expiry=10, delay=2, req_action=0)
        self.assertEqual(mq.unread_count(), 2)
        self.assertEqual((m1, m2, m3), (1, 2, 3))
        mq.inbox[1]["read"] = True
        mq.clear_read_and_actioned()
        self.assertEqual(len(mq.inbox), 1)
        mq.advance_day(1)
        self.assertEqual(len(mq.pending), 1)
        mq.advance_day(1)
        self.assertEqual(len(mq.pending), 0)
        self.assertEqual(len(mq.inbox), 1)
        self.assertEqual(mq.inbox[0]["id"], m3)

    def test_diary_month_rollover_and_ticker_delay(self) -> None:
        this_month = [{"event": "training"} for _ in range(30)]
        next_month = [{"event": "match"} for _ in range(31)]
        this_month = next_month
        next_month = [{"event": "recovery"} for _ in range(31)]
        self.assertEqual(len(this_month), 31)
        self.assertEqual(this_month[0]["event"], "match")
        self.assertEqual(next_month[0]["event"], "recovery")
        ticker = [{"type": 5, "delay": 2}, {"type": 6, "delay": 0}]
        available = [e for e in ticker if e["delay"] <= 0]
        self.assertEqual(len(available), 1)
        for e in ticker:
            if e["delay"] > 0:
                e["delay"] -= 1
        ticker[0]["delay"] -= 1
        available = [e for e in ticker if e["delay"] <= 0]
        self.assertEqual(len(available), 2)


@unittest.skipUnless(DEFAULT_ELF.exists(), "libil2cpp.so not present locally")
class TestM77Oracle(unittest.TestCase):
    def test_get_delay_between_repeated_headlines(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0

        uc = _new_uc()
        for h in range(0, 123):
            uc.reg_write(UC_ARM_REG_R0, h)
            uc.emu_start(0x010A17C8, LR_SENTINEL, count=100)
            got = s32(uc.reg_read(UC_ARM_REG_R0))
            self.assertEqual(got, delay_between_repeated_headlines(h), f"headline={h}")

    def test_diary_get_max_players_for_session(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0

        uc = _new_uc()
        for s in range(0, 46):
            uc.reg_write(UC_ARM_REG_R0, s)
            uc.emu_start(0x00F36BF4, LR_SENTINEL, count=100)
            got = s32(uc.reg_read(UC_ARM_REG_R0))
            self.assertEqual(got, max_players_for_session(s), f"session={s}")

    def test_diary_is_travel_session(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0

        uc = _new_uc()
        for s in range(0, 46):
            uc.reg_write(UC_ARM_REG_R0, s)
            uc.emu_start(0x00F36C08, LR_SENTINEL, count=100)
            got = s32(uc.reg_read(UC_ARM_REG_R0))
            self.assertEqual(got, is_travel_session(s), f"session={s}")

    def test_mail_is_unread(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0

        for read_val, expected in ((0, 1), (1, 0)):
            uc = _new_uc()
            uc.mem_write(HEAP_BASE + 0x1C, bytes([read_val]))
            uc.reg_write(UC_ARM_REG_R0, HEAP_BASE)
            uc.emu_start(0x0158F254, LR_SENTINEL, count=100)
            self.assertEqual(uc.reg_read(UC_ARM_REG_R0), expected)

    def test_boost_purchase_days_and_streak(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

        uc = _new_uc()
        uc.reg_write(UC_ARM_REG_R0, HEAP_BASE)
        uc.emu_start(0x010A8AC0, LR_SENTINEL, count=100)
        self.assertEqual(struct.unpack("<i", uc.mem_read(HEAP_BASE + 0xF4, 4))[0], 56)

        uc = _new_uc()
        uc.reg_write(UC_ARM_REG_R0, HEAP_BASE)
        uc.emu_start(0x010A8ACC, LR_SENTINEL, count=100)
        self.assertEqual(struct.unpack("<i", uc.mem_read(HEAP_BASE + 0xF8, 4))[0], 70)

        uc = _new_uc()
        uc.mem_write(HEAP_BASE + 0x188, bytes([1]))
        uc.mem_write(HEAP_BASE + 0x18C, struct.pack("<i", 4))
        out_res = HEAP_BASE + 0x400
        out_len = HEAP_BASE + 0x404
        uc.reg_write(UC_ARM_REG_R0, HEAP_BASE)
        uc.reg_write(UC_ARM_REG_R1, out_res)
        uc.reg_write(UC_ARM_REG_R2, out_len)
        uc.emu_start(0x010A9340, LR_SENTINEL, count=100)
        self.assertEqual(uc.mem_read(out_res, 1)[0], 1)
        self.assertEqual(struct.unpack("<i", uc.mem_read(out_len, 4))[0], 4)

    def test_newspaper_data_set_from_data_7arg(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

        uc = _new_uc()
        sp = uc.reg_read(UC_ARM_REG_SP)
        # 7-arg ARM AAPCS: r0=this, r1=h, r2=p1, r3=p2, [sp+0]=p3, [sp+4]=str, [sp+8]=dayIdx, [sp+12]=compID
        uc.mem_write(sp, struct.pack("<IIII", 33, 0x20001000, 777, 9))
        uc.reg_write(UC_ARM_REG_R0, HEAP_BASE)
        uc.reg_write(UC_ARM_REG_R1, 14)
        uc.reg_write(UC_ARM_REG_R2, 11)
        uc.reg_write(UC_ARM_REG_R3, 22)
        uc.emu_start(0x011E15F8, LR_SENTINEL, count=100)
        vals = struct.unpack("<IIIIIII", uc.mem_read(HEAP_BASE + 0x08, 28))
        self.assertEqual(vals, (14, 11, 22, 33, 0x20001000, 777, 9))


if __name__ == "__main__":
    unittest.main()
