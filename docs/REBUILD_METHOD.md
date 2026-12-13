# Método de rebuild: como o FCM26 foi reconstruído e como cada corpo foi descoberto

Este documento registra o procedimento repetível usado para reconstruir o
jogo nativamente em Unity `6000.0.63f1` (Linux) a partir do XAPK Android,
e — principalmente — como cada método reconstruído foi localizado no
binário `libil2cpp.so`, já que a exportação não traz corpos de código.

## 1. Fontes disponíveis

| Fonte | O que entrega | O que falta |
| --- | --- | --- |
| XAPK (`com.goplaygames.fcm26-1.1.7.xapk`) | assets, cenas, `global-metadata.dat`, `libil2cpp.so` (ARMv7) | — |
| AssetRipper (exportação) | projeto Unity com cenas/prefabs/scripts C# | **todos os corpos de método** (stubs vazios/`return null`) |
| `global-metadata.dat` | tipos, campos, métodos, tokens, strings literais | ponteiros de código |
| `libil2cpp.so` | código ARM real de todos os métodos | símbolos (labels não confiáveis, ver §4) |

Nada do conteúdo original é versionado (`unity-project/`, `unity-build/`,
`*.xapk`, `*.unity`, `*.prefab`, `*.asset` ficam fora do git).

## 2. Pipeline (`bun tools/rebuild.ts <xapk>`)

Ordem obrigatória, cada etapa com gate que aborta em falha:

1. **Exportar** com AssetRipper (`--export-only` para só exportar).
2. **Reparar ciclos de cena** (`tools/fix_scene_ref_cycles.py`): inlineia
   referências circulares entre cenas/assets (4942 na exportação real).
3. **Rebind uGUI** (`tools/rebind_ugui_scripts.py`): adiciona
   `com.unity.ugui` 2.0.0 ao manifest, remove os plugins extraídos
   `UnityEngine.UI.dll`/`Unity.TextMeshPro.dll` e rebinda 67.160
   referências `m_Script` de cenas/prefabs para os GUIDs do pacote.
4. **Patches de script inteiro** (`tools/patches/*.cs`): classes pequenas
   substituídas pelos corpos reconstruídos.
5. **Patches de corpo** (`tools/apply_body_patches.py` +
   `tools/patches/bodies/<Classe>.<Método>.csbody`): para stubs grandes
   (`DataManager`, `PanelManager`, `LoadSaveGamePanel`), substitui só o
   corpo do método-alvo. Aceita stubs vazios, stubs de retorno trivial
   (`return null/false/0/default`) e acessores `get`/`set` de propriedade.
   Sobe `--verify` ao final; corpo aplicado ausente aborta o rebuild.
6. **Build Linux** via `Fcm26LocalBuild.Build` em batchmode.

Testes: `bun test tools/rebuild.test.ts` (pipeline sintético com
AssetRipper/Unity falsos, asserções por etapa) e
`python3 -m unittest discover -s tools -p 'test_*.py'`.

## 3. Descoberta 1 — por que a UI era uma tela cinza uniforme

Sintoma: player carregava a cena StartUp mas nada desenhava.
Sonda em editor mostrou `Graphic.canvas == null` em **387/387** componentes
uGUI. Causa: o `UnityEngine.UI.dll` **extraído do APK** carregava no Unity 6,
mas seus `Graphic` nunca registravam no `Canvas` da engine.
Correção: o rebind da etapa 3 acima.
Evidência: após o rebind, um `RawImage` criado por código desenhou
tela-cheia vermelha no player (`withCanvas` 386/386).
Armadilha irmã: `com.unity.ugui` 2.0 já traz TextMeshPro; manter o plugin
TMP extraído duplicava tipos (`CS0121`), por isso ele também é removido.

## 4. Descoberta 2 — os rótulos do codemap estão deslocados localmente

