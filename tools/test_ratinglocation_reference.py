#!/usr/bin/env python3
"""GetRatingForLocationFromStats reference against the decoded body.

The body at 0x107b628 calls FormationManager.GetPosForPitchCoord
(type-init guards block direct Unicorn execution), so this pins the
decoded per-position weighted sums and crossing tail with float32
rounding at every operation, and binds them to the shipped C# body.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "Player.GetRatingForLocationFromStats.csbody"

GK, CB, LB, RB, LWB, RWB, CDM, CM, LM, RM, CAM, LW, RW, CF = range(14)
WIDE = {LB, RB, LWB, RWB, LM, RM, LW, RW}


def f32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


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


def rating(loc, de_, mid, atk, fin, crs, pace) -> float:
    pos = get_pos(*loc)
    d, m, a, f, p = f32(de_), f32(mid), f32(atk), f32(fin), f32(pace)
    if pos == CB:
        r = f32(f32(m * 10.0) * f32(0.007))
        r = f32(r + f32(d * f32(0.9)))
        r = f32(r + f32(f32(a * 10.0) * f32(0.0015)))
        r = f32(r + f32(f32(f * 10.0) * f32(0.0015)))
    elif pos in (LB, RB):
        r = f32(f32(m * 20.0) * f32(0.0065))
        r = f32(r + f32(d * f32(0.8)))
        r = f32(r + f32(f32(a * 20.0) * f32(0.001)))
        r = f32(r + f32(f32(f * 20.0) * f32(0.0005)))
        r = f32(r + f32(f32(p * 20.0) * f32(0.002)))
    elif pos in (LWB, RWB):
        r = f32(f32(m * 20.0) * f32(0.003))
        r = f32(r + f32(d * f32(0.8)))
        r = f32(r + f32(f32(a * 20.0) * f32(0.0045)))
        r = f32(r + f32(f32(f * 20.0) * f32(0.001)))
        r = f32(r + f32(f32(p * 20.0) * f32(0.0015)))
    elif pos == CDM:
        r = f32(f32(d * 30.0) * f32(0.009))
        r = f32(r + f32(m * f32(0.7)))
        r = f32(r + f32(f32(a * 30.0) * f32(0.0005)))
        r = f32(r + f32(f32(f * 30.0) * f32(0.0005)))
    elif pos == CM:
        r = f32(f32(d * 20.0) * f32(0.0045))
        r = f32(r + f32(m * f32(0.8)))
        r = f32(r + f32(f32(a * 20.0) * f32(0.004)))
        r = f32(r + f32(f32(f * 20.0) * f32(0.0015)))
    elif pos in (LM, RM):
        r = f32(f32(d * 20.0) * f32(0.00325))
        r = f32(r + f32(m * f32(0.8)))
        r = f32(r + f32(f32(a * 20.0) * f32(0.00325)))
        r = f32(r + f32(f32(f * 20.0) * f32(0.002)))
        r = f32(r + f32(f32(p * 20.0) * f32(0.0015)))
    elif pos == CAM:
        r = f32(f32(d * 25.0) * f32(0.001))
        r = f32(r + f32(m * f32(0.75)))
        r = f32(r + f32(f32(a * 25.0) * f32(0.006)))
        r = f32(r + f32(f32(f * 25.0) * f32(0.0025)))
        r = f32(r + f32(f32(p * 25.0) * f32(0.0005)))
    elif pos in (LW, RW):
        r = f32(f32(m * 35.0) * f32(0.00125))
        r = f32(r + f32(a * f32(0.65)))
        r = f32(r + f32(f32(d * 35.0) * f32(0.00025)))
        r = f32(r + f32(f32(f * 35.0) * f32(0.007)))
        r = f32(r + f32(f32(p * 35.0) * f32(0.0015)))
    elif pos == CF:
        r = f32(f32(m * 40.0) * f32(0.0005))
        r = f32(r + f32(a * f32(0.6)))
        r = f32(r + f32(f32(d * 40.0) * f32(0.0003)))
        r = f32(r + f32(f32(f * 40.0) * f32(0.009)))
        r = f32(r + f32(f32(p * 40.0) * f32(0.0002)))
    else:
        r = 0.0
    crs_f = f32(crs)
    if pos in WIDE:
        if crs_f >= 75.0:
            r = f32(r * f32(1.01))
    else:
        if crs_f < 75.0:
            r = f32(r * f32(1.01))
    return r


class RatingLocationReferenceTest(unittest.TestCase):
    def test_zero_stats_give_zero(self) -> None:
        for loc in [(10, 6), (3, 8), (17, 19), (10, 22), (10, 1)]:
            self.assertEqual(rating(loc, 0, 0, 0, 0, 0, 0), 0.0)

    def test_defender_heavy_cb(self) -> None:
        value = rating((10, 6), 90, 50, 30, 40, 10, 50)
        self.assertGreater(value, 80.0)
        self.assertLess(value, 95.0)

    def test_crossing_tail_wide_vs_central(self) -> None:
        wide_low = rating((3, 8), 90, 50, 30, 40, 10, 50)
        wide_high = rating((3, 8), 90, 50, 30, 40, 90, 50)
        self.assertAlmostEqual(wide_high / wide_low, 1.01, places=5)
        central_low = rating((10, 6), 90, 50, 30, 40, 10, 50)
        central_high = rating((10, 6), 90, 50, 30, 40, 90, 50)
        self.assertAlmostEqual(central_low / central_high, 1.01, places=5)

    def test_csbody_weights_present(self) -> None:
        text = BODY.read_text(encoding="utf-8")
        for token in ("0.0065f", "0.00325f", "0.00125f", "0.0002f", "1.01f", "GetPosForPitchCoord"):
            self.assertIn(token, text)


if __name__ == "__main__":
    unittest.main()
