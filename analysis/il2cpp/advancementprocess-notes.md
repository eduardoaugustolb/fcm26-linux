# GameController.AdvancementProcess — mapa de estados (d__29)

Evidencia de decode do corpo real em `libil2cpp.so` (labels do TSV deslocadas
neste cluster; identidades ancoradas por offsets de campo do stub exportado).

## Identidade do corpo

- Corpo: `0xf75f18` (push {r4,r5,r6,r7,r8,sb,sl,fp,lr}, stack 0xa0).
- `sl` = iterador (`<>1__state` +8, `<>2__current` +0xc); `sb` = `<>4__this`.
- Dispatch: `state=[sl,#8]; cmp #0xd; bhi exit; table@0xf76170` (14 estados).
- Locais do stub batem com os offsets usados no corpo:
  `date` +0x18 (r6), `monthlyProcessingDay` +0x20, `weeklyProcessingDay` +0x21,
  `seasonFinishWindowStart` +0x28 (r2), `seasonFinishWindowEnd` +0x30 (r3),
  `tomorrow` +0x38 (r7), `numberRetrained` +0x40, `i` +0x44.
- Dump completo: `/tmp/opencode/advproc.txt` (4200 instrucoes; regeneravel com
  `python3 tools/il2cpp_disasm.py 0xf75f18 --count 4200`).

## Offsets GameController (ordem do stub, base +0x10)

`_pauseAdvance` +0x10 (bool), `_currentUser` +0x14, `_myClub` +0x18,
`_matchDay` +0x1c (bool), `_todaysFixture` +0x20, `_haltAdvancement` +0x24
(bool), `_awaitingRating` +0x25, `_newSeasonProcessing` +0x26 (bool),
`_advancing` +0x27 (bool). Estaticos: `Instance`, `ClubChanged`,
`AdvanceStarted`, `AdvanceFinished`, `ProcessingStageChanged`.

## Helpers chamados no estado 0 e na saida

- `0xf6faa8(this)`: `strb #1,[this,#0x27]` (`_advancing=true`) + invoke de
  delegate estatico via singleton (`[&type]+0x5c` campo +8, metodo +0xc) —
  candidato a `StartAdvance()` disparando `AdvanceStarted`.
- `0xf6fb20(this)`: `strb #0,[this,#0x27]` (`_advancing=false`) + checks
  (`0xfeb5e8`/`0xffdc60`, labels deslocadas) + invoke similar — candidato a
  `StopAdvance()` disparando `AdvanceFinished`.
- Sequencia provavel: `Advance()` -> `StartCoroutine(AdvancementProcess())`;
  estado 0 chama o helper-start; saida chama o helper-stop.

## Estados (alvo da jump table -> acao decodificada)

- **0** `0xf761a8`: helper-start (acima); `WaitForSeconds(0.3f)`
  (float `0x3e99999a`); yield -> estado 1.
- **1** `0xf76490` -> cauda `0xf76f98`: `date = DateManager` (campo estatico
  +0x5c+0, data corrente); zera byte flag de singleton (+0x14);
  `DebugManager.CheckAndHaltEndOfSeasonSkips(date)` (bl `0xf255c4`);
  se `date.Month==6 && date.Day>=24` -> `0xf7716c`, senao -> `0xf770a8`.
  - `0xf7716c`: (entre `0xf77124` e `0xf77190`, nao despejado) leva ao bloco
    `0xf771cc`: `yield return StartCoroutine(CheckAllLastMonthsFixturesArePlayed(date))`
    -> estado 2. Factory `0xf6d6f0`.
  - `0xf770a8` (compartilhado com o else do estado 3): call `0x126cccc(date)`
    (label deslocada `WillFixtureBeTelevised`; identidade nao resolvida);
    `date.Month==6`? != -> `0xf78c00` (yield null -> estado 7);
    == -> checagem `Day` em `0xf77120` (parcialmente despejada).
- **2** `0xf762d4`: `yield return StartCoroutine(CheckAllSeasonsFixturesArePlayed())`
  (factory `0xf6d774`; registradores r2/r3 recebem a `date` do caller, mas
  `methods.txt` registra `params=()` — divergencia nao resolvida) -> estado 3.
- **3** `0xf76300`: se `_matchDay` (+0x1c) != 0 -> **exit** (`0xf79f6c`:
  `_haltAdvancement=false`; helper-stop; return false). Senao -> `0xf770a8`.
- **4** `0xf76200`: `yield return StartCoroutine(CheckAllLastWeeksFixturesArePlayed(date))`
  (factory `0xf6d668`) -> estado 5.
