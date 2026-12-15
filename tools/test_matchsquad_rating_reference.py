#!/usr/bin/env python3
"""MatchSquad rating reference (#19).

The three raters share the template decoded at 0xfb55a8
(defense), 0xfb5878 (midfield/possession) and 0xfb5b48
(attack): uninitialised -> 0, cache reuse only when both
flags are set and the cache is >= 0, positions 1..10 averaged
with per-stat PitchCoord.y weighting tables. This pins the
weighted-average mirror and the cache tokens in the bodies.
"""

from __future__ import annotations

import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODIES = REPO / "tools" / "patches" / "bodies"

DEFENSE_W = [0, 100, 100, 100, 90, 90, 80, 70, 60, 40, 30, 10, 10, 10, 10, 10]


def weighted_average(stats, origin_ys, table):
    total = 0.0
    weights = 0.0
    for stat, y in zip(stats, origin_ys):
        w = table[max(7, min(22, y)) - 7]
        if stat is not None:
            total += w * stat
        weights += w
    return total / weights if weights else 0.0


class MatchSquadRatingReferenceTest(unittest.TestCase):
    def test_weighted_average_mirror(self) -> None:
        stats = [50.0] * 10
        ys = [6, 4, 4, 6, 10, 10, 13, 13, 19, 19]
        self.assertAlmostEqual(weighted_average(stats, ys, DEFENSE_W), 50.0)
        self.assertAlmostEqual(weighted_average([None] * 10, ys, DEFENSE_W), 0.0)
        self.assertAlmostEqual(weighted_average([], [], DEFENSE_W), 0.0)

    def test_rater_bodies_pin_caches_and_weightings(self) -> None:
        expectations = {
            "MatchSquad.GetDefensiveRating(bool,bool).csbody": (
                "cachedDefenseRatingWithModsAndMentality", "GetDefenseWeighting", "GetDefense("),
            "MatchSquad.GetAttackRating(bool,bool).csbody": (
                "cachedAttackRatingWithModsAndMentality", "GetAttackWeighting", "GetAttacking("),
            "MatchSquad.GetMidRating(bool,bool).csbody": (
                "cachedMidfieldRatingWithModsAndMentality", "GetMidfieldWeighting", "GetPossession("),
        }
        for name, tokens in expectations.items():
            text = (BODIES / name).read_text(encoding="utf-8")
            for token in tokens:
                self.assertIn(token, text, name)
            self.assertIn("!_initialised", text, name)
            self.assertIn(">= 0f", text, name)

    def test_clear_cache_sentinel(self) -> None:
        text = (BODIES / "MatchSquad.ClearCachedRatings().csbody").read_text(encoding="utf-8")
        self.assertIn("cachedDefenseRatingWithModsAndMentality = -1f", text)
        self.assertIn("cachedMidfieldRatingWithModsAndMentality = -1f", text)
        self.assertIn("cachedAttackRatingWithModsAndMentality = -1f", text)


if __name__ == "__main__":
    unittest.main()
