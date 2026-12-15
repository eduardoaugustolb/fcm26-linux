#!/usr/bin/env python3
"""Goal-distribution mirror (#19, coverage #27).

Replays the decoded tick chain in Python with synthetic
squads: GetAreaForZone dispatch (@0xee0914), the
CheckForChallenge roll (@0xee2574 constants) including
the coverage pre-pass totals (@0xee3b40, #27) for
build-up play, and the Shoot probability/bands (@0xededdc)
for Shooting areas. Seeded RNG keeps the run reproducible.
Asserts the decoded formulas produce plausible football
scores (non-trivial share of matches with goals, mean total
in a sane band) rather than the collapsed 0-0 of the old
shapes. Mirrors only - the shipped C# is pinned separately
by the structural reference tests.
"""

from __future__ import annotations

import random
import unittest


def stat_value(base_level: float, cum_growth: float, byte: float) -> float:
    growth = base_level + cum_growth * (100 - base_level)
    return growth / 100 * (7 + 0.35 * byte)


class Player:
    def __init__(self, rng: random.Random) -> None:
        self.finishing = stat_value(70, 0.5, rng.uniform(60, 88))
        self.goalkeeping = stat_value(70, 0.5, rng.uniform(60, 88))
        self.defense = stat_value(70, 0.5, rng.uniform(60, 88))
        self.attacking = stat_value(70, 0.5, rng.uniform(60, 88))
        self.pace_byte = rng.uniform(50, 90)


def area(x: int, y: int) -> str:
    if y > 28:
        return "Possession"
    if y <= 10:
        return "Defense"
    if y <= 17:
        return "Possession"
    if y <= 20:
        return "Penetrate" if 4 <= x < 17 else "CrossLong"
    if y <= 22:
        return "AttackingLong" if 4 <= x < 17 else "CrossLong"
    if y <= 24:
        return "AttackingMid" if 4 <= x < 17 else "CrossLong"
    if y == 25:
        return "AttackingShort" if 4 <= x < 17 else "CrossShort"
    if y == 26:
        if x < 4 or x > 16:
            return "CrossShort"
        return "CrossMax" if x in (4, 16) else "Shooting"
    if y == 27:
        if x < 4 or x > 16:
            return "CrossShort"
        return "CrossMax" if x < 6 or x >= 15 else "Shooting"
    if x < 4 or x > 16:
        return "CrossShort"
    return "CrossMax" if x < 8 or x >= 13 else "Shooting"


# Template live origins for _activePlayers[1..10] (the
# bodied FormationManager shape the coverage loops read).
ORIGINS = [(3, 6), (8, 4), (12, 4), (17, 6), (5, 10),
           (15, 10), (3, 13), (17, 13), (7, 19), (13, 19)]


def coverage_total(squad, dest, attack: bool) -> float:
    # Non-live GenerateReceiverCoverageValues loop (#27):
    # falloff 0.1, Distance (not True), zone bands by
    # clamped x/y, receiver stat as the cached template.
    total = 0.0
    for player, pos in zip(squad[1:11], ORIGINS):
        if attack:
            zone = 0.002 if pos[0] < 4 else (0.00075 if pos[1] <= 18 else 0.00125)
            recv = player.attacking
        else:
            zone = 0.002 if pos[0] < 4 else 0.00075
            recv = player.defense
        pace = 7 + 0.35 * player.pace_byte
        dist = abs(dest[1] - pos[1]) + (abs(dest[0] - pos[0]) >> 1)
        value = recv * (1.1 - (1 - pace * zone) * (dist + 1) * 0.1)
        total += max(0.1, min(200.0, value))
    return total


