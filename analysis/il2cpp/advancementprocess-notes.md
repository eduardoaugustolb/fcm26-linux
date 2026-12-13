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

## Decodes incrementais (segunda leva)

- **Estado 1 -> 2** (`0xf7716c`): `ldrd` date; factory `0xf6d6f0`
  (CheckAllLastMonths) com r2/r3=date; `StartCoroutine` (bl `0x1e8d044`);
  yield -> estado 2 (bloco em `0xf771e8`).
- **Bloco compartilhado `0xf770a8`** (estados 1-else e 3-else):
  call `0x126cccc(date)` (identidade nao resolvida; retorno ignorado);
  se `date.Month != 6` -> `0xf78c00` (yield null -> estado 7);
  se `Month==6`: se `date.Day != 30` -> `0xf77e88` (nao despejado);
  se `Day==30` (= `seasonTicketSalesDay`): call `0xfe7b1c` (label
  deslocada) e, com `this!=null`, call `0xf6915c(this)` (label deslocada;
  candidato a processamento de venda de ingressos) -> `0xf77e80`.
- **Estado 5 (cauda `0xf76604`)**: `newobj` (bl `0xdfe170`) + ctor via
  `0x265a814` (r1 = objeto singleton corrente) -> grava no campo
  estatico +8 do singleton; chama `0x240af1c` (provavel `List.get_Item`
  ou indexer) sobre singleton campo +0x28; int em `[result,#0xc]` ->
  `ToString` -> `String.Concat(r8, ...)` onde r8 = string localizada
  carregada antes; resultado via `0x1e8cff4` (candidato
  `PanelManager.ShowProcessingMessage`). Padrao repetido de mensagem
  de estagio com numero (cf. `ProcessingStageChanged`).
- **Estado 9 (loop `0xf79ae8`)**: singleton via `0xf0dfa0` (getter;
  label TSV deslocada), lista em `[singleton,#0x1c]`, `i` em +0x44;
  `List.get_Item(i)` (bl `0x240a4c8`) -> clube; call `0x1039334`
  rotulado `Club::set__stadiumLevel` (label provavelmente deslocada —
  setter com valor 0 nao faz sentido; provavel reset por clube na
  virada de temporada); recarrega lista e `i` (continua apos o dump).
  Fim do loop (estado 9 cauda): `numberRetrained` (+0x40) -> mensagem.
- **Estado 10 (cauda `0xf76788`)**: `PanelManager.ShowStaffEditorPanel`
  (bl `0x13db738`) e cai no corpo do estado 11 (`GetManagersAdvicePanel`
  polling) — ou seja, 10 -> (mostra staff editor) -> 11.
- **Exit alternativo `0xf76f80`** (de `beq` em 12/13 quando painel null):
  se `_haltAdvancement` (+0x24) != 0 -> exit `0xf79f6c`; senao cai no
  corpo do estado 1 (`0xf76f98`) — ou seja, o estado 1 e tambem o ponto
  de reentrada do loop diario quando nao ha painel para esperar.
- **Estado 7 ramo** `Month==6 && Day>=8` -> `0xf7721c`: chama `0xfd44e4`
  (label deslocada, retorno em r6=0), carrega singleton via `0xf0dfa0`,
  lista `[singleton,#0x1c]`, compara indice r6 com `[lista,#0xc]`
  (count) -> loop de clubes irmao do estado 9, saida em `0xf773ec`
  (nao despejado) provavelmente para o yield do estado 8.

## Decodes incrementais (terceira leva)

- **Estado 5 (fechado)**: apos a mensagem de estagio (call `0x1e8cff4`),
  `0xf766b4`: `_haltAdvancement=true` (`strb [sb,#0x24]`), `current=null`,
  yield -> estado 6. Ou seja, `_haltAdvancement` e ligado no meio do
  processamento e so e religado na saida (exit zera +0x24) ou via loop
  de reentrada em `0xf76f80` quando falso.
