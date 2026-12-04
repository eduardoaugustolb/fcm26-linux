#!/usr/bin/env python3
"""Gera especificacoes de layout das telas Unity do FCM26.

Le GameObject/RectTransform/MonoBehaviour diretamente dos bundles Unity com
UnityPy. Quando o typetree de um MonoBehaviour nao esta disponivel, decodifica
o cabecalho serializado e os campos usados por Image/Text sem inventar dados.

Saida:
  analysis/ui/screens/*.json
  analysis/ui/screen-map.md

Uso:
  python3 tools/unity_ui_specs.py
"""

from __future__ import annotations

import argparse
import json
import math
import struct
from dataclasses import dataclass
from pathlib import Path
from typing import Any

try:
    import UnityPy
except ImportError as error:  # pragma: no cover
    raise SystemExit("UnityPy 1.25.4 ou superior e necessario") from error

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "analysis" / "ui"
SCREEN_DIR = OUT_DIR / "screens"

DATAPACK = ROOT / "extracted" / "rebuilt-datapack"
BASE_DATA = ROOT / "extracted" / "base-data" / "assets" / "bin" / "Data" / "data.unity3d"
REBUILT_DATA = ROOT / "extracted" / "rebuilt-data"

# Valores observados no RectTransform raiz "UI Manager" e no CanvasScaler.
REFERENCE_RESOLUTION = {"w": 524, "h": 1136}

SCREENS = [
    # bundle-base: login, persistencia e configuracoes.
    ("login", BASE_DATA, "Login Screen", 1),
    ("login-email", BASE_DATA, "Login Screen (email)", 1),
    ("create-account", BASE_DATA, "Login Screen Create Account", 1),
    ("processing", BASE_DATA, "Processing Screen", 1),
    ("save-load", BASE_DATA, "LoadSaveGamePopup", 1),
    ("select-dataset", BASE_DATA, "SelectDataSetPanel", 1),
    ("settings", BASE_DATA, "Settings Panel", 1),
    ("options", BASE_DATA, "Options", 1),
    # datapack: navegacao principal e gerenciamento do clube.
    ("main-hub", DATAPACK / "level3", "Main Hub", 1),
    ("squad", DATAPACK / "level3", "Squad Dynamic", 1),
    ("team", DATAPACK / "level3", "Team Main", 1),
    ("transfer-market", DATAPACK / "level3", "Transfers Main", 1),
    ("transfer-room", DATAPACK / "level3", "Transfer Room", 1),
    ("transfer-offer", DATAPACK / "level3", "Staff/Player Contracts - Make Offer", 1),
    ("staff", DATAPACK / "level3", "Staff Main", 1),
    ("academy", DATAPACK / "level3", "Youth Team - Academy", 1),
    ("finances", DATAPACK / "level3", "Finances", 3),
    ("budgets", DATAPACK / "level3", "Budgets", 1),
    ("calendar", DATAPACK / "level3", "CalendarDisplay", 1),
    ("fixtures-results", DATAPACK / "level3", "Fixtures and Results - Main", 1),
    ("league-table", DATAPACK / "level3", "League Tables - Main (1)", 1),
    ("training", DATAPACK / "level3", "Training Session PLanner", 1),
    ("tactics", DATAPACK / "level3", "Tactical Effectiveness", 1),
    ("scouting", DATAPACK / "level3", "Scout Hub", 1),
    ("messages", DATAPACK / "level3", "Mailbox", 1),
    ("player-detail", DATAPACK / "level3", "Team - Player Info New", 1),
    ("profile", DATAPACK / "level3", "Your Info - Profile", 1),
    ("settings-hub", DATAPACK / "level3", "Settings Panel", 1),
    ("help", DATAPACK / "level3", "Help", 1),
    ("tutorial", DATAPACK / "level3", "Tutorial", 1),
    # datapack: fluxo de partida.
    ("pre-match", DATAPACK / "level2", "Pre Match Team Selections (scout)", 1),
    ("match-stats", DATAPACK / "level2", "Match Stats", 3),
    ("half-time", DATAPACK / "level2", "HalfTimePanel", 1),
    ("post-match-results", DATAPACK / "level2", "Post Match Results", 1),
    ("start-game", DATAPACK / "level2", "Start Game Screen", 1),
    ("end-game", DATAPACK / "level2", "End Game Screen", 1),
    ("rewards", DATAPACK / "level2", "Rewards Screen", 1),
]