`tools/il2cpp_codemap.py` pareia os ponteiros do `Il2CppCodeGenModule` com
os métodos do metadata em ordem de tipo. O pareamento acerta em regiões
inteiras (`Tweener`, `PanelManager.Awake`, `LoginPanel`), mas em clusters
como `DataManager`/`Player`/`LoadSaveGamePanel` os rótulos estão deslocados
por algumas entradas: o endereço rotulado `DataManager::Awake` contém, na
prática, um wrapper de `Staff::GetRating`, e entradas de 4–8 bytes rotuladas
como métodos grandes são thunks de `.ctor` (`mov r1,#0; b Object..ctor`).

Consequência prática: **nunca confiar no nome; identificar pelo corpo.**
Sinais de identidade usados, nesta ordem de confiança:

1. **Alvos de chamadas** — `bl` para métodos com comportamento inconfundível
   (`BasePanel::BringIn`, `String.Concat`, `File.GetLastWriteTime`,
   `WaitForSeconds..ctor`, `StartCoroutine`), resolvidos por
   `tools/il2cpp_disasm.py` (Capstone + tabela de RVAs). Varredura de
   chamadores por encoding `BL` no `.text` inteiro localiza quem chama um
   alvo conhecido mesmo sem saber o nome do chamador.
2. **Offsets de campo** — layout de campos calculado da ordem dos campos no
   stub (base `MonoBehaviour` + campos empacotados). Ex.: no
   `LoadSaveGamePanel`, `this+0xc0..0xc9` são os dez bools
   `cloudResultReturned…localBinarySaveAvailable2` em ordem; um `strh #0x101`
   em `0xc0` só pode ser “dois bools true”. Isso identificou
   `OnCloudSaveExists` (no endereço rotulado `OnEnable`), `OnLocalSaveExists`
   (rotulado `OnCloudSaveDoesntExist`) etc.
3. **Padrões estruturais IL2CPP** — guarda de inicialização de classe
   (`ldrb`/`bl 0xdfdf10`), `throw` de null (`bl 0xdfe17c`), despacho virtual
   (`ldr r3,[r0,#0x318]; blx r3` = `Text.set_text`), icalls de engine em
   `0x1e8d0xx` (`SetActive`, `op_Inequality`…) e o padrão singleton
   (`[type+0x5c]` + campo estático).
4. **Constantes** — `3.0f` (`0x40400000`) no timer de erro do `LoginPanel`,
   `27` (Escape) no `Input.GetKeyDown`, `0.3f` no `WaitForSeconds` do
   `GameController` confirmam a leitura.

Onde a leitura estrutural foi ambígua (ex.: qual método do
`CloudDataManager` é chamado no fim de `LoginPanel.BringIn`), o patch usa
o método de nome correspondente no stub e registra a hipótese em comentário.

## 5. Descoberta 3 — os painéis nascem fora da tela

Na cena, painéis começam autorados fora do viewport (Login em `y=-2400`)
e só entram via `BasePanel.BringIn` → `PanelGroup.ShowPanel` →
`TransitionManager.PlayTransition`/`Transition.UpdateTransition`.
Como esses corpos eram stubs, nada nunca aparecia em cima da Processing
Screen. Por isso a ordem de reconstrução seguiu o grafo de boot:
`Tweener` → `Transition` → `TransitionManager` → `BasePanel`/`PanelGroup`
→ `UIManager`/`PanelManager.Awake` → `ProcessingPanel` → `DataManager`
(`Login`/`LoadData1`/`PostLogin`) → `LoginPanel` → `LoadSaveGamePanel`.

## 6. Validação anti-drift

- **Oráculo diferencial** (`tools/il2cpp_oracle.py`, Unicorn ARMv7):
  executa o corpo real no `libil2cpp.so` e compara com a fórmula C#
  reconstruída. As 21 famílias polinomiais do `Tweener` (Penner) bateram
  bit-exato (`tools/test_tweener_oracle.py`). Famílias transcendentais
  chamam libm via icall com resolver lazy que o Unicorn não executa —
  ficam para inspeção de desassembly.
