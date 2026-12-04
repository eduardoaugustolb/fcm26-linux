#!/usr/bin/env python3
"""
Extractor de roster do Football Club Manager 26 a partir dos arquivos .csd.

O formato CSD do FCM26 é binário e proprietário. Este extrator usa a varredura
de strings de `parse_csd.py` e reconstrói registros heurísticos:

  - StaffBinary.csd  -> nome, sobrenome, ano de nascimento, data de contrato
  - PlayerBinary.csd -> nome, sobrenome, ...
  - ClubsBinary.csd  -> nome do clube, estádio, ...

A saída é um JSON com os campos detectados por tipo, preservando o offset de
cada string para que a análise do layout possa ser refinada depois.

Uso:
    python3 tools/extract_roster.py extracted/datasets/assets --out analysis/rosters
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from parse_csd import scan_strings  # noqa: E402

# Nomes no FCM26 são "Inicial Sobrenome" (ex.: "F.Gallin", "A.Hütter").
_RE_PERSON = re.compile(r"^[A-ZÁÉÍÓÚÀÂÃÇÉÈÊËÌÎÏÒÔÕÖÜ]\.[^\x00-\x1f]{2,40}$")
# Anos de 4 dígitos (nascimento / contrato).
_RE_YEAR = re.compile(r"^(?:19|20)\d{2}$")
# Nomes de clube: duas ou mais palavras capitalizadas.
_RE_CLUB = re.compile(r"^[A-ZÁÉÍÓÚÀÂÃÇÉÈÊËÌÎÏÒÔÕÖÜ][\w'À-ÿ\-]*(?: [A-ZÁÉÍÓÚÀÂÃÇÉÈÊËÌÎÏÒÔÕÖÜ][\w'À-ÿ\-]*)+$")


def classify(text: str) -> str:
    """Classifica uma string detectada em um tipo de campo."""
    if _RE_YEAR.match(text):
        return "year"
    if _RE_PERSON.match(text):
        return "person"
    if "Stadio" in text or "Stadium" in text or "Arena" in text:
        return "stadium"
    if _RE_CLUB.match(text) and len(text) > 4:
        return "club"
    return "other"


def parse_file(path: Path) -> dict:
    data = path.read_bytes()
    fields = scan_strings(data, min_len=2, names_only=True)
    buckets: dict[str, list[dict]] = defaultdict(list)
    for f in fields:
        kind = classify(f.text)
        buckets[kind].append({"offset": f.offset, "text": f.text, "length": f.length})

    # Heurística de agrupamento: um registro de pessoa começa com um nome e
    # termina antes do próximo nome. Coleta os anos associados.
    people = []
    for i, p in enumerate(buckets["person"]):
        years = []
        nxt = buckets["person"][i + 1]["offset"] if i + 1 < len(buckets["person"]) else len(data)
        for y in buckets["year"]:
            if p["offset"] < y["offset"] < nxt:
                years.append(int(y["text"]))
        people.append({**p, "years": years})

    return {
        "file": path.name,
        "size": len(data),
        "counts": {k: len(v) for k, v in sorted(buckets.items())},
        "people": people,
        "clubs": buckets["club"][:5000],
        "stadiums": buckets["stadium"],
        "other_sample": buckets["other"][:200],
    }


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("assets_dir", type=Path, help="diretório com os .csd")
    ap.add_argument("--out", type=Path, default=Path("analysis/rosters"))
    args = ap.parse_args()

    files = sorted(args.assets_dir.rglob("*.csd"))
    if not files:
        print(f"erro: nenhum .csd em {args.assets_dir}", file=sys.stderr)
        return 1

    args.out.mkdir(parents=True, exist_ok=True)
    summary = []

    for path in files:
        result = parse_file(path)
        out_path = args.out / f"{path.parent.name or 'root'}-{path.stem}.json"
        out_path.write_text(json.dumps(result, ensure_ascii=False, indent=1), encoding="utf-8")

        people = result["people"]
        summary.append(
            {
                "file": str(path.relative_to(args.assets_dir)),
                "bytes": result["size"],
                "people": len(people),
                "clubs": result["counts"].get("club", 0),
                "years": result["counts"].get("year", 0),
                "out": str(out_path),
            }
        )
        print(f"{path.name:24s} people={len(people):6d} clubs={result['counts'].get('club',0):5d} "
              f"years={result['counts'].get('year',0):5d} -> {out_path}")

    (args.out / "SUMMARY.json").write_text(
        json.dumps(summary, ensure_ascii=False, indent=1), encoding="utf-8"
    )
    print(f"\n{len(files)} arquivo(s) processado(s). Resumo em {args.out/'SUMMARY.json'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
