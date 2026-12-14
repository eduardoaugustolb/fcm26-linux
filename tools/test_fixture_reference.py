#!/usr/bin/env python3
"""Differential oracle + structural reference for Fixture leaf bodies.

Decoded from libil2cpp.so (Fixture cluster, labels aligned):
  ctor          0x1083538  _round=1, _replay=-1, _gameID=-1
  SetMatchDate  0x1081460  DateTime pair stored at this+0x38
  GetMatchDate  0x1081470  DateTime pair loaded from this+0x38
  SetMatchStats 0x1082d68  strd at this+0x40 (+0x40 home, +0x44 away)
  GetTeamStats  0x1082d78  offset 0x40 if homeTeam else 0x44
  WentToPenalties 0x1082d8c  bytes at +0x1b/+0x1c
  IsCup         0x1083518  mask 0x3f2 over type at +0x28, t < 10
  GetWinner     0x1081ed8  literal branch order (see body)
  GetLoser      0x1081f3c  literal branch order, pens >=

Field offsets: _played +0x18, _homeScore +0x19, _awayScore +0x1a,
_homePenalties +0x1b, _awayPenalties +0x1c, _fixtureType +0x28,
_homeTeam +0x2c, _awayTeam +0x30, _matchDate +0x38,
homeTeamStats +0x40, awayTeamStats +0x44.

Oracle cases run the real ARM bodies under Unicorn; structural cases
pin the shipped C# bodies. Oracle skipped without extracted/.
"""

from __future__ import annotations

import struct
import unittest
from pathlib import Path

from tools import il2cpp_oracle as oracle

REPO = Path(__file__).resolve().parents[1]
ELF = oracle.DEFAULT_ELF
THIS = oracle.HEAP_BASE
HOME = THIS + 0x1000
AWAY = THIS + 0x2000


def _words(fields: dict[int, int]) -> dict[int, bytes]:
    return {THIS + off: struct.pack("<I", val & 0xFFFFFFFF) for off, val in fields.items()}


def _bytes(fields: dict[int, int]) -> dict[int, bytes]:
    return {THIS + off: struct.pack("<B", val & 0xFF) for off, val in fields.items()}


def run(rva: int, args: tuple[int, ...], writes: dict[int, bytes]) -> int:
    return oracle.run_function(ELF, rva, args=args, heap_writes=writes)


def ref_winner(played, hs, as_, hp, ap):
    if not played:
        return 0
    if hs == as_ and hp == ap:
        return 0
    if hs > as_:
        return HOME
    if hp > ap:
        return HOME
    return AWAY


def ref_loser(played, hs, as_, hp, ap):
    if not played:
        return 0
    if hs == as_ and hp == ap:
        return 0
    if hs < as_:
        return HOME
    if hp >= ap:
        return AWAY
    return HOME


@unittest.skipUnless(ELF.exists(), "libil2cpp.so ausente (sem extracted/)")
class FixtureOracleTests(unittest.TestCase):
    def test_iscup_matches_binary(self) -> None:
        for t in range(-2, 16):
            with self.subTest(t=t):
                got = run(0x1083518, (THIS,), _words({0x28: t}))
                want = 1 if (0 <= t < 10 and (0x3F2 >> t) & 1) else 0
                self.assertEqual(got, want)

    def test_went_to_penalties_matches_binary(self) -> None:
        for hp, ap in [(0, 0), (1, 0), (0, 3), (5, 5)]:
            with self.subTest(hp=hp, ap=ap):
                got = run(0x1082D8C, (THIS,), _bytes({0x1B: hp, 0x1C: ap}))
                self.assertEqual(got, 1 if (hp or ap) else 0)

    def test_get_team_stats_matches_binary(self) -> None:
        writes = _words({0x40: 111, 0x44: 222})
        self.assertEqual(run(0x1082D78, (THIS, 1), writes), 111)
        self.assertEqual(run(0x1082D78, (THIS, 0), writes), 222)
        self.assertEqual(run(0x1082D78, (THIS, 7), writes), 111)

    def test_get_winner_loser_match_binary(self) -> None:
        cases = [
            (0, 3, 1, 0, 0), (1, 3, 1, 0, 0), (1, 1, 3, 0, 0),
            (1, 2, 2, 0, 0), (1, 2, 2, 4, 3), (1, 2, 2, 3, 4),
            (1, 1, 2, 5, 1), (1, 2, 1, 1, 5), (1, 0, 0, 0, 0),
        ]
        for played, hs, as_, hp, ap in cases:
            with self.subTest(case=(played, hs, as_, hp, ap)):
                writes = {}
                writes.update(_bytes({0x18: played, 0x19: hs, 0x1A: as_, 0x1B: hp, 0x1C: ap}))
                writes.update(_words({0x2C: HOME, 0x30: AWAY}))
                self.assertEqual(run(0x1081ED8, (THIS,), writes), ref_winner(played, hs, as_, hp, ap))
                self.assertEqual(run(0x1081F3C, (THIS,), writes), ref_loser(played, hs, as_, hp, ap))


