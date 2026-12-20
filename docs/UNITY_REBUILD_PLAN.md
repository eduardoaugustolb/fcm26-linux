# Roadmap do rebuild Unity 6

As issues do GitHub registram as dependências, os critérios de aceite e as evidências de cada etapa. O alvo local é Unity 6000.0.63f1 no Linux.

| Etapa | Issue |
| --- | --- |
| M0.1 Exportação e auditoria | [#1](https://github.com/eduardoaugustolb/fcm26-linux/issues/1) |
| M1.1 Importação no Unity Editor Linux | [#2](https://github.com/eduardoaugustolb/fcm26-linux/issues/2) |
| M1.1a Referências de script no startup | [#10](https://github.com/eduardoaugustolb/fcm26-linux/issues/10) |
| M1.1b Anotação DOTS na compilação | [#11](https://github.com/eduardoaugustolb/fcm26-linux/issues/11) |
| M1.1c Ciclo de importação entre localização e cena | [#12](https://github.com/eduardoaugustolb/fcm26-linux/issues/12) |
| M1.2 Player Linux offline | [#3](https://github.com/eduardoaugustolb/fcm26-linux/issues/3) |
| M2.1 Loaders CSD | [#4](https://github.com/eduardoaugustolb/fcm26-linux/issues/4) |
| M2.2 Carreira, hub e save offline | [#5](https://github.com/eduardoaugustolb/fcm26-linux/issues/5) |
| M2.3 Responsividade e entrada | [#15](https://github.com/eduardoaugustolb/fcm26-linux/issues/15) |
| M3.1 Oráculo diferencial ARMv7 | [#6](https://github.com/eduardoaugustolb/fcm26-linux/issues/6) |
| M3.2 Paridade das rotinas de gameplay | [#7](https://github.com/eduardoaugustolb/fcm26-linux/issues/7) |
| M4.1 Match Day | [#8](https://github.com/eduardoaugustolb/fcm26-linux/issues/8) |
| M5.1 Smoke e build Linux | [#9](https://github.com/eduardoaugustolb/fcm26-linux/issues/9) |

## Auditoria da exportação

O log da primeira tentativa parou durante a exportação dos scripts. O projeto parcial foi preservado em `unity-project/ExportedProject.partial/`. A nova tentativa completou os 8.785 itens e gravou `ProjectSettings/ProjectVersion.txt` com Unity 6000.0.63f1. O projeto completo está em `unity-project/ExportedProject/`.

`make audit` encontrou 67 cenas, 23 shaders e 745 GUIDs de scripts C# indexados. Das 96.745 referências a MonoBehaviour, 30.623 correspondem a scripts e 66.116 a metadados de DLL. Restam quatro referências nulas e duas referências com o mesmo GUID sem correspondência local, nas cenas `FCM - StartUp` e `FTM - StartUp`. A validação no Editor deve verificar os componentes carregados e os tipos referenciados nas DLLs. `make check` passou com quatro testes sintéticos.

Para verificar a extração atual:

```bash
make audit
make check
```

O Unity Editor Linux é necessário para verificar a importação, a compilação e o boot. O auditor estático só inspeciona os arquivos exportados.

## Primeira importação no Editor Linux

O Unity Editor 6000.0.63f1, com Linux Build Support instalado, chegou à compilação no modo batch. A primeira execução falhou com CS0122 para `DOTSCompilerGeneratedAttribute`. No projeto local, removemos a linha `[Unity.Jobs.DOTSCompilerGenerated]` de `__JobReflectionRegistrationOutput__1221673671587648887.cs` em `Assets/Scripts/Assembly-CSharp/`. A execução seguinte gerou `Library/ScriptAssemblies/Assembly-CSharp.dll` sem erros C#.

A importação ficou presa em `MonoBehaviour_2727.asset`. O asset de localização aponta para um objeto na cena `FTM - Game Hub`, que também referencia o asset. A execução foi encerrada após milhares de repetições de `Do not use ReadObjectThreaded on scene objects!`. Os logs locais são `.quality/editor.log` e `.quality/editor-dots.log`.

## Reparo do ciclo de importação (M1.1c)

`make fix-scene-cycles` reinseriu cada MonoBehaviour extraído que apontava para a cena de volta no bloco YAML da cena dona do alvo, reconfigurou as referências (`mLocalizeTarget`/`mTarget`) para os novos fileIDs locais e removeu os assets órfãos. O `make verify-scene-cycles` confirma zero ciclos restantes.

Com cache `Library/` novo, a importação em batchmode terminou com `Exiting batchmode successfully now!` e o verificador `make verify-import-log` passou: zero ocorrências de `Do not use ReadObjectThreaded`, zero erros de compilação e zero exceções (`.quality/editor-12-clean.log`). Na cena `FTM - Game Hub`, os 1.673 alvos de `mTarget` e os 1.674 alvos não nulos de `mLocalizeTarget` resolvem para componentes na própria cena; o asset `MonoBehaviour_2727.asset` não existe mais.

## Fase de responsividade e entrada ([#15](https://github.com/eduardoaugustolb/fcm26-linux/issues/15))

### Diagnóstico de cliques (sonda Xvfb + Xlib, `.quality/smoke-probe5.log`)

Clicks sintéticos no player instrumentado provaram que a cadeia de entrada
funciona: `LockInput`/`UnlockInput` balanceam (contador volta a 0) e o clique
no CONTINUE do slot 1 disparou `OnLoadLocalSave`. Ou seja, o `EventSystem`
não fica travado — a percepção de “clique morto” vem dos **handlers ainda
stubs** (`OnLoadLocalSave`, `OnStartNewGame`, `OnSaveLocalSaveToCloud` na
tela de saves) e de interações que só eram exercitadas no fluxo automático
(`ActivePanelUpdate` → `SkipLogin`). A fase abaixo trata os dois lados.

### Medida provisória de enquadramento (interim)

A UI foi autorada para retrato de celular (CanvasScaler de referência
524×1136, match-height). Até a fase de responsividade, o build Linux roda
em janela retrato fixa 540×1170 (`tools/Fcm26LocalBuild.cs`:
`FullScreenMode.Windowed`, `allowFullscreenSwitch=false`), em vez de
esticar para o monitor desktop. Evidência: `.quality/smoke-lsg1.png`
(retrato) vs. capturas landscape anteriores.

### Critérios de aceite da fase

1. Handlers de botão do fluxo de saves implementados e clicáveis com mouse
   (sonda repetida: cada botão visível dispara seu método nomeado no log).
2. Auditoria de entrada: `EventSystem` + módulo de entrada presentes em
   todas as cenas de jogo; contador de `LockInput` retorna a 0 após cada
   transição (log de sonda) e ESC/voltar funciona com teclado.
3. Layout responsivo: scaler e âncoras validados em pelo menos duas
   resoluções desktop (ex.: 540×1170 retrato e 1280×720 paisagem) sem
   corte de botões primários; então remover o limite provisório de janela
   ou mantê-lo como modo retrato opcional documentado.
4. Smoke com clique real (Xvfb+Xlib ou device) cobrindo
   Login→LoadSave→START NEW GAME, com screenshot por etapa.

### Estado M2.3 (2026-12-14)

- **Auditoria de entrada** (`make audit` → `.quality/unity-audit.json`,
  campo `input_audit`): as 11 cenas de jogo (FCM/FTM StartUp, User
  Creation, Game Hub, Stadium, Match Day + Editor&Comps) têm `Event
  System` + `StandaloneInputModule`; `missing=0`. Isentas por evidência:
  as 54 `STD_*` de estádio (3D puro, zero `Canvas`) e `Loading`/`Restart`
  (transição sem elementos interativos).
- **Botões das telas de boot/saves** (perfil offline, clique real na
  sonda): CONTINUE→`LoginPanel.SkipLogin`, START NEW GAME→
  `LoadSaveGamePanel.OnStartNewGame` (overlay do dataset sobre o
  LoadSave confirmado em screenshot), BACK→`GoToLastPanel`,
  LATEST TRANSFER DATA→`SelectDataSetPanel.OnStartNewGame`, engrenagem→
  `SettingsPanel.BringIn` (corpo novo, 0x1239c54) com ESC de retorno
  (`m_allowBackOnEsc=1`), ícones sociais→`OnTwitter`/`OnFaceBook`/
  `OnForum` (`Application.OpenURL`, literais do `libil2cpp.so`).
  `LoginPanelEmail`/`CreateAccountPanel` ganharam corpos (visíveis só
  com internet/VIP; offline mostram erro na própria tela — Firebase
  neutralizado na M1.2). Os botões de nuvem do LoadSave permanecem
  ocultos offline pelas travas do `BringIn`/`ActivePanelUpdate`
  decodificados (callbacks de nuvem nunca disparam sem PlayFab), por
  isso ficam fora do conjunto visível.
- **LockInput**: `UIManager` loga `[ui-lock] count=N` a cada
  trava/destrava; a sonda M2.3 exige contador retornando a 0 ao final
  de cada transição (EventSystem re-habilitado).
- **Janela/layout**: retrato 540×1170 mantido como **decisão
  documentada** (padrão em `tools/Fcm26LocalBuild.cs`); paisagem
  1280×720 é opt-in via `FCM26_WINDOW_WIDTH`/`FCM26_WINDOW_HEIGHT` ou
  `-screen-width/-screen-height`. Na validação em paisagem, a coluna
  retrato fica centrada e os botões primários visíveis, mas os
  hitboxes retrato não mapeiam de forma confiável (sonda em grade,
  2026-12-14) — daí o retrato seguir como padrão.
- **Teclado**: ESC volta pelo `BasePanel` onde `m_allowBackOnEsc=1`
  (Settings, Login email) e no Login (SkipLogin); no dataset, ESC
  espelha o BACK por adição desktop do M2.3 em
  `SelectDataSetPanel.ActivePanelUpdate`.
- **Evidência**: `tools/smoke_m23.sh` (retrato passo a passo +
  `--landscape`) com screenshots e asserts de log em `.quality/m23/`.

## Match Day ponta a ponta ([#8](https://github.com/eduardoaugustolb/fcm26-linux/issues/8))

Fluxo Game Hub → Match Day → Game Hub validado no player Linux
(`tools/smoke_m41.sh`, evidência em `.quality/m41w/`):

- **Geração**: ligas inicializadas antes da geração; calendário da
  temporada gravado em `FixturesBinary.csd` (15424 registros × 28 B).
  `ProcessMatches` (0xfacba0) simula os jogos do dia dos outros clubes
  e marca `_matchDay` no jogo do meu clube; `AdvancementProcess`
  carrega `FCM - Match Day`.
- **Cena**: o painel prematch (`TeamSelection_Panel`, BringIn delegando
  ao `BasePanel`) renderiza o campo de formação com os marcadores dos
  jogadores; o gramado 3D renderiza atrás. Sem exceções e sem erros de
  shader nos logs das duas fases. Correções que destravaram a cena:
  overlay `Transition` (alpha=1 autorado) zerado no `Start`, painel
  forçado visível, `MatchEnded` sem limpar `_matchDay` em sims de fundo
  e bypass documentado do gate live do `QuickSimFixture` apenas para o
  simulate invocado pelo usuário (`simmingMissedFixture=true`).
- **Resultado**: START GAME (`TeamSelection_Panel.Confirm`) simula o
  jogo do dia; `MatchEnded` registra (played, placar, vencedor) e
  retorna ao hub via `PMResults_Panel.GoGackHome` (save + cena).
  O hub atualiza NEXT MATCH (próximo jogo) já no retorno e após
  restart+reload, com o hash do `.csd` idêntico antes/depois.
- **Desvios documentados** (follow-up): playback ao vivo via
  `MatchEngine.Update` não transcrito (simulação síncrona no lugar);
  cadeia de gols do `MatchFrame` colapsada nos shapes atuais (sims
  registram 0-0); população de marcadores (`SetupLists`) omitida
  (slots autorados); fábricas não-liga ainda retornam listas vazias.

## Fidelidade do playback ao vivo ([#19](https://github.com/eduardoaugustolb/fcm26-linux/issues/19))

A partida ao vivo roda via `MatchEngine.Update` com jogadores
visíveis no campo, as simulações registram placares construídos pela
cadeia decodificada e os marcadores prematch refletem o elenco
selecionado (`tools/smoke_m42.sh`, evidência em `.quality/m42-final/`):

- **Driver**: `Update` (@0xedc9a4: gate `_matchPaused`, contagem de
  `_delay`, acumulação até `_tickDelay`) chama `MatchUpdate`
  (@0xedca40: shootout, injury-time por tabela de divisores de faltas,
  tick ordinário com `MatchFrame`, timer, `_matchTicks++`, advice,
  trigger tático e comentário silencioso). `SkipToEnd`, `StartMatch`
  e o ciclo de speed-boost (timescale 4 por 15 minutos de jogo)
  transcritos dos corpos reais isolados no cluster deslocado.
- **Cadeia de gols**: `MatchFrame` (@0xed8d9c) despacha kickoff
  (`KickOff` @0xed8c78), free-kick/penalty/rebound/corner, frames de
  substituição e sweeps de fitness/lesão (roll
  `Pow(100-sharpness, 0.7)`), terminando no switch por `ActionArea`
  (`GetAreaForZone` @0xee0914, jump table de 29 zonas). Os dez
  `Action_*` chamam `CheckForChallenge` (@0xee2574: roll com fatores
  de distância/largura/altura/tática do pool literal e desfechos por
  `SwitchPossession`), `Cross` (@0xee7d48) ou `Shoot` (@0xededdc:
  fator `Pow(2.6, 29-y) + Pow(2.5, 10-x)` via `powf` resolvido no GOT
  do PLT, faixas gol/save/canto/parry), além de
  `Corner`/`FreeKick`/`Penalty`/`Parry`/`KeeperSave`/`HalfTime`
  (períodos 450/900/1050/1200) e o shootout completo.
  `QuickSimFixture` (@0xed9f8c) volta aos loops reais de 900 ticks
  (+ extra-time de copa e shootout), com `ResetMatchData` entre
  fixtures do mesmo dia no `ProcessMatches`.
- **Ratings/marcadores**: template de stats do `Player`
  (finishing/goalkeeping/defense/attacking/possession com clamp
  [0,95]), ratings ponderados por posição do `MatchSquad`
  (defesa/meio/ataque com tabelas de weighting extraídas do binário),
  `PitchCoord` fiel, fitness/lesões/`GetNewStatModifier` e origens
  genéricas de formação. O prematch (`BringInCompleteEvent` +
  `CreateYourMarkers`/`CreateOppMarkers`) resolve os elencos do
  fixture do dia, auto-seleciona, popula marcadores reutilizando os
  autorados da cena e mostra ratings reais; ao vivo, o pitch vincula
  displays aos elencos e os reposiciona por tick (origem mesclada à
  bola do time com posse).
- **Evidência**: smoke m42 no player incremental da HEAD —
  partida ao vivo Ipswich 93 × Manchester U 201 termina **3–3**,
  retorna ao hub via `GoGackHome`, salva e o reload confirma o mesmo
  placar (`match.json`: `ticks: 900`, `played: 1`, `{3,3}` antes e
  depois); os 386 fixtures jogados no save têm 385 com gols
  (média 4.97, máximo 12 — distribuição alta, ver desvios);
  mirror Python das fórmulas (`test_goal_distribution_reference`)
  produz média 2.07 em elencos sintéticos. Sem exceções nos logs.
- **Desvios restantes** (documentados nos corpos): scans de receptor
  aproximados (fechados na M4.3 abaixo);
  getter inteiro `@0xfb330c` via proxy `GetGamePlan`; tabelas de
  `GetPositionOrigin` por formação não transcritas (template
  genérico); `GetScrenPosFromPitchCoord` linear; curva early-shootout
  aproximada; gate do `QuickSimFixture` prepara ao vivo apenas
  liga/copa do meu clube (o binário compara só o mandante e delega
  ao worker `@0xed1e34`); displays de pitch por mescla
  origem→bola (animações por evento do binário não transcritas).
- **Fábricas não-liga** (follow-up da própria issue): `GenerateSuperCups`
  (13 fixtures, compIDs 91–103), `GenerateFixturesForCup`/
  `GenerateCupFixtures` (copas domésticas 70–90 com bracket real na
  primeira rodada e placeholders `-1` nas seguintes),
  `GenerateChampionsLeagueFixtures`/`GenerateEuropaFixtures`/
  `GenerateEuropaConferenceFixtures`/`GenerateCopaLiberatoresFixtures`
  (compIDs 104–107 ancorados no binário; fases de grupo não
  transcritas — knockout único como shape), `GenerateWinnersCups`
  (placeholders ClubWC) e `GenerateFriendlies` (pré-temporada do clube
  do usuário, resolvido via `CurrentUser._club` porque o
  `LoadData1` gera fixtures antes do `GameController.Initialise`).
  Evidência no save do smoke final: 15905 registros =
  15424 de liga + 355 DomCup + 31 Champs + 31 Europa + 31 EuropaConf +
  15 Copa + 13 SuperCup + 3 WinnersCup + 2 Friendly, com DomCup e
  SuperCup já jogados/simulados pelo dia de jogo. A ausência de
  U23 neste save foi investigada na M4.5 abaixo (mecanismo sob
  demanda do clube do usuário, não ligas do dataset).

## Coverage do CheckForChallenge ([#27](https://github.com/eduardoaugustolb/fcm26-linux/issues/27))

O pre-pass omitido na M4.2 foi transcrito do binário:
`GenerateReceiverCoverageValues` (@0xee3b40, ~900 instruções;
o rótulo TSV `Foul` está deslocado) roda dois loops de 10
jogadores (`_activePlayers[1..10]`) com origem viva
(`GetLivePositionOrigin`/`GetLiveDefPositionOrigin`), bandas
de zona 0.002/0.00075/0.00125, `GetPace`, `DistanceTrue`
(ao vivo) ou `Distance`, `GetReceiverAttackValue`/
`GetReceiverDefensiveValue` com falloff 0.1 do chamador,
clamp [0.1, 200] e multiplicadores táticos ao vivo
(`GetOur/OppTacticalEffectiveness` @0xee8e60/@0xee8f2c,
sessões Wide/Central por `covMod`). Os arrays de índices
guardam **totais acumulados** (stores @0xee4068/@0xee4360),
então os scans comparam `roll <= acumulado[i]` — seleção
ponderada que sempre encontra receptor. `CheckForChallenge`
consome `possCoverage` no lado completo e `offCoverage` no
limiar, com bandas de `targetX` por `ExploitTactic`
(jump table @0xee26c0), fator tático por `GetBuildTactic`
(y<=10), `GetCreateTactic` (y<=17) e `GetPlayStyle(false)`
(y>=18; getters re-fundamentados pelos campos armazenados:
identidades reais @0xfb330c/@0xfb3564/@0xfb3844/@0xfb3b08/
@0xfb3ef8/@0xfb3f98/@0xfb4038), outcomes via
`ProcessChallenge` (@0xee4944: 0 jogada segue, 1 tackle,
2 falta→`Foul` @0xee4b34 núcleo com `_foulsInHalf` e flags
de restart). Getters do `Player` transcritos e validados
no oráculo (`GetReceiverValue`/`Defensive`/`Attack`
@0x1074208/@0x1074224/@0x10742a0 bit-exatos no Unicorn;
`GetPace`/`GetGrowthMonth` espelhados).

- **Evidência**: `make check` verde (209 testes); smoke m42
  oficial OK no player incremental; distribuição medida em
  save estendido (mesmos helpers de sessão do smoke,
  41 dias de avanços com os matches do usuário jogados,
  `.quality/m43-drive4/`): **416 fixtures jogados, média
  total 2.67, sem gols 7.5% (31/416), máximo 17, placar
  exato mais frequente 12.3% (1–0)** — dentro das faixas
  da issue (média 2.0–3.8, sem-gols 3–20%), contra 4.97/
  0.26% da M4.2.
- **Desvios restantes**: `_activeRating` zerado
  (`UpdateActiveRating`/`GetRatingForPosition` não
  transcritos e o prep shape não chama o sweep real);
  origens vivas são os templates genéricos da M4.2 (sem
  mirroring/shift por bola); gates de debug e derivações
  por game-plan dos getters táticos omitidas (campo
  armazenado retorna no caminho comum); cauda de cartões
  do `Foul` (@0xee4bf4+) não transcrita.

## Fases de grupo continentais e progressão de copas ([#28](https://github.com/eduardoaugustolb/fcm26-linux/issues/28))

O switch em `0xf62800` (`GetTargetDates`, chave
compID-104, jump table @0xf62848) foi decodificado por
parser dos stores: ChampionsLeague (27 entradas, caso
@0xf62c6c), EuropaLeague (26, @0xf630dc) e o caso
compartilhado EuropaConference/Copa (28, @0xf62858;
entradas com só o byte de round zeram semana/dia/contagem
— `matchCount` 0 não gera fixtures). As quatro fábricas
continentais (segmentos Copa @0xf58138 tipo7/comp107,
Champions @0xf58598 tipo6/comp104, Europa @0xf589c4
tipo4/comp105, EuropaConf @0xf58df0 tipo5/comp106) agora
geram fixtures da tabela com `-1/-1`, `replay=-1` e
round/data do `TargetDate`; qualificatórias pareadas e
fases de liga (Champions 36×7=126, Europa 36×8=144,
EuropaConf/Copa 32×8=128) usam round-robin por círculo
— desvio documentado, pois o draw real vive no
`CupData.InitialiseCups` não transcrito. A progressão é a
fatia mínima prevista no critério de bloqueio: varredura
idempotente de `CupData.RoundComplete` (corpos reais no
cluster deslocado não isolados) preenche a segunda perna
(participantes trocados) e escreve o vencedor (`GetWinner`
literal) na primeira vaga livre da rodada seguinte;
`CompetitionManager.ReportMatchResult` roteia copas para
um `CupData` transitório porque `GetCompetition` só
resolve ligas. Avanço de fase de liga é sequencial (não
por pontos) e o mata-mata em duas pernas usa o resultado
da segunda perna, não o agregado — desvios registrados
nos corpos.

- **Evidência**: `make check` verde; rebuild incremental
  OK; smoke novo `m44` (48 dias jogando todos os matchdays
  do usuário, `.quality/m44-long/run-pioPS7/`): **16491
  registros, contagens 183/165/173/173 = soma das tabelas
  (Champions/Europa/EuropaConf/Copa), 60 fixtures de copa
  jogados (Champions qualificatória 12, Europa 16, DomCup
  32) com 0 placeholders jogados**; copas domésticas 70/71
  com rodada 1 completa e rodada 2 14/14 e 10/10 slots
  preenchidos pelos vencedores reais (o 15º vencedor da
  copa 70 é o time ímpar descartado pelo halving pré-existente
  da fábrica da M4.2).
- **Desvios restantes**: registro de semana via chamada
  `0xf608ec(date, blob)` omitido nas fábricas; draw e
  ranking de fase de liga não transcritos; criação
  dinâmica de rodadas do `RoundComplete` real, mensagens,
  prêmios, replay/extra-time e agregado de duas pernas
  fora da fatia mínima.

## Fixtures U23 sob demanda ([#29](https://github.com/eduardoaugustolb/fcm26-linux/issues/29))

Investigação da ausência de U23 no save da M4.2. Os datasets
(`ClubsBinary`/`PlayerBinary`/`StaffBinary` em
`extracted/datasets/assets/DataSet{1,2}/`) não contêm
competições: `InitialiseLeagues` cria exatamente 41 ligas
profissionais e `GenerateLeagueFixtures` (@0xf59428) tem só
dois stores de `_fixtureType` (#2 liga @0xf5acc8, #3 playoffs
@0xf5b41c). Varredura de encoding em todo o `libil2cpp.so`
encontra **um único** sítio `mov #10 -> [fixture+0x28]`:
@0x1044730, dentro de `Club.GetU23MatchFixture`
(@0x10444b8), que monta **um** fixture sob demanda —
`_compID=2` (Under23), `_played=false`, `_replay=-1`, data
`DateManager.GetDate()` (statics+0 via getter inlinado) e
mando decidido por `Random 0..99 < 51` — passando pelos
gates de U23Manager contratado (`GetStaffMember(9)`,
@0xfb892c) e do oponente já selecionado no registro do
usuário (campo +0xe4 `!= -1`). Chamadores: `QuickSimU23Match`
(@0x1045164, único caller é o gate `_myClub` @0x11b3370) e o
slot transitório `_todaysFixture` (@0x11b69dc). Ou seja: no
jogo original U23 é jogo único semanal do clube do usuário
com manager contratado — não há liga U23 para gerar, e o
fixture nem persiste (desvio M4.5 registra via
`FixtureManager.AddFixture` para persistir no save).

Transcritos: `Club.GetU23MatchFixture`,
`Club.QuickSimU23Match` (engine + squads U23 +
`QuickSimU23Fixture` @0xed8700), `Club.CanPlayU23GameThisWeek`
(cadência: 1 U23/7 dias lida dos fixtures registrados),
`Club.SelectU23OpponentAndSendMail` e `Club.CheckForU23Game`
(shapes ancorados nos gates; pool/mails não isolados),
`StaffController.GetStaffMember` (@0xfb892c, slots por papel
com scan do dataset como desvio), `Staff.GetStaffType` e
`FixtureManager.AddFixture` (shape ancorado). Fiação semanal
shape-based no `AdvancementProcess` fora de match day
(slots 8-13 não transcritos).

- **Evidência (critério 1)**: varredura reproduzível dos
  datasets (só clubes/jogadores/staff) + dos dois stores da
  factory de liga + sítio único tipo 10 @0x1044730 (comando no
  corpo da issue).
- **Evidência (critérios 2-3)**: `make check` verde (224
  testes); rebuild incremental `passed: true` (0 erros de
  compilação); smoke novo `m45` OK
  (`.quality/m45/run-N5LZXE/`): save com **1 fixture U23
  jogado** (comp=2, tipo=10, `played=1`, Parma visitante,
  oponente 773 mandante, 2-2) gravado no primeiro avanço
  semanal. O seed m45 aponta `_club` para o Parma (1) —
  único desvio de fixture de teste, documentado no smoke: o
  clube 201 do seed `career-boot87` não tem U23Manager em
  nenhum dos dois datasets, então o gate decodificado nunca
  dispararia para ele.
- **Desvios restantes**: predicado do pool de oponentes e
  `0x106f0d0` do `CanPlay` real não isolados; escalação U23
  dedicada (`GetU23MatchDaySquad`) segue stub (fallback para
  `GetMatchDaySquad` dentro do `QuickSimU23Fixture`);
  apresentação assistida na tela de Match Day do fixture
  transitório original não reproduzida (quick-sim direto).

## Release M5.1: build Linux e smoke reproduzível ([#9](https://github.com/eduardoaugustolb/fcm26-linux/issues/9))

Verificação final do rebuild sobre a issue-mãe que dependia de
#8 (fechada) e dos sub-steps M5.1a–h, M4.3–M4.5. Novo alvo
`make smoke-release` (`tools/smoke_release.sh`, mode m42) para o
percurso completo num comando só — o `make smoke` padrão cobre
apenas boot/desktop.

- **Critério 1 (`make check` sem XAPK/exportação)**: worktree
  detached em `d443659`, sem `extracted/`, `unity-project/`,
  `unity-build/` nem `*.xapk`: **225 testes OK (skipped=21 —
  oráculos/datasets que exigem `libil2cpp.so`)**, exit 0; o CI
  do push (`49697303069`) repete o mesmo `make check` +
  `bun test tools/rebuild.test.ts` (4 pass) em checkout limpo
  com sucesso.
- **Critério 2 (smoke boot→carreira→partida→reload)**: rebuild
  incremental na HEAD (`passed: true`, 0 erros de compilação,
  0 scripts alterados) e `make smoke-release` exit 0
  (`.quality/smoke-release/run-CfX1pQ/`): boot→LoadSave→hub
  (clube 201), avanço até o Match Day (data 45836), partida ao
  vivo de **900 ticks** encerrada **4–1** (201 × 66, fixture
  16490), save e reload no player reiniciado confirmando o
  mesmo fixture/placar (`match.json`: `played: 1` antes e
  depois), **zero exceções** nos dois logs do player.
- **Critério 3 (árvore Git sem assets originais)**:
  `git ls-files | rg -i
  "\.(xapk|apk|unity|prefab|asset)$|^(unity-project|unity-build|extracted|\.tools)/"`
  vazio (629 arquivos); o gate `tools/check_changes.py` barra
  esses caminhos em todo commit.

- **Desvios restantes**: o smoke de release semeia a carreira
  local `.quality/career-boot87/before-reload` (perfil fora do
  Git, como os demais smokes de partida); a evidência completa
  (frames, logs, `match.json`) fica em `.quality/` e o resumo
  reproduzível acima. Distribuição pública segue fora do
  escopo da issue.

## Hub: navegação do PanelManager ([#30](https://github.com/eduardoaugustolb/fcm26-linux/issues/30))

- **Getters do `PanelManager`**: todos os ~60 getters reconstruídos
  no padrão verificado no binário (campo nulo → `GetComponentInChildren<T>(true)`
  cacheado; amostras decodificadas nos offsets +0x70/+0x90/+0xa0/+0xc8/+0xe4).
  O codemap `method-rvas.tsv` está deslocado no cluster
  PanelManager/PanelGroup (identidades ancoradas por offset de campo
  e callees, não pelo rótulo).
- **Navegação por grupo**: `GetPanelGroup` (0x13d8774),
  `GetGroupContainingPanel` (0x13d88b0), `MoveToLastPanel`
  (0x13d875c)/`MoveToNextPanel` (0x13d8824), `IsPopUpActive`
  (0x13d6760) e `IsUserCreationWarning*` (0x13d66e0/0x13d869c)
  decodificados; literais estáticos de runtime não recuperáveis
  ficam como desvio documentado para a #52.
- **`MainHubManager`/`MainNavPanel`**: `BringIn`/`Dismiss`, ciclo
  de áudio em 3 estados (`ToggleMusic`/`ToggleSFX` nos flags
  +0x38/+0x39), `OnClubOverView` (ShowClub + BringIn(false)),
  `OnSaveAndQuit`, `OnGoToEditor`, filosofia/resign/restart via
  ticker (tipos 44/408/409/410) e `MainNavPanel.Start`
  (`NewsBar.Startup` por barra).
- **Painéis primários do Hub**: overrides vazios de
  `BringIn(bool)`/`BringInCompleteEvent`/`DismissCompleteEvent`
  encaminham para a base (o vazio descartava o `UnlockInput` e
  vazava um lock por transição); inclui TrainingPlanner,
  SocialMediaNews, TransferMarketMain e `ShowSquadList`. Correções
  colaterais no caminho de retorno: `HomeScreen_Panel` completion/
  dismiss → base, `Club.GetCurrentLeague` implementado (era stub
  nulo) e guardas nulas em `LeagueSnapshotPanel.RefreshPanel`.
- **Evidência**: rebuild incremental verde (0 erros), `make check`
  (225 testes) e `bun test tools/rebuild.test.ts` (4 pass) verdes;
  novo smoke `tools/smoke_m61.sh` (`.quality/m61/run-4MGiKF/`):
  ícones Facilities/Transfers/Squad/Mail abrem
  ClubOverview/TransferMarketMain/SquadList/MailBox, Home retorna,
  ESC fecha para a Home, `[ui-lock] count=0` após cada transição e
  zero exceções; regressão `smoke_m23` OK no mesmo player.

## Loop de temporada: AdvancementProcess estados 0–13 ([#31](https://github.com/eduardoaugustolb/fcm26-linux/issues/31))

- **`Player.ApplyGrowth`** (@0x1077808 + overload @0x1078324):
  guard de `_clubID`, declínio a partir do mês 384
  (`1 - (0.0002 + (50-_behaviour)·1e-6)·min(36, mês-384)`,
  retorno abaixo de 0.5), crescimento com fator de treino
  (coaching level do staff do clube do usuário,
  `GetClubRating` para clubes estrangeiros,
  `GetPotential()-4` sem clube), boost via
  `playersGivenGrowthBoost` (dobra `pct`), dicionário
  `monthlyPlayerGrowth` (+1 e reset), fator 0.5 para sub-21
  elegíveis, clamp 1.05 e reversão com overall arredondado
  ≥ 94. **`GetGrowthPercent`** (@0x10777b8) é folha pura:
  tabela de 19 floats indexada por idade−16 (mágica
  div-por-12), verificada bit-a-bit no oráculo Unicorn.
- **`AdvancementProcess`** (@0xf75f18): gate do estado 1
  corrigido (`Month!=6` também dispara `CheckAllLastMonths`),
  bloco compartilhado de junho (Day7
  `GetSecondAssistantManager`, Day8
  `PromoteAssistantManagerToManager` com `StaffType` de
  `year==2025`, gate de vencedores Jun7/2026+, Day30
  `FinaliseSeasonTicketSales` por clube com liga), flags do
  estado 7 + loops `ProcessStaffActions`, gate de papel do
  estado 8 (fixture em 2 dias → halt quando
  `!managerTookTodaysTraining`), loop mensal (`ApplyGrowth`
  em todos os jogadores, `monthlyPlayerGrowth.Clear()`,
  `UpdateSquadStatuses` por clube, moral Nov/Dec/Jan/Mai,
  `CheckOnYouthContracts` Mar/Abr, `UpdateMonthlyFinances`,
  `FanbaseCampaign.MonthlyUpdate`), janela semanal de quinta
  (halt), loop de retreino do estado 9, janela
  `[31/mai, 7/jun)` com yield para `PrepareNewSeason`,
  caminho de quarta-feira por targets, miolo semanal de
  segunda (`FinalWeeklyUpdate` + `CheckTrainingFocus`),
  `FanbaseCampaign.DailyUpdate` e polls dos estados 12/13.
- **`PrepareNewSeason`** (@0xf7d980): corpo mínimo fiel com
  `FixtureManager.GenerateFixtures(false)` (o passo que gera
  o calendário da nova temporada); estados de reciclagem de
  staff/árbitros ficam para a sub-step M6.2a (#54), junto dos
  hooks de notícias/mail/diário já isolados com guardas.
- **Desvios documentados** no corpo: placement shape do
  `AdvanceDate`/`ProcessMatches` (mantido do M4.1 para
  preservar +1 dia/Advance), calls sem identidade isolada no
  cluster deslocado (`0x126cccc`, `0xfe7b1c/0xf6915c/
  0xf69834`, `0xfa66f0/0xfc7538`, rotativos `0xfd44e4/
  0xfd6a20`, rumours `0xf73d7c/0xf74294/0xf73ab4/0xf6a79c`)
  e templates de notícia/mail (M7.7).
- **Evidência**: rebuild incremental verde (0 erros),
  `make check` verde com oráculo de `GetGrowthPercent` e
  referências de crescimento/avanço; smoke
  `tools/smoke_m62.sh` de temporada completa em segmentos
  encadeados por autosave (26/jun/2025→09/jul/2026 cruzando
  30/jun→01/jul, virada com `GenerateFixtures(false)`;
  segmento final em `.quality/m62-seg4/run-vecYWR/`:
  146 avanços, 4 partidas ao vivo de 900 ticks,
  3147 fixtures jogados no save, 13410 fixtures da nova
  temporada a partir de 03/jul/2026 e `cumulativeGrowth`
  alterado em 26344 jogadores pelo processamento mensal,
  zero exceções). Runs longos únicos são fracionados pelo
  modo `M62_SEGMENT` porque o ambiente derruba processos
  longos (restarts/Xvfb) e o playback ao vivo pode travar
  entre ticks 800–900 em estados raros de partida — o
  segmento final usa o caminho SkipToEnd transcrito.
