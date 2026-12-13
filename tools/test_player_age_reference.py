#!/usr/bin/env python3
"""Player.GetAge parity against the decoded IL2CPP body (issue #7).

Decoded at RVA 0x106e274 in libil2cpp.so: age = today.Year - dob.Year,
minus 1 when today.DayOfYear < dob.DayOfYear, where dob is the DateTime
at Player+0xa8 and today is DateManager's static gameDate. The test runs
that algorithm over the ESPN reference birthdates in
analysis/player-age-reference.json at the game start date
(DateManager consts: 2025-06-23) and pins the leap-year DayOfYear edge.
"""

from __future__ import annotations

import json
import unittest
from datetime import date
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
REFERENCE = REPO / "analysis" / "player-age-reference.json"
GAME_START = date(2025, 6, 23)


def age_at(dob: date, today: date) -> int:
    age = today.year - dob.year
    if today.timetuple().tm_yday < dob.timetuple().tm_yday:
        age -= 1
    return age


class PlayerAgeReferenceTest(unittest.TestCase):
    def test_reference_birthdates_have_sane_ages_at_game_start(self):
        data = json.loads(REFERENCE.read_text(encoding="utf-8"))
        players = data["jogadores"]
        self.assertGreater(len(players), 0)
        for entry in players:
            dob = date.fromisoformat(entry["nascimento"])
            age = age_at(dob, GAME_START)
            self.assertTrue(16 <= age <= 50, f"{entry['nome']}: idade implausível {age}")

    def test_specific_known_ages(self):
        data = json.loads(REFERENCE.read_text(encoding="utf-8"))
        by_name = {p["nome"]: date.fromisoformat(p["nascimento"]) for p in data["jogadores"]}
        self.assertEqual(age_at(by_name["A.Marchesín"], GAME_START), 37)
        self.assertEqual(age_at(by_name["J.Ruiz"], GAME_START), 18)

    def test_leap_year_day_of_year_edge(self):
        dob = date(2000, 2, 29)
        self.assertEqual(age_at(dob, date(2025, 2, 28)), 24)
        self.assertEqual(age_at(dob, date(2025, 3, 1)), 25)


if __name__ == "__main__":
    unittest.main()
