#!/usr/bin/env python3
"""GenerateReceiverCoverageValues reference (#27).

Mirrors the decoded loops at 0xee3b40: per-player value =
clamp(receiver * (1.1 - (1-pace*zoneMult)*(dist+1)*falloff),
0.1, 200) with zone multipliers from the clamped-origin
bands (attack: x<4 -> 0.002, else y<=18 -> 0.00075, else
0.00125; defense live: x<4 or x>=17 -> 0.002 else 0.00075;
defense non-live: x<4 -> 0.002 else 0.00075), DistanceTrue
in live matches and Distance otherwise. Structural pins
bind the constants and branches in the shipped C# body.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"
COVERAGE = BODIES / "MatchEngine.GenerateReceiverCoverageValues.csbody"

# GetPositionOrigin template rows (posNum 1..10) from the
# bodied FormationManager shape used by the live-origin calls.
ORIGINS = {
    1: (3, 6), 2: (8, 4), 3: (12, 4), 4: (17, 6), 5: (5, 10),
    6: (15, 10), 7: (3, 13), 8: (17, 13), 9: (7, 19), 10: (13, 19),
}


def distance_true(a, b) -> int:
    return abs(a[0] - b[0]) + abs(a[1] - b[1])


def distance(a, b) -> int:
    return abs(a[1] - b[1]) + (abs(a[0] - b[0]) >> 1)


def attack_zone(pos) -> float:
    if pos[0] < 4:
        return 0.002
    return 0.00075 if pos[1] <= 18 else 0.00125


def defense_zone(pos, live: bool) -> float:
    if live:
        return 0.002 if (pos[0] < 4 or pos[0] >= 17) else 0.00075
    return 0.002 if pos[0] < 4 else 0.00075


def cover_value(recv: float, pace: float, zone: float, dist: int, falloff: float) -> float:
    value = recv * (1.1 - (1 - pace * zone) * (dist + 1) * falloff)
    return max(0.1, min(200.0, value))


def coverage(recv: float, pace: float, dest, live: bool, attack: bool, falloff=0.1):
    # Index arrays hold running totals (cumulative), per
    # the stores at 0xee4068/0xee4360.
    total = 0.0
    values = []
    for i in range(1, 11):
        pos = ORIGINS[i]
        zone = attack_zone(pos) if attack else defense_zone(pos, live)
        dist = distance_true(pos, dest) if live else distance(pos, dest)
        value = cover_value(recv, pace, zone, dist, falloff)
        total += value
        values.append(total)
    return total, values


class CoverageReferenceTest(unittest.TestCase):
    def test_zone_bands(self) -> None:
        self.assertEqual(attack_zone((3, 20)), 0.002)
        self.assertEqual(attack_zone((10, 18)), 0.00075)
        self.assertEqual(attack_zone((10, 19)), 0.00125)
        self.assertEqual(defense_zone((3, 10), True), 0.002)
        self.assertEqual(defense_zone((16, 10), True), 0.00075)
        self.assertEqual(defense_zone((17, 10), True), 0.002)
        self.assertEqual(defense_zone((17, 10), False), 0.00075)
        self.assertEqual(defense_zone((3, 10), False), 0.002)

    def test_value_clamps(self) -> None:
        self.assertEqual(cover_value(20.0, 30.0, 0.002, 40, 0.1), 0.1)
        self.assertEqual(cover_value(500.0, 0.0, 0.0, 0, 0.1), 200.0)
        near = cover_value(20.0, 30.0, 0.00075, 2, 0.1)
        self.assertGreater(near, 15.0)

    def test_loop_totals_are_sane(self) -> None:
        dest = (10, 20)
        atk_total, atk_values = coverage(21.0, 31.5, dest, live=False, attack=True)
        def_total, def_values = coverage(21.0, 31.5, dest, live=False, attack=False)
        self.assertGreater(atk_total, 25.0)
        self.assertLess(atk_total, 220.0)
        self.assertGreater(def_total, 25.0)
        # cumulative indices are non-decreasing and end at the total
        self.assertEqual(atk_values[-1], atk_total)
        self.assertTrue(all(b >= a for a, b in zip(atk_values, atk_values[1:])))

    def test_live_uses_true_distance(self) -> None:
        dest = (10, 20)
        live_total, _ = coverage(21.0, 31.5, dest, live=True, attack=True)
        sim_total, _ = coverage(21.0, 31.5, dest, live=False, attack=True)
        self.assertNotEqual(live_total, sim_total)

    def test_body_pins(self) -> None:
        text = COVERAGE.read_text(encoding="utf-8")
        for token in (
            "new float[10]", "0.002f", "0.00075f", "0.00125f", "1.1f",
            "200f", "0.1f", "DistanceTrue(passDestLoc)", "Distance(passDestLoc)",
            "GetLivePositionOrigin", "GetLiveDefPositionOrigin",
            "GetReceiverAttackValue", "GetReceiverDefensiveValue",
            "GetSquadModifier(_teamOnBall)", "GetSquadModifier(1 - _teamOnBall)",
            "DiarySession.attackingCentrally", "DiarySession.attackingWideAreas",
            "DiarySession.defendingCentrally", "DiarySession.defendingWideAreas",
            "GetOurTacticalEffectiveness(session)", "GetOppTacticalEffectiveness(session)",
            "CoverageModifier.CentralPass", "CoverageModifier.None",
            "possCovIndices[i] = possCoverage", "offCovIndices[i] = offCoverage",
        ):
            self.assertIn(token, text)

    def test_tactical_bodies_pin(self) -> None:
        ours = (BODIES / "MatchEngine.GetOurTacticalEffectiveness.csbody").read_text(encoding="utf-8")
        self.assertIn("halfTimeTeamTalkDefendingBoost", ours)
        self.assertIn("halfTimeTeamTalkAttackingBoost", ours)
        self.assertIn("0.05f", ours)
        opp = (BODIES / "MatchEngine.GetOppTacticalEffectiveness.csbody").read_text(encoding="utf-8")
        self.assertIn("return 1f;", opp)


if __name__ == "__main__":
    unittest.main()
