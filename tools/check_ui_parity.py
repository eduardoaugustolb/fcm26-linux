#!/usr/bin/env python3
"""Compara os textos observados no jogo original com o codigo das telas do port.

Para cada captura em analysis/ui/screens/*.json extrai os textos visiveis e
procura cada um deles no arquivo C++ da tela correspondente. O resultado e um
inventario estatico de ocorrencias, sem verificar a interface executada.
"""

from __future__ import annotations

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCREENS = ROOT / "analysis" / "ui" / "screens"
UI = ROOT / "src" / "ui"

# Telas cujo arquivo fonte tem outro nome.
ALIASES = {
    "main-hub": "screen_main",
    "finances": "screen_finance",
    "league-table": "screen_league",
    "post-match-results": "screen_post_match",
    "transfer-market": "screen_market",
    "select-dataset": "screen_select_dataset",
    "create-account": "screen_create_account",
    "login-email": "screen_login_email",
    "settings-hub": "screen_settings_hub",
    "match-stats": "screen_match_stats",
}


def screen_source(stem: str) -> pathlib.Path | None:
    name = ALIASES.get(stem, stem.replace("-", "_"))
    if name.startswith("screen_"):
        name = name[len("screen_"):]
    path = UI / f"screen_{name}.cpp"
    return path if path.exists() else None


def texts_from_capture(path: pathlib.Path) -> list[str]:
    raw = path.read_text(encoding="utf-8", errors="replace")
    data = json.loads(raw)
    found: list[str] = []

    def walk(node):
        if isinstance(node, dict):
            for key, value in node.items():
                if key == "text" and isinstance(value, str) and value.strip():
                    found.append(value.strip())
                else:
                    walk(value)
        elif isinstance(node, list):
            for item in node:
                walk(item)

    walk(data)
    return found


def normalise(value: str) -> str:
    # C++ may express one visible label as adjacent literals. Join those
    # fragments before comparing, and turn source-level escape sequences into
    # the whitespace they represent in the running interface.
    value = re.sub(r'"\s*\+\s*"', " ", value)
    value = re.sub(r'"\s*"', " ", value)
    value = value.replace(r"\n", " ").replace(r"\t", " ")
    return re.sub(r"\s+", " ", value).strip().lower()


# Servicos Google, login e monetizacao nao sao portados por decisao do
# usuario: o item e entregue por um botao local. Esses textos ficam de fora da
# metrica de paridade.
EXCLUDED = (
    "vip",
    "google",
    "facebook",
    "forums",
    "@clubsoccergame",
    "login to",
    "log in to",
    "cloud",
    "other devices",
    "buy ",
    "purchase",
    "subscription",
    "free coins",
    "daily reward",
    "download data packs",
    "beta test",
)

# Textos que sao valores dinamicos no original (nomes, datas, numeros).
DYNAMIC = re.compile(r"^[\d\W_]+$")

# Valores semanticos da fixture original. O port substitui todos eles pelos
# dados reais da carreira; mantem-los no denominador falsely mede paridade de
# Strings, nao de comportamento. A lista abaixo e explicita para nao excluir
# silenciosamente rotulos estaticos.
DYNAMIC_FIXTURE = {
    "l.chambers",
    "ipswich town",
    "st james park",
    "@jscott",
    "well done @ipswich t good team performance!dddddd",
    "j.scott (ipswich)",
    "previous year £0",
    "previous year 0",
    "this account is already attached to another device. do you want to bind this account to this device instead?",
    "160cm",
    "80kg",
    "on loan from accrington stanley",
    "injured - expected kkkkkkkkkkkk",
    "saturday 18th april 2018",
    "man utd have agreed a record transfer fee for paul pogba from juventus. joe hard has been told that his future lies elsewhere by manager pep guardiola",
    "p 200 w 160 d 14 l 36 win ratio 46% 1.95 pts per game",
    "create account",
    "j.day",
    "debug",
    "hhh",
    "fffffffffffffffffffff",
    "fffffffffffff",
    "round 1",
    "portman road",
    "sat 25th july",
    "4th",
    "my client is looking for a wage of around £5000",
}


def is_excluded(text: str) -> bool:
    lowered = normalise(text)
    if not lowered:
        return True
    if DYNAMIC.match(lowered):
        return True
    if lowered in DYNAMIC_FIXTURE:
        return True
    return any(token in lowered for token in EXCLUDED)


def main() -> int:
    total_texts = 0
    total_found = 0
    report: list[tuple[str, int, int, str]] = []

    for capture in sorted(SCREENS.glob("*.json")):
        source = screen_source(capture.stem)
        if source is None:
            report.append((capture.stem, 0, 0, "sem fonte"))
            continue
        code = normalise(
            source.read_text(encoding="utf-8", errors="replace") + "\n" +
            (UI / "screens.hpp").read_text(encoding="utf-8", errors="replace")
        )
        texts = texts_from_capture(capture)
        found = 0
        counted = 0
        for text in texts:
            needle = normalise(text)
            if is_excluded(text):
                continue
            total_texts += 1
            counted += 1
            if needle in code or needle.replace("'", "") in code:
                found += 1
                total_found += 1
        report.append((capture.stem, found, counted, "ok" if source else "sem fonte"))

    print(f"{'tela':<26} {'presentes':>10} {'total':>6}")
    for name, found, total, status in report:
        flag = "" if status == "ok" else f"  ({status})"
        print(f"{name:<26} {found:>10} {total:>6}{flag}")

    if not total_texts:
        print("Inventário exploratório indisponível: nenhuma entrada comparável.", file=sys.stderr)
        return 2

    percentage = (total_found / total_texts * 100) if total_texts else 0.0
    print(f"\nInventário exploratório de strings: {total_found}/{total_texts} ({percentage:.1f}%)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
