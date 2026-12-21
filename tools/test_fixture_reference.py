#!/usr/bin/env python3
"""ARMv7 reference tests for Fixture winning side, penalties, type and team stats."""

from __future__ import annotations

import struct
import unittest

from tools import il2cpp_oracle as oracle

ELF = oracle.DEFAULT_ELF
THIS = oracle.HEAP_BASE
HOME = THIS + 0x1000
AWAY = THIS + 0x2000


def _words(fields: dict[int, int]) -> dict[int, bytes]:
    return {THIS + off: struct.pack("<I", val & 0xFFFFFFFF) for off, val in fields.items()}


def _bytes(fields: dict[int, int]) -> dict[int, bytes]:
    return {THIS + off: struct.pack("<B", val & 0xFF) for off, val in fields.items()}


def run(rva: int, args: tuple[int, ...], writes: dict[int, bytes]) -> int:
    return oracle.run_function(ELF, rva, args=args, heap_writes=writes)


def ref_winner(played, hs, as_, hp, ap):
    if not played:
        return 0
    if hs == as_ and hp == ap:
        return 0
    if hs > as_:
        return HOME
    if hp > ap:
        return HOME
    return AWAY


def ref_loser(played, hs, as_, hp, ap):
    if not played:
        return 0
    if hs == as_ and hp == ap:
        return 0
    if hs < as_:
        return HOME
    if hp >= ap:
        return AWAY
    return HOME


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class FixtureOracleTests(unittest.TestCase):
    def test_iscup_matches_binary(self) -> None:
        for t in range(-2, 16):
            with self.subTest(t=t):
                got = run(0x1083518, (THIS,), _words({0x28: t}))
                want = 1 if (0 <= t < 10 and (0x3F2 >> t) & 1) else 0
                self.assertEqual(got, want)

    def test_went_to_penalties_matches_binary(self) -> None:
        for hp, ap in [(0, 0), (1, 0), (0, 3), (5, 5)]:
            with self.subTest(hp=hp, ap=ap):
                got = run(0x1082D8C, (THIS,), _bytes({0x1B: hp, 0x1C: ap}))
                self.assertEqual(got, 1 if (hp or ap) else 0)

    def test_get_team_stats_matches_binary(self) -> None:
        writes = _words({0x40: 111, 0x44: 222})
        self.assertEqual(run(0x1082D78, (THIS, 1), writes), 111)
        self.assertEqual(run(0x1082D78, (THIS, 0), writes), 222)
        self.assertEqual(run(0x1082D78, (THIS, 7), writes), 111)

    def test_get_winner_loser_match_binary(self) -> None:
        cases = [
            (0, 3, 1, 0, 0), (1, 3, 1, 0, 0), (1, 1, 3, 0, 0),
            (1, 2, 2, 0, 0), (1, 2, 2, 4, 3), (1, 2, 2, 3, 4),
            (1, 1, 2, 5, 1), (1, 2, 1, 1, 5), (1, 0, 0, 0, 0),
        ]
        for played, hs, as_, hp, ap in cases:
            with self.subTest(case=(played, hs, as_, hp, ap)):
                writes = {}
                writes.update(_bytes({0x18: played, 0x19: hs, 0x1A: as_, 0x1B: hp, 0x1C: ap}))
                writes.update(_words({0x2C: HOME, 0x30: AWAY}))
                self.assertEqual(run(0x1081ED8, (THIS,), writes), ref_winner(played, hs, as_, hp, ap))
                self.assertEqual(run(0x1081F3C, (THIS,), writes), ref_loser(played, hs, as_, hp, ap))


if __name__ == "__main__":
    unittest.main()
