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

## 8. Como reconstruir um método novo (receita)

1. Ache o corpo por forma (§4): comece de um chamador ou de um alvo de
   `bl` conhecido; nunca do rótulo do codemap.
2. Calcule os offsets dos campos envolvidos a partir do stub.
3. Escreva o fragmento em `tools/patches/bodies/<Classe>.<Método>.csbody`
   (ou arquivo inteiro em `tools/patches/` se a classe for pequena).
4. Adicione stub sintético + asserções em `tools/rebuild.test.ts`.
5. Aplique no export de teste, compile em batchmode, rode o smoke.
6. Commit serial único, com o endereço/corpo de evidência na mensagem.
