#!/usr/bin/env python3
"""Generate reproducible metrics and semantic metadata for FCM26 UI images."""

from __future__ import annotations

import argparse
import json
import re
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any

import numpy as np
from PIL import Image

CATEGORIES = (
    "background",
    "panel",
    "card",
    "button",
    "tab",
    "header",
    "icon",
    "badge",
    "avatar",
    "kit",
    "logo",
    "ball",
    "flag",
    "cursor",
    "progress_bar",
    "slider",
    "toggle",
    "scrollbar",
    "chart",
    "trophy",
    "medal",
    "list_row",
    "dialog",
    "other",
)

DOMAIN_PATTERNS = {
    "elenco": r"squad|team|player|avatar|staff|coach|formation|lineup|fitness|injur|morale|personality|mentality|playingstyle|talent|boot|shirt|kit_",
    "mercado": r"transfer|market|loan|offer|bid|deal|wage|salary|value|contract|money|finance|financial|dollar|allied|scout",
    "treino": r"train|training|fitness|gym|agility|athlet|mental|recover|wellbeing|attribute|skill|stopwatch",
    "táticas": r"tactic|attacking|defending|formation|position|playstyle|mentality|instruct|preset|strategy|attcross|attsetplay|attwide|attcentral",
    "calendário": r"calendar|schedule|fixture|nextmatch|match|day|week|month|season|fixturelist|competition",
    "copas": r"trophy|cup|champion|league|liga|serie|copa|europa|euro|fa cup|fifa|world|medal",
    "finanças": r"finance|financial|budget|wage|salary|dollar|money|budget|clubfinances|revenue|cost|transferbudget",
    "pessoal": r"staff|coach|manager|board|director|personnel|scouting|teambuilding|avatar|suit|tracksuit|academy",
}

ATLAS_INFO = {
    "sactx-0-1024x1024-Uncompressed-Non_Compressed-23db6b53": {
        "unity_atlas": "Non Compressed",
        "bundle": "extracted/rebuilt-data/globalgamemanagers.assets",
        "layout": "Atlas genérico de 1024×1024; os 97 sprites empacotados têm regiões de 128×128, 64×64 ou 32×32, distribuídos por linhas/colunas sem uma grade rígida única.",
    },
    "sactx-1-512x512-Uncompressed-Non_Compressed-23db6b53": {
        "unity_atlas": "Non Compressed",
        "bundle": "extracted/rebuilt-data/globalgamemanagers.assets",
        "layout": "Segunda página de 512×512 do atlas genérico, com regiões quadradas de até 128×128 e separação por transparência.",
    },
    "sactx-0-2048x2048-ETC2-Sprite_Atlas_-_Avatars-2089f7bb": {
        "unity_atlas": "Sprite Atlas - Avatars",
        "bundle": "extracted/rebuilt-data/sharedassets0.assets",
        "layout": "Grade flexível 2048×2048 para avatares, com peças quadradas e canais transparentes entre rosto, cabelo, corpo e uniforme.",
    },
    "sactx-0-2048x1024-ETC2-Sprite_Atlas_-_Trophies-2f394d1c": {
        "unity_atlas": "Sprite Atlas - Trophies",
        "bundle": "extracted/rebuilt-datapack/sharedassets3.assets",
        "layout": "Atlas 2048×1024 com 57 troféus; cada peça mantém proportions individuais e é separada dos vizinhos por transparência.",
    },
    "LiberationSans_SDF_Atlas": {
        "unity_atlas": "LiberationSans SDF Atlas",
        "bundle": "extracted/rebuilt-data/sharedassets0.assets",
        "layout": "Atlas SDF de fonte 1024×1024; glifos organizados em linhas, não é atlas de elementos de interface interativos.",
    },
    "ARIAL_Atlas": {
        "unity_atlas": "ARIAL Atlas",
        "bundle": "extracted/rebuilt-datapack/resources.assets",
        "layout": "Atlas tipográfico 1024×1024 com glifos em grade; usado como fonte, não como conjunto de botões/painéis.",
    },
}


