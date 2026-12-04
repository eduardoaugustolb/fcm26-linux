#!/usr/bin/env python3
"""Parser deterministico dos datasets CSD do FCM26.

Layouts decodificados empiricamente (ver vault: "Dados - PlayerBinary"):

ClubsBinary.csd
    id u16 | nameLen u16 | name | marker 4 bytes (01 00 01 00 / 01 00 02 00)
           | stadiumLen u16 | stadium | payload fixo de 653 bytes

PlayerBinary.csd
    id u16 | nameLen u16 | name | payload fixo de 126 bytes
      payload+0  u16  id interno
      payload+6  u16  id do clube
      payload+16 u16  ano de fim de contrato
      payload+18 u8   codigo de posicao
      payload+70 u8   slot na formacao (heuristica)
      payload+121 u8  overall
      payload+122 u8  potencial
"""

import argparse
import json
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

PLAYER_HEADER = 4
PLAYER_PAYLOAD = 126
CLUB_MARKERS = {b"\x01\x00\x01\x00", b"\x01\x00\x02\x00"}
CLUB_PAYLOAD = 653

POSITION_NAMES = {
    0: "Goleiro",
    1: "Zagueiro",
    2: "Lateral esquerdo",
    3: "Lateral direito",
    4: "Desconhecido 4",
    5: "Desconhecido 5",
    6: "Meia central",
    7: "Meia defensivo",
    8: "Meia aberta",
    9: "Ponta direita",
    10: "Meia ofensivo",
    11: "Meia atacante",
    12: "Atacante central",
    13: "Centroavante",
}


def read_u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def read_u8(data, offset):
    return data[offset]


def parse_players(path):
    data = Path(path).read_bytes()
    offset = 0
    players = []
    while offset + PLAYER_HEADER <= len(data):
        pid = read_u16(data, offset)
        name_len = read_u16(data, offset + 2)
        name_start = offset + PLAYER_HEADER
        name_end = name_start + name_len
        payload_start = name_end
        payload_end = payload_start + PLAYER_PAYLOAD
        if payload_end > len(data):
            break
        try:
            name = data[name_start:name_end].decode("utf-8")
        except UnicodeDecodeError:
            break
        payload = data[payload_start:payload_end]
        players.append(
            {
                "id": pid,
                "name": name,
                "internalId": read_u16(payload, 0),
                "clubId": read_u16(payload, 6),
                "contractYear": read_u16(payload, 16),
                "position": read_u8(payload, 18),
                "slot": read_u8(payload, 70),
                "rating": read_u8(payload, 121),
                "potential": read_u8(payload, 122),
            }
        )
        offset = payload_end
    return players, offset, len(data)


def parse_clubs(path, limit=40):
    data = Path(path).read_bytes()
    offset = 0
    clubs = []
    while offset + PLAYER_HEADER <= len(data) and len(clubs) < limit:
        cid = read_u16(data, offset)
        name_len = read_u16(data, offset + 2)
        name_start = offset + PLAYER_HEADER
        name_end = name_start + name_len
        if name_end + 4 > len(data):
            break
        name = data[name_start:name_end].decode("utf-8", "replace")
        marker = data[name_end:name_end + 4]
        if marker not in CLUB_MARKERS:
            break
        cursor = name_end + 4
        stadium_len = read_u16(data, cursor)
        cursor += 2
        stadium = data[cursor:cursor + stadium_len].decode("utf-8", "replace")
        cursor += stadium_len
        payload = data[cursor:cursor + CLUB_PAYLOAD]
        if len(payload) < CLUB_PAYLOAD:
            break
        cursor += CLUB_PAYLOAD
        clubs.append(
            {
                "id": cid,
                "name": name,
                "stadium": stadium,
                "marker": marker.hex(),
                "colors": extract_colors(payload),
            }
        )
        offset = cursor
    return clubs, offset, len(data)


def extract_colors(payload):
    colors = []
    index = 0
    while index < len(payload) - 3:
        if payload[index] == 6:
            length = read_u16(payload, index + 1)
            if 0 < length <= 12:
                chunk = payload[index + 3:index + 3 + length]
                if all(32 <= byte < 127 for byte in chunk):
                    colors.append(chunk.decode("ascii"))
                    index += 3 + length
                    continue
        index += 1
    return colors


def summarize(players, clubs):
    by_club = defaultdict(list)
    for player in players:
        by_club[player["clubId"]].append(player)
    report = {
        "players": len(players),
        "clubs": len(clubs),
        "distinctClubIds": len(by_club),
        "positions": dict(sorted(Counter(p["position"] for p in players).items())),
        "ratingRange": [min(p["rating"] for p in players), max(p["rating"] for p in players)],
        "potentialRange": [min(p["potential"] for p in players), max(p["potential"] for p in players)],
        "squadSizes": {
            club["id"]: len(by_club.get(club["id"], [])) for club in clubs
        },
    }
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", default="extracted/datasets/assets")
    parser.add_argument("--club-count", type=int, default=31)
    parser.add_argument("--json", help="caminho para salvar o dump em JSON")
    args = parser.parse_args()

    assets = Path(args.assets)
    clubs, club_end, club_total = parse_clubs(assets / "ClubsBinary.csd", args.club_count)
    players, player_end, player_total = parse_players(
        assets / "DataSet1" / "PlayerBinary.csd"
    )

    report = summarize(players, clubs)
    report["consumed"] = {
        "clubs": [club_end, club_total],
        "players": [player_end, player_total],
    }
    json.dump(report, sys.stdout, indent=2, ensure_ascii=False)
    sys.stdout.write("\n")

    if args.json:
        by_club = defaultdict(list)
        for player in players:
            by_club[player["clubId"]].append(player)
        payload = {
            "clubs": clubs,
            "squads": {str(cid): by_club.get(cid, []) for cid in (c["id"] for c in clubs)},
            "positionNames": POSITION_NAMES,
        }
        Path(args.json).write_text(
            json.dumps(payload, indent=2, ensure_ascii=False), encoding="utf-8"
        )


if __name__ == "__main__":
    main()
