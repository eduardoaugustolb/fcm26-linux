#!/usr/bin/env python3
"""Gera as notas de clube do vault Obsidian a partir dos datasets CSD reais."""

import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from csd_dump import POSITION_NAMES, parse_clubs, parse_players  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "extracted" / "datasets" / "assets"
VAULT = ROOT / "vault"
OUT = VAULT / "20 - Dados" / "Elencos"

FRONT = """---
title: {name}
type: clube
area: dados
status: verificado
club_id: {club_id}
stadium: "{stadium}"
squad_size: {squad_size}
avg_rating: {avg_rating}
avg_potential: {avg_potential}
tags:
  - fcm26
  - clube
  - argentina
  - dados/extraidos
---

# {name}

> [!info] Identidade do clube
> **ID no dataset:** `{club_id}` · **Estádio:** {stadium} · **Elenco extraído:** {squad_size} jogadores
> **Overall médio:** {avg_rating} · **Potencial médio:** {avg_potential}

## Elenco

| # | Nome | Posição | Slot | Overall | Potencial | Contrato |
|---|---|---|---|---|---|---|
"""

TAIL = """
## Referências

- [[Dados - ClubsBinary]] — layout do registro de clube
- [[Dados - PlayerBinary]] — layout do registro de jogador
- [[Dados - Posições]] — decoding do byte de posição
- [[Port - Arquitetura]] — como o elenco alimenta a simulação nativa
"""


def main():
    clubs, _, _ = parse_clubs(ASSETS / "ClubsBinary.csd", 31)
    players, _, _ = parse_players(ASSETS / "DataSet1" / "PlayerBinary.csd")

    by_club = defaultdict(list)
    for player in players:
        by_club[player["clubId"]].append(player)

    OUT.mkdir(parents=True, exist_ok=True)
    index_rows = []

    for club in clubs:
        squad = sorted(
            by_club.get(club["id"], []),
            key=lambda p: (-p["rating"], p["name"]),
        )
        avg_rating = round(sum(p["rating"] for p in squad) / len(squad), 1) if squad else 0
        avg_potential = (
            round(sum(p["potential"] for p in squad) / len(squad), 1) if squad else 0
        )
        note_name = f"{club['name']}.md"
        rows = []
        for index, player in enumerate(squad, start=1):
            rows.append(
                "| {i} | {name} | {pos} | {slot} | {rating} | {potential} | {year} |".format(
                    i=index,
                    name=player["name"],
                    pos=POSITION_NAMES.get(player["position"], "Desconhecido"),
                    slot=player["slot"],
                    rating=player["rating"],
                    potential=player["potential"],
                    year=player["contractYear"],
                )
            )
        content = FRONT.format(
            name=club["name"],
            club_id=club["id"],
            stadium=club["stadium"],
            squad_size=len(squad),
            avg_rating=avg_rating,
            avg_potential=avg_potential,
        ) + "\n".join(rows) + "\n" + TAIL
        (OUT / note_name).write_text(content, encoding="utf-8")
        index_rows.append((club["name"], club["id"], len(squad), avg_rating))

    print(f"{len(index_rows)} notas de clube escritas em {OUT}")
    for name, cid, size, avg in index_rows:
        print(f"  {name:<28} id={cid:<5} elenco={size:<3} media={avg}")


if __name__ == "__main__":
    main()
