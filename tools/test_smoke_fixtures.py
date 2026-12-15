import tempfile
import unittest
from pathlib import Path

from smoke_fixtures import RECORD, Result, next_fixture, verify_saved


class SmokeFixtureTest(unittest.TestCase):
    def test_requires_same_fixture_and_allows_a_real_nil_draw(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "fixtures"
            played = RECORD.pack(1, 12, 45600, 1, 0, 1, 0, 0, 0, 0, 5, 8, 0)
            other_club = RECORD.pack(1, 13, 45600, 1, 0, 1, 2, 0, 0, 0, 6, 7, 0)
            upcoming = RECORD.pack(1, 14, 45601, 1, 0, 0, 0, 0, 0, 0, 5, 9, 0)
            expected = Result.from_log("1 12 45600 5 8 1 0 0 0 0")
            path.write_bytes(played + other_club + upcoming)
            self.assertEqual(next_fixture(verify_saved(path, expected), 5, 45600).game, 14)

            for data in (other_club, played + played, played + b"a", b""):
                with self.subTest(size=len(data)):
                    path.write_bytes(data)
                    with self.assertRaises(ValueError):
                        verify_saved(path, expected)

            path.write_bytes(played[:15] + b"\x01" + played[16:])
            with self.assertRaisesRegex(ValueError, "placar divergente"):
                verify_saved(path, expected)
