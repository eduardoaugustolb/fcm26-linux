#!/usr/bin/env python3
"""GetPosForPitchCoord reference against the decoded IL2CPP body.

The classifier at 0x15acdb4 cannot run in the Unicorn oracle on most
paths (IL2CPP type-init guards dereference runtime structures), so
this pins the decoded zone bands over the whole 21x29 pitch grid
with a Python mirror (Tweener-transcendental precedent) and binds it
to the shipped C# body with source assertions.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "FormationManager.GetPosForPitchCoord.csbody"

GK, CB, LB, RB, LWB, RWB, CDM, CM, LM, RM, CAM, LW, RW, CF = range(14)


def get_pos(x: int, y: int) -> int:
    if y < 2:
        return GK
    if 4 <= x <= 16:
        if y < 10:
            return CB
        if y < 14:
            return CDM
        if y < 17:
            return CM
        return CF if y > 19 else CAM
    if x <= 3:
        if y < 10:
            return LB
        if y < 14:
            return LWB
        return LW if y > 16 else LM
    if y < 10:
        return RB
    if y < 14:
        return RWB
    return RW if y > 16 else RM


class GetPosReferenceTest(unittest.TestCase):
    def test_zone_spot_checks(self) -> None:
        self.assertEqual(get_pos(10, 6), CB)
        self.assertEqual(get_pos(10, 0), GK)
        self.assertEqual(get_pos(10, 22), CF)
        self.assertEqual(get_pos(3, 19), LW)
        self.assertEqual(get_pos(17, 19), RW)
        self.assertEqual(get_pos(10, 14), CM)
        self.assertEqual(get_pos(4, 10), CDM)
        self.assertEqual(get_pos(16, 17), CAM)

    def test_full_grid_covers_all_positions(self) -> None:
        seen = {get_pos(x, y) for x in range(21) for y in range(29)}
        self.assertEqual(seen, set(range(14)))

    def test_csbody_matches_reference_bands(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for band in ("y < 2", "y < 10", "y < 14", "y < 17", "y > 19", "y > 16", "x >= 4 && x <= 16", "x <= 3"):
            self.assertIn(band, text)


if __name__ == "__main__":
    unittest.main()