- **Reentrada/loop diario**: `0xf76f80` (de 12-else/13-null):
  `_haltAdvancement==0` -> cai no corpo do estado 1 (`0xf76f98`);
  `!=0` -> exit. `0xf76f28` (12-else): se `tomorrow.Day==1 &&
  tomorrow.Month==7` -> `0xf76244` (ramo do estado 12 que chama
  `ShowStaffEditorPanel`), senao -> `0xf76f80`.
- **Estado 8 (entrada `0xf767f8`)**: se `date.Month==5 && date.Day==25 &&
  _myClub!=null && singleton[+0x14].field+0xf0 >= 2 &&
  !DateManager.IsFinalSeasonOfCareerMode()` (bl `0xf25084`) ->
  bloco `0xf76900` (nao despejado); senao -> `0xf769c0` (nao despejado).
  Multiplos ramos internos convergem para `0xf77628` (loop mensal),
  `0xf78c00` (yield -> estado 7) ou `0xf799e0` (bloco AdvanceDate).
- **Loop mensal (`0xf77628`)**: gate `monthlyProcessingDay` (+0x20);
  se falso -> `0xf79070`; se verdadeiro: lista do singleton campo
  +0x28, indice r7, `List.get_Item` -> `Player.ApplyGrowth()`
  (bl `0x1077808`), `r7++`, loop `0xf77660`. Fim do loop (`0xf77730`):
  call `0xf0e6e8` (label deslocada `StaffAndPlayerRecycling`), objeto
  campo +0x17c, check `Object` via `0x1e7b9e4` — continuacao nao despejada.
  Entrada compartilhada `0xf78c08` (de rumours `0xf78c14`:
  call `0xf73d7c` rotulado `CheckForStaffAndPlayerRumours`) zera
  `[sp,#0x38]` (indice) e cai em `0xf7763c`.
- **Ramo semanal (`0xf79070`)**: se `DayOfWeek(date)==4` (quinta) e
  (Month==5 -> `0xf79100` | Month!=5 -> continua em `0xf790ec`);
  demais casos -> `0xf79290` (nao despejado). Provavel janela de
  rumours/transferencias semanais.
- **Predecessor do bloco AdvanceDate**: bloco `0xf78bc0` chama
  `0xf50e68` (label deslocada `GenerateWinnersCups`), le `[res,#0xc]`;
  se `< 1` -> `0xf799e0` (DismissProcessingMessage,
  `_newSeasonProcessing=true`, yield `StartCoroutine(AdvanceDate())`
  -> estado 4); senao `_haltAdvancement=true` -> yield null -> estado 7.
  Ramos para `0xf77628` tambem vem de `0xf79930/0xf799d8/0xf79aa4`
  (bloco de noticias/budgets em `0xf79968..0xf799cc`:
  `ScriptLocalization.get_Budgets` + `PanelManager.GetNewsPapers`).

## Decodes incrementais (quarta leva)

- **Singleton `0xf0dfa0` = `DataManager.Instance` (provavel)**:
  getter estatico (r0=0 nos call sites; label TSV deslocada
  `<>c::.cctor`). Campos por offset com a ordem do stub
  (base +0x10): `DataLoaded` +0x10, `CurrentUser` +0x14 (validado
  independentemente), `Clubs` +0x18, `Staffs` +0x1c, `_managersOrdered`
  +0x20, `Players` +0x24, `EmptyPlayers` +0x28. Usos no corpo:
  `[+0x14]` objeto com campo int +0xf0 comparado `>=2` no estado 8
  (candidato `CurrentUser.userRole`); `[+0x1c]` lista de Staffs nos
  loops dos estados 7/9 (o do estado 9 alimenta `numberRetrained`);
  `[+0x28]` lista do loop mensal com `Player.ApplyGrowth` por item
  (se a ordem binaria difere do stub, este campo e `Players` —
  a transcrever como `DataManager.Instance.Players` com desvio
  documentado ou resolver o campo real pelo corpo do getter).
  `[lista,#0xc]` = `List.Count` (layout IL2CPP: items +8, size +0xc).
