#!/usr/bin/env python3
"""GetTargetDates round-table reference (#28).

Pins the TargetDate tables decoded from the switch at
0xf62800 in libil2cpp.so (compID-104 jump table at
0xf62848): ChampionsLeague case at 0xf62c6c (27 entries),
EuropaLeague at 0xf630dc (26), and the shared
EuropaConference/Copa case at 0xf62858 (28). Tuple form is
(week, DayOfWeek, matchCount, round); zero-count entries
are the round-byte-only pads the binary leaves zeroed.
"""

from __future__ import annotations

import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BODY = REPO / "tools" / "patches" / "bodies" / "FixtureManager.GetTargetDates.csbody"
DOW = {"Sunday": 0, "Monday": 1, "Tuesday": 2, "Wednesday": 3,
       "Thursday": 4, "Friday": 5, "Saturday": 6}

CHAMPIONS = [
    (2, 2, 6, 1), (3, 2, 6, 1), (0, 0, 0, 2), (0, 0, 0, 2),
    (12, 2, 9, 3), (12, 3, 9, 3), (14, 2, 9, 3), (14, 3, 9, 3),
    (17, 2, 9, 3), (17, 3, 9, 3), (19, 2, 9, 3), (19, 3, 9, 3),
    (22, 2, 9, 3), (22, 3, 9, 3), (24, 2, 9, 3), (24, 3, 9, 3),
    (30, 2, 18, 3), (0, 0, 0, 3),
    (33, 2, 8, 4), (34, 2, 8, 4), (36, 2, 8, 5), (37, 2, 8, 5),
    (41, 2, 4, 6), (42, 2, 4, 6), (44, 3, 2, 7), (45, 3, 2, 7),
    (47, 6, 1, 8),
]
EUROPA = [
    (2, 2, 8, 1), (4, 2, 8, 1),
    (12, 2, 9, 2), (12, 3, 9, 2), (14, 2, 9, 2), (14, 3, 9, 2),
    (17, 2, 9, 2), (17, 3, 9, 2), (19, 2, 9, 2), (19, 3, 9, 2),
    (22, 2, 9, 2), (22, 3, 9, 2), (24, 2, 9, 2), (24, 3, 9, 2),
    (30, 2, 9, 2), (30, 3, 9, 2), (31, 3, 18, 2),
    (0, 0, 0, 3), (0, 0, 0, 3), (0, 0, 0, 4), (0, 0, 0, 4),
    (0, 0, 0, 5), (0, 0, 0, 5),
    (44, 3, 2, 6), (45, 3, 2, 6), (47, 6, 1, 7),
]
SHARED = [
    (12, 2, 8, 1), (12, 3, 8, 1), (14, 2, 8, 1), (14, 3, 8, 1),
    (17, 2, 8, 1), (17, 3, 8, 1), (19, 2, 8, 1), (19, 3, 8, 1),
    (22, 2, 8, 1), (22, 3, 8, 1), (24, 2, 8, 1), (24, 3, 8, 1),
    (30, 2, 8, 1), (30, 3, 8, 1), (31, 3, 16, 1),
    (33, 2, 8, 2), (34, 2, 8, 2), (36, 2, 8, 3), (37, 2, 8, 3),
    (41, 2, 4, 4), (42, 2, 4, 4), (44, 3, 2, 5), (45, 3, 2, 5),
    (47, 6, 1, 6),
    (0, 0, 0, 0), (0, 0, 0, 0), (0, 0, 0, 0), (0, 0, 0, 0),
]


def tables(text: str) -> dict[str, list[tuple[int, int, int, int]]]:
    # Split the three return blocks by their condition.
    blocks = re.findall(
        r"if \(competitionID == (?P<cond>[^)]+)\)\s*\{\s*return new TargetDate\[\]\s*\{(?P<body>.*?)\};",
        text, re.S)
    out = {}
    for cond, body in blocks:
        entries = [
            (int(w), DOW[d], int(c), int(r))
            for w, d, c, r in re.findall(
                r"Td\((\d+), DayOfWeek\.(\w+), (\d+), (\d+)\)", body)
        ]
        out[cond.strip()] = entries
    return out


class GetTargetDatesReferenceTest(unittest.TestCase):
    def test_tables_match_binary_switch(self) -> None:
        found = tables(BODY.read_text(encoding="utf-8"))
        self.assertEqual(found["CompetitionID.ChampionsLeague"], CHAMPIONS)
        self.assertEqual(found["CompetitionID.EuropaLeague"], EUROPA)
        shared_key = ("CompetitionID.EuropaConference || "
                      "competitionID == CompetitionID.Copa")
        self.assertEqual(found[shared_key], SHARED)

    def test_fixture_totals_per_competition(self) -> None:
        # League-phase totals are round-robin sized:
        # Champions round 3: 36 teams x 7 matches / 2 = 126.
        champs_r3 = sum(c for _, _, c, r in CHAMPIONS if r == 3)
        self.assertEqual(champs_r3, 126)
        europa_r2 = sum(c for _, _, c, r in EUROPA if r == 2)
        self.assertEqual(europa_r2, 144)
        shared_r1 = sum(c for _, _, c, r in SHARED if r == 1)
        self.assertEqual(shared_r1, 128)

    def test_default_returns_null(self) -> None:
        self.assertIn("return null;", BODY.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
