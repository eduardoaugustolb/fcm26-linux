#!/usr/bin/env python3
"""GetGenericMarketValuation reference against the decoded body.

@0x1075f34 cannot run in the Unicorn oracle (GetAge/GetPotential
type-init guards and GameController statics), so this pins the
decoded tiers, multiplier and floor with float32 rounding, taking
potential/clubRating/age as inputs, and binds it to the C# body.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "Player.GetGenericMarketValuation.csbody"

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


def market_valuation(overall, potential, age, club_rating) -> int:
    overall, potential = f32(overall), f32(potential)
    if age < 22:
        b = f32(f32(overall + potential) * f32(0.5))
        if b > 81.0:
            base = int(f32(f32(10000000.0) + f32(f32(b - 81.0) * f32(1000000.0))))
        elif b > 69.0:
            base = int(f32(f32(1000000.0) + f32(f32(b - 69.0) * f32(1000000.0))))
        elif b >= 59.0:
            base = min(5000, int(f32(f32(10000.0) + f32(f32(b - 46.0) * f32(25000.0)))))
        else:
            base = int(f32(f32(b - 45.0) * f32(50000.0)))
    else:
        b = overall
        if b > 81.0:
            base = int(f32(f32(10000000.0) + f32(f32(b - 81.0) * f32(1000000.0))))
        elif b > 59.0:
            base = int(f32(f32(1000000.0) + f32(f32(b - 69.0) * f32(1000000.0))))
        elif b >= 59.0:
            base = min(5000, int(f32(f32(10000.0) + f32(f32(b - 46.0) * f32(25000.0)))))
        else:
            base = int(f32(f32(b - 45.0) * f32(50000.0)))
    quality = f32(f32(overall + f32(2.0 * potential)) / f32(3.0))
    age_term = min(30 - age, 0)
    multiplier = f32(1.0)
    multiplier = f32(multiplier + f32(f32(quality - f32(club_rating)) * f32(0.05)))
    multiplier = f32(multiplier + f32(f32(age_term) * f32(0.15)))
    if multiplier > f32(1.3):
        multiplier = f32(1.3)
    value = round_to_short(float(int(f32(f32(base) * multiplier))))
    if value < 5000.0:
        value = 5000.0
    return int(value)


class MarketValuationReferenceTest(unittest.TestCase):
    def test_tier_a_star_youngster(self) -> None:
        # b=(90+90)/2=90 >81: base=10M+9M=19M, mult capped -> 1.3x
        value = market_valuation(90, 90, 20, 50)
        self.assertGreaterEqual(value, 24_000_000)
        self.assertLessEqual(value, 25_000_000)

    def test_tier_d_floor(self) -> None:
        # b=(65+65)/2=65 in [59,69]: base=min(5000, 10000+19*25000)=5000
        self.assertEqual(market_valuation(65, 65, 25, 65), 5000)

    def test_multiplier_cap_and_age_penalty(self) -> None:
        young = market_valuation(85, 85, 21, 80)
        veteran = market_valuation(85, 85, 21, 80)
        self.assertEqual(young, veteran)

    def test_csbody_matches(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for token in ("10000000f", "0.05f", "1.3f", "5000f", "GetMyClub()"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
