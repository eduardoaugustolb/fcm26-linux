#!/usr/bin/env python3
"""Player receiver/pace getters reference (#27).

Decoded leaf routines in libil2cpp.so:

- GetReceiverValue @0x1074208: _activeRating(+0x8c) *
  _statModifier(+0xa0) * matchMod; zone ignored.
- GetReceiverDefensiveValue @0x1074224 / Attack @0x10742a0:
  cached no-mods stat template (growth/100 *
  (7+0.35*byte), caches at +0xcc/+0xd0, stat bytes
  m_defending+0x39 / m_attacking+0x3b) + the
  GetReceiverValue term.
- GetPace @0x106d370: 7+0.35*m_pace(+0x3d), scaled by
  (1-min(0.2,(months-384)*0.005)) past 384 growth months.
- GetGrowthMonth @0x106d3f8: 12*max(0,today.Year-dob.Year)
  + (today.Month-dob.Month) + 1 over _dob(+0xa8) and
  DateManager's gameDate.

The receiver getters are pinned bit-exactly against the
binary through the Unicorn oracle with a synthetic Player
object; GetPace/GetGrowthMonth are mirrored in Python
(the binary reads the DateManager singleton chain, which
the oracle harness cannot fabricate) and pinned
structurally against the shipped bodies.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"

try:
    from tools import il2cpp_oracle as oracle
except ImportError:  # direct-module execution (tools/ as cwd)
    import il2cpp_oracle as oracle  # type: ignore[no-redef]

ELF = oracle.DEFAULT_ELF
BASE = oracle.HEAP_BASE


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def fbits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def growth(base_level: float, cum_growth: float) -> float:
    return f32(base_level + f32(cum_growth * f32(100 - base_level)))


def receiver_cached(base_level: float, cum_growth: float, byte: float) -> float:
    return f32(f32(growth(base_level, cum_growth) / 100) * f32(7 + f32(0.35 * byte)))


def player_writes(base_level=50, cum_growth=0.5, defending=80, attacking=90,
                  pace=70, active_rating=2.0, stat_mod=0.5,
                  cached_def=0.0, cached_atk=0.0) -> dict[int, bytes]:
    return {
        BASE + 0x2D: bytes([base_level]),
        BASE + 0x39: bytes([defending]),
        BASE + 0x3B: bytes([attacking]),
        BASE + 0x3D: bytes([pace]),
        BASE + 0x40: struct.pack("<f", cum_growth),
        BASE + 0x8C: struct.pack("<f", active_rating),
        BASE + 0xA0: struct.pack("<f", stat_mod),
        BASE + 0xCC: struct.pack("<f", cached_def),
        BASE + 0xD0: struct.pack("<f", cached_atk),
    }


def run_getter(rva: int, writes: dict[int, bytes], zone: float, match_mod: float) -> float:
    result = oracle.run_function(
        ELF, rva, args=(BASE, fbits(zone), fbits(match_mod), 0),
        heap_writes=writes,
    )
    return struct.unpack("<f", struct.pack("<I", result))[0]


def pace_value(pace_byte: float, months: int) -> float:
    value = f32(7 + f32(0.35 * pace_byte))
    if months > 384:
        decline = min(0.2, f32((months - 384) * 0.005))
        value = f32(value * f32(1 - decline))
    return value


def growth_months(today_year: int, today_month: int, dob_year: int, dob_month: int) -> int:
    years = max(0, today_year - dob_year)
    return (today_month - dob_month) + years * 12 + 1


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class PlayerReceiverOracleTest(unittest.TestCase):
    def test_receiver_value_ignores_zone(self) -> None:
        for zone in (0.0, 14.0, 28.0):
            got = run_getter(0x1074208, player_writes(), zone, 1.5)
            self.assertEqual(got, f32(f32(2.0 * 0.5) * 1.5))

    def test_receiver_defensive_computes_and_caches(self) -> None:
        got = run_getter(0x1074224, player_writes(), 14.0, 1.5)
        expected = f32(receiver_cached(50, 0.5, 80) + f32(f32(2.0 * 0.5) * 1.5))
        self.assertEqual(got, expected)
        self.assertEqual(got, 27.75)

    def test_receiver_attack_computes_and_caches(self) -> None:
        got = run_getter(0x10742A0, player_writes(), 14.0, 1.5)
        expected = f32(receiver_cached(50, 0.5, 90) + f32(f32(2.0 * 0.5) * 1.5))
        self.assertEqual(got, expected)
        self.assertEqual(got, 30.375)

    def test_receiver_values_use_positive_cache(self) -> None:
        writes = player_writes(cached_def=10.0, cached_atk=12.0)
        self.assertEqual(run_getter(0x1074224, writes, 3.0, 2.0), f32(10.0 + f32(f32(2.0 * 0.5) * 2.0)))
        self.assertEqual(run_getter(0x10742A0, writes, 3.0, 2.0), f32(12.0 + f32(f32(2.0 * 0.5) * 2.0)))


class PlayerPaceMirrorTest(unittest.TestCase):
    def test_pace_decline(self) -> None:
        self.assertEqual(pace_value(70, 384), f32(7 + 0.35 * 70))
        self.assertAlmostEqual(pace_value(70, 385), (7 + 0.35 * 70) * (1 - 0.005), places=5)
        # decline caps at 0.2 from 425 months on (41*0.005 = 0.205)
        self.assertAlmostEqual(pace_value(70, 500), (7 + 0.35 * 70) * 0.8, places=5)
        self.assertEqual(pace_value(70, 425), pace_value(70, 5000))

    def test_growth_months(self) -> None:
        self.assertEqual(growth_months(2025, 6, 2000, 6), 301)
        self.assertEqual(growth_months(2025, 1, 2000, 12), 290)
        # future dob: year diff clamped to 0 by the bic trick
        self.assertEqual(growth_months(2025, 6, 2026, 1), 6)

    def test_bodies_pin_formulas(self) -> None:
        checks = {
            "Player.GetReceiverValue.csbody": ("_activeRating * _statModifier * matchMod",),
            "Player.GetReceiverDefensiveValue.csbody": (
                "cachedDefending", "m_defending", "0.35f",
                "_activeRating * _statModifier * matchMod"),
            "Player.GetReceiverAttackValue.csbody": (
                "cachedAttacking", "m_attacking", "0.35f",
                "_activeRating * _statModifier * matchMod"),
            "Player.GetPace.csbody": (
                "m_pace", "GetGrowthMonth()", "384", "0.005f", "0.2f", "0.35f"),
            "Player.GetGrowthMonth.csbody": (
                "DateManager.GetDate()", "_dob.Year", "_dob.Month",
                "today.Year", "today.Month"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
