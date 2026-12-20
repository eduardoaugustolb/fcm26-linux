"""Check the fixture actually played in a smoke, using the 28-byte save format."""

import struct
from dataclasses import dataclass
from pathlib import Path
from struct import Struct

RECORD = Struct("<BiiBi5BiiB")


@dataclass(frozen=True)
class Result:
    competition: int
    game: int
    date: int
    home: int
    away: int
    played: int
    home_score: int
    away_score: int
    home_penalties: int
    away_penalties: int

    @classmethod
    def from_log(cls, line: str):
        values = [int(value) for value in line.split()]
        return cls(*values)

    def involves(self, club):
        return club in (self.home, self.away)

    @property
    def identity(self):
        return self.competition, self.game, self.date, self.home, self.away


def read_results(path: Path) -> list[Result]:
    data = path.read_bytes()
    if not data or len(data) % RECORD.size:
        raise ValueError(f"arquivo de fixtures vazio ou truncado: {path}")
    results = []
    for comp, game, day, _, _, played, hs, aws, hp, ap, home, away, _ in RECORD.iter_unpack(data):
        if played not in (0, 1):
            raise ValueError(f"flag de fixture inválida: {game}")
        results.append(Result(comp, game, day, home, away, played, hs, aws, hp, ap))
    return results


def verify_saved(path: Path, expected: Result):
    results = read_results(path)
    exact = [result for result in results if result.identity == expected.identity]
    if expected.played != 1 or exact != [expected]:
        raise ValueError(f"fixture {expected.game} ausente, ambíguo ou com placar divergente: {path}")
    return results


def next_fixture(results, club, today):
    pending = (result for result in results if result.involves(club) and not result.played and result.date >= today)
    return min(pending, key=lambda result: result.date, default=None)


def _parse_players(path):
    """Sequential PlayerBinary.csd parse mirroring
    Player.Deserialize (tools/patches/bodies): returns
    {_pID: (clubID, cumulativeGrowth, attrs bytes, overall)}.
    Sub-stats have fixed sizes (21+8+8 bytes)."""
    data = Path(path).read_bytes()
    index = 0
    players = {}
    while index < len(data):
        pid = struct.unpack_from("<h", data, index)[0]
        index += 2
        length = struct.unpack_from("<h", data, index)[0]
        index += 2 + max(length, 0)
        index += 4  # dob index
        index += 2  # countryID
        club_id = struct.unpack_from("<h", data, index)[0]
        index += 2
        index += 4 + 4 + 2 + 1 + 1  # wages, contract start, contract end, position, playstyle
        index += 8  # morale, moraleChange
        index += 2  # aggression, baseLevel
        index += 8  # fitness, matchSharpness
        attrs = data[index:index + 7]
        index += 7
        cum_growth = struct.unpack_from("<f", data, index)[0]
        index += 4
        index += 8 + 1  # avatarID, listedValue, transferState
        overall = struct.unpack_from("<f", data, index)[0]
        index += 4
        index += 2 + 1 + 4 + 1 + 1  # lastClubID, squadStatus, lastFitnessUpdate, injury, secondary
        index += 21 + 8 + 8  # season/historical/career stats (fixed)
        index += 6  # matchRating shorts
        index += 3 + 2 + 1 + 1 + 1 + 1  # personality/behaviour/loan, totalMatches, foot, shirt, weight, height
        index += 2 + 1  # lastClubMatchStartTime, flags
        players[pid] = (club_id, cum_growth, bytes(attrs), overall)
    return players
