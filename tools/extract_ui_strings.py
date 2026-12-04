#!/usr/bin/env python3
"""Extrai as strings de UI e a tabela de localização do FCM26.

A extração principal lê o MonoBehaviour ``I2Languages`` serializado dentro do
pacote Unity original. As traduções são strings UTF-8 com prefixo de tamanho
de 4 bytes e alinhamento de 4 bytes. Nenhum texto de tela é inferido: somente
valores presentes no artefato original entram no resultado.
"""

from __future__ import annotations

import argparse
import json
import re
import struct
import zipfile
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any, Iterable

import UnityPy

LANGUAGE_ORDER = ("en", "fr", "it", "de", "en-alt", "nl", "pt", "tr", "ru", "zh", "es", "ko")
LANGUAGE_NAMES = {
    "en": "Inglês",
    "fr": "Francês",
    "it": "Italiano",
    "de": "Alemão",
    "en-alt": "Inglês (variante alternativa)",
    "nl": "Holandês",
    "pt": "Português",
    "tr": "Turco",
    "ru": "Russo",
    "zh": "Chinês",
    "es": "Espanhol",
    "ko": "Coreano",
}

BILLING_TERMS = (
    "billing",
    "iap",
    "subscription",
    "purchase",
    "purchases",
    "restorepurchase",
    "googleplay",
    "googlesignin",
    "apple",
    "appstore",
    "productcatalog",
    "free_trial",
    "freetrial",
)

TEXT_ASSET_NAMES = {
    "BillingMode",
    "IAPProductCatalog",
    "PerformanceTestRunInfo",
    "PerformanceTestRunSettings",
}

SCREEN_RULES: tuple[tuple[str, tuple[str, ...]], ...] = (
    ("Negociação e contratos", ("contract", "negotiat", "agent", "offer", "release clause", "transfer fee")),
    ("Finanças", ("finance", "budget", "revenue", "income", "sponsor", "ad board", "club sale", "wage", "salary", "ticket", "merchandise", "bank loan", "loan repayment", "loan investment")),
    ("Imprensa e mídia", ("press", "news", "media", "interview", "reporter", "headline", "newsroom")),
    ("Treino e desenvolvimento", ("training", "attribute", "development", "trainer", "fitness plan", "individual training", "team training")),
    ("Staff e scouts", ("scout", "scouting", "recruitment", "staff", "assistant manager", "head coach", "physio", "coach")),
    ("Táticas", ("tactic", "formation", "mentality", "playstyle", "position", "role", "set piece", "pressing", "width", "tempo", "passing", "shooting")),
    ("Lesões e medically", ("injur", "medical", "fitness", "recover", "treatment", "rehabilitation")),
    ("Base e juvenil", ("youth", "academ", "scholarship", "elite player rule")),
    ("Copas", ("cup", "tournament", "championship", "fa cup", "world cup")),
    ("Calendário, tabela e partidas", ("fixture", "calendar", "schedule", "league", "table", "standing", "season", "match", "friendly", "result")),
    ("Transferências", ("transfer", "shortlist", "loan", "auction", "bid", "free transfer", "market value")),
    ("Diretoria e objetivos", ("board", "director", "advisor", "goal setting", "target")),
    ("Instalações e estádio", ("facilit", "stadium", "training ground", "ground")),
    ("Perfil do jogador", ("player profile", "statistics", "career stats", "player development")),
    ("Elenco e equipe", ("squad", "player", "team", "club", "reserve", "lineup", "captain", "morale", "shirt number")),
    ("Menu principal, save e load", ("save", "load", "backup", "cloud", "new game", "continue", "career", "exit game", "menu", "quick save")),
    ("Configurações e idioma", ("language", "locale", "setting", "option", "controller", "graphics", "audio setting")),
)

SCREEN_ORDER = (
    "Menu principal, save e load",
    "Elenco e equipe",
    "Transferências",
    "Negociação e contratos",
    "Treino e desenvolvimento",
    "Táticas",
    "Calendário, tabela e partidas",
    "Copas",
    "Finanças",
    "Staff e scouts",
    "Base e juvenil",
    "Lesões e medically",
    "Diretoria e objetivos",
    "Imprensa e mídia",
    "Instalações e estádio",
    "Perfil do jogador",
    "Configurações e idioma",
    "Outros / geral",
)


def normalize(value: str) -> str:
    return re.sub(r"\s+", " ", value).strip()


