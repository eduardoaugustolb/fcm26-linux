#!/usr/bin/env python3
"""
Parser do formato CSD (Custom Serialized Data) do Football Club Manager 26.

Os datasets extraídos do APK (PlayerBinary.csd, StaffBinary.csd, ClubsBinary.csd)
usam um formato binário próprio do jogo, com strings UTF-8/ASCII intercaladas com
campos binários de largura fixa. Este parser faz uma varredura heurística que
recupera todos os campos string legíveis com seus offsets, o que é suficiente
para:

  1. mapear o esquema do formato (quais campos existem, em que ordem);
  2. extrair o roster completo de jogadores, técnicos e clubes;
  3. servir de base para um parser determinístico de campo a campo.

Uso:
    python3 tools/parse_csd.py <arquivo.csd> [--strings-only] [--min-len N]

Saída: JSON Lines no stdout, um registro por string detectada.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass, asdict
from pathlib import Path

# Sequências de bytes que NÃO podem fazer parte de um nome próprio legível.
# Objetivo: reduzir falsos positivos em blobs binários.
NOISE_BYTES = bytes(range(0x00, 0x20)) + b"\x7f\xff\xfe"

# Uma string útil costuma ter >= 3 caracteres e conter pelo menos uma letra.
MIN_TEXT = 3
_RE_TEXTY = re.compile(r"[A-Za-zÀ-ÿ]")

# Nomes no FCM26 são sequences ASCII curtas (ex.: "F.Gallin", "A.Hütter").
# Um byte fora de [A-Za-z0-9 .'\-À-ÿ] encerra o campo mesmo que seja imprimível,
# porque no CSD esses bytes são o início de um campo binário (int/float/enum).
_NAME_CHARS = set(
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "0123456789 .'-"
    "ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞß"
    "àáâãäåæçèéêëìíîïðñòóôõöøùúûüýþÿ"
)


def _looks_like_name(text: str) -> bool:
    """Heurística: um nome é majoritariamente alfanumérico/espaco-apóstrofo."""
    if not text:
        return False
    good = sum(1 for ch in text if ch in _NAME_CHARS)
    return good / len(text) >= 0.85


@dataclass
class Field:
    """Um campo string detectado dentro de um registro CSD."""
    offset: int
    length: int
    text: str
    encoding: str


def _is_printable_ascii(chunk: bytes) -> bool:
    return all(32 <= b < 127 for b in chunk)


def _decode(chunk: bytes) -> tuple[str, str] | None:
    """Tenta decodificar um trecho como texto, retornando (texto, encoding) ou None."""
    if not chunk:
        return None
    if _is_printable_ascii(chunk):
        try:
            return chunk.decode("ascii"), "ascii"
        except UnicodeDecodeError:
            return None
    # UTF-8 estendido (nomes acentuados,行业 grafias)
    try:
        text = chunk.decode("utf-8")
    except UnicodeDecodeError:
        return None
    # Rejeita se tiver controles ou substituições
    if any(ord(c) < 32 or ord(c) == 0x7F for c in text):
        return None
    if not _RE_TEXTY.search(text):
        return None
    return text, "utf-8"


def scan_strings(data: bytes, min_len: int = MIN_TEXT, names_only: bool = False) -> list[Field]:
    """Varre o blob procurando sequências legíveis contíguas.

    Quando ``names_only`` é verdadeiro, o scan é interrompido por qualquer byte
    fora do alfabeto de nomes, o que separa "F.Gallin" do int16 que vem logo
    depois (cuja representação ASCII seria um caractere qualquer).
    """
    fields: list[Field] = []
    i = 0
    n = len(data)
    while i < n:
        b = data[i]
        if b < 0x20 or b >= 0x7F:
            i += 1
            continue
        # consumido: bytes imprimíveis (ASCII 0x20..0x7E) ou >=0x80 (possível UTF-8)
        j = i
        while j < n and (0x20 <= data[j] < 0x7F or data[j] >= 0x80):
            if names_only:
                # aceita byte ASCII imprimível apenas se for caractere de nome
                # ou se forma parte de uma sequência UTF-8 multibyte
                if data[j] < 0x80 and chr(data[j]) not in _NAME_CHARS:
                    break
                if data[j] >= 0x80:
                    # UTF-8 lead byte -> consome a sequência multibyte inteira
                    length = 2 if data[j] < 0xE0 else (3 if data[j] < 0xF0 else 4)
                    if j + length > n:
                        break
                    try:
                        chunk = data[j : j + length].decode("utf-8")
                    except UnicodeDecodeError:
                        break
                    if not all(ch in _NAME_CHARS for ch in chunk):
                        break
                    j += length
                    continue
            j += 1
        chunk = data[i:j]
        decoded = _decode(chunk)
        if decoded and len(decoded[0]) >= min_len:
            if not names_only or _looks_like_name(decoded[0]):
                fields.append(Field(offset=i, length=j - i, text=decoded[0], encoding=decoded[1]))
        i = max(j, i + 1)
    return fields


def group_records(fields: list[Field], data: bytes) -> list[list[Field]]:
    """Agrupa strings em registros usando os separadores estruturais do formato.

    O CSD do FCM26 interpõe campos de largura fixa entre as strings. A heurística
    usada: um novo registro começa quando o gap (bytes não-printáveis) entre duas
    strings consecutivas é grande o suficiente para conter um bloco de inteiros.
    """
    records: list[list[Field]] = []
    current: list[Field] = []
    for field in fields:
        if current:
            gap = field.offset - (current[-1].offset + current[-1].length)
            # gap >= 3 sugere um campo binário (int16/int32/float) entre as strings
            if gap >= 3:
                records.append(current)
                current = [field]
                continue
        current.append(field)
    if current:
        records.append(current)
    return records


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("path", type=Path, help="arquivo .csd a parsear")
    ap.add_argument("--strings-only", action="store_true", help="uma string por linha (não JSON)")
    ap.add_argument("--min-len", type=int, default=MIN_TEXT, help="comprimento mínimo de string")
    ap.add_argument("--records", action="store_true", help="agrupa strings em registros")
    ap.add_argument(
        "--names-only",
        action="store_true",
        help="modo restrito a nomes (interrompe no primeiro byte fora do alfabeto de nomes)",
    )
    args = ap.parse_args()

    if not args.path.is_file():
        print(f"erro: arquivo não encontrado: {args.path}", file=sys.stderr)
        return 1

    data = args.path.read_bytes()
    fields = scan_strings(data, args.min_len, names_only=args.names_only)

    if args.records:
        for idx, record in enumerate(group_records(fields, data)):
            if args.strings_only:
                print("\t".join(f.text for f in record))
            else:
                print(json.dumps({"record": idx, "fields": [asdict(f) for f in record]}, ensure_ascii=False))
    else:
        for field in fields:
            if args.strings_only:
                print(field.text)
            else:
                print(json.dumps(asdict(field), ensure_ascii=False))

    print(
        f"# {args.path.name}: {len(data)} bytes, {len(fields)} strings detectadas",
        file=sys.stderr,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
