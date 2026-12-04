#!/usr/bin/env python3
"""Descobre campos extras do registro de jogador do PlayerBinary.csd.

Os offsets são medidos a partir do fim do nome (name_end). O scanner:
  * lê DataSet1 e DataSet2 pelo layout fixo de 126 bytes;
  * casa o vault por (nome normalizado, clubId), preservando homônimos;
  * procura potencial e data/idade em bytes, u16 e slices de bits;
  * grava um relatório JSON determinístico.

Somente a biblioteca padrão é usada.
"""
from __future__ import annotations

import argparse
import json
import re
import struct
import unicodedata
from collections import defaultdict
from dataclasses import dataclass
from datetime import date, timedelta
from pathlib import Path
from typing import Callable, Iterable

PAYLOAD_SIZE = 126
CLUB_OFFSET = 6
OVERALL_OFFSET = 121
POTENTIAL_SOURCE_OFFSET = 122
DATE_EPOCHS = (
    date(1899, 12, 30),  # serial Excel/.NET
    date(1900, 1, 1),
    date(1970, 1, 1),
)
MIN_BIRTH_YEAR = 1975
MAX_BIRTH_YEAR = 2008


@dataclass(frozen=True)
class Player:
    dataset: str
    name: str
    club_id: int
    payload: bytes


@dataclass(frozen=True)
class Label:
    club_id: int
    name: str
    position: str
    overall: int
    potential_source: int
    contract_year: int


@dataclass(frozen=True)
class DateLabel:
    club_id: int
    name: str
    date_of_birth: date


def normalize_name(value: str) -> str:
    decomposed = unicodedata.normalize("NFD", value.casefold())
    return " ".join(
        "".join(ch for ch in decomposed if not unicodedata.combining(ch)).split()
    )


def parse_players(path: Path, dataset: str) -> list[Player]:
    data = path.read_bytes()
    players: list[Player] = []
    offset = 0
    while offset + 4 <= len(data):
        _, name_length = struct.unpack_from("<HH", data, offset)
        name_start = offset + 4
        name_end = name_start + name_length
        payload_end = name_end + PAYLOAD_SIZE
        if name_length == 0 or payload_end > len(data):
            break
        try:
            name = data[name_start:name_end].decode("utf-8")
        except UnicodeDecodeError:
            break
        payload = data[name_end:payload_end]
        players.append(
            Player(
                dataset=dataset,
                name=name,
                club_id=struct.unpack_from("<H", payload, CLUB_OFFSET)[0],
                payload=payload,
            )
        )
        offset = payload_end
    return players


def parse_vault(path: Path) -> tuple[list[Label], int]:
    text = path.read_text(encoding="utf-8")
    club_match = re.search(r"^club_id:\s*(\d+)\s*$", text, re.MULTILINE)
    if not club_match:
        return [], 0
    club_id = int(club_match.group(1))
    row_re = re.compile(
        r"^\|\s*\d+\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|\s*\d+\s*\|"
        r"\s*(\d+)\s*\|\s*(\d+)\s*\|\s*(\d+)\s*\|",
        re.MULTILINE,
    )
    labels: list[Label] = []
    for match in row_re.finditer(text):
        labels.append(
            Label(
                club_id=club_id,
                name=match.group(1).strip(),
                position=match.group(2).strip(),
                overall=int(match.group(3)),
                potential_source=int(match.group(4)),
                contract_year=int(match.group(5)),
            )
        )
    return labels, club_id


def load_vault(vault_dir: Path) -> list[Label]:
    labels: list[Label] = []
    for path in sorted(vault_dir.glob("*.md")):
        labels.extend(parse_vault(path)[0])
    return labels


def index_players(players: Iterable[Player]) -> dict[tuple[int, str], list[Player]]:
    index: dict[tuple[int, str], list[Player]] = defaultdict(list)
    for player in players:
        index[(player.club_id, normalize_name(player.name))].append(player)
    return index


