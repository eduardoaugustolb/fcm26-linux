# Relatório — telas de shell/entrada com sprites e fontes reais (FCM26)

Data: 2026-12-05 · Escopo: apenas as 17 telas atribuídas (`src/ui/screen_shell.cpp`,
`screen_main`, `screen_login`, `screen_login_email`, `screen_create_account`,
`screen_start_game`, `screen_select_dataset`, `screen_processing`, `screen_tutorial`,
`screen_settings_hub`, `screen_settings`, `screen_options`, `screen_help`,
`screen_save_load`, `screen_profile`, `screen_rewards`, `screen_vault`).
Lógica, eventos (`addButton`/ações), seleção e scroll permanecem intactos — só o desenho mudou.

## Infra compartilhada (`src/ui/screen_shell.cpp`, namespace `fcm::ui::shellvis`)

Helpers usados por todas as telas do shell (definidos em `screen_shell.cpp` e
declarados localmente em cada tela):

- `enableBlend` — ativa `SDL_BLENDMODE_BLEND` (o código já usava alpha em
  `SDL_RenderFillRect`, que sem blend ignora o alfa).
- `drawBackground` — fundo real do jogo: `sprites/Background.png` +
  `sprites/gradsquaretop-bot.png` + véu escuro translúcido para leitura.
- `drawTitle`/`titleWidth`/`drawTitleCentered` — fonte de display real do jogo
  (`fonts/impact.ttf`, "CocogooseCompressed Bold" do APK) para títulos/rótulos
  em negrito. Motivo: `ctx.fontBold` é aberto em `src/sdl_main.cpp` com
  `fonts/Uni_Sans_Heavy.ttf`, que não existe no APK (só há o atlas PNG), então
  `textBold` não desenha nada; como `sdl_main.cpp` está fora do escopo, as
  telas do shell resolvem a fonte de título localmente.
- `drawPanel` (Square_9_ + véu), `drawLightPanel` (WhiteCard_Transparent90_),
  `drawHeaderBand` (header_main_-_frame_256px).
- `drawButton` (button-h100---normal amarelo, hover clareado com
  WhiteCard_Transparent70_), `drawBlueButton` (Square_3_ azul), `isHovered`,
  `addButton`.

## Shell (barras)

| Elemento | Sprites usados |
|---|---|
| Fundo da janela | `Background.png` (esticado 1360x820) |
| Barra superior | `header_main_-_frame_256px.png`, `FCM26logo.png`, `Button_blank.png` + `Home_Btn.png` (botão Home no canto, ação `tab`→`main`) |
| Barra inferior (nav) | `Square_9_.png`, item ativo com `gradientheaderRounded.png` + véu, ícones reais por aba (`home_icon__1_.png`, `squad_icon.png`, …) |

## Telas

