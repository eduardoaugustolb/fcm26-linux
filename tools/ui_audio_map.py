#!/usr/bin/env python3
"""Gera o mapa reproduzível de áudio e ícones do FCM26 Linux."""

from __future__ import annotations

import argparse
import json
import math
import re
import struct
import wave
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
AUDIO_DIR = ROOT / "assets" / "extracted" / "audio"
SPRITE_DIR = ROOT / "assets" / "extracted" / "sprites"
MANIFEST = ROOT / "assets" / "extracted" / "manifest.json"
JSON_OUT = ROOT / "assets" / "ui" / "audio_map.json"
AUDIO_MD = ROOT / "analysis" / "ui" / "audio-map.md"
ICON_MD = ROOT / "analysis" / "ui" / "icon-semantics.md"

EDGE_SILENCE_DBFS = -60.0
EDGE_SILENCE_MS = 100
MAX_RMS_BYTES = 1024 * 1024


def riff_chunks(path: Path):
    with path.open("rb") as fh:
        riff = fh.read(12)
        if len(riff) != 12 or riff[:4] != b"RIFF" or riff[8:12] != b"WAVE":
            return
        while True:
            header = fh.read(8)
            if len(header) != 8:
                return
            chunk_id, size = struct.unpack("<4sI", header)
            if chunk_id == b"smpl":
                data = fh.read(min(size, 60))
                if len(data) >= 36:
                    yield data
                fh.seek((size - len(data) + 1) & ~1, 1)
            else:
                fh.seek(size + (size & 1), 1)


def has_smpl_loop(path: Path) -> bool:
    for data in riff_chunks(path):
        manufacturer, product, sample_period = struct.unpack_from("<III", data, 4)
        midi_unity, midi_pitch, midi_fraction = struct.unpack_from("<III", data, 16)
        sample_loops, sampler_data = struct.unpack_from("<II", data, 28)
        if sample_loops:
            # O loop point e o play point exigem os offsets 36..43 e 48..55.
            if len(data) >= 56:
                loop_start, loop_end = struct.unpack_from("<II", data, 36)
                play_start, play_end = struct.unpack_from("<II", data, 48)
                return True
    return False


def edge_silence(path: Path, channels: int, rate: int, frames: int) -> bool:
    window = min(frames, max(1, round(rate * EDGE_SILENCE_MS / 1000)))
    threshold = 10 ** (EDGE_SILENCE_DBFS / 20)
    with wave.open(str(path), "rb") as wav:
        head = wav.readframes(window)
        wav.setpos(max(0, frames - window))
        tail = wav.readframes(window)
    for data in (head, tail):
        samples = np.frombuffer(data, dtype="<i2").astype(np.float64) / 32768.0
        if samples.size == 0 or np.max(np.abs(samples)) > threshold:
            return False
    return True