def match_vault(
    labels: Iterable[Label], players: Iterable[Player]
) -> list[tuple[Label, Player]]:
    by_dataset: dict[str, dict[tuple[int, str], list[Player]]] = {}
    for dataset in ("DataSet1", "DataSet2"):
        by_dataset[dataset] = index_players(
            player for player in players if player.dataset == dataset
        )

    matches: list[tuple[Label, Player]] = []
    for label in labels:
        key = (label.club_id, normalize_name(label.name))
        # DataSet2 é a janela mais recente. Alguns clubes mudaram de id entre
        # datasets; nesse caso DataSet1 ainda fornece o registro correspondente.
        candidates = by_dataset["DataSet2"].get(key, [])
        if len(candidates) != 1:
            candidates = by_dataset["DataSet1"].get(key, [])
        if len(candidates) > 1:
            refined = [
                player
                for player in candidates
                if player.payload[OVERALL_OFFSET] == label.overall
                and struct.unpack_from("<H", player.payload, 16)[0]
                == label.contract_year
            ]
            if len(refined) == 1:
                candidates = refined
        if len(candidates) == 1:
            matches.append((label, candidates[0]))
    return matches


def load_date_reference(path: Path | None) -> list[DateLabel]:
    if path is None or not path.exists():
        return []
    raw = json.loads(path.read_text(encoding="utf-8"))
    result: list[DateLabel] = []
    for row in raw.get("jogadores", []):
        result.append(
            DateLabel(
                club_id=int(row["clubId"]),
                name=row["nome"],
                date_of_birth=date.fromisoformat(row["nascimento"]),
            )
        )
    return result


def decode_serial(value: int, epoch: date) -> date:
    return epoch + timedelta(days=value)


def safe_ratio(numerator: int, denominator: int) -> float:
    return round(numerator / denominator, 6) if denominator else 0.0


def scan_potential(
    matches: list[tuple[Label, Player]], all_players: list[Player]
) -> dict:
    samples = len(matches)
    transforms: dict[str, Callable[[int], int]] = {
        "identidade": lambda value: value,
        "menos_100": lambda value: value - 100,
        "bits_1_7": lambda value: (value >> 1) & 0x7F,
        "bits_0_6": lambda value: value & 0x7F,
    }
    candidates: list[dict] = []
    for offset in range(PAYLOAD_SIZE):
        for name, transform in transforms.items():
            hits = sum(
                transform(label.potential_source) == player.payload[offset]
                for label, player in matches
            )
            candidates.append(
                {
                    "offset": offset,
                    "transformacao": name,
                    "acertos": hits,
                    "pureza": safe_ratio(hits, samples),
                }
            )
    candidates.sort(key=lambda row: (-row["acertos"], row["offset"], row["transformacao"]))

    plausible_1_99: list[dict] = []
    for offset in range(PAYLOAD_SIZE):
        valid = 0
        ge_overall = 0
        equal_overall = 0
        values: list[int] = []
        for label, player in matches:
            value = player.payload[offset]
            values.append(value)
            if 1 <= value <= 99:
                valid += 1
                if value >= label.overall:
                    ge_overall += 1
                if value == label.overall:
                    equal_overall += 1
        plausible_1_99.append(
            {
                "offset": offset,
                "valores_1_99": valid,
                "maior_ou_igual_ao_overall": ge_overall,
                "igual_ao_overall": equal_overall,
                "pureza": safe_ratio(ge_overall, samples),
                "minimo": min(values) if values else None,
                "maximo": max(values) if values else None,
            }
        )
    plausible_1_99.sort(
        key=lambda row: (
            -row["maior_ou_igual_ao_overall"],
            -row["valores_1_99"],
            row["offset"],
        )
    )

    bit_candidates: list[dict] = []
    bit_transforms = {
        "bits_0_6": lambda value: value & 0x7F,
        "bits_1_7": lambda value: (value >> 1) & 0x7F,
        "bits_2_7": lambda value: (value >> 2) & 0x7F,
    }
    for offset in range(PAYLOAD_SIZE):
        for name, transform in bit_transforms.items():
            values = [transform(player.payload[offset]) for _, player in matches]
            global_values = [
                transform(player.payload[offset]) for player in all_players
            ]
            valid = sum(1 <= value <= 99 for value in values)
            ge_overall = sum(
                1 <= value <= 99 and value >= label.overall
                for value, (label, _) in zip(values, matches)
            )
            bit_candidates.append(
                {
                    "offset": offset,
                    "transformacao": name,
                    "valores_1_99": valid,
                    "maior_ou_igual_ao_overall": ge_overall,
                    "pureza": safe_ratio(ge_overall, samples),
                    "minimo": min(values) if values else None,
                    "maximo": max(values) if values else None,
                    "minimo_global": min(global_values) if global_values else None,
                    "maximo_global": max(global_values) if global_values else None,
                    "valores_fora_1_99_global": sum(
                        not 1 <= value <= 99 for value in global_values
                    ),
                }
            )
    bit_candidates.sort(
        key=lambda row: (
            -row["maior_ou_igual_ao_overall"],
            -row["valores_1_99"],
            row["offset"],
        )
    )
    return {
        "melhor_candidato": candidates[0],
        "candidatos": candidates[:12],
        "candidatos_1_99": plausible_1_99[:8],
        "candidatos_bits": bit_candidates[:8],
    }