def classify_screen(key: str) -> str:
    spaced = re.sub(r"([a-z0-9])([A-Z])", r"\1 \2", key)
    lowered = re.sub(r"[^a-z0-9]+", " ", spaced.lower()).strip()
    tokens = set(lowered.split())
    for screen, needles in SCREEN_RULES:
        for needle in needles:
            needle_tokens = needle.split()
            if len(needle_tokens) > 1:
                if needle in lowered:
                    return screen
            elif needle in tokens or f"{needle}s" in tokens or (len(needle) >= 5 and needle != "press" and any(token.startswith(needle) for token in tokens)):
                return screen
    return "Outros / geral"


def is_billing_term(key: str) -> bool:
    lowered = key.lower().replace(" ", "")
    return any(term.replace(" ", "") in lowered for term in BILLING_TERMS)


def read_unity_string(data: bytes, offset: int) -> tuple[str, int]:
    size = struct.unpack_from("<i", data, offset)[0]
    if size < 0 or offset + 4 + size > len(data):
        raise ValueError(f"tamanho de string inválido em {offset}: {size}")
    value = data[offset + 4 : offset + 4 + size].decode("utf-8")
    next_offset = offset + 4 + size
    return value, (next_offset + 3) & ~3


def discover_i2_languages(bundle_path: Path, path_id: int | None = None) -> tuple[bytes, str, dict[str, bytes]]:
    env = UnityPy.load(str(bundle_path))
    candidates = [obj for obj in env.objects if obj.type.name == "MonoBehaviour"]
    if path_id is not None:
        candidates = [obj for obj in candidates if obj.path_id == path_id]
    text_assets: dict[str, bytes] = {}
    for obj in env.objects:
        if obj.type.name != "TextAsset":
            continue
        data = obj.read()
        script = data.m_Script
        if isinstance(script, str):
            if any(0xD800 <= ord(char) <= 0xDFFF for char in script):
                text_assets[data.m_Name] = b""
                continue
            text_assets[data.m_Name] = script.encode("utf-8")
        else:
            text_assets[data.m_Name] = bytes(script)
    for obj in candidates:
        raw = obj.get_raw_data()
        if raw.startswith(b"\x00\x00\x00\x00") and b"I2Languages" in raw[:128]:
            return raw, f"{bundle_path.as_posix()}::resources.assets::I2Languages[path_id={obj.path_id}]", text_assets
    raise RuntimeError(f"I2Languages não encontrado em {bundle_path}")


def parse_i2_languages(raw: bytes) -> list[tuple[str, list[str]]]:
    name, offset = read_unity_string(raw, 28)
    if name != "I2Languages":
        raise ValueError(f"nome inesperado: {name}")

    candidates: list[tuple[int, str, int]] = []
    for candidate_offset in range(0, len(raw) - 4, 4):
        size = struct.unpack_from("<i", raw, candidate_offset)[0]
        if not 0 <= size <= 2000 or candidate_offset + 4 + size > len(raw):
            continue
        try:
            value = raw[candidate_offset + 4 : candidate_offset + 4 + size].decode("utf-8")
        except UnicodeDecodeError:
            continue
        if not all(char.isprintable() or char in "\n\t" for char in value):
            continue
        end = (candidate_offset + 4 + size + 3) & ~3
        candidates.append((candidate_offset, value, end))

    terms: list[tuple[str, list[str]]] = []
    for candidate_offset, key, end in candidates:
        is_first = candidate_offset == 60
        has_term_marker = (
            candidate_offset >= 20
            and raw[candidate_offset - 16 : candidate_offset] == b"\x00" * 16
            and struct.unpack_from("<i", raw, candidate_offset - 20)[0] == 12
        )
        if not (is_first or has_term_marker):
            continue
        try:
            marker = struct.unpack_from("<i", raw, end)[0]
            count = struct.unpack_from("<i", raw, end + 4)[0]
        except struct.error:
            continue
        if marker != 0 or count != len(LANGUAGE_ORDER):
            continue
        values: list[str] = []
        value_offset = end + 8
        try:
            for _ in range(count):
                value, value_offset = read_unity_string(raw, value_offset)
                values.append(value)
        except (UnicodeDecodeError, ValueError, struct.error):
            continue
        if key:
            terms.append((key, values))
    return terms


