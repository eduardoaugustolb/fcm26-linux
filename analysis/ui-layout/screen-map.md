---
title: UI — mapa telas originais vs port
type: nota
area: port
tags:
  - fcm26
  - ui
---

# Mapa telas originais (Unity) → port SDL

Origem da geometria: `tools/unity_ui_dump.py` (UnityPy) sobre os bundles em
claro. Saídas:

- `analysis/ui-layout/UI_Manager.json` — cena de boot (level0 do `data.unity3d`).
- `analysis/ui-layout/datapack/levelN.json` — cenas do `datapack.unity3d` (197
  arquivos).
- `analysis/ui-layout/datapack/index.json` — índice por cena.

Todas as telas do jogo original vivem como subárvores de um `UI Manager` único,
posicionadas lado a lado (offsets grandes em X/Y). As coordenadas são
`anchoredPosition`/`sizeDelta` relative ao pai; a resolução de referência do
Canvas é 1920x1080 (Android) e o port renderiza em 1360x820 (escala ≈0.708).

## Cenas → telas

| Cena | Telas originais | Telas do port |
|---|---|---|
| `level11` + `data.unity3d` | Login Screen, Login Screen (email), Login Screen Create Account, Processing Screen, SelectDataSetPanel, LoadSaveGamePopup, CorruptDataPopup, Settings Panel | `screen_login`, `screen_login_email`, `screen_create_account`, `screen_processing`, `screen_select_dataset`, `screen_save_load`, `screen_settings` |
| `level2` / `level9` | Bottom Panel, DisplayPanels, End Game Screen, HalfTimePanel, InfoPanel, MakeChangesPanel, MatchStatsPanel, Middle Panel, PitchDisplayPanel, PlayerDisplayPanel, Rewards Screen, Start Game Screen | `screen_pre_match`, `screen_match_stats`, `screen_post_match`, `screen_half_time`, `screen_end_game` |
| `level3` / `level8` | Auction Panel, Fanbase Panel, League Table(s), Player Overview, Staff Overview, Sponsor Overview, Interview, PurchasePopup, LoanAgreementPopup, Take Training Panel, Panel Players/Report/Treatments, Advancing Panel, CalenderEditPopUp | `screen_market`, `screen_league`, `screen_fixtures_results`, `screen_player_detail`, `screen_staff`, `screen_training`, `screen_scouting`, `screen_academy`, `screen_calendar`, `screen_messages`, `screen_finance`, `screen_budgets` |
| `level1` / `level10` | ConstructionPanel, FAIU_MenuBoard, Upgrades, World_Assets | `screen_tactics`, `screen_vault` |
| `level12` | Select Any Club Panel | `screen_team` |
| `level13`+ | `Screen_01..05`, `HLSTD_*` (estádios por liga), `AdBoards`, `Lighting` | (3D: fora do escopo do port 2D) |

## Assets disponíveis

- Sprites: `assets/extracted/sprites/` (591 PNG) — `Background.png`,
  `FCM26logo.png`, `Button_blank.png`, `button-h100---{normal,lighter}.png`,
  `gradientheaderRounded.png`, `header_main_-_frame_256px.png`,
  `framepanel-256px.png`, `scorepanel.png`, `InputFieldBackground.png`,
  `backarrow-normal.png`, `WhiteCard_*`, `Square_3_/9_`, `DropdownArrow.png`,
  `Checkmark.png`, `tick.png`, escudos/cabeças quando exportados.
- Fontes: `assets/extracted/fonts/` — `impact.ttf` (títulos), `ARIAL.ttf`
  (texto), `wt040.ttf`, `LiberationSans.ttf`.
- Áudio: `assets/extracted/audio/` (336 WAV) + mapa `assets/ui/audio_map.json`.

## Como consultar a geometria

```bash
python3 - <<'PY'
import json
d = json.load(open('analysis/ui-layout/datapack/level11.json'))
for e in d:
    if e['path'].startswith('/UI Manager/Login Screen/') and e['depth'] <= 4:
        print(e['depth'], e['name'], e.get('rect'))
PY
```

Exemplo real (Login Screen, level11): Logo em y=-117 (h=160), campo de login
553x62 em y=-88, botões 449x132, `Button - Buy VIP` 339x72 em y=-162.