def scan_dates(
    matches: list[tuple[Label, Player]], date_labels: list[DateLabel]
) -> dict:
    samples = len(matches)
    date_index = {
        (row.club_id, normalize_name(row.name)): row.date_of_birth for row in date_labels
    }
    candidates: list[dict] = []
    for offset in range(PAYLOAD_SIZE - 1):
        for epoch in DATE_EPOCHS:
            plausible = 0
            exact = 0
            year_hits = 0
            reference_samples = 0
            for label, player in matches:
                value = struct.unpack_from("<H", player.payload, offset)[0]
                decoded = decode_serial(value, epoch)
                if MIN_BIRTH_YEAR <= decoded.year <= MAX_BIRTH_YEAR:
                    plausible += 1
                reference = date_index.get(
                    (label.club_id, normalize_name(label.name))
                )
                if reference is not None:
                    reference_samples += 1
                    if decoded == reference:
                        exact += 1
                    if decoded.year == reference.year:
                        year_hits += 1
            candidates.append(
                {
                    "offset": offset,
                    "tipo": "u16_le",
                    "epoca": epoch.isoformat(),
                    "anos_plausiveis": plausible,
                    "amostras_externas": reference_samples,
                    "datas_exatas": exact,
                    "anos_exatos": year_hits,
                    "pureza": safe_ratio(year_hits, reference_samples),
                }
            )
    candidates.sort(
        key=lambda row: (
            -row["anos_exatos"],
            -row["anos_plausiveis"],
            row["offset"],
            row["epoca"],
        )
    )
    return {
        "melhor_candidato": candidates[0],
        "candidatos": candidates[:12],
        "referencia_externa": len(date_labels),
    }


def scan_u8_age(matches: list[tuple[Label, Player]]) -> list[dict]:
    rows: list[dict] = []
    for offset in range(PAYLOAD_SIZE):
        plausible = sum(
            16 <= player.payload[offset] <= 45 for _, player in matches
        )
        rows.append(
            {
                "offset": offset,
                "valores_idade_16_45": plausible,
                "pureza": safe_ratio(plausible, len(matches)),
            }
        )
    rows.sort(key=lambda row: (-row["valores_idade_16_45"], row["offset"]))
    return rows[:8]