def tokens(name: str) -> list[str]:
    value = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    return [token.lower() for token in re.split(r"[^A-Za-z0-9]+", value) if token]


def classify(name: str) -> str:
    n = name.lower()
    words = set(tokens(name))
    compact = re.sub(r"[^a-z0-9]", "", n)
    if re.search(r"(^|_)background($|_)|(^|_)back[-_ ]?\d|^sky_back$|player_backgrounds", n):
        return "background"
    if "cursor" in compact or "mouse" in compact:
        return "cursor"
    if "scrollbar" in compact or "scroll_bar" in n:
        return "scrollbar"
    if "progress" in compact or "progressbar" in compact or "barfill" in compact:
        return "progress_bar"
    if "slider" in compact:
        return "slider"
    if "toggle" in compact or "checkbox" in compact or "checkmark" in compact:
        return "toggle"
    if "dialog" in compact or "popup" in compact or "modal" in compact:
        return "dialog"
    if "trophy" in compact:
        return "trophy"
    if "medal" in compact:
        return "medal"
    if "badge" in compact:
        return "badge"
    if "avatar" in compact or "face_" in n:
        return "avatar"
    if "logo" in compact:
        return "logo"
    if "flag" in compact:
        return "flag"
    if "ball" in compact:
        return "ball"
    if "kit" in compact or "tracksuit" in compact or "shirt" in compact:
        return "kit"
    if "cursor" in words:
        return "cursor"
    if any(token in words for token in ("button", "btn", "menu")) or "button" in compact:
        return "button"
    if any(token in words for token in ("tab", "tabs")):
        return "tab"
    if "header" in compact:
        return "header"
    if any(token in words for token in ("panel", "pane", "frame", "box", "base")) or any(token in compact for token in ("panel", "pane", "frame", "box", "base")):
        return "panel"
    if "card" in compact:
        return "card"
    if "icon" in compact or any(token in words for token in ("arrow", "arrows")):
        return "icon"
    if "row" in words or "list_row" in compact:
        return "list_row"
    if "chart" in compact or "graph" in compact or "heatmap" in compact:
        return "chart"
    if "ui" in words or "uisprite" in compact or "uimask" in compact:
        return "panel"
    return "other"


def infer_state(name: str) -> str | None:
    n = name.lower()
    if any(token in n for token in ("pressed", "press", "active")):
        return "pressed"
    if any(token in n for token in ("hover", "lighter", "highlight")):
        return "hover"
    if any(token in n for token in ("disabled", "inactive")):
        return "disabled"
    if "normal" in n:
        return "normal"
    return None


def classify_domain(name: str) -> list[str]:
    n = name.lower()
    return [domain for domain, pattern in DOMAIN_PATTERNS.items() if re.search(pattern, n)]


def mean_rgb(rgb: np.ndarray, alpha: np.ndarray) -> np.ndarray:
    if len(rgb) == 0:
        return np.array([0, 0, 0], dtype=np.float32)
    return rgb.astype(np.float32).mean(axis=0)


