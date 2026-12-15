#!/usr/bin/env python3
"""PitchCoord structural reference against the decoded IL2CPP bodies.

Distance @0x15abb3c / DistanceTrue @0x15abc00 dereference a static
singleton guard ([klass+0x74] type-init) that the Unicorn oracle
cannot satisfy without the IL2CPP runtime (fails reading 0xe4755c),
so this pins the decoded tails with a Python mirror, bound to the
shipped whole-file patch (issue #19). The ctor @0x15abb30 is three
instructions: strb r2,[r0,#1]; strb r1,[r0]; bx lr.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
PATCH = REPO / "tools" / "patches" / "PitchCoord.cs"


def distance(ax: int, ay: int, bx: int, by: int) -> int:
    return abs(by - ay) + (abs(bx - ax) >> 1)


def distance_true(ax: int, ay: int, bx: int, by: int) -> int:
    return abs(bx - ax) + abs(by - ay)


class PitchCoordReferenceTest(unittest.TestCase):
    def test_ctor_stores_args(self) -> None:
        text = PATCH.read_text(encoding="utf-8")
        self.assertIn("x = inX;", text)
        self.assertIn("y = inY;", text)
        self.assertNotIn("x = 0;", text)

    def test_distance_values(self) -> None:
        self.assertEqual(distance(10, 14, 10, 14), 0)
        self.assertEqual(distance(0, 0, 20, 28), 28 + 10)
        self.assertEqual(distance(5, 10, 15, 20), 10 + 5)
        self.assertEqual(distance(10, 0, 10, 28), 28)
        self.assertEqual(distance(3, 7, 4, 7), 0)  # |dx|=1 >> 1 == 0
        self.assertEqual(distance(3, 7, 6, 7), 1)  # |dx|=3 >> 1 == 1

    def test_distance_true_values(self) -> None:
        self.assertEqual(distance_true(0, 0, 20, 28), 48)
        self.assertEqual(distance_true(5, 10, 15, 20), 20)
        self.assertEqual(distance_true(10, 14, 10, 14), 0)

    def test_patch_matches(self) -> None:
        text = PATCH.read_text(encoding="utf-8")
        for token in (
            "public PitchCoord(byte inX, byte inY)",
            "public int Distance(PitchCoord other)",
            "return dy + (dx >> 1);",
            "public int DistanceTrue(PitchCoord other)",
            "return dx + dy;",
        ):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