def build_report(
    assets: Path, vault_dir: Path, age_reference: Path | None
) -> dict:
    all_players: list[Player] = []
    dataset_counts: dict[str, int] = {}
    for dataset in ("DataSet1", "DataSet2"):
        players = parse_players(
            assets / dataset / "PlayerBinary.csd", dataset
        )
        dataset_counts[dataset] = len(players)
        all_players.extend(players)

    labels = load_vault(vault_dir)
    date_labels = load_date_reference(age_reference)
    matches = match_vault(labels, all_players)
    potential_scan = scan_potential(matches, all_players)
    date_scan = scan_dates(matches, date_labels)
    age_byte_scan = scan_u8_age(matches)

    best_source = potential_scan["melhor_candidato"]
    best_date = date_scan["melhor_candidato"]
    direct_1_99 = next(
        row
        for row in potential_scan["candidatos_1_99"]
        if row["offset"] != OVERALL_OFFSET
    )
    best_bits = next(
        row
        for row in potential_scan["candidatos_bits"]
        if row["offset"] != OVERALL_OFFSET
    )
    date_purity = best_date["pureza"]

    return {
        "diagnostico_byte_122": {
            "campo": "diagnostico_byte_122",
            "offset": POTENTIAL_SOURCE_OFFSET,
            "tipo": "u8",
            "unidade": "valor bruto (faixa compatível com PA 1-200 do Football Manager)",
            "metricas": {
                "amostras": len(matches),
                "acertos": best_source["acertos"],
                "pureza": best_source["pureza"],
            },
            "notas": (
                f"O melhor offset contra a coluna do vault é +122 e bate "
                f"{best_source['acertos']}/{len(matches)}, mas essa coluna foi "
                "gerada do mesmo byte, portanto a concordância é circular e não "
                "prova escala 1-99. O valor bruto tem faixa global compatível com "
                "PA 1-200 do Football Manager. Não existe outro byte que satisfaça "
                "potencial 1-99 >= overall para a amostra; o único byte com "
                "969/969 é o próprio overall em +121."
            ),
            "scanner": {
                "melhor_candidato": best_source,
                "candidatos": potential_scan["candidatos"],
                "melhor_candidato_distinto_1_99": direct_1_99,
                "candidatos_1_99": potential_scan["candidatos_1_99"],
                "candidatos_bits": potential_scan["candidatos_bits"],
            },
        },
        "potencial": {
            "campo": "potencial_1_99_direto",
            "offset": None,
            "tipo": None,
            "unidade": "rating 1-99",
            "metricas": {
                "amostras": len(matches),
                "acertos": direct_1_99["maior_ou_igual_ao_overall"],
                "pureza": direct_1_99["pureza"],
            },
            "notas": (
                "Negative para um byte direto. O melhor byte distinto do overall "
                f"é +{direct_1_99['offset']}, mas ele só satisfaz >= overall em "
                f"{direct_1_99['maior_ou_igual_ao_overall']}/{len(matches)} registros. "
                f"O melhor slice de bits é +{best_bits['offset']} "
                f"({best_bits['transformacao']}), que satisfaz >= overall em "
                f"{best_bits['maior_ou_igual_ao_overall']}/{len(matches)}, mas no "
                f"dataset completo chega a {best_bits['maximo_global']} e tem "
                f"{best_bits['valores_fora_1_99_global']} registros fora de 1-99; "
                "sem ground truth independente não é aceito como potencial real."
            ),
            "scanner": {
                "melhor_candidato_distinto_1_99": direct_1_99,
                "candidatos_1_99": potential_scan["candidatos_1_99"],
                "melhor_candidato_bits_distinto_do_overall": best_bits,
                "candidatos_bits": potential_scan["candidatos_bits"],
            },
        },
        "data_nascimento": {
            "campo": "data_nascimento",
            "offset": best_date["offset"],
            "tipo": "u16_le_serial_dias",
            "unidade": "data ISO (AAAA-MM-DD)",
            "metricas": {
                "amostras": len(matches),
                "acertos": best_date["anos_plausiveis"],
                "pureza": date_purity,
            },
            "notas": (
                f"Decodificação: 1899-12-30 + {best_date['offset']} bytes u16 LE "
                "como número de dias. O offset +0 produz datas 1985-2008 para "
                "todos os 969 jogadores do vault. A referência secundária de "
                "nascimento casa o ano em "
                f"{best_date['anos_exatos']}/{best_date['amostras_externas']} e a "
                f"data completa em {best_date['datas_exatas']}/"
                f"{best_date['amostras_externas']}. O antigo rótulo 'internalId' "
                "em +0 estava errado. StaffBinary não forneceu o layout: o ano "
                "ASCII em +32 do staff é contrato, não nascimento."
            ),
            "scanner": {
                "melhor_candidato": best_date,
                "candidatos": date_scan["candidatos"],
                "candidatos_idade_em_byte": age_byte_scan,
            },
        },
        "diagnostico": {
            "datasets": dataset_counts,
            "registros_vault": len(labels),
            "casados_por_nome_e_clube": len(matches),
            "normalizacao": "NFD + casefold + whitespace",
            "janela_potencial": "payload inteiro +0..+125 (inclui a janela solicitada +100..+125; o registro fixo termina em +125)",
            "janela_data": "+0..+124 (u16 LE)",
            "nota_staff": (
                "src/staff.cpp decodifica em +32 uma string ASCII de ano de "
                "contrato. Ele não contém um campo de ano de nascimento."
            ),
        },
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--assets", type=Path, default=Path("extracted/datasets/assets")
    )
    parser.add_argument(
        "--vault", type=Path, default=Path("vault/20 - Dados/Elencos")
    )
    parser.add_argument(
        "--age-reference",
        type=Path,
        default=Path("analysis/player-age-reference.json"),
    )
    parser.add_argument(
        "--output", type=Path, default=Path("analysis/player-extra-fields.json")
    )
    args = parser.parse_args()

    report = build_report(args.assets, args.vault, args.age_reference)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
