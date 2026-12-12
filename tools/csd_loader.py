#!/usr/bin/env python3
"""Loader determinístico dos datasets CSD do FCM26 (clubes, jogadores, staff).

Diferente do uso ad-hoc de `parse_csd.py`, este loader entrega uma carga
validada e atômica:

  - Reaproveita o mesmo algoritmo de varredura e agrupamento de `parse_csd.py`
    (fonte de referência validada), garantindo paridade 1:1 de campos/registros.
  - Valida integridade UTF-8: um arquivo truncado no meio de uma sequência
    multibyte gera `TruncatedCsdError` ANTES de qualquer registro ser entregue
    (a carga só é construída no final — atomicidade).

Uso:
    python3 tools/csd_loader.py <arquivo.csd> [--json]
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass, asdict
from pathlib import Path

from parse_csd import Field, group_records, scan_strings


class TruncatedCsdError(ValueError):
    """Arquivo CSD truncado/corrompido; nenhum estado parcial é instalado."""

    def __init__(self, offset: int, reason: str):
        super().__init__(f"truncado/corrompido no offset {offset}: {reason}")
        self.offset = offset
        self.reason = reason


@dataclass(frozen=True)
class CsdDataset:
    path: str
    size: int
    records: list[list[Field]]

    @property
    def record_count(self) -> int:
        return len(self.records)


def _check_utf8_terminator(data: bytes) -> None:
    """Falha se o arquivo termina dentro de uma sequência UTF-8 multibyte."""
    n = len(data)
    if n == 0:
        return
    i = n - 1
    while i >= 0 and (data[i] & 0xC0) == 0x80:  # bytes de continuação
        i -= 1
    if i < 0:
        return
    lead = data[i]
    expected = 2 if lead < 0xE0 else (3 if lead < 0xF0 else 4)
    if lead >= 0x80 and (n - i) < expected:
        raise TruncatedCsdError(
            i, f"sequência UTF-8 de {expected} bytes cortada no fim do arquivo"
        )


def load_csd(path: Path, min_len: int = 3) -> CsdDataset:
    """Carrega o CSD inteiro ou falha com TruncatedCsdError (sem estado parcial)."""
    data = path.read_bytes()
    _check_utf8_terminator(data)
    fields = scan_strings(data, min_len)
    records = group_records(fields, data)
    return CsdDataset(path=str(path), size=len(data), records=records)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("path", type=Path)
    ap.add_argument("--json", action="store_true", help="saída JSON completa")
    args = ap.parse_args()

    if not args.path.is_file():
        print(f"erro: arquivo não encontrado: {args.path}", file=sys.stderr)
        return 1

    try:
        dataset = load_csd(args.path)
    except TruncatedCsdError as exc:
        print(f"erro: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(
            json.dumps(
                {
                    "path": dataset.path,
                    "size": dataset.size,
                    "record_count": dataset.record_count,
                    "records": [
                        [asdict(f) for f in record] for record in dataset.records
                    ],
                },
                ensure_ascii=False,
            )
        )
    else:
        for record in dataset.records:
            print("\t".join(f.text for f in record))
    print(
        f"# {args.path.name}: {dataset.size} bytes, {dataset.record_count} registros",
        file=sys.stderr,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