- **5** `0xf7649c`: `_newSeasonProcessing=false` (+0x26);
  `PanelManager.DismissProcessingMessage` (bl `0x13dcf9c`, arg r1=1);
  monta string: `singleton[+0x28].field+0xc` (int) -> `ToString` ->
  `String.Concat` (literal) -> call `0x1e8cff4` (candidato
  `ShowProcessingMessage`); checks de singleton; `newobj` em `0xf76604`
  (cauda nao despejada) -> estado 6.
- **6** `0xf76714`: `yield return null` -> estado 7.
- **7** `0xf76328`: `monthlyProcessingDay = (date.Day == DaysInMonth(date.Year,date.Month))`
  (truque sub/clz, grava +0x20); `weeklyProcessingDay = DateManager.IsWeeklyProcessDay()`
  (+0x21); se `date.Month==6 && date.Day>=8` -> `0xf7721c`; senao resto
  (magic `smmul` 0x55555556) sobre campo estatico int, call `0xfd44e4`
  (label deslocada) -> `0xf775bc`: yield null -> estado 8. Ramo `beq 0xf775a8`
  chama `0xfd6a20` antes do mesmo yield.
- **8** `0xf767f8`: salva ponteiros dos locais; `date.Month==5`? `Day==25`?
  (janela de fim de temporada); multiplos ramos `bne 0xf78c00` (yield -> 7)
  na regiao `0xf78494..0xf785a0`; ramo `blt 0xf799e0` (linha 2869 do dump):
  `PanelManager.DismissProcessingMessage`; `_newSeasonProcessing=true`;
  `yield return StartCoroutine(AdvanceDate())` (factory `0xf73a34`, unico
  caller BL em `0xf79a24`) -> estado 4.
- **9** `0xf762b4` -> cauda `0xf79c68`: loop `i` (+0x44) sobre lista de
  clubes do singleton (`[+0x1c]`, count +0xc): corpo em `0xf79ae8`
  (le `Club` da lista, chama setters tipo `Club.set__stadiumLevel`);
  fim do loop: `numberRetrained` (+0x40) `ToString` + `Concat` -> mensagem.
- **10** `0xf76720`: singleton estatico via `0x1e8d008` (provavel
  `Object.op_Implicit`); se falso -> `0xf767d8` (exit se `this!=null`);
  senao continua (cauda nao despejada a partir de `0xf76788`).
- **11** `0xf761f4` -> `0xf76794`: `PanelManager.GetManagersAdvicePanel()`
  (bl `0x13db8dc`); se != null: yield null -> estado 11 (loop);
  se null -> exit via `0xf767d8`.
- **12** `0xf76220`: byte estatico singleton +0x14; se 0 -> `0xf76f28`;
  senao `PanelManager.ShowStaffEditorPanel` (bl `0x13db738`) -> `0xf766d4`.
- **13** `0xf766cc`: `state=-1`; `GetManagersAdvicePanel()`; se != null:
  `r6=13` -> `0xf767d0` (yield null, loop no 13); se null -> `0xf76f80`.
- **Exit** `0xf79f6c`: `_haltAdvancement=false` (+0x24); helper-stop
  (`0xf6fb20`); return false. **Yield helpers**: `0xf79abc` (current=null) e
  `0xf79ac0` (current em r1); ambos `strd state,current,[sl,#8]`, return 1.

## Runtime atual (baseline boot75, antes da fiacao)

Probe Xvfb `/tmp/opencode/flow75c` (hub A.MINEIRO, clique ADVANCE):
data 23->24 June exatamente uma vez (caminho atual
`AdvancePressed -> Advance -> StartCoroutine(AdvanceDate())`), zero
excecoes, `LockInput` retorna a 0. A fiacao do `AdvancementProcess` deve
preservar esse invariante (data +1 por ADVANCE) — gate de regressao.

## Pendencias de decode antes da transcricao

1. Cauda do estado 5 apos `0xf76604` (newobj + transicao ao estado 6).
2. Bloco `0xf7716c` (estado 1 -> yield CheckAllLastMonths) e ramo
   `Month==6` de `0xf77120` (estado 3/1 compartilhado).
3. Identidade do call `0x126cccc(date)` e dos singletons via `0xf0dfa0`
   (label deslocada `<>c::.cctor`; 16 chamadas no corpo).
4. Corpo do loop do estado 9 (`0xf79ae8`) e caudas dos estados 8 e 10.
5. Factory do `d__29` e caller real (provavel `StartAdvance` em
   `Advance()`): scan BL nao encontrou callers diretos ao `.ctor` rotulado
   `0xf74dd0` (aquele corpo e um getter — labels deslocadas).
6. Assinaturas reais: `CheckAllLastWeeks/MonthsFixturesArePlayed(DateTime)`
   confirmadas em `methods.txt`; `CheckAllSeasonsFixturesArePlayed()`
   sem parametros la, mas o caller prepara r2/r3 com a data.