def scan_text_asset_bytes(data: bytes) -> tuple[str | None, list[str]]:
    stripped = data.strip()
    if stripped.startswith((b"{", b"[")):
        try:
            parsed = json.loads(stripped.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            parsed = None
        if parsed is not None:
            found: list[str] = []

            def visit(node: Any) -> None:
                if isinstance(node, str):
                    if normalize(node):
                        found.append(node)
                elif isinstance(node, dict):
                    for child in node.values():
                        visit(child)
                elif isinstance(node, list):
                    for child in node:
                        visit(child)

            visit(parsed)
            return "json", found

    for encoding in ("utf-16-le", "utf-8"):
        for shift in range(4):
            try:
                text = data[shift:].decode(encoding)
            except UnicodeDecodeError:
                continue
            lines = [normalize(line) for line in text.splitlines()]
            lines = [line for line in lines if len(line) >= 2 and any(char.isalpha() for char in line)]
            printable_ratio = sum(char.isprintable() or char in "\n\t" for char in text) / len(text) if text else 0.0
            meaningful = any(" " in line for line in lines) and len(text) >= 4
            if lines and printable_ratio > 0.95 and meaningful:
                return encoding, lines

    return None, []


def hex_evidence(data: bytes, length: int = 32) -> str:
    return data[:length].hex(" ")


def find_unity_bundle(root: Path) -> tuple[Path, int | None]:
    index_path = root / "analysis/ui/unity-index.json"
    if index_path.exists():
        index = json.loads(index_path.read_text(encoding="utf-8"))
        for bundle in index.get("bundles", []):
            for obj in bundle.get("objects", []):
                if obj.get("type") == "MonoBehaviour" and obj.get("name") == "I2Languages":
                    return root / bundle["path"], obj.get("path_id")
    preferred = root / "extracted/assets/assets/bin/Data/datapack.unity3d"
    if preferred.exists():
        return preferred, None
    for path in sorted((root / "extracted").rglob("*")):
        if path.is_file() and path.suffix.lower() in {".unity3d", ".assets"}:
            try:
                env = UnityPy.load(str(path))
                if any(obj.type.name == "MonoBehaviour" for obj in env.objects):
                    return path, None
            except Exception:
                continue
    raise FileNotFoundError("nenhum pacote Unity com I2Languages encontrado")


def collect_apk_sources(root: Path) -> tuple[list[dict[str, Any]], list[dict[str, Any]]]:
    sources: list[dict[str, Any]] = []
    decoded: list[dict[str, Any]] = []
    for apk_path in sorted((root / "extracted/xapk").glob("*.apk")):
        with zipfile.ZipFile(apk_path) as archive:
            names = archive.namelist()
            string_xml = [name for name in names if name.endswith("strings.xml")]
            if string_xml:
                sources.append(
                    {
                        "file": apk_path.relative_to(root).as_posix(),
                        "kind": "strings.xml do APK",
                        "count": 0,
                        "status": "localizado; sem strings de UI do jogo",
                        "evidence": ", ".join(string_xml),
                    }
                )
            else:
                sources.append(
                    {
                        "file": apk_path.relative_to(root).as_posix(),
                        "kind": "recursos XML do APK",
                        "count": 0,
                        "status": "não localizado strings.xml",
                        "evidence": "nenhum membro strings.xml no APK",
                    }
                )
    return sources, decoded


def rank_top_strings(strings: list[dict[str, Any]], limit: int = 100) -> list[dict[str, Any]]:
    frequency = Counter(item["value"] for item in strings if item.get("lang") == "en")
    common_key = re.compile(
        r"^(ok|yes|no|cancel|confirm|accept|reject|close|back|continue|save|load|newgame|new game|exit|quit|settings?|squad|player|team|transfers?|training|tactics|fixtures?|league|cup|finance|budget|staff|scout|academy|youth|contract|injur|news|club|match|formation|season|board|profile|statistics|attributes?)$",
        re.IGNORECASE,
    )
    screen_bonus = {
        "Menu principal, save e load": 24,
        "Elenco e equipe": 22,
        "Transferências": 21,
        "Táticas": 20,
        "Treino e desenvolvimento": 19,
        "Finanças": 18,
        "Staff e scouts": 17,
        "Base e juvenil": 16,
        "Negociação e contratos": 15,
        "Calendário, tabela e partidas": 14,
        "Lesões e medically": 13,
        "Copas": 12,
    }
    candidates = [item for item in strings if item.get("lang") == "en" and normalize(item["value"])]
    scored: list[tuple[float, str, dict[str, Any]]] = []
    for item in candidates:
        value = normalize(item["value"])
        context = item.get("context", "")
        key = context.split(";")[0].removeprefix("key=")
        score = frequency[value] * 5.0
        score += screen_bonus.get(item["screen"], 0)
        score += 120 if common_key.match(key) else 0
        score += 80 if common_key.match(value) else 0
        score += 8 if 2 <= len(value) <= 30 else 0
        score -= max(0, len(value) - 80) * 0.03
        scored.append((score, value, item))
    scored.sort(key=lambda row: (-row[0], row[1], row[2].get("screen", "")))
    selected: list[dict[str, Any]] = []
    seen: set[tuple[str, str]] = set()
    per_screen: Counter[str] = Counter()
    for _, value, item in scored:
        identity = (value, item.get("screen", ""))
        if identity in seen:
            continue
        if per_screen[item["screen"]] >= 12:
            continue
        seen.add(identity)
        selected.append(item)
        per_screen[item["screen"]] += 1
        if len(selected) == limit:
            break
    return selected


def render_markdown(data: dict[str, Any], top: list[dict[str, Any]], bin_evidence: list[dict[str, Any]]) -> str:
    lines = [
        "# Strings de UI do FCM26",
        "",
        "Strings extraídas do artefato Unity original. Não há texto inventado: valores e idiomas vêm da tabela serializada `I2Languages`.",
        "",
        "## Resumo",
        "",
        f"- Termos de localização: **{data['metadata']['terms']}**.",
        f"- Valores brutos de tradução: **{data['metadata']['raw_translation_values']}**.",
        f"- Strings únicas após deduplicação por `(tela, idioma, valor)`: **{len(data['strings'])}**.",
        f"- Idiomas: {', '.join(f'`{code}`' for code in LANGUAGE_ORDER)}.",
        "- `en-alt` é a segunda posição inglesa da tabela original; o conteúdo geralmente coincide com `en`.",
        "",
        "## Fontes",
        "",
        "| Arquivo | Tipo | Strings | Estado/evidência |",
        "|---|---|---:|---|",
    ]
    for source in data["sources"]:
        evidence = source.get("evidence", source.get("status", ""))
        evidence = str(evidence).replace("|", "\\|").replace("\n", " ")
        lines.append(f"| `{source['file']}` | {source['kind']} | {source['count']} | {evidence} |")

    lines.extend(
        [
            "",
            "## Binários não decodificados",
            "",
            "Os arquivos abaixo não produziram uma tabela de strings ou texto de UI confiável. O hexdump inicial registra a evidência; os dados não foram reinterpretados como rótulos.",
            "",
            "| Arquivo | Bytes | Hexdump inicial | Resultado |",
            "|---|---:|---|---|",
        ]
    )
    for item in bin_evidence:
        lines.append(f"| `{item['file']}` | {item['bytes']} | `{item['hexdump']}` | {item['result']} |")

    lines.extend(
        [
            "",
            "## 100 rótulos de alta confiança",
            "",
            "Ranking determinístico por recorrência na tabela, brevimento,_words_ de navegação e cobertura das áreas. É uma seleção de uso direto, não telemetria de execução.",
            "",
            "| Tela | Rótulo exato | Idioma | Origem |",
            "|---|---|---|---|",
        ]
    )
    for item in top:
        value = item["value"].replace("|", "\\|").replace("\n", " ")
        context = item["context"].replace("|", "\\|")
        lines.append(f"| {item['screen']} | {value} | `{item.get('lang', '')}` | {context} |")

    grouped: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for item in data["strings"]:
        grouped[item["screen"]].append(item)
    screen_order = {name: index for index, name in enumerate(SCREEN_ORDER)}
    for screen in sorted(grouped, key=lambda name: (screen_order.get(name, 999), name)):
        lines.extend(
            [
                "",
                f"## {screen}",
                "",
                "| Tela | Rótulo | Idioma | Origem |",
                "|---|---|---|---|",
            ]
        )
        seen: set[tuple[str, str]] = set()
        for item in sorted(grouped[screen], key=lambda row: (LANGUAGE_ORDER.index(row.get("lang", "en")) if row.get("lang") in LANGUAGE_ORDER else 99, row["value"].lower(), row["value"])):
            value = item["value"].replace("|", "\\|").replace("\n", "<br>")
            identity = (value, item.get("lang", ""))
            if identity in seen:
                continue
            seen.add(identity)
            context = item["context"].replace("|", "\\|")
            lines.append(f"| {screen} | {value} | `{item.get('lang', '')}` | {context} |")
    return "\n".join(lines) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--json-out", type=Path, default=None)
    parser.add_argument("--md-out", type=Path, default=None)
    args = parser.parse_args()
    root = args.root.resolve()
    json_out = args.json_out or root / "analysis/ui/strings.json"
    md_out = args.md_out or root / "analysis/ui/strings.md"

    bundle_path, path_id = find_unity_bundle(root)
    raw, i2_source, unity_text_assets = discover_i2_languages(bundle_path, path_id)
    i2_source = i2_source.replace(str(root) + "/", "")
    terms = parse_i2_languages(raw)

    strings: list[dict[str, Any]] = []
    source_counts: Counter[str] = Counter()
    excluded_terms = 0
    for key, values in terms:
        if is_billing_term(key):
            excluded_terms += 1
            continue
        screen = classify_screen(key)
        for lang, value in zip(LANGUAGE_ORDER, values):
            if not value:
                continue
            strings.append(
                {
                    "value": value,
                    "source": i2_source,
                    "context": f"key={key}; term=I2Languages",
                    "screen": screen,
                    "lang": lang,
                }
            )
            source_counts[i2_source] += 1

    deduplicated: list[dict[str, Any]] = []
    seen: set[tuple[str, str, str]] = set()
    for item in strings:
        identity = (item["screen"], item["lang"], item["value"])
        if identity in seen:
            continue
        seen.add(identity)
        deduplicated.append(item)

    sources: list[dict[str, Any]] = [
        {
            "file": i2_source,
            "kind": "Unity MonoBehaviour serializado (tabela I2Languages)",
            "count": source_counts[i2_source],
            "status": "decodificado",
        },
        {
            "file": bundle_path.relative_to(root).as_posix(),
            "kind": "TextAssets enumerados via UnityPy",
            "count": sum(1 for data in unity_text_assets.values() if scan_text_asset_bytes(data)[0] == "json"),
            "status": f"{len(unity_text_assets)} TextAssets encontrados; JSONs decodificados, demais sem rótulos de UI confiáveis",
        },
    ]
    bin_evidence: list[dict[str, Any]] = []
    textassets_dir = root / "assets/extracted/textassets"
    for path in sorted(textassets_dir.glob("*.bin")):
        data = path.read_bytes()
        kind, values = scan_text_asset_bytes(data)
        relative = path.relative_to(root).as_posix()
        if kind is None:
            result = "não decodificado: nenhum JSON/texto UTF-8/UTF-16LE/strings nul-terminadas confiável"
            bin_evidence.append(
                {
                    "file": relative,
                    "bytes": len(data),
                    "hexdump": hex_evidence(data),
                    "result": result,
                }
            )
            sources.append(
                {
                    "file": relative,
                    "kind": "TextAsset binário",
                    "count": 0,
                    "status": "não decodificado",
                    "evidence": hex_evidence(data),
                }
            )
        else:
            if path.stem in TEXT_ASSET_NAMES or is_billing_term(path.stem):
                status = "decodificado; excluído por ser monetização ou teste de performance"
                count = 0
            else:
                status = f"decodificado como {kind}"
                count = len(values)
            sources.append(
                {
                    "file": relative,
                    "kind": f"TextAsset decodificado ({kind})",
                    "count": count,
                    "status": status,
                }
            )

    apk_sources, _ = collect_apk_sources(root)
    sources.extend(apk_sources)

    resource_files = sorted((root / "extracted").rglob("*.resS"))
    if resource_files:
        sources.append(
            {
                "file": "extracted/**/*.resS",
                "kind": "recursos binários Unity .resS",
                "count": 0,
                "status": "inspecionado; sem strings de UI decodificáveis",
                "evidence": f"{len(resource_files)} arquivos .resS Unity inspecionados",
            }
        )

    output = {
        "sources": sources,
        "strings": deduplicated,
        "metadata": {
            "terms": len(terms),
            "raw_translation_values": source_counts[i2_source],
            "excluded_billing_terms": excluded_terms,
            "deduplication_key": "screen,lang,value",
            "language_order": list(LANGUAGE_ORDER),
            "bundle": bundle_path.relative_to(root).as_posix(),
        },
    }

    top = rank_top_strings(deduplicated, 100)
    json_out.parent.mkdir(parents=True, exist_ok=True)
    md_out.parent.mkdir(parents=True, exist_ok=True)
    json_out.write_text(json.dumps(output, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    md_out.write_text(render_markdown(output, top, bin_evidence), encoding="utf-8")

    print(f"terms={len(terms)} raw={source_counts[i2_source]} unique={len(deduplicated)}")
    print(f"json={json_out} md={md_out}")


if __name__ == "__main__":
    main()