def color_metrics(rgb: np.ndarray, alpha: np.ndarray) -> tuple[int, list[str]]:
    visible = alpha > 0
    if not np.any(visible):
        return 0, []
    pixels = rgb[visible]
    quantized = (pixels.astype(np.uint16) // 16).astype(np.uint16)
    packed = (quantized[:, 0] << 8) | (quantized[:, 1] << 4) | quantized[:, 2]
    unique, counts = np.unique(packed, return_counts=True)
    order = np.argsort(counts)[::-1][:5]
    colors: list[str] = []
    for index in order:
        q = unique[index]
        qr = ((q >> 8) & 15) * 16 + 8
        qg = ((q >> 4) & 15) * 16 + 8
        qb = (q & 15) * 16 + 8
        mask = packed == q
        mean = pixels[mask].mean(axis=0)
        mean = np.clip(mean, 0, 255).astype(np.uint8)
        colors.append(f"#{mean[0]:02X}{mean[1]:02X}{mean[2]:02X}")
    return int(len(unique)), colors


def edge_uniform(line: np.ndarray, alpha: np.ndarray, threshold: int = 3) -> bool:
    visible = alpha > 0
    if np.count_nonzero(visible) < max(2, int(len(alpha) * 0.25)):
        return False
    quantized = (line[visible].astype(np.uint16) // 16).astype(np.uint16)
    packed = (quantized[:, 0] << 8) | (quantized[:, 1] << 4) | quantized[:, 2]
    return len(np.unique(packed)) <= threshold


def detect_nine_slice(rgb: np.ndarray, alpha: np.ndarray, name: str, distinct: int) -> dict[str, int] | None:
    height, width = alpha.shape
    if width < 16 or height < 16:
        return None

    def contiguous_rows(start: int, step: int) -> int:
        size = 0
        for offset in range(4):
            index = start + step * offset
            if index < 0 or index >= height:
                break
            if not edge_uniform(rgb[index], alpha[index]):
                break
            size += 1
        return size

    top = contiguous_rows(0, 1)
    bottom = contiguous_rows(height - 1, -1)
    left = 0
    for offset in range(4):
        index = offset
        if edge_uniform(rgb[:, index], alpha[:, index]):
            left += 1
        else:
            break
    right = 0
    for offset in range(4):
        index = width - 1 - offset
        if edge_uniform(rgb[:, index], alpha[:, index]):
            right += 1
        else:
            break

    if not (top and bottom and left and right):
        return None
    if 2 * top >= height or 2 * bottom >= height or 2 * left >= width or 2 * right >= width:
        return None

    edge = np.concatenate((rgb[0], rgb[-1], rgb[:, 0], rgb[:, -1]), axis=0)
    center = rgb[height // 4 : height * 3 // 4, width // 4 : width * 3 // 4]
    edge_alpha = np.concatenate((alpha[0], alpha[-1], alpha[:, 0], alpha[:, -1]))
    center_alpha = alpha[height // 4 : height * 3 // 4, width // 4 : width * 3 // 4]
    edge_mean = mean_rgb(edge, edge_alpha)
    center_mean = mean_rgb(center, center_alpha)
    visual_difference = float(np.linalg.norm(edge_mean - center_mean))
    transparent_corner = alpha[0, 0] < 250 or alpha[0, -1] < 250 or alpha[-1, 0] < 250 or alpha[-1, -1] < 250
    name_hint = bool(re.search(r"frame|button|panel|box|base|gradient|header|row", name, re.I))
    if not (visual_difference >= 10 or transparent_corner or (name_hint and distinct > 3)):
        return None
    return {"left": left, "top": top, "right": right, "bottom": bottom}


def image_metrics(path: Path) -> dict[str, Any]:
    with Image.open(path) as source:
        has_alpha_channel = "A" in source.getbands() or "transparency" in source.info
        image = source.convert("RGBA")
    array = np.asarray(image)
    alpha = array[:, :, 3]
    rgb = array[:, :, :3]
    visible = alpha > 0
    if np.any(visible):
        ys, xs = np.nonzero(visible)
        bbox = [int(xs.min()), int(ys.min()), int(xs.max() - xs.min() + 1), int(ys.max() - ys.min() + 1)]
    else:
        bbox = [0, 0, 0, 0]
    distinct, colors = color_metrics(rgb, alpha)
    name = path.stem
    category = classify(name)
    nine_slice = detect_nine_slice(rgb, alpha, name, distinct)
    stretch_categories = {"panel", "card", "button", "header", "background", "dialog"}
    strong_name_hint = bool(
        re.search(
            r"frame|button|panel|card|pane|base|gradient|header|(?:^|[_-])row(?:[_-]|$)|whitecard|outlin|playerhold",
            name,
            re.I,
        )
    )
    if category not in stretch_categories and not strong_name_hint:
        nine_slice = None
    return {
        "w": image.width,
        "h": image.height,
        "alpha": bool(has_alpha_channel),
        "transparent": bool(np.any(alpha < 255)),
        "bbox": bbox,
        "distinct_colors": distinct,
        "colors": colors,
        "nine_slice": nine_slice,
    }


def bundle_sources(manifest: Path) -> dict[str, str]:
    sources: dict[str, set[str]] = defaultdict(set)
    if not manifest.exists():
        return {}
    try:
        data = json.loads(manifest.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    for asset in data.get("assets", []):
        file = asset.get("file", "")
        if file.lower().endswith(".png"):
            sources[Path(file).name].add(asset.get("origin") or "unknown")
    return {name: ", ".join(sorted(values)) for name, values in sources.items()}


def atlas_description(name: str) -> str | None:
    return ATLAS_INFO.get(name, {}).get("layout")


def relevance(item: dict[str, Any]) -> int:
    name = item["name"].lower()
    category = item["category"]
    score = {
        "background": 100,
        "panel": 80,
        "card": 78,
        "button": 85,
        "tab": 80,
        "header": 78,
        "icon": 65,
        "badge": 58,
        "avatar": 55,
        "kit": 40,
        "logo": 85,
        "ball": 35,
        "flag": 35,
        "cursor": 70,
        "progress_bar": 70,
        "slider": 70,
        "toggle": 70,
        "scrollbar": 70,
        "chart": 60,
        "trophy": 45,
        "medal": 45,
        "list_row": 60,
        "dialog": 75,
        "other": 10,
    }[category]
    if any(key in name for key in ("hub", "home", "menu", "squad", "training", "tactic", "finance", "calendar")):
        score += 12
    if item.get("nine_slice"):
        score += 10
    if item.get("atlas"):
        score += 20
    return score


def markdown_table(items: list[dict[str, Any]]) -> str:
    lines = [
        "| Nome | Arquivo | Tamanho | Categoria | 9-slice (L/T/R/B) | Cor dominante |",
        "|---|---|---:|---|---|---|",
    ]
    for item in items:
        nine = item["nine_slice"]
        edges = f"{nine['left']}/{nine['top']}/{nine['right']}/{nine['bottom']}" if nine else "—"
        dominant = item["colors"][0] if item["colors"] else "—"
        lines.append(
            f"| {item['name']} | `{item['file']}` | {item['w']}×{item['h']} | {item['category']} | {edges} | `{dominant}` |"
        )
    return "\n".join(lines)


def build_report(records: list[dict[str, Any]]) -> str:
    by_category: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for record in records:
        by_category[record["category"]].append(record)

    ranked = sorted(records, key=lambda item: (-relevance(item), item["name"].lower(), item["file"]))
    relevant = ranked[:120]
    backgrounds = sorted(by_category["background"], key=lambda item: item["name"].lower())
    buttons = sorted(by_category["button"], key=lambda item: item["name"].lower())
    state_items = sorted(
        [item for item in records if item.get("state")],
        key=lambda item: (item["state"], item["name"].lower()),
    )
    panels = sorted(by_category["panel"] + by_category["card"], key=lambda item: item["name"].lower())

    parts = [
        "# Métricas e semântica dos sprites/texturas de UI",
        "",
        "Análise estática dos PNGs extraídos do Unity original. As dimensões são pixels; `bbox` usa origem no canto superior esquerdo. `alpha` indica presença de canal alfa e `transparent` indica transparência efetiva (algum canal alfa < 255). `distinct_colors` usa quantização RGB de 4 bits por canal.",
        "",
        "## Resumo",
        "",
        f"- PNGs indexados: **{len(records)}** ({len(by_category['icon'])} ícones e {len(by_category['avatar'])} avatares, entre outras classes).",
        f"- Assets com 9-slice sugerido: **{sum(bool(item['nine_slice']) for item in records)}**.",
        f"- Assets com transparência efetiva: **{sum(item['transparent'] for item in records)}**.",
        "",
        "## Fundos",
        "",
        "### Candidatos explícitos por nome",
        "",
        markdown_table(backgrounds) if backgrounds else "Nenhum candidato explícito.",
        "",
        "### Fundos com maior área (candidatos por dimensões e semântica de UI)",
        "",
        markdown_table(sorted([item for item in records if item["category"] != "other"], key=lambda item: -(item["w"] * item["h"]))[:20]),
        "",
        "## Botões e estados",
        "",
        "Estados são inferidos pelo sufixo do nome; quando não há sufixo explícito, o conjunto `normal` é o único estado observado. Não foram encontrados sprites um `hover`/`pressed`/`disabled` completos para cada botão; os estados abaixo são os arquivos realmente presentes.",
        "",
        markdown_table(buttons) if buttons else "Nenhum botão classificado.",
        "",
        "### Estados explicitamente nomeados",
        "",
        markdown_table(state_items) if state_items else "Nenhum sufixo de estado encontrado.",
        "",
        "## Painéis, cards e frames",
        "",
        markdown_table(panels) if panels else "Nenhum painel/card classificado.",
        "",
        "## Ícones por domínio",
        "",
    ]

    for domain in DOMAIN_PATTERNS:
        domain_items = [
            item
            for item in records
            if item["category"] == "icon" and domain in classify_domain(item["name"])
        ]
        domain_items.sort(key=lambda item: item["name"].lower())
        parts.extend((f"### {domain.capitalize()}", "", markdown_table(domain_items) if domain_items else "Nenhum ícone inequivocamente classificado.", ""))

    logos = sorted(by_category["logo"], key=lambda item: item["name"].lower())
    parts.extend(("## Logos", "", markdown_table(logos) if logos else "Nenhum logo classificado.", ""))

    atlas_items = [item for item in records if item.get("atlas")]
    parts.extend(("## Atlas Unity", "", "Os bundles foram percorridos com UnityPy 1.25.4. Os atlas de UI/recursos abaixo já estavam extraídos; nenhum arquivo novo foi necessário e nenhum foi sobrescrito.", ""))
    for item in atlas_items:
        parts.append(f"### {item['name']}")
        parts.append("")
        parts.append(f"- Arquivo: `{item['file']}`")
        parts.append(f"- Dimensões: {item['w']}×{item['h']}")
        parts.append(f"- Bundle Unity: `{item['atlas']['bundle']}`")
        parts.append(f"- Divisão: {item['atlas']['layout']}")
        parts.append("")

    parts.extend(("## Tabela dos assets de UI mais relevantes", "", markdown_table(relevant), ""))

    counts = Counter(item["category"] for item in records)
    parts.extend(("## Contagens por categoria", "", "| Categoria | Quantidade |", "|---|---:|"))
    parts.extend((f"| {category} | {counts.get(category, 0)} |" for category in CATEGORIES))
    parts.append("")
    return "\n".join(parts)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sprites", type=Path, default=Path("assets/extracted/sprites"))
    parser.add_argument("--textures", type=Path, default=Path("assets/extracted/textures"))
    parser.add_argument("--out", type=Path, default=Path("assets/ui/sprite_index.json"))
    parser.add_argument("--report", type=Path, default=Path("analysis/ui/sprite-metrics.md"))
    parser.add_argument("--manifest", type=Path, default=Path("assets/extracted/manifest.json"))
    parser.add_argument("--limit", type=int, default=0, help="Optional debugging limit per input directory")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    sources = bundle_sources(args.manifest)
    records: list[dict[str, Any]] = []
    for kind, directory in (("sprite", args.sprites), ("texture", args.textures)):
        files = sorted(directory.glob("*.png"), key=lambda path: path.name.lower())
        if args.limit:
            files = files[: args.limit]
        for path in files:
            metrics = image_metrics(path)
            name = path.stem
            atlas = ATLAS_INFO.get(name)
            record = {
                "name": name,
                "file": path.as_posix(),
                "w": metrics["w"],
                "h": metrics["h"],
                "alpha": metrics["alpha"],
                "transparent": metrics["transparent"],
                "bbox": metrics["bbox"],
                "distinct_colors": metrics["distinct_colors"],
                "colors": metrics["colors"],
                "nine_slice": metrics["nine_slice"],
                "category": classify(name),
                "state": infer_state(name),
                "bundle_source": sources.get(path.name, "unknown"),
                "asset_kind": kind,
            }
            if atlas:
                record["atlas"] = atlas
            records.append(record)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps({"sprites": records}, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(build_report(records), encoding="utf-8")
    print(f"Indexed {len(records)} PNGs -> {args.out}")
    print(f"Report -> {args.report}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