- **Estado 8 continuacao (`0xf76900`)**: com `Month==5 && Day==25`
  etc., chama dois getters bool em `_myClub` (`0x1035b94` e
  `0x1035b68` com arg 2; labels deslocadas); se ambos falsos ->
  `0xf769c0`; senao bloco `0xf76954`: singleton PanelManager,
  `ScriptLocalization.get_Budgets`, monta item com int 0x1b7 (439) e
  chama via `0x13d8c54` (rotulado `PanelManager.GetNewsPapers`) —
  padrao gemeo do bloco `0xf79968` (int 0x1f4=500): criacao de
  noticia/mail com template 439/500 (identidades nao resolvidas).
- **Estado 8 ramos seguintes (`0xf769c0`)**: `Month==6 && Day==23` ->
  `0xf76aa8`; `Month==6` -> `0xf76b58`; senao continua em `0xf76a54`
  (nova checagem de Month) — cadeia de janelas sazonais de junho.
- **Estado 1 fechado**: `date.Month==6 && date.Day>=24` -> `0xf7716c`
  (yield CheckAllLastMonths -> estado 2); caso contrario bloco
  compartilhado `0xf770a8`. No bloco: se `Month==6 && Day==30`
  (`seasonTicketSalesDay`) chama `0xfe7b1c` e `0xf6915c(this)`
  (labels deslocadas); `Day==7` em `0xf77e88` entra em `_myClub`
  campos +0x54/+0x50 com calls `0xfa66f0`/`0xfc5860` (rotulado
  `StaffController::GetSecondAssistantManager`; nao confirmado).
- **Loop mensal fechado**: gate `monthlyProcessingDay`; itens da
  lista +0x28 recebem `Player.ApplyGrowth()` (bl `0x1077808`);
  fim do loop (`0xf77730`) chama `0xf0e6e8` (label deslocada
  `StaffAndPlayerRecycling`), le campo +0x17c do retorno e testa
  via `0x1e7b9e4` (provavel `Object.op_Implicit`).

## Decodes incrementais (quinta leva: callees)

- `0x1e8cff4` = **UnityEngine.Debug.Log** (thunk icall): as
  "mensagens de estagio" do estado 5 sao `Debug.Log(Concat(...))`,
  nao UI. Idem segundo call em `0xf766a8`.
- `0x1e8d008` = **UnityEngine.Object.FindFirstObjectByType**
  (thunk): checks dos estados 10/12 sao
  `FindFirstObjectByType<T>() != null` (T generico nao resolvido;
  argumento vem de campo estatico do tipo do singleton).
- `0x240a4c8` = **List<T>.get_Item** (bounds vs `[this,#0xc]`,
  items em `[this,#8]`, throw generico) — confirma listas.
- `0x265a814` = **Delegate..ctor** (mapeia method ptr `[r2,#4]`->+8,
  target r1->+0x10, self +0x20): o newobj do estado 5 cria um
  `System.Action` cacheado no campo estatico +8 do singleton.
- `0x240af1c` (logo apos, estado 5): nao resolvido; recebe
  (objeto do singleton campo +0x28, delegate) — provavel
  `List<T>.Add`/`Enqueue` generico compartilhado.
- `0xf0dfa0` = **getter lazy de singleton**: le campo estatico 0
  do tipo A; chama `Object.FindObjectOfType` (thunk `0x1e8d054`);
  se achou, segue para `0xf0e044` (nao despejado; carrega outro
  tipo estatico campo +0x70); se nao achou, retorna o campo
  estatico 0 (`0xf0e0f8`). Equivalente pratico ao getter do export
  (`return _instance`, com `Awake` atribuindo + DontDestroyOnLoad)
  para o tipo provavel `DataManager`.