# A acao e inferida do nome do GameObject/Botao, nunca de telemetria.
FLOW = [
    ("login", "login-email", "Button - LoginWEmail"),
    ("login", "create-account", "Button - Create New Account"),
    ("login", "save-load", "Button - LoadLocalSave"),
    ("login", "processing", "Button - Continue / Login"),
    ("processing", "main-hub", "processamento concluido"),
    ("main-hub", "squad", "Button - Squad"),
    ("main-hub", "team", "Button - Team / Button - TeamSelection"),
    ("main-hub", "transfer-market", "Button - Transfer Market"),
    ("main-hub", "staff", "Button - Staff"),
    ("main-hub", "academy", "Button - Academy"),
    ("main-hub", "finances", "Button - Finances"),
    ("main-hub", "calendar", "Calendar / Calendar Advance"),
    ("main-hub", "fixtures-results", "Button - Fixtures Results"),
    ("main-hub", "league-table", "Button - League Tables"),
    ("main-hub", "training", "Button - Training / Button - Training Schedule"),
    ("main-hub", "tactics", "Button - Tactics"),
    ("main-hub", "scouting", "Button - Head Scout / Scout Hub"),
    ("main-hub", "messages", "Your Info - Jobs Screen / Scrolling List - Messages"),
    ("main-hub", "profile", "Button - Full Profile"),
    ("main-hub", "settings-hub", "Button - Options"),
    ("squad", "player-detail", "PlayerHolder / Player Name Text"),
    ("transfer-market", "transfer-room", "Button - Transfer Room"),
    ("transfer-market", "transfer-offer", "Button - Offer Contract / Make Offer"),
    ("staff", "transfer-market", "Button - Staff Search"),
    ("settings-hub", "main-hub", "Button - Back"),
    ("help", "main-hub", "Button - Back"),
    ("tutorial", "main-hub", "Button - Skip / Button - Back"),
    ("main-hub", "pre-match", "MATCHDAY / Next match"),
    ("pre-match", "match-stats", "Button - Match Stats"),
    ("pre-match", "half-time", "HalfTimePanel"),
    ("half-time", "post-match-results", "MatchOverlaysCanvas / fim da partida"),
    ("post-match-results", "main-hub", "Button - Back To Match"),
    ("start-game", "pre-match", "Start Game Screen"),
    ("end-game", "rewards", "End Game Screen"),
    ("rewards", "main-hub", "Button - Back / continuar"),
]

KEY_SCREENS = [
    "login",
    "main-hub",
    "squad",
    "transfer-market",
    "finances",
    "training",
    "fixtures-results",
    "pre-match",
]


def vec2(value: Any) -> list[float]:
    return [round(float(value.x), 5), round(float(value.y), 5)]


def align4(value: int) -> int:
    return (value + 3) & ~3


def read_string(raw: bytes, offset: int) -> tuple[str | None, int]:
    if offset + 4 > len(raw):
        return None, offset
    length = struct.unpack_from("<i", raw, offset)[0]
    if length < 0 or length > 1_000_000 or offset + 4 + length > len(raw):
        return None, offset
    value = raw[offset + 4 : offset + 4 + length].decode("utf-8", errors="replace")
    return value, offset + 4 + align4(length)


def read_pptr(raw: bytes, offset: int) -> tuple[int, int] | None:
    if offset + 12 > len(raw):
        return None
    file_id, path_id = struct.unpack_from("<iq", raw, offset)
    return file_id, path_id


