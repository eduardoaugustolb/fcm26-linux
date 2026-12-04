#!/usr/bin/env python3
"""Reverte o layout do registro de jogador do PlayerBinary usando os elencos
rotulados do vault (vault/20 - Dados/Elencos/*.md) como ground truth.

Os elencos rotulados dão, por jogador: posição, número (slot), overall,
potencial e ano de contrato. Para cada offset candidato do registro, mede se
o valor bate com o rótulo. Saída: tools/../analysis/player-layout.json
"""

from __future__ import annotations

import collections
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ROSTERS = ROOT / "vault/20 - Dados/Elencos"
CSDS = [
    ROOT / "extracted/datasets/assets/DataSet2/PlayerBinary.csd",
    ROOT / "extracted/datasets/assets/DataSet1/PlayerBinary.csd",
]

ROW = re.compile(
    r"^\|\s*\d+\s*\|\s*(?P<name>[^|]+?)\s*\|\s*(?P<pos>[^|]+?)\s*\|\s*(?P<slot>\d+)\s*\|"
    r"\s*(?P<ovr>\d+)\s*\|\s*(?P<pot>\d+)\s*\|\s*(?P<contract>\d{4})\s*\|"
)
CLUB_ID = re.compile(r"^club_id:\s*(\d+)", re.M)


def load_labels() -> dict[str, dict]:
    labels: dict[str, dict] = {}
    for path in sorted(ROSTERS.glob("*.md")):
        text = path.read_text(encoding="utf-8")
        club = CLUB_ID.search(text)
        club_id = int(club.group(1)) if club else -1
        for line in text.splitlines():
            m = ROW.match(line)
            if not m:
                continue
            name = m.group("name").strip()
            labels[name] = {
                "club": club_id,
                "pos": m.group("pos").strip(),
                "slot": int(m.group("slot")),
                "ovr": int(m.group("ovr")),
                "pot": int(m.group("pot")),
                "contract": int(m.group("contract")),
            }
    return labels


def index_records(data: bytes) -> dict[str, tuple[int, int]]:
    """Mapeia nome -> (inicio_do_nome, fim_do_nome) no blob."""
    out: dict[str, tuple[int, int]] = {}
    n = len(data)
    for o in range(2, n - 2):
        length = data[o - 2] | (data[o - 1] << 8)
        if not (3 <= length <= 40) or o + length > n:
            continue
        name = data[o:o + length]
        if len(name) < 4 or name[1:2] != b".":
            continue
        if not all(32 <= c < 127 for c in name):
            continue
        out.setdefault(name.decode("ascii"), (o, o + length))
    return out


def main() -> int:
    labels = load_labels()
    print(f"[layout] {len(labels)} jogadores rotulados")
    data = CSDS[0].read_bytes()
    records = index_records(data)
    matched = {name: records[name] for name in labels if name in records}
    print(f"[layout] {len(matched)} encontrados em {CSDS[0].name}")
    if len(matched) < 50:
        print("[layout] amostra insuficiente")
        return 1

    end_offset = 64
    report: dict[str, dict] = {}

    # --- campos numéricos: procura offset cujo valor bate com o rótulo ---
    for field in ("ovr", "pot", "slot", "contract"):
        best = []
        for rel in range(-8, end_offset):
            for width, reader in ((1, "b"), (2, "<H"), (2, ">H")):
                hits = 0
                total = 0
                for name, (start, end) in matched.items():
                    label = labels[name]
                    pos = end + rel
                    if pos < 0 or pos + width > len(data):
                        continue
                    value = struct.unpack_from(reader, data, pos)[0]
                    total += 1
                    if value == label[field]:
                        hits += 1
                if total and hits / total > 0.9:
                    best.append({"rel": rel, "width": width, "endian": "le" if reader == "<H" else ("be" if reader == ">H" else "u8"), "match": hits / total, "hits": hits, "total": total})
        best.sort(key=lambda x: (-x["match"], x["rel"]))
        report[field] = best[:5]
        print(f"[layout] {field}: {best[:3]}")

    # --- posição: procura offset cujo valor mapeie 1:1 com o rótulo ---
    pos_results = []
    for rel in range(-8, end_offset):
        for width, reader in ((1, "b"), (2, "<H")):
            mapping: dict[int, collections.Counter] = collections.defaultdict(collections.Counter)
            for name, (start, end) in matched.items():
                label = labels[name]
                p = end + rel
                if p < 0 or p + width > len(data):
                    continue
                value = struct.unpack_from(reader, data, p)[0]
                mapping[value][label["pos"]] += 1
            consistent = 0
            total = 0
            for value, counter in mapping.items():
                best_label, best_count = counter.most_common(1)[0]
                consistent += best_count
                total += sum(counter.values())
            if total and consistent / total > 0.85:
                pos_results.append({
                    "rel": rel, "width": width, "match": consistent / total,
                    "groups": {str(v): c.most_common(1)[0][0] for v, c in sorted(mapping.items())},
                })
    pos_results.sort(key=lambda x: -x["match"])
    report["position"] = pos_results[:5]
    print(f"[layout] position: {[ (r['rel'], r['width'], round(r['match'],3)) for r in pos_results[:5] ]}")

    out = ROOT / "analysis/player-layout.json"
    out.write_text(json.dumps(report, indent=2, ensure_ascii=False))
    print(f"[layout] -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