def inspect_wav(path: Path) -> dict:
    with wave.open(str(path), "rb") as wav:
        channels = wav.getnchannels()
        rate = wav.getframerate()
        sample_width = wav.getsampwidth()
        frames = wav.getnframes()
        compression = wav.getcomptype()
        block_align = wav.getnchannels() * wav.getsampwidth()
        total_squares = 0.0
        count = 0
        bytes_read = 0
        max_frames = max(1, MAX_RMS_BYTES // max(1, block_align))
        while bytes_read < MAX_RMS_BYTES:
            data = wav.readframes(min(65536, max_frames))
            if not data:
                break
            remaining = MAX_RMS_BYTES - bytes_read
            data = data[:remaining - (remaining % block_align)]
            bytes_read += len(data)
            if sample_width == 2:
                samples = np.frombuffer(data, dtype="<i2").astype(np.float64) / 32768.0
            elif sample_width == 1:
                samples = (np.frombuffer(data, dtype=np.uint8).astype(np.float64) - 128.0) / 128.0
            elif sample_width == 4:
                samples = np.frombuffer(data, dtype="<i4").astype(np.float64) / 2147483648.0
            else:
                samples = np.frombuffer(data, dtype=np.uint8).astype(np.float64) / 255.0
            total_squares += float(np.dot(samples, samples))
            count += samples.size
    rms = math.sqrt(total_squares / count) if count else 0.0
    rms_db = 20.0 * math.log10(rms) if rms > 0 else -120.0
    duration_ms = round(frames * 1000.0 / rate) if rate else 0
    loop = has_smpl_loop(path)
    edge_loop = False
    if frames and not loop:
        edge_loop = edge_silence(path, channels, rate, frames)
    return {
        "duration_ms": duration_ms,
        "sample_rate": rate,
        "channels": channels,
        "loop": bool(loop or edge_loop),
        "rms_db": round(rms_db, 2),
        "_edge_loop": edge_loop,
        "_sample_width": sample_width,
        "_compression": compression,
    }


def classify(stem: str) -> tuple[str, str]:
    """Classifica pelo nome original; nomes puramente numéricos ficam desconhecidos."""
    n = stem.lower().replace("-", "_").replace(" ", "_")
    rules = [
        (r"button.*click|click_0|^click$|^snappybutton", "click"),
        (r"ui_accept|purchase_confirm|submit|investment_confirmed", "success/confirm"),
        (r"ui_decline|investment_no_thanks|close|back", "back/close"),
        (r"error|denied|refused", "error/denied"),
        (r"level_complete|special_item|reward_chest|mistery_box", "reward/success"),
        (r"notification|newssound|newspaper|email", "notification"),
        (r"whistle", "whistle"),
        (r"goal_cheer|^goal", "goal"),
        (r"kickoff|start_game|play_match", "kickoff/match_start"),
        (r"result_screen|fulltime|full_time|final_whistle", "fulltime"),
        (r"coin|cash|dollar|money", "coin/cash"),
        (r"amb_training|training", "training"),
        (r"contract_accept|contract_accepted", "contract_accept"),
        (r"transfer_done|transfer_complete|transfer_completed", "transfer_done"),
        (r"crowd|claps|boos", "crowd"),
        (r"construction", "construction"),
        (r"swoosh|whoosh|ui_advance|ui_menu", "transition/page"),
        (r"badge", "badge"),
        (r"scoring|counting_score", "scoring"),
        (r"ball_kick", "ball_kick"),
        (r"ball_post", "ball_post"),
        (r"net_whoosh", "net_whoosh"),
        (r"energyboost", "training/recovery"),
        (r"incoming_call|phone_call|end_call", "call"),
        (r"ui_add", "add"),
        (r"ui_delete", "delete"),
        (r"ui_clear_read_emails", "inbox/clear"),
        (r"ui_typing", "typing"),
        (r"text_pop_up", "notification/popup"),
        (r"session[1-4]", "training/session"),
        (r"^miss(_saved)?$", "miss"),
        (r"faith_and_passion|piano_cinem", "ambience/music"),
        (r"quality", "desconhecido"),
    ]
    for pattern, event in rules:
        if re.search(pattern, n):
            return event, "name"
    return "desconhecido", "name"


def build_audio_map() -> tuple[list[dict], dict[str, str]]:
    manifest_names = {}
    if MANIFEST.exists():
        data = json.loads(MANIFEST.read_text(encoding="utf-8"))
        for asset in data.get("assets", []):
            filename = asset.get("file", "")
            if filename.startswith("assets/extracted/audio/"):
                manifest_names[Path(filename).name] = asset.get("name", "")

    sounds = []
    for path in sorted(AUDIO_DIR.iterdir(), key=lambda p: p.name.lower()):
        if not path.is_file() or path.suffix.lower() not in {".wav", ".ogg"}:
            continue
        if path.suffix.lower() == ".wav":
            meta = inspect_wav(path)
        else:
            meta = {
                "duration_ms": 0,
                "sample_rate": 0,
                "channels": 0,
                "loop": False,
                "rms_db": -120.0,
            }
        original_name = manifest_names.get(path.name, path.stem)
        event, confidence = classify(original_name)
        sounds.append({
            "file": f"assets/extracted/audio/{path.name}",
            "event": event,
            "confidence": confidence,
            "duration_ms": meta["duration_ms"],
            "sample_rate": meta["sample_rate"],
            "channels": meta["channels"],
            "loop": meta["loop"],
            "rms_db": meta["rms_db"],
        })
    return sounds, manifest_names


ICON_RULES = [
    ("calendário", r"calender|calendar|timer|stopwatch|date|schedule"),
    ("copas", r"trophy|cupf|cup\.png|champ|leagueimage|confleague|worldcup|uefa|eurochamp|fatrophy|facup|fcm26|ftm26|ftm27|lgetrophy"),
    ("finanças", r"bank|dollar|coin|cash|financ|invest|business|sponsor|token|bluco|savings|marble"),
    ("staff", r"staff|coach|academy|board_|behaviour|personality|mentality|playingstyle|ass_manager|managersmorale"),
    ("treino", r"training|fitness|sharpness|weight|height|quality|cryochamber|icebath|oxygen|infrared|swim|padel|soccerbot|agilit|massage|physi|treatment|construction_timer|energyboost"),
    ("táticas", r"tactics|formation|defending|attcentral|attcross|attwide|attset|defset|defcross|defthebox|directplay|longball|offside|pitch|net\.png|grass|centrecircle|arrows|heat|flatpitch|match_day|goal|goalkeeper|hoover|shooting|handling|football-icon"),
    ("transferências", r"transfer|loan|contract|scout|interested|notinterested|mysterprize|playerholder|playerhold|captain|injury|morale"),
    ("inbox", r"email|mail|message|news|inbox|notification|newspaper"),
    ("elenco", r"squad|player|avatar|face|hair|facial|glasses|kit_|shirt|shorts|tracksuit|tshirt|suit_|football-boot|headestat|avatar_male|avatar_female|fitnessoutline"),
    ("base", r"club|newbank|global|globe|world|stadium|arena|office|board_|whitecard"),
]


def icon_meaning(name: str) -> str:
    stem = Path(name).stem
    words = stem.replace("-", "_").replace(" ", "_").lower()
    rules = [
        (r"^home|home_btn|home_icon|levelhome", "navegação — ícone/botão de início"),
        (r"^close|close_btn", "navegação — botão de fechar"),
        (r"^back|backarrow|back_arrow", "navegação — botão de voltar"),
        (r"arrow(left|right)|previous_icon|^up$|^down$", "navegação — seta de direção"),
        (r"^menu", "navegação — ícone de menu"),
        (r"^news", "notícias — ícone/aba de notícias"),
        (r"^search", "busca — magnifying/search"),
        (r"^settings", "configurações — ícone de ajustes"),
        (r"^audio(on|off)$|^audiosfx", "áudio — ligado/desligado/efeitos"),
        (r"^savegame", "ação — salvar jogo"),
        (r"^share|shareic|cloud_share", "ação — compartilhar"),
        (r"^cloud(_load)?_icon", "nuvem/sincronização"),
        (r"^eye(-icon)?$|^eye_(blue|brown|green)", "personalização — olhos/cor dos olhos"),
        (r"^camera", "câmera"),
        (r"^dropdown|dropdownarrow", "controle — seleção suspensa"),
        (r"^check|^tick|^icon_ok|^uicheckmark", "feedback — confirmação positiva"),
        (r"^exclamation|construction_warning", "feedback — alerta"),
        (r"^star|star_|_grey_|starhome", "favorito/estrela"),
        (r"^level", "progresso/nível"),
        (r"^message|messages-icon|socialreply|socialretweet|sociallike", "inbox/social — mensagens e respostas"),
        (r"^inputfieldbackground|dropdown\.png|button|buttoncorner", "controle — fundo de botão/campo"),
        (r"^information|info_002", "informação"),
        (r"^padlock", "privacidade/bloqueio"),
        (r"^fcm26logo|^logo_512|^fcmappicon|^fcmtv", "marca/logotipo"),
        (r"^flag_|header_flag", "selo de destaque"),
        (r"^xp$", "experiência (XP)"),
        (r"^squad_icon$", "aba — elenco"),
        (r"^team_icon", "aba — equipe"),
        (r"^club\.png$|^club_icon|^club-overview", "aba — clube"),
        (r"^tactics", "aba — táticas"),
        (r"^training_icon", "aba — treino"),
        (r"^football-icon|^football_icon", "aba — futebol"),
        (r"^formation", "táticas — formação"),
        (r"^badge[0-9]|^badge_", "badge/emblem — variação numerada"),
        (r"^square", "badge/emblem — variação numerada"),
        (r"^trophy_", "copas — troféu de competição"),
        (r"^clubworldcup|^uefachamp|^eurochamp|^facup|^winnerscup|^supercup|^leaguecup", "copas — competitions"),
        (r"^academyicon", "staff — academy"),
        (r"^behaviouricon", "staff — comportamento"),
        (r"^personalityicon", "staff — personalidade"),
        (r"^mentalityicon", "táticas — mentalidade"),
        (r"^playingstyleicon", "táticas — estilo de jogo"),
        (r"^trainingcamp", "treino — acampamento de treino"),
        (r"^academy|manager|coach|staff", "staff — componente do elenco técnico"),
        (r"^avatar_.*face|^avatar_male_001|^avatar_female_headbase", "elenco — avatar/rosto"),
        (r"^_?f_hair|^hair_|^facial_hair", "personalização — cabelo/barba"),
        (r"^_?m_glasses", "personalização — óculos"),
        (r"^avatar_.*kit|^soccer_shirt|^soccer_shorts|^kit_0|^tracksuit|^tshirt_|^suit_", "elenco — uniforme/roupa"),
        (r"^football_boot", "personalização — chuteira"),
        (r"^fitnessoutline", "elenco — contorno de condicionamento"),
        (r"^playerhold|^playerholder|^staffholder", "elenco — moldura de card de jogador/staff"),
        (r"^captain", "elenco — capitão"),
        (r"^icon_morale|^morale", "elenco — moral"),
        (r"^icon_injury|^injured", "elenco — lesão"),
        (r"^icon_(happy|angry|unhappy|very_happy)|^interested_|^icon_notinterested", "elenco — humor/interesse"),
        (r"^mysterprize", "transferências — prêmio incerto"),
        (r"^loan|icon_interested_loan", "transferências — empréstimo"),
        (r"^contract", "transferências — contrato"),
        (r"^scout_search", "transferências — busca/scouting"),
        (r"^news|^newspaper", "inbox — notícia"),
        (r"^email|^message", "inbox — mensagem/e-mail"),
        (r"^allied_banking|^newbank|^liberty_bank|^standard_life", "finanças — instituição financeira"),
        (r"^dollar|^cashbundles|^coin_stack", "finanças — dinheiro/moedas"),
        (r"^global|^localbusiness|^celebrity|^millionaire|^supportersinvestment", "finanças — investimento"),
        (r"^marble|^silicon|^edutechnology", "base — tecnologia/facilidade"),
        (r"^soccer.stadium|^soccer.football.stadium", "base — estádio"),
        (r"^globe|^world", "base — visão global"),
        (r"^newcalender|^construction_timer|^stopwatch", "calendário — agenda/temporizador"),
    ]
    for pattern, meaning in rules:
        if re.search(pattern, words):
            return meaning
    if words.endswith((".png",)):
        words = words[:-4]
    return "recurso visual sem semântica específica no nome"


def build_icon_index() -> dict[str, list[str]]:
    groups = defaultdict(list)
    for path in sorted(SPRITE_DIR.glob("*.png"), key=lambda p: p.name.lower()):
        groups["geral"].append(path.name)
    for path in sorted(SPRITE_DIR.glob("*.png"), key=lambda p: p.name.lower()):
        name = path.name
        stem = path.stem.lower().replace("-", "_")
        placed = False
        for domain, pattern in ICON_RULES:
            if re.search(pattern, stem):
                groups[domain].append(name)
                placed = True
                break
        if not placed:
            groups["geral"].append(name)
    # Remove duplicidades: geral primeiro recebeu todos, mas só os não classificados devem ficar.
    classified = {name for domain, names in groups.items() if domain != "geral" for name in names}
    groups["geral"] = [name for name in groups["geral"] if name not in classified]
    return dict(groups)


def write_audio_md(sounds: list[dict]) -> None:
    counts = Counter(s["event"] for s in sounds)
    by_event = defaultdict(list)
    for sound in sounds:
        by_event[sound["event"]].append(sound)
    recommendations = [
        ("clique de botão", "assets/extracted/audio/button_click.wav", "curto e neutro; confirma o toque"),
        ("clique alternativo", "assets/extracted/audio/click_02.wav", "alternativa mais seca"),
        ("clique destacado", "assets/extracted/audio/BUTTON_Very_Bright_Click__mono_.wav", "use com parcimônia em ação principal"),
        ("confirmar/aceitar", "assets/extracted/audio/ui_accept.wav", "aceitar, confirmar e concluir"),
        ("cancelar/voltar", "assets/extracted/audio/ui_decline.wav", "cancelar ou recusar"),
        ("subir página", "assets/extracted/audio/ui_advance.wav", "avançar uma etapa/página"),
        ("transição", "assets/extracted/audio/LittleSwoosh1a.wav", "whoosh curto para mudança de tela"),
        ("abrir menu", "assets/extracted/audio/ui_menu.wav", "abertura de menu"),
        ("erro", "assets/extracted/audio/error_03.wav", "validação recusada ou operação inválida"),
        ("notificação", "assets/extracted/audio/GenericNotification2.wav", "aviso genérico de sistema"),
        ("mensagem nova", "assets/extracted/audio/text_pop_up.wav", "notificação curta / popup"),
        ("limpar inbox", "assets/extracted/audio/ui_clear_read_emails.wav", "ação de limpar e-mails lidos"),
        ("excluir", "assets/extracted/audio/ui_delete.wav", "excluir item"),
        ("digitação", "assets/extracted/audio/ui_typing.wav", "tecla digitada"),
        ("add item", "assets/extracted/audio/ui_add.wav", "adicionar item"),
        ("partida", "assets/extracted/audio/ui_play_match.wav", "iniciar partida"),
        ("gol", "assets/extracted/audio/Goal_Cheer.wav", "gol confirmado"),
        ("apito", "assets/extracted/audio/basic_whistle.wav", "início/fim de partida"),
        ("moeda", "assets/extracted/audio/233346461-collectable-game-item-coin-59.wav", "ganho de moedas"),
        ("treino", "assets/extracted/audio/amb_training.wav", "ambiente de treino"),
    ]
    lines = [
        "# Mapa de áudio do FCM26",
        "",
        f"- Arquivos catalogados: **{len(sounds)}**",
        f"- Formato observado: **WAV PCM 16-bit**",
        "- RMS: dBFS sobre amostras PCM lineares dos primeiros 1 MiB de cada arquivo; `-120 dBFS` representa silêncio digital.",
        "- Loop: chunk WAV `smpl` com loop, ou silêncio PCM abaixo de -60 dBFS por pelo menos 100 ms no início **e** no fim.",
        "- `confidence=name`: classificação sustentada pelo nome original do asset Unity. Nomes somente numéricos foram deixados como `desconhecido`.",
        "",
        "## Contagem por evento",
        "",
        "| Evento | Quantidade |",
        "|---|---:|",
    ]
    for event, count in counts.most_common():
        lines.append(f"| {event} | {count} |")
    lines += [
        "",
        "## Sons recomendados para a UI do port",
        "",
        "| Ação | Caminho exato | Aplicação |",
        "|---|---|---|",
    ]
    for action, path, note in recommendations:
        lines.append(f"| {action} | `{path}` | {note} |")
    lines += [
        "",
        "## Inventário por evento",
        "",
    ]
    for event in sorted(by_event):
        lines += [
            f"### {event} ({len(by_event[event])})",
            "",
            "| Arquivo | Duração (ms) | Hz | Canais | Loop | RMS dBFS |",
            "|---|---:|---:|---:|---|---:|",
        ]
        for sound in by_event[event]:
            lines.append(
                f"| `{sound['file']}` | {sound['duration_ms']} | {sound['sample_rate']} | "
                f"{sound['channels']} | {'sim' if sound['loop'] else 'não'} | {sound['rms_db']:.2f} |"
            )
        lines.append("")
    AUDIO_MD.parent.mkdir(parents=True, exist_ok=True)
    AUDIO_MD.write_text("\n".join(lines), encoding="utf-8")


def write_icon_md() -> None:
    groups = build_icon_index()
    order = ["elenco", "transferências", "treino", "táticas", "calendário", "copas", "finanças", "staff", "base", "inbox", "geral"]
    domain_intro = {
        "elenco": "Elenco, condição, estado de jogadores e personalização visual.",
        "transferências": "Negociação, loans, scouting e contratos de jogadores.",
        "treino": "Centro médico, condicionamento, recuperação e instalações de treino.",
        "táticas": "Formação, desenho tático, posições e elementos do campo.",
        "calendário": "Agenda, temporizadores e sinais temporais.",
        "copas": "Competições, torneios, troféus e emblemas de liga.",
        "finanças": "Bancos, investimentos, moedas, sponsors e indicadores financeiros.",
        "staff": "Comissões, academy, personalidade e atributos de gestão.",
        "base": "Clube, instalações, estádios e vista global.",
        "inbox": "E-mail, mensagens, notícias e alertas de entrada.",
        "geral": "Controles, navegação, feedback e sprites cujo nome não define domínio de negócio.",
    }
    lines = [
        "# Semântica dos sprites do FCM26",
        "",
        "Fonte exclusiva: `assets/extracted/sprites/*.png` (591 PNGs). O significado abaixo é derivado **do nome do arquivo**, não de uma atribuição de gameplay não comprovada.",
        "",
        "## Resumo por domínio",
        "",
        "| Domínio | Sprites | Leitura principal |",
        "|---|---:|---|",
    ]
    for domain in order:
        lines.append(f"| {domain} | {len(groups.get(domain, []))} | {domain_intro[domain]} |")
    lines += [
        "",
        "## Ícones de UI centrais",
        "",
        "Estes nomes são os candidatos mais fortes para abas, botões e feedback frequentemente visíveis:",
        "",
        "| Sprite | Papel pela nomenclatura |",
        "|---|---|",
        "| `Home_Btn.png` | botão de início/home |",
        "| `Close_Btn.png` | botão de fechar |",
        "| `back-arrow---normal_0.png` / `backarrow-normal.png` | botão de voltar |",
        "| `menu---normal.png` | ícone de menu |",
        "| `football-icon-53581.png` | ícone/aba de futebol |",
        "| `squad_icon.png` | ícone/aba de elenco |",
        "| `Tactics.png` | ícone/aba de táticas |",
        "| `Training_Icon.png` | ícone/aba de treino |",
        "| `FACupF.png` | ícone/aba de copas |",
        "| `NewCalender.png` | ícone/aba de calendário |",
        "| `News.png` / `news---normal.png` | ícone/aba de notícias |",
        "| `emailicon_btn.png` / `email_recievedicon_btn.png` | botões de e-mail |",
        "| `messages-icon---active.png` | ícone de mensagens ativo |",
        "| `UICheckMark.png` / `checkmark.png` | confirmação positiva |",
        "| `exclamation.png` | alerta/negação |",
        "| `star.png` | favorito ou destaque |",
        "| `icon_morale.png` | estado de moral do elenco |",
        "| `injuredicon.png` | marcador de lesão |",
        "| `Badge*.png` / `Square*.png` | badges/emblemas numerados |",
        "| `Coin`/moedas e `Dollar_Icon.png` | valores financeiros |",
    ]
    lines += ["", "## Mapeamento sprite → significado", ""]
    for domain in order:
        names = groups.get(domain, [])
        lines += [f"### {domain} ({len(names)})", ""]
        if domain == "geral":
            lines += [
                "Os sprites abaixo entram em controle de UI, feedback ou elements whose name doesn't determine a business domain.",
                "",
                "| Sprite | Significado pelo nome |",
                "|---|---|",
            ]
            for name in names:
                lines.append(f"| `{name}` | {icon_meaning(name)} |")
        else:
            lines += ["| Sprite | Significado pelo nome |", "|---|---|"]
            for name in names:
                lines.append(f"| `{name}` | {icon_meaning(name)}; domínio {domain} |")
        lines.append("")
    ICON_MD.parent.mkdir(parents=True, exist_ok=True)
    ICON_MD.write_text("\n".join(lines), encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--audio-only", action="store_true", help="não regenerar o mapa de ícones")
    args = parser.parse_args()
    sounds, _ = build_audio_map()
    JSON_OUT.parent.mkdir(parents=True, exist_ok=True)
    JSON_OUT.write_text(json.dumps({"sounds": sounds}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    write_audio_md(sounds)
    if not args.audio_only:
        write_icon_md()
    print(f"{len(sounds)} sons -> {JSON_OUT.relative_to(ROOT)}")
    print(f"áudio -> {AUDIO_MD.relative_to(ROOT)}")
    if not args.audio_only:
        print(f"ícones -> {ICON_MD.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