| Tela | Sprites usados |
|---|---|
| `screen_main.cpp` | fundo (`Background.png`+gradiente+véu), `FCM26logo.png` no cabeçalho do manager, `scorepanel.png` atrás do placar da última partida, painéis `Square_9_` (via `drawPanel`), `Square_7_`/`Square_8_`, `gradientheader(Rounded)`, `Badge*`, `Button_blank`, `gradientbottotop`, títulos em `impact.ttf` |
| `screen_login.cpp` | fundo real + `WhiteCard_Transparent70_` + véu, `FCM26logo.png`, ticks `tick.png` nos benefícios, botão CONTINUE com `button-h100---normal.png` |
| `screen_login_email.cpp` | fundo real + `WhiteCard_Transparent70_`, faixa de título `header_main_-_frame_256px.png`, `InputFieldBackground.png`, botões `Square_3_.png` (LOG IN / RESET PASSWORD), BACK com `Square.png` + `backarrow-normal.png` |
| `screen_create_account.cpp` | fundo real, cartão `Square_9_.png`, faixa `header_main_-_frame_256px.png`, linhas de clube `InputFieldBackground.png` + `tick.png` no selecionado, botões `button-h100---normal.png`, BACK com `backarrow-normal.png` |
| `screen_start_game.cpp` | fundo real, painel do jogo `Square_9_.png`, faixa inferior `WhiteCard_Transparent90_`, cards de time `Square_7_.png` + `gradientheader.png` + `Badge7b/Badge1F`, rodapés `button-h100---normal.png` |
| `screen_select_dataset.cpp` | fundo real, cards `Square_3_.png` + `tick.png` no dataset ativo, CONTINUE com `button-h100---normal.png`, BACK com `Square.png` + `backarrow-normal.png` |
| `screen_processing.cpp` | fundo real + `WhiteCard_Transparent70_`, `FCM26logo.png`, "LOADING GAME..." em `impact.ttf`, `logo_512_.png`, CONTINUE com `button-h100---normal.png` |
| `screen_tutorial.cpp` | fundo real, overlay `BlackTransparentGRAD.png`, mensagem em `WhiteCard_512x512.png`, ícone `Info_002_Icon.png`, botões `button-h100---normal.png`, logo `FCM26logo.png` na imagem avulsa |
| `screen_settings_hub.cpp` | fundo real (substitui o gradiente cinza chapado), cartões `Square_9_.png`, bandeiras reais, `tick.png`, `audiooff.png`, `button-small-square.png`, `construction_warning.png`, ícones sociais, `home_icon__1_.png` no cartão Player, rodapés `button-h100---normal.png` + `backarrow-normal.png` |
| `screen_settings.cpp` | fundo real, seções `Square_9_.png` + `gradientheader.png`, botões `button-h100---normal.png` (Delete/Permissions/Back/Save) e `Square_3_/Square_6_` nos demais, `tick.png`, `audiooff.png`, `backarrow-normal.png` |
| `screen_options.cpp` | tela refeita: fundo real, painel `Square_9_.png`, faixa `header_main_-_frame_256px.png`, botões `Square_3_.png` (Highlights/Game Speed/Audio, ações `options.*` preservadas), `audiooff.png` |
| `screen_help.cpp` | fundo real, painel `Square_9_.png`, título com `gradientheader.png`, botões `Square_3_.png`, ícone `messages-icon---active.png`, redes `Btn_Twitter/Btn_Facebook/FCMAppIcon512` |
| `screen_save_load.cpp` | fundo real, `WhiteCard_Transparent70_/20_`, `FCM26logo.png`, `NewSquad.png`, `Square_8_/Square_9_`, SAVE/LOAD com `button-h100---normal.png`, `England.png`, `settings.png`, `backarrow-normal.png` |
| `screen_profile.cpp` | fundo real, cabeçalho `gradsquaretop-bot.png` + `Badge7b/Badge1F` + `Button_blank.png`, painéis `WhiteCard_Transparent70_/Square_11_/Square_6_`, `gradientheader.png`, `contract-_1_.png`, `Btn_Token_Ingame.png`, `VIP.png`, `CoachingBadge2.png`, `Shadow.png`, `backarrow-normal.png`, `Shareic.png` |
| `screen_rewards.cpp` | fundo real, `non-interactivebase-frame256px.png`, `gradientheader.png`, `WhiteCard_Transparent90_.png`, `Square_8_.png`, rodapés `Square.png` |
| `screen_vault.cpp` | tela refeita: fundo real, cabeçalho `header_main_-_frame_256px.png` + `home_icon__1_.png`, lista `Square_9_.png` + `InputFieldBackground.png`, botão RECEBER com `button-h100---normal.png`, rodapé `Square_9_.png` |

## Verificação

- Compilação (sem `make`, conforme instrução):
  `g++ -std=c++20 -O2 -Wall -Wextra $(pkg-config --cflags sdl2 freetype2) src/*.cpp src/ui/*.cpp -o /tmp/check-shell.bin $(pkg-config --libs sdl2 freetype2) -lSDL2_image`
  — sem erros nem warnings nos arquivos alterados.
  Observação: o comando literal do pedido (`src/*.cpp` + `src/sdl_main.cpp`)
  falha no link por `main` duplicado (`src/main.cpp` e `src/sdl_main.cpp`
  ambos definem `main`); `src/sdl_main.cpp` já está incluído em `src/*.cpp`.
- Execução headless: `SDL_VIDEODRIVER=dummy timeout 10 /tmp/check-shell.bin`
  — roda os 10s sem falhar (dados carregados, carreira iniciada).
- Capturas headless (`FCM26_SHOT_SCREEN`/`FCM26_SCREENSHOT`) geradas para
  `main`, `login`, `vault`, `options`, `settings-hub` e `start-game`; análise
  de pixels confirma fundo escuro com textura, painéis e botões amarelos
  (`button-h100---normal`) presentes.

## Observações / follow-up

- `ctx.fontBold` continua sem fonte (Uni_Sans_Heavy só existe como atlas);
  corrigir em `src/sdl_main.cpp` (fora do escopo) abriria `fonts/impact.ttf`
  e tornaria o helper `shellvis::drawTitle` redundante.
- `Background.png` é 32x32; esticado fica suave — o véu escuro mantém o
  contraste do texto.
