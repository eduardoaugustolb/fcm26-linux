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

    def test_weighting_tables(self) -> None:
        defense = [0, 100, 100, 100, 90, 90, 80, 70, 60, 40, 30, 10, 10, 10, 10, 10]
        midfield = [10, 10, 10, 20, 60, 70, 80, 90, 100, 100, 90, 70, 60, 30, 20, 5]
        attack = [5, 5, 5, 5, 5, 10, 10, 40, 50, 60, 70, 80, 90, 90, 100, 100]

        def w(table, pos):
            pos = max(7, min(22, pos))
            return table[pos - 7]

        self.assertEqual(w(defense, 0), 0)
        self.assertEqual(w(defense, 8), 100)
        self.assertEqual(w(midfield, 15), 100)
        self.assertEqual(w(midfield, 28), 5)
        self.assertEqual(w(attack, 22), 100)
        self.assertEqual(w(attack, 3), 5)
        for name, table in (
            ("Player.GetDefenseWeighting(int).csbody", defense),
            ("Player.GetMidfieldWeighting(int).csbody", midfield),
            ("Player.GetAttackWeighting(int).csbody", attack),
        ):
            text = (BODIES / name).read_text(encoding="utf-8")
            joined = " ".join(f"{float(v):g}f" if float(v) != int(v) else f"{int(v)}f" for v in table)
            for token in joined.split():
                self.assertIn(token, text, name)

    def test_bodies_pin_stat_bytes(self) -> None:
        expectations = {
            "Player.GetFinishing(bool,float).csbody": "m_finishing",
            "Player.GetGoalkeeping(bool,float).csbody": "m_goalkeeping",
            "Player.GetDefense(bool,float).csbody": "m_defending",
            "Player.GetAttacking(bool,float).csbody": "m_attacking",
            "Player.GetPossession(bool,float).csbody": "m_midfielding",
            "Player.GetMidfielding().csbody": "m_midfielding",
        }
        for name, field in expectations.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            self.assertIn(field, text, name)
            self.assertIn("0.35f", text, name)
            if "(bool,float)" in name:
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
