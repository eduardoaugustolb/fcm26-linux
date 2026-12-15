#!/usr/bin/env python3
"""Player.GetAge parity against the decoded IL2CPP body (issue #7).

Decoded at RVA 0x106e274 in libil2cpp.so: age = today.Year - dob.Year,
minus 1 when today.DayOfYear < dob.DayOfYear, where dob is the DateTime
at Player+0xa8 and GameDate's reference date). Synthetic birthdates cover
the rollover and the leap-year DayOfYear edge.
"""

from __future__ import annotations

import unittest
from datetime import date

GAME_START = date(2025, 6, 23)


def age_at(dob: date, today: date) -> int:
    age = today.year - dob.year
    if today.timetuple().tm_yday < dob.timetuple().tm_yday:
        age -= 1
    return age


class PlayerAgeReferenceTest(unittest.TestCase):
    def test_birthdays_before_on_and_after_game_start(self):
        self.assertEqual(age_at(date(1998, 6, 22), GAME_START), 27)
        self.assertEqual(age_at(date(1998, 6, 23), GAME_START), 27)
        self.assertEqual(age_at(date(1998, 6, 24), GAME_START), 26)

    def test_leap_year_day_of_year_edge(self):
        dob = date(2000, 2, 29)
        self.assertEqual(age_at(dob, date(2025, 2, 28)), 24)
        self.assertEqual(age_at(dob, date(2025, 3, 1)), 25)


if __name__ == "__main__":
    unittest.main()