def mono_base_end(raw: bytes) -> int:
    if len(raw) < 32:
        return len(raw)
    name_length = struct.unpack_from("<i", raw, 28)[0]
    if name_length <= 0 or name_length > 1_000_000:
        return 32
    return 32 + align4(name_length + 1)


def mono_script_id(raw: bytes) -> tuple[int, int] | None:
    if len(raw) < 28:
        return None
    return struct.unpack_from("<iq", raw, 16)


@dataclass
class ScreenScene:
    path: Path
    environment: Any
    game_objects: dict[int, Any]
    transforms: dict[int, Any]
    transform_by_go: dict[int, int]
    go_by_transform: dict[int, int]
    objects_by_file: dict[str, dict[int, Any]]
    serialized_by_name: dict[str, Any]
    script_names: dict[int, str]
    go_owner: dict[int, Any]

    @classmethod
    def load(cls, path: Path) -> "ScreenScene":
        environment = UnityPy.load(str(path))
        serialized_by_name: dict[str, Any] = {}
        for file in environment.files.values():
            if hasattr(file, "externals"):
                serialized_by_name[file.name] = file
            nested = getattr(file, "files", None)
            if isinstance(nested, dict):
                for name, child in nested.items():
                    if hasattr(child, "externals"):
                        serialized_by_name[name] = child

        game_objects: dict[int, Any] = {}
        transforms: dict[int, Any] = {}
        transform_by_go: dict[int, int] = {}
        go_by_transform: dict[int, int] = {}
        objects_by_file: dict[str, dict[int, Any]] = {}
        go_owner: dict[int, Any] = {}

        for serialized in serialized_by_name.values():
            index: dict[int, Any] = {}
            for obj in (getattr(serialized, "objects", None) or {}).values():
                index[obj.path_id] = obj
            objects_by_file[serialized.name] = index

        for serialized in serialized_by_name.values():
            for obj in (getattr(serialized, "objects", None) or {}).values():
                if obj.type.name != "GameObject":
                    continue
                try:
                    game = obj.read()
                except Exception:
                    continue
                game_objects[obj.path_id] = game
                go_owner[obj.path_id] = serialized
                for component in game.m_Component:
                    component_path = component.component.path_id
                    reader = serialized.objects.get(component_path)
                    if reader is None or reader.type.name not in ("Transform", "RectTransform"):
                        continue
                    try:
                        transform = reader.read()
                    except Exception:
                        continue
                    transforms[component_path] = transform
                    transform_by_go[obj.path_id] = component_path
                    go_by_transform[component_path] = obj.path_id

        script_names: dict[int, str] = {}
        for serialized in serialized_by_name.values():
            for obj in (getattr(serialized, "objects", None) or {}).values():
                if obj.type.name != "MonoScript":
                    continue
                try:
                    script = obj.read()
                except Exception:
                    continue
                name = getattr(script, "m_ClassName", "") or getattr(script, "m_Name", "")
                script_names[obj.path_id] = name or "MonoBehaviour"

        return cls(
            path=path,
            environment=environment,
            game_objects=game_objects,
            transforms=transforms,
            transform_by_go=transform_by_go,
            go_by_transform=go_by_transform,
            objects_by_file=objects_by_file,
            serialized_by_name=serialized_by_name,
            script_names=script_names,
            go_owner=go_owner,
        )

    def owner_file(self, go_id: int) -> Any:
        return self.go_owner.get(go_id)

    def external_target(self, owner: Any, file_id: int) -> Any | None:
        if file_id <= 0 or owner is None:
            return None
        externals = getattr(owner, "externals", [])
        if file_id > len(externals):
            return None
        external = externals[file_id - 1]
        path = getattr(external, "path", "")
        target = self.serialized_by_name.get(path)
        if target is not None:
            return target
        fallback = self.fallback_external(path)
        if fallback is None:
            return None
        return self.serialized_by_name.get(fallback)

    def fallback_external(self, path: str) -> str | None:
        if path == "globalgamemanagers.assets":
            if "globalgamemanagers.assets" in self.serialized_by_name:
                return "globalgamemanagers.assets"
            candidate = REBUILT_DATA / "globalgamemanagers.assets"
            return self.load_fallback_serialized(candidate)
        if path == "sharedassets0.assets":
            if "sharedassets0.assets" in self.serialized_by_name:
                return "sharedassets0.assets"
            candidate = REBUILT_DATA / "sharedassets0.assets"
            return self.load_fallback_serialized(candidate)
        return None

    def load_fallback_serialized(self, candidate: Path) -> str | None:
        if not candidate.exists():
            return None
        environment = UnityPy.load(str(candidate))
        serialized = next(
            (file for file in environment.files.values() if hasattr(file, "externals")),
            None,
        )
        if serialized is None:
            return None
        self.serialized_by_name[serialized.name] = serialized
        self.objects_by_file[serialized.name] = dict((getattr(serialized, "objects", None) or {}).items())
        for obj in (getattr(serialized, "objects", None) or {}).values():
            if obj.type.name != "MonoScript":
                continue
            try:
                script = obj.read()
            except Exception:
                continue
            name = getattr(script, "m_ClassName", "") or getattr(script, "m_Name", "")
            self.script_names[obj.path_id] = name or "MonoBehaviour"
        return serialized.name

    def resolve_name(self, owner: Any, file_id: int, path_id: int, wanted: str | None = None) -> str | None:
        target = self.external_target(owner, file_id) if file_id else owner
        if target is None:
            return None
        reader = (getattr(target, "objects", None) or {}).get(path_id)
        if reader is None:
            return None
        if wanted and reader.type.name != wanted:
            return None
        try:
            data = reader.read()
        except Exception:
            return None
        return getattr(data, "m_Name", None)

    def script_class(self, owner: Any, raw: bytes) -> str:
        pointer = mono_script_id(raw)
        if pointer is None:
            return "MonoBehaviour"
        file_id, path_id = pointer
        name = self.resolve_name(owner, file_id, path_id, "MonoScript")
        return name or "MonoBehaviour"

    def component_type(self, owner: Any, reader: Any) -> str:
        if reader.type.name in ("Canvas", "CanvasGroup", "CanvasRenderer", "RectTransform", "Transform"):
            return reader.type.name
        if reader.type.name != "MonoBehaviour":
            return reader.type.name
        try:
            raw = reader.get_raw_data()
        except Exception:
            return "MonoBehaviour"
        name = self.script_class(owner, raw)
        if name == "Image":
            return "Image"
        if name == "Text":
            return "Text"
        if name in ("Button", "CSDButton"):
            return "Button"
        if name in ("ScrollRect", "Scrollbar"):
            return name
        if name in ("CanvasScaler", "GraphicRaycaster", "Mask", "Shadow", "FontUtility"):
            return name
        return name or "MonoBehaviour"

    def component_info(self, owner: Any, reader: Any) -> dict[str, Any]:
        component_type = self.component_type(owner, reader)
        info: dict[str, Any] = {"type": component_type}
        if reader.type.name != "MonoBehaviour":
            return info
        try:
            raw = reader.get_raw_data()
        except Exception:
            return info
        base = mono_base_end(raw)
        if component_type == "Image" and base + 88 <= len(raw):
            color = struct.unpack_from("<4f", raw, base + 12)
            sprite = read_pptr(raw, base + 56)
            info.update(
                {
                    "color": [round(value, 5) for value in color],
                    "raycast": bool(raw[base + 28]),
                    "sprite": self.resolve_name(owner, sprite[0], sprite[1], "Sprite") if sprite else None,
                    "spriteRef": {"fileID": sprite[0], "pathID": sprite[1]} if sprite else None,
                }
            )
        elif component_type == "Text" and base + 116 <= len(raw):
            color = struct.unpack_from("<4f", raw, base + 12)
            font = read_pptr(raw, base + 56)
            font_size = struct.unpack_from("<i", raw, base + 68)[0]
            alignment_value = struct.unpack_from("<i", raw, base + 88)[0]
            text, _ = read_string(raw, base + 112)
            info.update(
                {
                    "color": [round(value, 5) for value in color],
                    "raycast": bool(raw[base + 28]),
                    "font": self.resolve_name(owner, font[0], font[1], "Font") if font else None,
                    "fontRef": {"fileID": font[0], "pathID": font[1]} if font else None,
                    "fontSize": font_size,
                    "alignment": alignment_name(alignment_value),
                    "text": text,
                }
            )
        return info

    def find_roots(self, name: str, occurrence: int) -> list[int]:
        hits = [go_id for go_id, game in self.game_objects.items() if game.m_Name == name]
        return sorted(hits)

    def path_for(self, go_id: int) -> str:
        names: list[str] = []
        transform_id = self.transform_by_go.get(go_id)
        seen: set[int] = set()
        while transform_id and transform_id not in seen:
            seen.add(transform_id)
            current_go = self.go_by_transform.get(transform_id)
            if current_go is None:
                break
            names.append(self.game_objects[current_go].m_Name)
            transform = self.transforms[transform_id]
            transform_id = transform.m_Father.path_id if transform.m_Father else 0
        return "/".join(reversed(names))

    def rect(self, go_id: int) -> dict[str, Any] | None:
        transform_id = self.transform_by_go.get(go_id)
        if transform_id is None:
            return None
        transform = self.transforms[transform_id]
        if transform.object_reader.type.name != "RectTransform":
            return None
        return {
            "anchorMin": vec2(transform.m_AnchorMin),
            "anchorMax": vec2(transform.m_AnchorMax),
            "pivot": vec2(transform.m_Pivot),
            "sizeDelta": vec2(transform.m_SizeDelta),
            "anchoredPosition": vec2(transform.m_AnchoredPosition),
        }

    def resolved_rect(self, go_id: int) -> dict[str, float] | None:
        transform_id = self.transform_by_go.get(go_id)
        if transform_id is None:
            return None
        transform = self.transforms[transform_id]
        if transform.object_reader.type.name != "RectTransform":
            return None
        parent_id = transform.m_Father.path_id if transform.m_Father else 0
        parent_go = self.go_by_transform.get(parent_id)
        parent_rect = self.resolved_rect(parent_go) if parent_go is not None else {
            "x": 0.0,
            "y": 0.0,
            "width": float(REFERENCE_RESOLUTION["w"]),
            "height": float(REFERENCE_RESOLUTION["h"]),
        }
        amin, amax = transform.m_AnchorMin, transform.m_AnchorMax
        pivot, delta, pos = transform.m_Pivot, transform.m_SizeDelta, transform.m_AnchoredPosition
        width = (parent_rect["width"] * (amax.x - amin.x)) + delta.x
        height = (parent_rect["height"] * (amax.y - amin.y)) + delta.y
        anchor_x = parent_rect["x"] + parent_rect["width"] * amin.x
        anchor_y = parent_rect["y"] + parent_rect["height"] * amin.y
        center_x = anchor_x + pos.x
        center_y = anchor_y + pos.y
        return {
            "x": round(center_x - pivot.x * width, 3),
            "y": round(center_y - pivot.y * height, 3),
            "width": round(width, 3),
            "height": round(height, 3),
        }

    def meaningful(self, go_id: int) -> bool:
        owner = self.owner_file(go_id)
        game = self.game_objects[go_id]
        for component in game.m_Component:
            reader = owner.objects.get(component.component.path_id) if owner else None
            if reader is None:
                continue
            component_type = self.component_type(owner, reader)
            if component_type in ("Image", "Text", "Button", "ScrollRect", "Scrollbar"):
                return True
        return False

    def descendants(self, root_id: int, max_depth: int = 4) -> list[tuple[int, int]]:
        result: list[tuple[int, int]] = []
        root_transform = self.transform_by_go.get(root_id)
        if root_transform is None:
            return result
        queue: list[tuple[int, int]] = []
        for child in self.transforms[root_transform].m_Children:
            child_go = self.go_by_transform.get(child.path_id)
            if child_go is not None:
                queue.append((child_go, 1))
        while queue:
            go_id, depth = queue.pop(0)
            if depth > max_depth:
                continue
            result.append((go_id, depth))
            transform_id = self.transform_by_go.get(go_id)
            if transform_id is None or depth == max_depth:
                continue
            for child in self.transforms[transform_id].m_Children:
                child_go = self.go_by_transform.get(child.path_id)
                if child_go is not None:
                    queue.append((child_go, depth + 1))
        return result

    def node(self, go_id: int) -> dict[str, Any]:
        owner = self.owner_file(go_id)
        game = self.game_objects[go_id]
        components: list[dict[str, Any]] = []
        for component in game.m_Component:
            reader = owner.objects.get(component.component.path_id) if owner else None
            if reader is None:
                continue
            components.append(self.component_info(owner, reader))
        node: dict[str, Any] = {
            "name": game.m_Name,
            "path": self.path_for(go_id),
            "rect": self.rect(go_id),
            "resolvedRect": self.resolved_rect(go_id),
            "active": bool(game.m_IsActive),
            "components": components,
        }
        return node


