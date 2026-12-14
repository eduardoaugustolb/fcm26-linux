#!/usr/bin/env python3
"""GetGenericPlayerValuation reference against the decoded body.

@0x1075584 cannot run in the Unicorn oracle (GetAge/GetPotential
guards and GameController statics), so this pins the decoded
branches, star factor, per-status scales and final rounding with
float32 rounding, taking potential/age/clubRating/star/avgWage as
inputs, and binds it to the shipped C# body.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "Player.GetGenericPlayerValuation.csbody"

NONE, FIRST, SECOND, RESERVES, PROSPECTS, SURPLUS = range(6)

THRESHOLDS = [
    (99_000_000, 5_000_000), (50_000_000, 2_000_000), (10_000_000, 1_000_000),
    (5_000_000, 500_000), (1_000_000, 100_000), (500_000, 50_000),
    (100_000, 10_000), (50_000, 5_000), (10_000, 1_000), (5_000, 500),
    (1_000, 100),
]


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def round_to_short(amount: float) -> float:
    divisor = 50.0
    for threshold, div in THRESHOLDS:
        if amount > threshold:
            divisor = float(div)
            break
    return round(amount / divisor) * divisor


def generic_valuation(overall, potential, age, club_rating, status, star, avg_wage, has_club=True) -> int:
    if not has_club:
        return 0
    overall, potential = f32(overall), f32(potential)
    if status == PROSPECTS:
        quality = f32(f32(f32(2.0 * overall) + potential) / f32(3.0))
        multiplier = f32(1.0 + f32(f32(quality - f32(club_rating)) * f32(0.05)))
        if multiplier < f32(0.04):
            multiplier = f32(0.04)
    elif overall > f32(club_rating):
        age_term = min(31 - age, 0)
        multiplier = f32(1.0 + f32(f32(overall - f32(club_rating)) * f32(0.04)))
        multiplier = f32(multiplier + f32(f32(age_term) * f32(0.2)))
        if multiplier > f32(1.3):
            multiplier = f32(1.3)
    else:
        quality = f32(f32(f32(2.0 * potential) + f32(4.0 * overall)) / f32(6.0))
        age_term = min(31 - age, 0)
        multiplier = f32(1.0 + f32(f32(quality - f32(club_rating)) * f32(0.06)))
        multiplier = f32(multiplier + f32(f32(age_term) * f32(0.2)))
        if multiplier < f32(0.04):
            multiplier = f32(0.04)
    low = 0.0 if overall >= 55.0 else f32(f32(60.0 - overall) / f32(20.0))
    multiplier = f32(multiplier - low)
    scaled = f32(multiplier * f32(0.9))
    if scaled < f32(0.04):
        scaled = f32(0.04)
    if star:
        star_factor = 2.0 if age < 30 else max(0.2, f32(f32(1.2) + f32(f32(30 - age) * f32(0.15))))
    else:
        star_factor = 1.0
    wage = f32(avg_wage)
    if status == FIRST:
        raw = f32(f32(scaled * f32(f32(f32(overall + potential) * f32(0.5)) * wage)) * f32(4.0))
        raw = f32(raw * f32(star_factor))
    elif status == SECOND:
        raw = f32(f32(scaled * f32(overall * wage)) * f32(4.0))
        raw = f32(raw * f32(star_factor))
    elif status == RESERVES:
        raw = f32(f32(scaled * f32(overall * wage)) * f32(5.0))
        raw = f32(raw * f32(star_factor))
    elif status == PROSPECTS:
        raw = f32(f32(scaled * f32(overall * wage)) * f32(2.0))
    else:
        quality = f32(f32(f32(2.0 * overall) + potential) / f32(3.0))
        raw = f32(f32(scaled * f32(quality * wage)) * f32(2.0))
    truncated = int(raw)
    if status == NONE:
        return truncated
    value = round_to_short(float(truncated))
    if value < 5000.0:
        value = 5000.0
    return int(value)


class GenericValuationReferenceTest(unittest.TestCase):
    def test_no_club_is_zero(self) -> None:
        self.assertEqual(generic_valuation(90, 90, 20, 50, FIRST, True, 200000, has_club=False), 0)

    def test_first_string_star_youngster_is_large(self) -> None:
        value = generic_valuation(85, 88, 21, 80, FIRST, True, 200000)
        self.assertGreater(value, 50_000_000)

    def test_none_status_skips_rounding_floor(self) -> None:
        # tiny wage -> truncated small value returned as-is (no 5000 floor)
        value = generic_valuation(50, 50, 25, 50, NONE, False, 1)
        self.assertLess(value, 5000)

    def test_prospects_branch(self) -> None:
        value = generic_valuation(70, 80, 19, 60, PROSPECTS, False, 100000)
        self.assertGreater(value, 0)

    def test_csbody_matches(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for token in ("0.05f", "0.04f", "1.3f", "IsStarPlayer()", "RoundToShortFigure", "SquadStatus.None"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
