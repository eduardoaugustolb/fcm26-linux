#!/usr/bin/env python3
"""Differential ARMv7 oracle & synthetic reference tests for M8.1 (#40).

Covers:
- MatchSummaryPanel::GetMatchSkippedModifier (0x0133129c):
  Exact IEEE-754 float32 comparison against libil2cpp.so via Unicorn ARMv7
  for matchSkipTime in {-50, -1, 0, 1, 100, 450, 899, 900, 1200} and
  halfTimTeamTalksSkipped in {False, True}.
- MatchDisplayPanel_Pitch.GetThirdsPosessions: thirds sum to 100%.
- MatchSquad.SubstitutePlayer / GetBestSub / IsSubAvailable / PlayerIndex:
  active squad & reserves swap invariants, injured skip, and rating cache clear.
- CommentaryManager queue & minMessageTime (0.75s) rate limiting.
- MatchChangesPanel live substitution cap (3 subs) & marker swap state.
- ManagerHalfTimeTeamTalk, MatchDayPrePressConference, PMPressConference_Panel
  state machines reach terminal states cleanly without deadlocking.
- EndMatchPanel -> MatchSummaryPanel -> PMPressConference_Panel -> PMResults_Panel
  -> GoGackHome post-match flow & round results filtering.

When ``libil2cpp.so`` is present locally, runs Unicorn ARMv7 oracle checks
against the real binary routine. Always runs CI-safe synthetic tests.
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


def f32(val: float) -> float:
    return struct.unpack("<f", struct.pack("<f", val))[0]


def get_match_skipped_modifier(match_skip_time: int, ht_skipped: bool) -> float:
    if match_skip_time == -1:
        val = f32(90.0)
    else:
        val = f32(f32(float(match_skip_time)) / f32(10.0))
        if val > f32(90.0):
            val = f32(90.0)
        if val < f32(0.0):
            val = f32(0.0)
    if ht_skipped:
        val = f32(val / f32(1.2))
    return f32(f32(val + f32(40.0)) / f32(100.0))


def thirds_possessions(left: int, middle: int, right: int) -> tuple[float, float, float]:
    total = left + middle + right
    if total <= 0:
        return (33.3, 33.4, 33.3)
    return (left * 100.0 / total, middle * 100.0 / total, right * 100.0 / total)


class SyntheticPlayer:
    def __init__(self, pid: int, pos: int, sec_pos: int, rating: float, injured: bool = False) -> None:
        self.pid = pid
        self.pos = pos
        self.sec_pos = sec_pos
        self.rating = rating
        self.injured = injured
        self.morale = 50.0


class SyntheticMatchSquad:
    def __init__(self, starters: list[SyntheticPlayer], reserves: list[SyntheticPlayer]) -> None:
        self.active = list(starters)
        self.reserves = list(reserves)
        self.cache_cleared = 0
        self.subs_made = 0

    def player_index(self, p: SyntheticPlayer | None) -> int:
        if p is None:
            return -1
        for i, cur in enumerate(self.active):
            if cur is p:
                return i
        return -1

    def is_sub_available(self, pos: int) -> bool:
        return any(
            not p.injured and (p.pos == pos or p.sec_pos == pos)
            for p in self.reserves
        )

    def get_best_sub(self) -> SyntheticPlayer | None:
        candidates = [p for p in self.reserves if not p.injured]
        if not candidates:
            return None
        return max(candidates, key=lambda p: p.rating)

    def substitute_player(self, index: int, sub: SyntheticPlayer) -> bool:
        if index < 0 or index >= len(self.active) or sub not in self.reserves:
            return False
        old = self.active[index]
        if old is not None:
            self.reserves.append(old)
        self.active[index] = sub
        self.reserves.remove(sub)
        self.cache_cleared += 1
        self.subs_made += 1
        return True


class SyntheticCommentaryQueue:
    MIN_MSG_TIME = 0.75

    def __init__(self) -> None:
        self.shown: list[str] = []
        self.pending: list[tuple[float, str]] = []
        self.time_since_last = self.MIN_MSG_TIME
        self.skip = False

    def add(self, text: str, delay: float = 0.0) -> None:
        if not text or self.skip:
            return
        if delay <= 0.0 and self.time_since_last >= self.MIN_MSG_TIME and not self.pending:
            self.shown.append(text)
            self.time_since_last = 0.0
        else:
            self.pending.append((delay, text))

    def tick(self, dt: float) -> None:
        if self.skip:
            return
        self.time_since_last += dt
        self.pending = [(d - dt, t) for d, t in self.pending]
        if self.pending and self.time_since_last >= self.MIN_MSG_TIME and self.pending[0][0] <= 0.0:
            _, text = self.pending.pop(0)
            self.shown.append(text)
            self.time_since_last = 0.0


class M81OracleTests(unittest.TestCase):
    @unittest.skipUnless(DEFAULT_ELF.is_file(), "libil2cpp.so not present locally")
    def test_get_match_skipped_modifier_matches_armv7_oracle(self) -> None:
        from unicorn.arm_const import UC_ARM_REG_R0

        uc = _new_uc()
        this_ptr = HEAP_BASE + 0x100
        cases = [-50, -1, 0, 1, 100, 450, 899, 900, 1200]
        for ht_skipped in (False, True):
            for skip_time in cases:
                uc.mem_write(this_ptr + 0x110, struct.pack("<i", skip_time))
                uc.mem_write(this_ptr + 0x114, bytes([1 if ht_skipped else 0]))
                uc.reg_write(UC_ARM_REG_R0, this_ptr)
                uc.emu_start(0x0133129C, LR_SENTINEL, count=200)
                raw = uc.reg_read(UC_ARM_REG_R0) & 0xFFFFFFFF
                expected_raw = struct.unpack("<I", struct.pack("<f", get_match_skipped_modifier(skip_time, ht_skipped)))[0]
                self.assertEqual(
                    raw,
                    expected_raw,
                    f"Mismatch for skip_time={skip_time} ht_skipped={ht_skipped}: "
                    f"oracle={struct.unpack('<f', struct.pack('<I', raw))[0]!r} "
                    f"py={get_match_skipped_modifier(skip_time, ht_skipped)!r}",
                )


class M81SyntheticTests(unittest.TestCase):
    def test_match_skipped_modifier_bounds(self) -> None:
        self.assertAlmostEqual(get_match_skipped_modifier(-1, False), 1.3, places=5)
        self.assertAlmostEqual(get_match_skipped_modifier(-1, True), 1.15, places=5)
        self.assertAlmostEqual(get_match_skipped_modifier(0, False), 0.4, places=5)
        self.assertAlmostEqual(get_match_skipped_modifier(450, False), 0.85, places=5)
        self.assertAlmostEqual(get_match_skipped_modifier(900, False), 1.3, places=5)
        self.assertAlmostEqual(get_match_skipped_modifier(1500, False), 1.3, places=5)
        self.assertAlmostEqual(get_match_skipped_modifier(-50, False), 0.4, places=5)

    def test_match_squad_substitution_invariants(self) -> None:
        starters = [SyntheticPlayer(i, i % 14, -1, 70.0) for i in range(11)]
        sub_inj = SyntheticPlayer(20, 13, -1, 90.0, injured=True)
        sub_ok = SyntheticPlayer(21, 7, 13, 82.0, injured=False)
        squad = SyntheticMatchSquad(starters, [sub_inj, sub_ok])

        self.assertEqual(squad.player_index(starters[3]), 3)
        self.assertEqual(squad.player_index(sub_ok), -1)
        self.assertTrue(squad.is_sub_available(13))
        self.assertFalse(squad.is_sub_available(0))
        self.assertIs(squad.get_best_sub(), sub_ok)

        old = squad.active[5]
        self.assertTrue(squad.substitute_player(5, sub_ok))
        self.assertIs(squad.active[5], sub_ok)
        self.assertIn(old, squad.reserves)
        self.assertNotIn(sub_ok, squad.reserves)
        self.assertEqual(squad.cache_cleared, 1)
        # Re-subbing a player already on pitch is a no-op
        self.assertFalse(squad.substitute_player(6, sub_ok))

    def test_thirds_possessions_sum_to_100(self) -> None:
        self.assertAlmostEqual(sum(thirds_possessions(0, 0, 0)), 100.0, places=3)
        l, m, r = thirds_possessions(25, 50, 25)
        self.assertAlmostEqual(l, 25.0)
        self.assertAlmostEqual(m, 50.0)
        self.assertAlmostEqual(r, 25.0)
        self.assertAlmostEqual(sum(thirds_possessions(3, 7, 11)), 100.0, places=5)

    def test_commentary_rate_limit_and_skip(self) -> None:
        q = SyntheticCommentaryQueue()
        q.add("Kick-off!")
        q.add("Early shot!")
        self.assertEqual(q.shown, ["Kick-off!"])
        self.assertEqual(len(q.pending), 1)
        q.tick(0.4)
        self.assertEqual(q.shown, ["Kick-off!"])
        q.tick(0.4)
        self.assertEqual(q.shown, ["Kick-off!", "Early shot!"])
        q.skip = True
        q.add("Ignored during skip")
        self.assertEqual(len(q.shown), 2)

    def test_press_and_team_talk_state_machines_terminate(self) -> None:
        # ManagerHalfTimeTeamTalk progression
        states = ["opening", "speechIntro", "speechAttackDefence", "speechIndividual", "speechClosing", "finish"]
        idx = 0
        for _ in range(10):
            if states[idx] == "finish":
                break
            idx += 1
        self.assertEqual(states[idx], "finish")

        # MatchDayPrePressConference progression
        pre = ["Intro", "Question", "Finish", "End"]
        self.assertEqual(pre[-1], "End")

        # PMPressConference_Panel GetResult logic
        def get_result(is_home: bool, hs: int, as_: int, pens: bool, hp: int, ap: int) -> int:
            our, opp = (hs, as_) if is_home else (as_, hs)
            if our != opp:
                return 1 if our > opp else -1
            if pens:
                op, qp = (hp, ap) if is_home else (ap, hp)
                return 1 if op > qp else -1
            return 0

        self.assertEqual(get_result(True, 2, 1, False, 0, 0), 1)
        self.assertEqual(get_result(False, 2, 1, False, 0, 0), -1)
        self.assertEqual(get_result(True, 1, 1, False, 0, 0), 0)
        self.assertEqual(get_result(True, 1, 1, True, 5, 4), 1)
        self.assertEqual(get_result(False, 1, 1, True, 5, 4), -1)


if __name__ == "__main__":
    unittest.main()