def alignment_name(value: int) -> str:
    return {
        0: "UpperLeft",
        1: "UpperCenter",
        2: "UpperRight",
        3: "MiddleLeft",
        4: "MiddleCenter",
        5: "MiddleRight",
        6: "LowerLeft",
        7: "LowerCenter",
        8: "LowerRight",
    }.get(value, str(value))


def component_value(node: dict[str, Any], component_type: str) -> dict[str, Any]:
    for component in node.get("components", []):
        if component.get("type") == component_type:
            return component
    return {}


def format_rect(node: dict[str, Any]) -> str:
    rect = node.get("resolvedRect")
    if not rect:
        local = node.get("rect") or {}
        return f"local {local.get('anchoredPosition', [])} / {local.get('sizeDelta', [])}"
    return f"x={rect['x']:.1f}, y={rect['y']:.1f}, w={rect['width']:.1f}, h={rect['height']:.1f}"


def format_color(component: dict[str, Any]) -> str:
    color = component.get("color")
    if not color:
        return "—"
    return ", ".join(f"{value:.3f}" for value in color[:3]) + (f", a={color[3]:.3f}" if len(color) > 3 else "")


def make_table(spec: dict[str, Any]) -> str:
    rows = [spec["root"]] + spec.get("children", [])
    lines = [
        "| Elemento | Posição/tamanho | Cor | Sprite | Fonte/tamanho | Texto |",
        "|---|---:|---|---|---|---|",
    ]
    for node in rows:
        image = component_value(node, "Image")
        text = component_value(node, "Text")
        button = component_value(node, "Button")
        sprite = image.get("sprite") or "—"
        color = format_color(image or text)
        font = text.get("font") or "—"
        if text.get("fontSize") is not None:
            font = f"{font} / {text['fontSize']}px"
        label = node["name"]
        if button:
            label += " [Button]"
        value = text.get("text")
        if value is None or value == "":
            value = "—"
        lines.append(
            f"| {label} | {format_rect(node)} | {color} | {sprite} | {font} | {str(value).replace('|', '/')} |"
        )
        if len(lines) >= 14:
            break
    return "\n".join(lines)


