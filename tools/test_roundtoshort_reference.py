#!/usr/bin/env python3
"""Utils.RoundToShortFigure reference against the decoded IL2CPP body.

Divisor thresholds from @0x13ce414 and banker's quotient rounding
from @0x13ce5b0 (modf/floorf/ceilf via libm GOT shims). The helper
cannot run in the Unicorn oracle (libm PLT jumps leave the mapped
ELF), so this pins the decoded algorithm in Python and binds it to
the shipped C# body.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "Utils.RoundToShortFigure.csbody"

THRESHOLDS = [
    (99_000_000, 5_000_000), (50_000_000, 2_000_000), (10_000_000, 1_000_000),
    (5_000_000, 500_000), (1_000_000, 100_000), (500_000, 50_000),
    (100_000, 10_000), (50_000, 5_000), (10_000, 1_000), (5_000, 500),
    (1_000, 100),
]


def round_to_short(amount: float) -> float:
    divisor = 50.0
    for threshold, div in THRESHOLDS:
        if amount > threshold:
            divisor = float(div)
            break
    q = amount / divisor
    # Python round() is banker's rounding, like the binary's modf path
    return round(q) * divisor


class RoundToShortReferenceTest(unittest.TestCase):
    def test_known_values(self) -> None:
        self.assertEqual(round_to_short(12345678), 12000000)
        self.assertEqual(round_to_short(5000), 5000)   # divisor 50 -> q=100
        self.assertEqual(round_to_short(999), 1000)    # divisor 50 -> q=19.98 -> 20
        self.assertEqual(round_to_short(150000000), 150000000)
        self.assertEqual(round_to_short(0), 0)

    def test_bankers_tie(self) -> None:
        # divisor 500000 (amount > 5M): q = 12.5 exactly -> ties to even 12
        self.assertEqual(round_to_short(6250000), 6000000)
        # q = 13.5 -> ties to even 14
        self.assertEqual(round_to_short(6750000), 7000000)

    def test_csbody_thresholds(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for token in ("99000000f", "5000000f", "1000000f", "MidpointRounding.ToEven"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