class FixtureBodyTests(unittest.TestCase):
    def body(self, name: str) -> str:
        return (REPO / "tools" / "patches" / "bodies" / name).read_text(encoding="utf-8")

    def test_ctor_defaults(self) -> None:
        text = self.body("Fixture..ctor.csbody")
        for token in ("_round = 1;", "_replay = -1;", "_gameID = -1;"):
            self.assertIn(token, text)

    def test_date_and_stats_bodies(self) -> None:
        self.assertIn("_matchDate = newDate;", self.body("Fixture.SetMatchDate.csbody"))
        self.assertIn("return _matchDate;", self.body("Fixture.GetMatchDate.csbody"))
        stats = self.body("Fixture.SetMatchStats.csbody")
        self.assertIn("homeTeamStats = homeTeamMatchStats;", stats)
        self.assertIn("awayTeamStats = awayTeamMatchStats;", stats)
        self.assertIn("homeTeam ? homeTeamStats : awayTeamStats;",
                      self.body("Fixture.GetTeamStats.csbody"))

    def test_serialize_field_order(self) -> None:
        text = self.body("Fixture.Serialize.csbody")
        order = [
            "data.Add((byte)_compID);",
            "BitConverter.GetBytes(_gameID)",
            "BitConverter.GetBytes((int)_matchDate.ToOADate())",
            "data.Add(_round);",
            "BitConverter.GetBytes(_replay)",
            "_played ? (byte)1 : (byte)0",
            "data.Add(_homeScore);",
            "data.Add(_awayScore);",
            "data.Add(_homePenalties);",
            "data.Add(_awayPenalties);",
            "BitConverter.GetBytes(_homeTeamID)",
            "BitConverter.GetBytes(_awayTeamID)",
            "data.Add((byte)_fixtureType);",
            "return data.ToArray();",
        ]
        positions = [text.index(token) for token in order]
        self.assertEqual(positions, sorted(positions))

    def test_deserialize_offsets_and_size(self) -> None:
        text = self.body("Fixture.Deserialize.csbody")
        for token in (
            "_compID = (CompetitionID)data[index];",
            "BitConverter.ToInt32(data, index + 1)",
            "DateTime.FromOADate(BitConverter.ToInt32(data, index + 5))",
            "_round = data[index + 9];",
            "BitConverter.ToInt32(data, index + 10)",
            "BitConverter.ToBoolean(data, index + 14)",
            "_homeScore = data[index + 15];",
            "_awayScore = data[index + 16];",
            "_homePenalties = data[index + 17];",
            "_awayPenalties = data[index + 18];",
            "BitConverter.ToInt32(data, index + 19)",
            "BitConverter.ToInt32(data, index + 23)",
            "_fixtureType = (FixtureType)data[index + 27];",
            "return index + 28;",
        ):
            self.assertIn(token, text)
        self.assertIn("return data.Count;", self.body("Fixture.GetDataSize.csbody"))

    def test_initialise_resolves_clubs(self) -> None:
        text = self.body("Fixture.Initialise.csbody")
        self.assertIn("DataManager.Instance.Clubs.Find", text)
        self.assertIn("c._clubID == _homeTeamID", text)
        self.assertIn("c._clubID == _awayTeamID", text)

    def test_aggregate_score_shape(self) -> None:
        text = self.body("Fixture.GetAggregateScore(out int aggHomeScore, out int aggAwayScore).csbody")
        for token in (
            "if (_replay != -1)",
            "FixtureManager.GetAllFixturesForCompetition(_compID)",
            "f._gameID == _replay",
            "firstLeg != null && IsSecondLegMatch()",
            "aggHomeScore = _homeScore + firstLeg._awayScore;",
            "aggAwayScore = _awayScore + firstLeg._homeScore;",
            "aggHomeScore = _homeScore;",
            "aggAwayScore = _awayScore;",
        ):
            self.assertIn(token, text)

    def test_winner_loser_branch_order(self) -> None:
        winner = self.body("Fixture.GetWinner.csbody")
        self.assertLess(winner.index("_homeScore > _awayScore"),
                        winner.index("_homePenalties > _awayPenalties"))
        loser = self.body("Fixture.GetLoser.csbody")
        self.assertLess(loser.index("_homeScore < _awayScore"),
                        loser.index("_homePenalties >= _awayPenalties"))


if __name__ == "__main__":
    unittest.main()