def challenge(rng, atk, dfn, ball_x, ball_y, target_x, target_y, pd):
    in_width = 4 <= ball_x <= 16
    dist = max(0.0, min(20.0, 29 + abs(target_x - 10) - target_y))
    t1 = 0.08 if in_width else 0.06
    t2 = 0.10 if in_width else 0.05
    height = min(1.6, 1 + (12 - target_y) * 0.02)
    s22 = max(0.2, 1 + t1 * (target_y - 18)) + (6.0 if in_width else 1.0) / max(dist, 0.0001) + t2 * pd
    atk_rating = sum(p.attacking for p in atk) / len(atk)
    def_rating = sum(p.defense for p in dfn) / len(dfn)
    dest = (target_x, target_y)
    cov_atk = coverage_total(atk, dest, True)
    cov_def = coverage_total(dfn, dest, False)
    complete = (1.4 - 0.08 * pd) * height * (cov_atk + 2 * atk_rating)
    threshold = complete + s22 * (cov_def + 2 * def_rating)
    return rng.uniform(0, threshold) <= complete


def shoot(rng, scorer, keeper, atk_rating, def_rating, x, y):
    dist_factor = min(0.85, 2.6 / (2.6 ** (29 - y) + 2.5 ** (10 - x)))
    modifier = 0.6 * dist_factor
    atk_power = scorer.finishing * 3 + atk_rating
    def_power = keeper.goalkeeping * 3 + def_rating
    prob = atk_power / def_power * modifier * 100
    roll = rng.randint(0, 99)
    if prob > roll:
        return "goal"
    if roll <= 84:
        return "save"
    if roll <= 95:
        return "corner"
    return "parry"


def simulate_match(rng, home, away):
    squads = [home, away]
    ball_x, ball_y = 10, 14
    team = 0
    goals = [0, 0]
    for _tick in range(900):
        zone = area(ball_x, ball_y)
        atk = squads[team]
        dfn = squads[1 - team]
        atk_rating = sum(p.attacking for p in atk) / len(atk)
        def_rating = sum(p.defense for p in dfn) / len(dfn)
        if zone == "Shooting":
            scorer = max(atk, key=lambda p: p.finishing)
            keeper = dfn[0]
            result = shoot(rng, scorer, keeper, atk_rating, def_rating, ball_x, ball_y)
            if result == "goal":
                goals[team] += 1
                team = 1 - team
                ball_x, ball_y = 10, 14
            elif result == "save":
                team = 1 - team
                ball_x, ball_y = 10, 28 - ball_y
            elif result == "corner":
                ball_y = 28
            else:  # parry: rebound shot next tick, simplify to a save
                team = 1 - team
                ball_x, ball_y = 10, 28 - ball_y
            continue
        # build-up: advance toward target zone by tactic band
        if zone in ("Defense", "Possession"):
            target_y = min(28, ball_y + rng.randint(2, 7))
        elif zone in ("Penetrate", "AttackingLong", "AttackingMid"):
            target_y = min(28, ball_y + rng.randint(1, 10))
        else:  # crosses
            target_y = min(28, ball_y + rng.randint(0, 4))
        target_x = rng.randint(4, 16)
        pd = target_y - ball_y
        if challenge(rng, atk, dfn, ball_x, ball_y, target_x, target_y, pd):
            ball_x, ball_y = target_x, target_y
        else:
            team = 1 - team
            ball_x, ball_y = 20 - target_x, 28 - target_y
    return goals


class GoalDistributionReferenceTest(unittest.TestCase):
    def test_decoded_formulas_produce_plausible_scores(self) -> None:
        rng = random.Random(20261215)
        totals = []
        home_goals = 0
        scoreless = 0
        for _match in range(30):
            home = [Player(rng) for _ in range(11)]
            away = [Player(rng) for _ in range(11)]
            goals = simulate_match(rng, home, away)
            totals.append(sum(goals))
            home_goals += goals[0]
            if sum(goals) == 0:
                scoreless += 1
        mean_total = sum(totals) / len(totals)
        print(f"mirror sims: mean total goals={mean_total:.2f} scoreless={scoreless}/30 home_goals={home_goals}")
        self.assertGreaterEqual(mean_total, 0.8)
        self.assertLessEqual(mean_total, 5.0)
        self.assertLessEqual(scoreless, 10)
        self.assertGreater(home_goals, 0)


if __name__ == "__main__":
    unittest.main()
