#!/usr/bin/env python3
"""Player fitness/injury/modifier reference (#19).

Mirrors the decoded formulas: ApplyFitnessChange(int, bool)
@0x1073ca0 (factor max(1, 50-dist), divisor 350/250),
ApplyFitnessChange(float) @0x1073c3c (clamp [0, 99]),
GetNewStatModifier @0x1072dd0 (literal-pool constants),
CheckForReturnFromInjury @0x1073574 (fitness >= 60 gate),
GetRandomInjury @0x15a020c (severity bands).
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"


def fitness_delta(dist: int, in_poss: bool, decrement: float) -> float:
    factor = max(1.0, 50.0 - dist)
    return factor * decrement / (350.0 if in_poss else 250.0)


def clamp_fitness(value: float) -> float:
    return min(99.0, max(0.0, value))


def stat_modifier(behaviour, aggression, personality, fitness, sharpness, morale) -> float:
    pers = behaviour / 50 + aggression / 60 + personality / 120 + 97.5
    pers_factor = min(1.02, max(0.98, pers / 100))
    fitness_pow = ((100 - fitness) * 0.01) ** 2.2
    sharp_term = 1 + (sharpness - 95) * 0.002
    morale_term = (0.945 + morale * 0.00075) * (1 - fitness_pow)
    return max(0.92, sharp_term * morale_term * pers_factor)


def injury_band(roll: int):
    if roll <= 2:
        return ("severe", 4)
    if roll <= 11:
        return ("mid", 8, 4)
    if roll <= 39:
        return ("low", 12, 12)
    return ("mild", 24, 24)


class PlayerFitnessReferenceTest(unittest.TestCase):
    def test_fitness_delta(self) -> None:
        self.assertAlmostEqual(fitness_delta(15, True, -10.0), 35 * -10 / 350)
        self.assertAlmostEqual(fitness_delta(15, False, -10.0), 35 * -10 / 250)
        self.assertAlmostEqual(fitness_delta(80, True, -10.0), 1 * -10 / 350)
        self.assertEqual(clamp_fitness(120), 99.0)
        self.assertEqual(clamp_fitness(-5), 0.0)

    def test_stat_modifier(self) -> None:
        value = stat_modifier(5, 6, 12, 100.0, 95.0, 50.0)
        # fitness 100 -> pow 0; sharpness 95 -> term 1; morale term 0.9825
        self.assertAlmostEqual(value, 0.9825 * 0.98, places=6)
        self.assertGreaterEqual(stat_modifier(0, 0, 0, 0.0, 0.0, 0.0), 0.92)

    def test_injury_bands(self) -> None:
        self.assertEqual(injury_band(0)[0], "severe")
        self.assertEqual(injury_band(2)[0], "severe")
        self.assertEqual(injury_band(3)[0], "mid")
        self.assertEqual(injury_band(11)[0], "mid")
        self.assertEqual(injury_band(12)[0], "low")
        self.assertEqual(injury_band(39)[0], "low")
        self.assertEqual(injury_band(40)[0], "mild")

    def test_bodies_pin_constants(self) -> None:
        checks = {
            "Player.ApplyFitnessChange(float).csbody": ("99f", "CheckForReturnFromInjury()"),
            "Player.ApplyFitnessChange(int,bool).csbody": ("350f", "250f", "50f - distanceFromBall"),
            "Player.GetNewStatModifier().csbody": ("97.5f", "2.2f", "1.02f", "0.92f"),
            "Player.CheckForReturnFromInjury().csbody": ("60f", "_injuryIndex = -1"),
            "Player.InjurePlayer(sbyte).csbody": ("_fitness = 10f", "_matchSharpness -= 10f"),
            "Player.IsAcademyPlayer().csbody": ("_clubID < -9", "_currentClub"),
            "InjuryData.GetRandomInjury(bool).csbody": ("Range(0, 100)", "Range(0, 24)"),
        }
        for name, tokens in checks.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, f"{name}: {token}")


if __name__ == "__main__":
    unittest.main()
