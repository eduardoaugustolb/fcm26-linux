#!/usr/bin/env python3
"""Player stat-template reference (#19).

GetFinishing/GetGoalkeeping/GetDefense core bodies (0x107412c,
0x1073d9c, 0x1073e80) share one template with the stat byte swapped
(m_finishing+0x3c, m_goalkeeping+0x38, m_defending+0x39):
growth = _baseLevel + _cumulativeGrowth * (100 - _baseLevel);
value = (growth / 100) * (7 + 0.35 * stat); withMods multiplies by
matchMod * _statModifier and clamps to [0, 95]. The (bool)
overloads are 2-instruction wrappers loading matchMod = 1.0f.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def stat(base_level: float, growth: float, byte: float) -> float:
    g = base_level + growth * (100 - base_level)
    return g / 100 * (7 + 0.35 * byte)


def stat_mods(base_level: float, growth: float, byte: float,
              match_mod: float, stat_mod: float) -> float:
    result = match_mod * stat_mod * stat(base_level, growth, byte)
    return min(95.0, max(0.0, result))


class PlayerStatReferenceTest(unittest.TestCase):
    def test_template_values(self) -> None:
        self.assertAlmostEqual(stat(50, 0.5, 80), 0.75 * 35.0)
        self.assertAlmostEqual(stat(100, 0.0, 0), 7.0)
        self.assertAlmostEqual(stat(0, 1.0, 100), 42.0)
        self.assertAlmostEqual(stat_mods(50, 0.5, 80, 1.0, 1.0), 26.25)
        self.assertEqual(stat_mods(100, 1.0, 100, 3.0, 3.0), 95.0)
        self.assertEqual(stat_mods(50, 0.5, 80, -1.0, 1.0), 0.0)

    def test_bodies_pin_stat_bytes(self) -> None:
        expectations = {
            "Player.GetFinishing(bool,float).csbody": "m_finishing",
            "Player.GetGoalkeeping(bool,float).csbody": "m_goalkeeping",
            "Player.GetDefense(bool,float).csbody": "m_defending",
        }
        for name, field in expectations.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            self.assertIn(field, text, name)
            self.assertIn("0.35f", text, name)
            self.assertIn("95f", text, name)
            self.assertIn("_cumulativeGrowth", text, name)
            self.assertIn("_baseLevel", text, name)

    def test_wrappers_delegate_with_unit_matchmod(self) -> None:
        for name in (
            "Player.GetFinishing(bool).csbody",
            "Player.GetGoalkeeping(bool).csbody",
            "Player.GetDefense(bool).csbody",
        ):
            text = (BODIES / name).read_text(encoding="utf-8")
            self.assertIn(", 1f)", text, name)


if __name__ == "__main__":
    unittest.main()