- `0x126cccc(DateTime)` (bloco `0xf770a8`): copia o DateTime para
  a stack, chama `DateManager.GetFixtureWeek` (`0xf24874`) e
  `DateManager.GetWeek` (`0xf247b8`) — labels do cluster DateManager
  —, testa `DayOfWeek==Monday` e mascaras sobre
  `fixtureWeek-9` em `[0,28]` (`0x10000421`/`0x20000842`), com
  calls `0x1263b1c`/`0x1262664` (labels deslocadas). Retorno
  **ignorado** no call site: provavel geracao/validacao de semana
  de jogos com efeito colateral; identidade nao resolvida.
- `0x1e7b9e4` (fim do loop mensal): le `[obj,#0x10]` (count>=1),
  `[obj,#8]` (array) — op generica de lista nao identificada.
- **Transcricao**: estados 0-6 + exit ja sao transcreviveis;
  estados 7-13 exigem as continuacoes `0xf76900+` (noticias
  439/500), `0xf79070+` (semanal), `0xf79ae8+` (loop estado 9) e
  `0xf773ec+` (loop estado 7) ja parcialmente despejadas acima.

## Decodes incrementais (sexta leva: d__59 CheckAllLastWeeksFixturesArePlayed)

Corpo `0xf7c2b8` (dump completo regeneravel;
`python3 tools/il2cpp_disasm.py 0xf7c2b8 --count 300`).
Layout confere com o stub (sem campo `<>4__this`):
state +8, current +0xc, `today` +0x10, `yesterday` +0x18,
`lastWeek` +0x20, `unplayedFixtures` +0x28, `done` +0x2c,
`matchesSimmed` +0x30, `matchEngine` +0x34, `idx` +0x38.

- **Estado 0**: `yesterday = today - TimeSpan(1 dia)`;
  `lastWeek = yesterday - TimeSpan(6 dias)` (ambos via
  `DateTime.Subtract` com `TimeSpan` montado na stack);
  `unplayedFixtures=null`, `done=false`, `matchesSimmed=0`,
  `matchEngine=null`; vai para `0xf7c704`.
- **Coleta** (`0xf7c70c` -> `0xf7c470`): se `done` -> saida;
  static `(DateTime lastWeek, DateTime yesterday)` -> lista
  (bl `0xf51ba0`; candidato `FixtureManager.GetAllFixturesBetweenDates`,
  label deslocada) guardada em r6; se null/vazia -> `0xf7c5d4`.
  Senao cria delegate cacheado (newobj + `0x265a814` ctor) no
  estatico +0x4c do tipo singleton e `List.FindAll` (bl `0x240af1c`)
  -> `unplayedFixtures`; se Count<1 -> `0xf7c5d4`.
- **SimEngine** (`0xf7c554`, lista nao vazia): `matchEngine`
  (+0x34) via `FindObjectOfType` (bl `0x1e8d054`); se ausente,
  cria objeto (newobj tipo `0x02c514a4`, ctor bl `0x1e8d1bc`,
  AddComponent-ish bl `0x17df6bc`) e guarda em +0x34.
- **Loop de sim** (`0xf7c664`): `fixture = unplayedFixtures[idx]`
  (`List.get_Item` `0x240a4c8`); call `0xed9f8c` rotulado
  `MatchEngine::GetSpeed` (args: engine, fixture, 0, 0, struct
  (1,0) na stack — provavel metodo de simulacao por fixture,
  identidade nao confirmada); `matchesSimmed++`; se
  `matchesSimmed >= 20` -> zera e yield null (estado 1);
  `idx++`; loop enquanto `idx < Count`; fim -> `0xf7c700`:
  `done==0` volta a coletar (re-checa lista), senao saida.
- **Estado 1** (`0xf7c458`): `state=-1` -> `0xf7c6d8` (idx++
  continua o loop).