def build_map(specs: dict[str, dict[str, Any]]) -> str:
    lines = [
        "# Mapa de telas do FCM26 — FCM26 original Android / Unity",
        "",
        "> Fonte: hierarquias GameObject/RectTransform lidas dos assets Unity. `OBSERVADO` significa que o nome, rect ou componente existe no asset. Ações de navegação são `INFERIDAS` pelo nome do botão, pois não há runtime capture do original.",
        "",
        "## Convenção de coordenadas",
        "",
        f"- Resolução de referência observada no `UI Manager`/`CanvasScaler`: **{REFERENCE_RESOLUTION['w']}×{REFERENCE_RESOLUTION['h']}** (retrato).",
        "- `resolvedRect` usa a origem no canto inferior esquerdo do canvas e aplica anchors, pivôs e `sizeDelta`; coordenadas locais continuam em `rect`.",
        "- `path` é a hierarquia Unity completa. `sprite` e `font` são resolvidos por `PPtr` nos arquivos `sharedassets0.assets`/`globalgamemanagers.assets`.",
        "- Billing, IAP, Google services e Privacy/Legal não foram implementados nem detalhados.",
        "",
        "## Fluxo de telas",
        "",
        "| Origem | Destino | Botão/elemento | Evidência |",
        "|---|---|---|---|",
    ]
    for source, target, action in FLOW:
        lines.append(f"| `{source}` | `{target}` | `{action}` | ação INFERIDA pelo nome |")
    lines.extend(
        [
            "",
            "## Mapas por tela",
            "",
        ]
    )
    for key in KEY_SCREENS:
        spec = specs.get(key)
        if not spec:
            continue
        lines.extend(
            [
                f"### {key}",
                "",
                f"- **Status:** {spec.get('status', 'observado').upper()}",
                f"- **Prefab/cena:** `{spec.get('bundle')}` / `{spec.get('prefab')}`",
                f"- **Raiz:** `{spec['root']['path']}`",
                "",
                make_table(spec),
                "",
            ]
        )
    lines.extend(
        [
            "## Limitações e lacunas",
            "",
            "- Os bundles de gameplay foram reconstruídos sem typetree dos `MonoBehaviour`; classes são recuperadas pelo `m_Script` e campos de `Image`/`Text` pelo layout serializado observado.",
            "- `Button`, `CSDButton` e componentes de gameplay dependem de scripts IL2CPP; seu conteúdo textual final pode ser preenchido em runtime.",
            "- Botões sem `m_Text` observável recebem o rótulo inferido do nome do GameObject. Ações são inferidas, nunca tratadas como runtime observado.",
            "- Telas Legal/Privacy não foram encontradas nos assets inspecionados; mesmo que existam em serviços web, não fazem parte do escopo do port.",
            "- Prefabs com instances externas são percorridos por `m_PrefabInstance`/`m_SourcePrefab` quando resolvíveis; não houve hierarquia completa de prefabs externalizados para todos os templates.",
            "",
        ]
    )
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, default=OUT_DIR)
    args = parser.parse_args()
    out_dir = args.out.resolve()
    screen_dir = out_dir / "screens"
    screen_dir.mkdir(parents=True, exist_ok=True)

    scenes: dict[Path, ScreenScene] = {}
    specs: dict[str, dict[str, Any]] = {}
    for key, bundle, root_name, occurrence in SCREENS:
        bundle = bundle.resolve()
        if bundle not in scenes:
            scenes[bundle] = ScreenScene.load(bundle)
        scene = scenes[bundle]
        hits = scene.find_roots(root_name, occurrence)
        if not hits:
            raise RuntimeError(f"root nao encontrado: {key}: {bundle} :: {root_name}")
        root_id = hits[min(occurrence, len(hits)) - 1]
        root = scene.node(root_id)
        children = [
            scene.node(go_id)
            for go_id, _ in scene.descendants(root_id, 4)
            if scene.meaningful(go_id)
        ]
        spec = {
            "screen": key,
            "bundle": str(bundle.relative_to(ROOT)),
            "prefab": root_name,
            "resolution": REFERENCE_RESOLUTION,
            "status": "observed",
            "root": root,
            "children": children,
        }
        specs[key] = spec
        target = screen_dir / f"{key}.json"
        target.write_text(json.dumps(spec, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        print(f"{key}: {len(children)} nós significativos")

    (out_dir / "screen-map.md").write_text(build_map(specs), encoding="utf-8")
    print(f"geradas {len(specs)} telas em {screen_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
