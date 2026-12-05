# Relatório UI — Telas de Gameplay (onda 2)

Padrão aplicado: helpers `fcm::ui::shellvis` de `src/ui/screen_shell.cpp`
(`drawBackground`, `drawPanel`/`drawLightPanel`, `drawHeaderBand`,
`drawButton`/`drawBlueButton`, `drawTitle`/`drawTitleCentered`), redeclarados
localmente em cada tela (mesmo padrão de `screen_main.cpp`). Nenhuma lógica,
ação ou estado foi alterado — apenas apresentação. Sprites resolvidos via
`assets/extracted/sprites/` (índice: `assets/ui/sprite_index.json`).

Observação: não há sprites de escudo por clube no índice (apenas badges
genéricos `Badge*.png` e troféus), então o `kitStrip` foi mantido como
identidade visual de clube; `Badge7b/Badge1F` continuam nos cabeçalhos.

| Tela | Mudanças / sprites usados |
|---|---|
| `screen_squad.cpp` | Fundo real (`Background.png` + gradsquaretop-bot + véu); PROMOTE/SWAP com `button-h100---normal.png` (hover `WhiteCard_Transparent70_`); faixa de colunas com `header_main_-_frame_256px.png` |
| `screen_team.cpp` | Fundo real no lugar do azul chapado; mantém `gradientheader`, `Square_8_/6_/9_`, `Badge7b/1F`, `backarrow-normal`, `menu---normal` |
| `screen_player_detail.cpp` | Fundo real no lugar de `kBackground`; botão BACK com `button-h100---normal.png` + `backarrow-normal.png`; mantém WhiteCards, `Square_3_/7_/8_`, `Button_blank`, captain/attcrosses |
| `screen_league.cpp` | Fundo real; painéis com `Square_9_` (drawPanel) + `row---frame-256px---Copy.png`; botão Back com sprite real + `backarrow-normal.png` (antes `previous_icon.png`) |
| `screen_fixtures_results.cpp` | Fundo real no lugar do azul; Back com `button-h100---normal.png` + `backarrow-normal.png`; mantém Dropdown/DropdownArrow, `Square_3_`, WhiteCard90 |
| `screen_market.cpp` | Fundo real no lugar de `gradsquarebot-top` + azul; mantém `gradientheaderRounded`, tabs `Square.png`, `WhiteCard_Transparent90_`, `BlackTransparentGRAD` |
| `screen_transfer_offer.cpp` | Fundo real; NO THANKS/SUBMIT OFFER com `button-h100---normal.png` (antes `Square.png`) |
| `screen_transfer_room.cpp` | Fundo real no lugar de `gradsquarebot-top` + azul popup; mantém `gradientheaderRounded`, WhiteCard90 |
| `screen_cups.cpp` | Fundo real; painéis com drawPanel; Back e "Jogar" com `button-h100---normal.png` + `backarrow-normal.png`; mantém troféus reais (`Trophy_*.png`) e ícones de copa |
| `screen_tactics.cpp` | Fundo real; header com `header_main_-_frame_256px.png`; BACK e +/- com sprite real; mantém pitch (`grassnolines`, `_pitch_lines`, `centrecircle_0`) e ícones táticos |
| `screen_training.cpp` | Fundo real; lista do elenco com `Square_9_` (drawPanel); botões RETR./ESP. com `button-h100---normal.png`; mantém `header_main_-_frame_256px.png`, `gradientheader`, keycaps |
| `screen_staff.cpp` | Fundo real; painéis com drawPanel; HIRE/PREV/NEXT/DISMISS/BACK TO STAFF e back com sprite real; mantém `Staff2_Icon`, `CoachingBadge2`, `Male_Avatar_Coach_001`, `AcademyIcon`, `Info_002_Icon` |
| `screen_finance.cpp` | Fundo real; painéis FINANCES/BUDGETS com drawPanel; THE BOARD/RAISE FINANCE/UPGRADE com sprite real; mantém `Dollar_Icon`, `NewBank`, `coin_stack_01-512`, `Fiancial_Health`, `newwagebud-icon` |
| `screen_budgets.cpp` | Fundo real no lugar do preto; todos os botões (seções, Wage/Available Funds, Back, RAISE FINANCE, THE BOARD) com `button-h100---normal.png`; mantém WhiteCard90, `Square_9_`, badges, setas |
| `screen_calendar.cpp` | Fundo real; Back com sprite real; mantém `Square_8_/11_`, `NewCalender`, `Square_3_`, Dropdown, WhiteCard90 |
| `screen_scouting.cpp` | Fundo real no lugar de `gradsquarebot-top` + azul; SEARCH/SHORTLIST/back com sprite real; mantém `playerholder2`, `Shadow`, `scout_search`, `Staff2_Icon`, `Square_3_` |
| `screen_messages.cpp` | Fundo real; header MESSAGES com `header_main_-_frame_256px.png` (antes `gradsquarebot-top`); mantém WhiteCard90/20, `Square_7_` |
| `screen_pre_match.cpp` | Fundo real; tabs de táticas, SCOUTS/MANAGERS REPORT e ações (Team Selection/Tactics/Auto Pick/Submit Team) com `button-h100---normal.png`; mantém pitch, `Button_blank`, `Badge7b`, `Info_002_Icon`, `Square_6_` |
| `screen_match_stats.cpp` | Fundo real; CONTINUE com sprite real; mantém barras com `gradientheader` (xG) e `non-interactivebase-opaque-50-frame-256px` |
| `screen_post_match.cpp` | Fundo real no lugar do preto; botões do rodapé (Home/Press Conference/Continue) com `button-h100---normal.png`; mantém `FCMTV.png`, `Square_8_`, WhiteCard90, `Badge9b`, `LeagueImageF`, score bar amarela |
| `screen_half_time.cpp` | Fundo real no lugar de `kBackground`; mantém `non-interactivebase-frame256px`, `gradientheader(Rounded)`, `Square_7_`, `button-h100---normal.png` (drawActionButton) |
| `screen_end_game.cpp` | Fundo real no lugar do preto; mantém WhiteCard90, `Square_7_`, `gradientheaderRounded`, painéis de board/finanças |

## Verificação

- Compilação: `g++ -std=c++20 -O2 -Wall -Wextra $(pkg-config --cflags sdl2 freetype2) src/*.cpp src/ui/*.cpp -o /tmp/check-gameplay.bin ...` — sem warnings novos nas telas alteradas (restam 2 warnings pré-existentes em `src/lineup.cpp:472` e `src/playerattrs.cpp`, fora do escopo). Nota: `src/main.cpp` e `src/sdl_main.cpp` definem `main`; o link do binário SDL usa `sdl_main.cpp` (como no Makefile), excluindo `main.cpp`.
- Headless: `SDL_VIDEODRIVER=dummy timeout 10 /tmp/check-gameplay.bin` — carrega dados e inicia carreira sem crash.