- **Saida** (`0xf7c5d4`/`0xf7c650`): `FindFirstObjectByType`
  (bl `0x1e8d008`) sobre o MatchEngine; se existe, chama
  `0xec656c(engine)` e `0xec657c(result)` (identidades nao
  resolvidas; provavel teardown do engine); `done=true`;
  return false.
- **Nao localizado neste corpo**: onde `_matchDay`/`_todaysFixture`
  sao setados (provavel nos d__60/d__61 ou no MatchEngine) nem a
  assinatura real do call de simulacao `0xed9f8c`.

## Decodes incrementais (setima leva: carga de fixtures no LoadData1)

- **LoadData1 corpo real** (label `0xf1f468`; dump em
  `/tmp/opencode/load1.txt` regeneravel): fases staff/players/clubs
  + loop por item da lista `[iter,#0x1c]` (calls `0x10365b4`/
  `0x1036a28` por item com flag de `[item,#0x20]+0x10`), depois o
  bloco de fixtures em `0xf2136c`: se os dois bytes de flag
  (`[[this,#0x20],#0x11]` e `[this,#0x18]`, `this` capturado via
  `[sp,#4]`) sao verdadeiros -> `LoadFixtures(Concat(...))`
  (path com `persistentDataPath` estatico + `[iter,#0x18]`),
  `Debug.Log`, `GC.Collect`; senao -> `GenerateFixtures(true)`
  (bl `0xf549e8`, args r0=1/r1=0 em `0xf21480`), seguido de calls
  sobre statics (+8/+0xc/+0x10) nao identificados.
- **`FixturesBinary.csd`** existe nas strings do metadado
  (linha 179537) junto de `Fixtures Loaded`/`Fixtures does not
  exist` (179499/179514) — o branch de load usa esse nome.
  Datasets do APK (`DataSet1/2`) contem apenas Player/Staff/Clubs
  binaries: jogo novo sempre cai no `GenerateFixtures(true)`.
- **`FixtureManager.LoadFixtures(string)`** = corpo `0xf4e398`:
  `File.ReadAllBytes(path)` + tail-call `LoadFixtures(byte[])`
  em `0xf4df3c` (sem checagem de existencia no corpo).
- **`FixtureManager.GenerateFixtures(bool)`** = corpo provavel
  `0xf549e8` (unico caller BL localizado: LoadData1 `0xf21488`
  com r0=1/r1=0): chama helper `0xf54278(firstSeason)` (resultado
  descartado; apos o guard carrega a data estatica, `get_Year` e
  monta `DateTime(year,7,1)` — setup de datas da temporada);
  depois 8x `factory() -> List.Add` via thunk `0x240a984`
  (shared impl `0x240b870` comeca com null-check do item/colecao
  e bounds-check de indice — `Add`/`AddRange` nao distinguidos;
  factories: `0xf54d5c`, `0xf58138`, `0xf58598`, `0xf589c4`,
  `0xf58df0`, `0xf59250`, `0xf59428`, `0xf5bda0`, todas com
  guards longos de tipos); call bare `0xf5b6f8` (sem args
  visiveis); call `0xf5c5bc(0,0,1)`; loop sobre a lista estatica
  atribuindo IDs: para cada item com campo+0xc <= -1 grava o
  contador estatico +4 (`nextFixtureID`) e incrementa; se
  `firstSeason` retorna, senao tail-call `0xf4e40c` (rotulado
  `SendFixtureEmails`, provavel `SendFixtureEmails()` real).
  Labels TSV de todo o cluster `0xf67xxx` (onde o TSV coloca
  `GenerateFixtures` em `0xf67f6c`) sao de outra classe
  (predicados de Club) — deslocamento confirmado.
- **Nosso fragmento atual**: `DataManager.LoadData1` chama
  `LoadFixtures(prefix+"FixturesBinary.csd")` se existir, senao
  `GenerateFixtures(true)`, antes de `Initialise()`; desvio:
  guards de flags substituidos por `loadLocal` + existencia.