- **Build batchmode** a cada commit (`Build Finished, Result: Success`,
  zero `error CS`).
- **Smoke visual** no player real (Wayland + Vulkan + `grim`), com
  screenshot versionado em `.quality/`:
  `smoke-e2e2.png` (Processing), `smoke-e2e3.png` (Login pós-painel),
  `smoke-lsg1.png` (CHOOSE FILE TO LOAD).
- `make check-fast` no staged e `make check` na revisão final; um commit
  por responsabilidade, ≤400 linhas/10 arquivos (exceções justificadas com
  `Quality-Exception:` quando o acoplamento teste↔pipeline exige).

## 7. Estado atual e próximos passos

Pronto e verificado: boot → Processing → Login → LoadSaveGamePanel
(slots, START NEW GAME, nuvens) com saves locais via `PlayerPrefs`.
Falta: `OnStartNewGame` ligar à criação de carreira; `Club`/`Player`/
`Staff.Serialize`/`Deserialize` (layout já levantado em
`analysis/player-layout.json` e `tools/csd_loader.py`) para carregar os
datasets `.csd`; depois hub de carreira (#5), paridade (#7) e Match Day (#8).

## 8. Estado do cluster de serialização (Club/Player/Staff)

Os rótulos de `Serialize`/`Deserialize` em `Club` (0x1041f38/0x1042108)
também estão deslocados: em 0x1042108 há um getter de campo `sbyte`
(`ldrsb [r0,#0x1f]; cmp #0x1f`), não um desserializador.

Caça por forma no cluster 0x1032000–0x1034500 encontrou o corpo real de
serialização (início em 0x10324b4, `push {r4-r11,lr}`, ~0x1450 bytes,
rotulado `<>c__DisplayClass309_0::.ctor`):

- strings via `Encoding.GetBytes` virtual (`blx` por `[r0,#0x158]`) e
  acúmulo em lista por `[r0,#0x120]`;
- primeiro campo de objeto em `[r5,#0x38]`; depois objeto aninhado em
  `[r5,#0x40]` com campos `+0xc`, `+0x10` (strings), `+0x14`, `+0x18`
  (ints/`GetBytes@0x29904e8`), shorts `+0x1c`, `+0x1e`, `+0x22`, `+0x24`
  (`ldrh` + `GetBytes@0x29902e4`), int `+0x20` e int `+0x28`;
- o cluster de leitura correspondente (`ToInt32@0x2990784`,
  `ToInt16@0x2990774` em 0x10340b8–0x10341e0, com `strh` para
  `+0x1c/+0x1e/+0x20/+0x22/+0x24`) é o `Deserialize` espelhado, na
  mesma ordem de campos.

Receita para fechar: extrair a sequência completa campo→tipo dessa
região com o padrão acima (script de varredura por alvo de `bl`),
mapear offsets aos campos do stub `Club.cs` e gerar `Serialize`/
`Deserialize` espelhados; validar ida-e-volta com fixture sintética.
O layout binário dos datasets `.csd` (formato de arquivo, distinto do
formato em memória) já está em `tools/csd_loader.py`/`analysis/`.

## 9. Como reconstruir um método novo (receita)

1. Ache o corpo por forma (§4): comece de um chamador ou de um alvo de
   `bl` conhecido; nunca do rótulo do codemap.
2. Calcule os offsets dos campos envolvidos a partir do stub.
3. Escreva o fragmento em `tools/patches/bodies/<Classe>.<Método>.csbody`
   (ou arquivo inteiro em `tools/patches/` se a classe for pequena).
4. Adicione stub sintético + asserções em `tools/rebuild.test.ts`.
5. Aplique no export de teste, compile em batchmode, rode o smoke.
6. Commit serial único, com o endereço/corpo de evidência na mensagem.

## 9. Serialize/Deserialize (em andamento, #5/#7)

Os corpos reais de `Club.Serialize`/`Deserialize` não estão nos endereços
rotulados (0x1041f38/0x1042108 contêm getters de rating). Varredura por
chamadas a `BitConverter.GetBytes/ToInt32/ToInt16` no cluster
0x1032000–0x1035000 localizou um corpo grande em 0x10324b4 (rotulado
`DisplayClass309_0::.ctor`) com a sequência característica:
`Encoding.GetBytes` (BLX via `[r0,#0x158]`) para os primeiros campos string
do `this` (`[r5,#0x38]`), seguida de `GetBytes` de um sub-objeto em
`[r5,#0x40]` com campos int em +0xc/+0x10/+0x14/+0x18, shorts em
+0x1c..+0x24 e int em +0x28; o `Deserialize` correspondente usa
`ToInt32`/`ToInt16` nas proximidades de 0x10340b8–0x10341e0 com stores
espelhadas (+0x1c..+0x24). A extração campo-a-campo (com o empacotamento
de sbytes do stub) continua aberta; nenhum corpo de serialização foi
escrito ainda para não introduzir drift.

Atualização: `tools/extract_serialize.py` gera a sequência completa até
0x10343ec (31 sítios). Os 5 primeiros `Encoding.GetBytes` mapeiam para os
5 campos string do Club (`this+0xc/0x18/0x28/0x2c/0x30`), seguidos de um
`BitConverter.GetBytes` em `this+0x38`. O sub-objeto em `[this+0x40]`
casa campo a campo com `SeasonStats` (ints em +0xc/+0x10 = attendances,
floats +0x14/+0x18 = xG/xGAgainst, ushorts +0x1c..+0x24 = shots/passes/
crosses, float +0x28 = possession), o que calibra o layout: campos
empacotados sem padding além do alinhamento natural do tipo.

Os dois únicos chamadores de 0x10324b4 ficam no cluster do DataManager
(0xf18d28 e 0xf19478, rótulos não confiáveis): ambos fazem
`List.get_Item` (0x240a4c8) sobre uma lista do `this`, serializam o item
e acumulam os bytes (`AddRange` em 0xf19498; `mla` de offset em
0xf18d44). No call site 0xf19478 a lista vem de `[r4,#0x1c]`, o loop
incrementa o índice e concatena o nome do arquivo ao final — padrão do
`Save*ListBinary` do DataManager. A dona é `Club.Serialize`: são
exatamente 5 strings (Staff tem só `_name`/`_contractStart`), o layout
fecha campo a campo com o stub (auto-props primeiro no metadata:
`_clubID`@+0x8, `_clubName`@+0xc, `_countryID`@+0x10, `_tier/_lastTier`
@+0x14/+0x15, `_ground`@+0x18, 11 sbytes em +0x1c..+0x26,
`_color1/2/3`@+0x28/+0x2c/+0x30, `_countryNS`@+0x34, `_fanbase`@+0x38,
ranks@+0x3c..+0x3e, `_seasonStats`@+0x40, `_financeController`@+0x44),
e os sítios de `GetBytes` após 0x10339d8 (stores em `[sl,#off]`) já
pertencem ao `Deserialize` seguinte, não a este corpo.

### FinanceController.Serialize (cabeça mapeada, corpo não escrito)

O corpo em 0xf39598 (rótulo confere pelo call site em Club.Serialize)
começa com `List<byte>` + primeiro campo byte em `[this+0xc]`
(`ldrb` + `List.Add` inline), 5 ints via `GetBytes(int)`
(+0x10..+0x20), 2 floats (+0x24/+0x28), uma sequência longa de ints
(+0x2c..+0x130), um `GetBytes(bool)` em +0x13c e loops de array
(elementos via `[arr + i*4 + 0x10]`). O mapeamento nome↔offset não
fecha com a ordem de declaração do stub (backing fields de
auto-props parecem vir primeiro no metadata, como no Club), então o
corpo ainda não foi escrito para não introduzir drift. O
`Deserialize` espelhado começa com o byte em +0xc e stores
`[sl,#off]` na mesma ordem.

### Player.Serialize/Deserialize (extração parcial, #5)

O corpo em 0x106b3e8 (rótulo confere) serializa nesta ordem inicial:
`_pID` (Int16), `_playerName` (len Int16 + UTF-8), `_dob` via
`GetDobIndex()` como Int32, `_countryID` (Int16), `_clubID` (Int16),
`_contractEnd` (Int16), `_position` (Int32), datas via
`DateTime.ToOADate`→Int32, e então floats/atributos. O `Deserialize`
em 0x106c8b4 espelha com stores diretos (`_pID`@+0x8, nome@+0xc,
`SetDateOfBirth(double)` a partir do índice, `_countryID`@+0x10,
`_clubID`@+0x14, `_position` via setter, `FromOADate` para a data de
contrato, `_contractEnd`@+0x14...), seguido dos SeasonStats via
`PlayerSeasonStats.Deserialize` (0x1083ebc),
`PlayerSeasonStatsHistorical.Deserialize` (0x10842c4) e
`PlayerCareerStats.Deserialize` (0x108464c), cada um com `new`+ctor
explícito. A extração completa dos ~85 call sites está em
`/tmp/opencode/player-ser-full.txt` (não versionado); os corpos ainda
não foram escritos.

### Staff.Serialize (cabeça mapeada, corpo não escrito)

Sequência inicial decodificada (0x1084f54): `_staffID` Int16,
`_name` (len Int16 + UTF-8), `_dob` via `GetDobIndex()` Int32, byte de
posição/personality, `_clubID` Int16 (@+0x14), `_countryID` Int16
(@+0x18), `wage` Int32 (@+0x88), `preferredPlaystyle` via getter,
bytes de táticas, `_rating`, `_avatarID` Int32, `_contractStart`
string, `_contractEnd` Int16, `_wontRenew`/`_retiring` bool,
`_selection` byte, `_attribute1..5` floats, `StaffCareerStats.Serialize`,
`_dob` via `ToOADate`, e um bloco final de 3 shorts + 6 bytes
(`_lastMatchStats`?). O `Deserialize` (0x108614c) espelha com stores
por offset, mas a ordem de `_position`/`_countryID`/`wage` diverge
entre os dois lados na extração atual — o corpo não foi escrito até
fechar essa divergência.

### Player (layout calibrado pelos sítios do Serialize)

Âncoras de offset do corpo real: `_pID`@+0x8, `_playerName`@+0xc,
`_countryID`@+0x10 (serializado Int16), `_clubID`@+0x14, `_contractEnd`
@+0x16, `_morale`@+0x24, `_fitness`@+0x30, `_matchSharpness`@+0x34,
`_cumulativeGrowth`@+0x40, `_avatarID`@+0x44, `_listedValue`@+0x48,
`_overall`@+0x50, `_lastClubID`@+0x54, `_lastFitnessUpdate`@+0x5c,
`_totalMatchesPlayedForClub`@+0x78 e `_dob`@+0xa8 (confirmado pelo
`GetAge`). Isso fixa: enums de posição/status com storage maior que o
serializado (byte), consts fora do layout de instância, e a ordem de
escrita do Serialize (dob via `GetDobIndex()` no início, não a ordem
de declaração). Os corpos ainda não foram escritos.

### Player.Serialize (layout calibrado, corpo não escrito)

O layout do Player foi calibrado contra os loads do corpo de
serialização (0x106b3e8): `_pID` short@+0x8, `_playerName`@+0xc,
`_countryID`@+0x10 (serializado Int16), `_clubID`@+0x14,
`_contractEnd`@+0x16, `_position`/`_secondaryPosition` (enums,
serializados em byte), `_preferredPlaystyle`@+0x20, `_morale`@+0x24,
`_moraleChange`@+0x28, `_aggression`/`_baseLevel`@+0x2c/+0x2d,
`_fitness`@+0x30, `_matchSharpness`@+0x34 (float), 7 atributos byte em
+0x38..+0x3e, `_cumulativeGrowth`@+0x40, `_avatarID`@+0x44,
`_listedValue`@+0x48, `_transferState`@+0x4c, `_overall`@+0x50,
`_lastClubID`@+0x54, `_lastFitnessUpdate`@+0x5c,
`_totalMatchesPlayedForClub`@+0x78 e `_dob`@+0xa8 (âncora do
`GetAge`). `_dob` é serializado duas vezes no corpo extraído
(`GetDobIndex()` Int32 no início e `ToOADate`→Int32 no fim) — o par
ainda não foi escrito porque a cauda (bools/_activeRating/
_lastMatchStats) não fechou com os stores do `Deserialize`.

### Player.Serialize (layout calibrado, corpo não escrito)

O layout do Player foi calibrado contra os loads do corpo de
serialização (0x106b3e8): `_pID` short@+0x8, `_playerName`@+0xc,
`_countryID`@+0x10 (serializado Int16), `_clubID`@+0x14,
`_contractEnd`@+0x16, `_position`/`_secondaryPosition` (enums,
serializados em byte), `_preferredPlaystyle`@+0x20, `_morale`@+0x24,
`_moraleChange`@+0x28, `_aggression`/`_baseLevel`@+0x2c/+0x2d,
`_fitness`@+0x30, `_matchSharpness`@+0x34 (float), 7 atributos byte em
+0x38..+0x3e, `_cumulativeGrowth`@+0x40, `_avatarID`@+0x44,
`_listedValue`@+0x48, `_transferState`@+0x4c, `_overall`@+0x50,
`_lastClubID`@+0x54, `_lastFitnessUpdate`@+0x5c,
`_totalMatchesPlayedForClub`@+0x78 e `_dob`@+0xa8 (âncora do
`GetAge`). `_dob` é serializado duas vezes no corpo extraído
(`GetDobIndex()` Int32 no início e `ToOADate`→Int32 no fim) — o par
ainda não foi escrito porque a cauda (bools/_activeRating/
_lastMatchStats) não fechou com os stores do `Deserialize`.

### Player.Serialize (cauda mapeada)

Após os sub-serializes (SeasonStats/Historical/CareerStats), o corpo
escreve, nesta ordem: 3 shorts de `_matchRating` (array `short[]`,
elementos fixos em `[arr+0x10/+0x12/+0x14]`), `_personality`,
`_behaviour`, `_loanExpiryMonth` (bytes), `_totalMatchesPlayedForClub`
(Int16), `_dominantFoot`, `_shirtNumber`, `_weight`, `_height` (bytes),
`_lastClubMatchStartTime` (Int16, stub confirma `short`),
um byte de flags (bools empacotados) e `_dob` via `ToOADate`→Int32.
`_activeRating`, `_statModifier`, `_fitnessDecrement`,
`_lastActiveIndex/Pos/Role`, `_squadRef` e `_lastMatchStats` não têm
sítios de escrita próprios — derivados em runtime. O par
Serialize/Deserialize ainda não foi escrito: falta confirmar o
empacotamento dos bools e `_lastMatchStartTime` contra os stores do
`Deserialize`.

### Player (layout quase fechado)

Com enums de posição/status com storage Int32 (serializados em byte),
o layout calculado a partir do metadata acerta todas as âncoras
conhecidas exceto `_dob` (calculado +0xac vs. real +0xa8) e
`_totalMatchesPlayedForClub` (+0x78 confere). A diferença de 4 bytes
está entre `_totalMatchesPlayedForClub` e `_dob` (provavelmente
`_dominantFoot`/`_lastActivePos`/`_lastActiveRole` têm storage menor).
Os corpos de Serialize/Deserialize ainda não foram escritos.
