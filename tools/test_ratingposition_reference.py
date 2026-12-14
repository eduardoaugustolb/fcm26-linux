#!/usr/bin/env python3
"""GetRatingForPositionFromStats coord table + GetPotential GK branch.

Decoded from libil2cpp.so @0x106d948 (coord per position, then the
location rating) and @0x106d814 (GK potential (7+gk*0.35)*1.025,
otherwise position rating over (7+stat*0.35) scores). The coord
table is self-consistent with the GetPosForPitchCoord zones.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
POSITION_BODY = REPO / "tools" / "patches" / "bodies" / "Player.GetRatingForPositionFromStats.csbody"
POTENTIAL_BODY = REPO / "tools" / "patches" / "bodies" / "Player.GetPotential.csbody"

GK, CB, LB, RB, LWB, RWB, CDM, CM, LM, RM, CAM, LW, RW, CF = range(14)

COORDS = {
    CB: (10, 6), LB: (3, 8), RB: (17, 8), LWB: (3, 11), RWB: (17, 11),
    CDM: (10, 12), CM: (10, 14), LM: (3, 15), RM: (17, 15), CAM: (10, 16),
    LW: (3, 19), RW: (17, 19), CF: (10, 22),
}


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


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def gk_potential(goalkeeping: int) -> float:
    return f32(f32(7.0 + f32(f32(goalkeeping) * f32(0.35))) * f32(1.025))


class RatingPositionReferenceTest(unittest.TestCase):
    def test_coords_classify_to_their_position(self) -> None:
        for pos, (x, y) in COORDS.items():
            # Binary quirk: the CAM coord (10,16) sits in the CM zone
            # (y<17), so CAM ratings use the CM weights.
            expected = CM if pos == CAM else pos
            self.assertEqual(get_pos(x, y), expected, f"pos {pos} coord {(x, y)}")

    def test_gk_potential_formula(self) -> None:
        self.assertAlmostEqual(gk_potential(0), 7.175, places=4)
        self.assertAlmostEqual(gk_potential(100), 43.05, places=4)
        self.assertGreater(gk_potential(255), gk_potential(100))

    def test_position_body_table_matches(self) -> None:
        text = POSITION_BODY.read_text(encoding="utf-8")
        for x, y in COORDS.values():
            self.assertIn(f"new PitchCoord({x}, {y})", text)

    def test_potential_body_branches(self) -> None:
        text = POTENTIAL_BODY.read_text(encoding="utf-8")
        self.assertIn("PlayingPosition.GK", text)
        self.assertIn("1.025f", text)
        self.assertIn("GetRatingForPositionFromStats", text)


if __name__ == "__main__":
    unittest.main()
