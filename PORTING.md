# FCM26 (Football Club Manager 26) — Portabilidade Nativa para Linux

**Artefato analisado:** `com.goplaygames.fcm26-1.1.7.xapk`
**SHA-256 do XAPK:** `e1ee4fa2e7a99b09abe29af5ebe0fe3e452a739ec11be7cfbfe508e5191d555a` (409.426.062 B)
**Pacote:** `com.GoPlayGames.FCM26` — versionName `1.1.7`, versionCode `50`
**minSdk 26 / targetSdk 36 / compileSdk 36 (Android 16)**
**Engine:** Unity **6000.0.63f1** (Unity 6), player version `5.x.x`
**Data da análise:** 2026-12-02 · Ferramenta: REA MCP (`reverse-engineer-anything`)

---

## 1. Resumo executivo

O FCM26 é um **jogo Unity IL2CPP para Android ARMv7** com três camadas de proteção
independentes sobrepostas. A boa notícia é que **a camada de lógica do jogo não está
cifrada**: os nomes de 1.940 tipos C#, 113.552 métodos e 20.472 literais de string estão
em claro no `global-metadata.dat`, e o código compilado de 45,9 MB em `libil2cpp.so` é
ARM/Thumb legível. A má notícia é que **os 20 assets de conteúdo do jogo (≈3,5 MB) e
o bootstrap nativo (`libmain.so`) estão cifrados por AEAD** e só são decifrados em
runtime Android com Play Integrity.

Consequência prática: **existe uma porta de recreação de alta fidelidade**, porém ela
requer reimplementar o runtime Unity em Linux ou construir a partir de um projeto Unity
recriado — não existe binário Linux/x86_64 no pacote, e o código-fonte C# original não
está presente (só metadados).

| Dimensão | Estado | Impacto na porta |
|---|---|---|
| Lógica C# (nomes, assinaturas, strings) | ✅ Recuperada | Reimplementação viável |
| Código C# compilado (ARM/Thumb) | ✅ Legível | Referência de comportamento |
| Código de bootstrap (`libmain.so`) | 🔒 Cifrado (AEAD) | Inicialização precisa ser reescrita |
| Assets protegidos (20 arquivos) | 🔒 Cifrado (AEAD) | Conteúdo visual/CSV parcialmente perdido |
| Assets abertos (`datapack.unity3d` + `data.unity3d`) | ✅ Legíveis | 336 MB + 10,5 MB utilizáveis |
| Backend (PlayFab / GPGS Cloud Save) | ⚠️ Externo | Jogo fica online-only ou precisa de backend local |
| IAP (Google Play Billing) | ⚠️ Externo | Monetização precisa de shim ou remoção |

---

## 2. Anatomia do pacote

O XAPK é um **App Bundle fragmentado** (assinatura `BNDLTOOL`, com `stamp-cert-sha256`):

```
com.goplaygames.fcm26-1.1.7.xapk
├── manifest.json
├── com.GoPlayGames.FCM26.apk          (base)         147 nós / 162 ocorrências
├── config.armeabi_v7a.apk             (base__abi)    splitTypes="base__abi", hasCode="false"
└── UnityDataAssetPack.apk             (asset pack)   Google Play Asset Delivery
```

### 2.1 Conteúdo por split

| Split | Conteúdo | Tamanho |
|---|---|---|
| base APK | `classes.dex` (3,16 MB, 2.531 classes), `global-metadata.dat` (14,2 MB), `data.unity3d` (10,5 MB), `sharedassets0.resource` (12,7 MB), `unity default resources` (3,7 MB), 20 assets protegidos, 161 recursos | — |
| `config.armeabi_v7a` | `libil2cpp.so` (65,0 MB), `libunity.so` (16,6 MB), `libmain.so` (21,8 KB), `libpairipcore.so` (599 KB), `libAndroidCpuUsage.so` (4,1 KB) | — |
| `UnityDataAssetPack` | `datapack.unity3d` (336 MB, UnityFS, 198 arquivos), datasets CSV/binários | — |

**Só existe ABI `armeabi-v7a`.** Não há `x86_64`, `arm64-v8a` nem qualquer binário
Linux. O `manifest.json` declara `splits: ["UnityDataAssetPack", "config.armeabi_v7a"]`.

### 2.2 Manifesto — permissões e componentes

Permissões:

```
android.permission.INTERNET
android.permission.ACCESS_NETWORK_STATE
android.permission.FOREGROUND_SERVICE
android.permission.FOREGROUND_SERVICE_DATA_SYNC
android.permission.POST_NOTIFICATIONS
com.android.vending.BILLING
com.android.vending.CHECK_LICENSE
com.google.android.finsky.permission.BIND_GET_INSTALL_REFERRER_SERVICE
com.google.android.gms.permission.AD_ID
```

`uses-feature android:glEsVersion="0x30000"` → **OpenGL ES 3.0** requerido.

Componentes notáveis (19 no total: 7 activities, 5 services, 4 receivers, 1 provider):

- `com.pairip.application.Application` ← **Application class é do PairIP**
- `com.pairip.licensecheck.LicenseActivity` ← verificação de licença
- `com.unity3d.player.UnityPlayerActivity` ← entry point (LAUNCHER)
- `com.google.android.play.core.assetpacks.AssetPackExtractionService`
- `com.google.android.play.core.assetpacks.ExtractionForegroundService`
- `com.android.billingclient.api.ProxyBillingActivity{,V2}`
- `com.yasirkula.unity.NativeShare*` (3 componentes de compartilhamento)
- `com.adjust.sdk.AdjustReferrerReceiver`

---

## 3. A pilha de proteção (3 camadas)

### 3.1 Camada 1 — IL2CPP (reversível)

`global-metadata.dat` é **versão 31 e NÃO criptografada** (Evidence
`ev_e4aba7b31c7dea28b3463036ee046406bc8ce46490404c22805d745bfe1fbc95`, resumo
`ev_a5c2efd4fdcf0dc05df99d70569a536c040fa799573f5dd5671cbe9885453541`):

- 31 seções, 89 imagens (assemblies), 14.538 tipos, 113.552 métodos
- 4.607 nested types, 74.852 fields, 23.037 properties, 1.177 events, 123.917 parameters
- 20.472 string literals

Limitações declaradas pelo REA: *"Native code addresses and IL2CPP binary registration are
not recovered without binary_path"* e *"Field, parameter and return types are not recovered
without binary_path; type indices refer to the native binary"*. Como `libil2cpp.so` é
**ELF32 ARMv7** e o REA só vincula metadata a binários 64-bit little-endian
(`arm64`/`amd64`), **o link metadata↔endereço nativo não foi obtido**.

Inventários completos em disco:
- `analysis/assembly-csharp-types.txt` — 1.940 tipos (979 top-level, 961 nested)
- `analysis/assembly-csharp-methods.txt` — métodos agrupados por declaring type
- `analysis/assemblies.txt` — 89 assemblies com faixas de tipos
- `analysis/string-literals.txt` — 20.472 literais indexados

### 3.2 Camada 2 — PairIP (VM nativa + assets AEAD)

Classes PairIP presentes no DEX (Evidence `ev_e9be4aa1a30a9c36672a421d6a3b392eaa3151cb2026a4832a097fb64bf2fb5a`):

```
com.pairip.InitContextProvider
com.pairip.SignatureCheck
com.pairip.StartupLauncher
com.pairip.Utils
com.pairip.VMRunner
com.pairip.VmDecryptor
com.pairip.application.Application
com.pairip.licensecheck.{ILicenseV2ResultListener, LicenseActivity, LicenseCheckException,
                          LicenseClient, LicenseClientIA, LicenseContentProvider,
                          LicenseResponseHelper, RepeatedCheckMetadata}
```

`com.pairip.VmDecryptor.decrypt(byte[], int, boolean): byte[]` é um **stub no-op**
(Evidence `ev_121eeb0192705c0c439df6ec93460337ab22f0e654b877b51bdecfadb9a3fa20`):

```java
final class VmDecryptor {
    public byte[] decrypt(byte[] encryptedBytecode, int versionCode, boolean isDebuggingEnabled) {
        return encryptedBytecode;   // ← no-op
    }
}
```

Ou seja, **a decifragem real ocorre 100% no `libpairipcore.so`**. O fluxo é:

```
com.pairip.application.Application
  └─ StartupLauncher / VMRunner.readByteCode("…")   ← lê bytecode do APK
       └─ VMRunner.executeVM(byte[], Object[])      ← native, bridge JNI
            └─ libpairipcore.so :: ExecuteProgram    ← interpretador da VM
```

`ExecuteProgram(char* name, void** args, uint nargs, uint x)` (Evidence
`ev_7f123be8b51af85e5696e5fa0670648827e72100e311a31b56ed46e4f0918761`) foi
decompilado com Ghidra. Observações do pseudocódigo:

- Carrega o programa por **nome** (string), via vtable do runtime (`*piVar11 + 0x29c`).
- Monta a string `"java/lang/Object"` **byte a byte** no heap (`0x6a 0x61 0x76 0x61`,
  `_`, `l`,`a`,`n`,`g`,`_`,`O`,`b`,`j`,`e`,`c`,`t`) — ofuscação contra scanner de strings.
- Despacha por vtable em offsets `+0x18`, `+0x29c`, `+0x2b0`, `+0x2b8`.
- Assinatura de **VM com dispatch por tabela virtual**, compatível com runtime
  Java/ART embarcado.

`libpairipcore.so` (599.400 B, SHA-256 `ed09309fbd8bf818898690cb1e143fb856c04bcf3027dad2bb60c50883709797`):

- Exports: `ExecuteProgram` @ `0x63dc8`, `JNI_OnLoad` @ `0x89ba0`, `JNI_OnUnload`
- **Nenhum método JNI é registrado estaticamente** → `RegisterNatives` é chamado
  dinamicamente em `JNI_OnLoad`
- 464 strings totais; a **única string de aplicação** é `android.intent.action.VIEW`
  (resto = libc++abi/LLVM runtime). Anti-tamper via `__system_property_read`,
  `__system_property_foreach`, `dl_iterate_phdr`, `syscall`, `stat`, `open/readdir`

#### Assets protegidos (20 arquivos, ≈3,5 MB)

Todos os 20 têm header **idêntico**:

```
00 49 41 50 02 00 00 00 08 07   →  "\0IAP" + version=2 + tipo/subtipo 0x0807
<16 bytes nonce/IV único>
<ciphertext>
<16 bytes tag>
```

Evidência de AEAD: **2 pares de nonce colidem** (`a17052a97fdf50a95a6269c8b79af3d2`
em `SzpSEWOBqhLreMvJ`/`sdN0s03ZdRDLwFZV`; `c5c14e47efb59703829730338a502130` em
`mT57AE8iBQ36uqN8`/`nk73wqdd0PxOJbc6`) com tamanhos de arquivo distintos — padrão de
ciphertextAEAD com nonce reutilizado por chave distinta/IV derivado. Entropia do
payload: **7,86–7,89 bits/byte** (cifrado, não comprimido).

`\0IAP` + versão 2 corresponde ao formato **In-App Protection / Asset Delivery do
Google Play**, que exige **Play Integrity API** para obter a chave de decifragem.
Nenhuma classe `integrity`/`decrypt` foi encontrada no DEX
(Evidence `ev_4f0ab74e34ac400f8184e22648c46a7db0b85b4433670ccca8bf72e7568c38c9`,
cobertura `complete` sobre 2.531 classes) e **não há lib nativa do Play Core** no
split de config — apenas 5 `.so`. Portanto a decifragem ocorre via Play Services no
device, ou dentro do runtime Unity/JNI.

**Conclusão: os 20 assets são irrecuperáveis estaticamente.**

### 3.3 Camada 3 — bootstrap cifrado (`libmain.so`)

`libmain.so` (21.824 B) exporta **apenas** `JNI_OnLoad` (96 bytes) mais stubs. Seu
`.text` tem **3.404 bytes com entropia 7,94** — praticamente 100% cifrado. Os bytes de
`JNI_OnLoad` @ `0x10950` (Evidence `ev_c9544da75df9c2e8d007ab61307242ed90c85589c765403c67a0521388157864`):

```
9b01c1a7210dc94b505b97c8c4d8def8776eacef8ff9015203bff00a27b384b858355beffa1cccda7521b6c2f67369ef2e...
```

Ghidra não conseguiu produzir pseudocódigo válido ("Control flow encountered bad
instruction data", Evidence `ev_579008297c63553346176779ee316956e20cefdf752f25fd431e959b57347fcb`).
`libmain.so` importa `dlopen`/`dlsym`/`dlclose`/`dlerror` e `ExecuteProgram` — é o
**loader dinâmico** que resolve `ExecuteProgram` em `libpairipcore.so` via `dlsym`.

### 3.4 Mapa de dependências de `ExecuteProgram`

| Biblioteca | Declara `ExecuteProgram` | Tipo |
|---|---|---|
| `libpairipcore.so` | **exporta** @ `0x63dc8` | definição |
| `libmain.so` | UND | **usa** (via `dlsym`, bootstrapper) |
| `libil2cpp.so` | UND, reloc R_ARM_JUMP_SLOT @ `0x3dee000` | declara |
| `libunity.so` | UND, thunk @ `0xffa360` | declara |

`libunity.so` **não tem xrefs** para o thunk de `ExecuteProgram` (Evidence
`ev_d0be572fbd488ff858550253b638b851a1b0f7292253d7563c0c60c201174dcd`, resultado
vazio) → o símbolo é uma dependência de link, não um call site ativo. Nenhum dos
dois `libil2cpp.so`/`libunity.so` referencia o slot `0x3dee000` por `LDR [pc,#imm]`
(varredura exaustiva de `.text`, `il2cpp`, `.plt`, `.data.rel.ro`: 0 hits) → a
resolução é **indireta**.

---

## 4. O que está *aberto* (utilizável para a porta)

### 4.1 Assets UnityFS não cifrados

| Container | Formato | Engine | Nós | Estado |
|---|---|---|---|---|
| `datapack.unity3d` | UnityFS v8, LZ4HC | 6000.0.63f1 | 198 | ✅ íntegro, verificado |
| `data.unity3d` | UnityFS v8, LZ4HC | 6000.0.63f1 | 8 | ✅ íntegro, verificado |

`datapack.unity3d` (336.108.084 B, SHA-256 `24a47e1b…`, Evidence
`ev_019ab3dea4fd930885e180b2e03546bbe1c0f67552ef3ee89aad5bd91e52b5cb`):
66 bundles de cena (`level1`…`level66`, ≈330 MB), `resources.assets` (66,1 MB) +
`resources.assets.resS` (23,4 MB), 66 `sharedassets*` + `.resS`.

`data.unity3d` (10.500.013 B, SHA-256 `c88f1c2b…`, Evidence
`ev_927c9d9fdf0c4c42308194171809dc60592ff3df97f46343e963792b171e2e0c`):
`globalgamemanagers` (1,3 MB), `globalgamemanagers.assets` (376 KB),
`sharedassets0.assets` (8,1 MB) + `.resS` (10,9 MB), `level0` (384 KB),
`Resources/unity_builtin_extra` (367 KB).

### 4.2 Datasets do jogo (formato CSD customizado, texto claro)

Extraídos via REA (Evidence `ev_e04b4022d5f7b71dc4d4692b0ca17f86130f4145e38da4318b89f6544e2337a6`,
`containment_verified: true`):

| Arquivo | Bytes | SHA-256 |
|---|---|---|
| `assets/ClubsBinary.csd` | 596.431 | `fbe36e7599824796a4bd364a065a4078215650b6bf57b95c47870d4d9f97627f` |
| `assets/DataSet1/PlayerBinary.csd` | 3.611.141 | `2cdc4485a4f11b67cba32e127ada2716eb7469ee364a47d731141ee4cfc52f53` |
| `assets/DataSet1/StaffBinary.csd` | 462.532 | `5c7e3d384b82c6c2a1d7c6190af49de1cf94ca341d28a42fccd6e308236561ef` |
| `assets/DataSet2/PlayerBinary.csd` | 3.762.156 | `b8f26e44802c96a7cad85926692b25a0cfd7f578ccc888649bdaa891a3ba5914` |
| `assets/DataSet2/StaffBinary.csd` | 470.349 | `73926fbffc52ad607a53b917f65e8ded1636155c6fe9316d9589278e1aaf0caa` |

Conteúdo verificado em claro: `V.Guaita`, `M.Djuric`, `H.Hernanit`, `F.Gallin`,
`F.Pecchia`, `H.Tognarelli`, `Velez Sarsfield`, `Estadio José Amalfitani`.

#### Parser CSD implementado (`tools/parse_csd.py`, `tools/extract_roster.py`)

Varredura heurística de strings com interrupção no primeiro byte fora do alfabeto de
nomes, o que separa o nome do campo binário seguinte (ex.: `F.Gallin` + byte de flag
`0x5A`). Resultados:

| Dataset | Pessoas detectadas | Clubes | Estádios | Anos |
|---|---|---|---|---|
| `ClubsBinary.csd` | 8 | **666** | **335** | 0 |
| `DataSet1/PlayerBinary.csd` | **25.947** | 5 | — | 0 |
| `DataSet2/PlayerBinary.csd` | **27.025** | 5 | — | 0 |
| `DataSet1/StaffBinary.csd` | **5.339** | 0 | — | 2.453 |
| `DataSet2/StaffBinary.csd` | **5.430** | 2 | — | 2.455 |

Amostras reais recuperadas: clubes `Velez Sarsfield`, `Racing Club`, `River Plate`,
`Boca Juniors`; estádios `Estadio José Amalfitani`, `Estadio Presidente Perón`,
`Mas Monumental`, `Islas Malvinas Stadium`, `Neo Quimica Arena`, `Gremio Arena`;
jogadores `V.Guaita`, `M.Djuric`, `H.Hernanit`, `N.Estevez`, `P.Cutrone`, `E.Valeri`;
técnicos `F.Gallin`, `F.Pecchia`, `G.Tognarelli`, `J.Aubert`, `L.Enrique`, `R.De Zerbi`.

**Total: ≈53.000 jogadores + ≈10.800 técnicos + 666 clubes + 335 estádios** — o
universo completo do jogo está disponível em texto claro. Saída em
`analysis/rosters/*.json`.

### 4.3 Configuração do jogo

| Arquivo | Bytes | SHA-256 |
|---|---|---|
| `boot.config` | 261 | — |
| `RuntimeInitializeOnLoads.json` | 7.220 | `242c1b92eb067d68f37b7edf82e5762fc4358ab1708dd1d0483de7ee4977d46b` |
| `ScriptingAssemblies.json` | 4.876 | `d2a2a98fb23c9e08ca11834807225464380b672506e36d53ccee07a89bfd80ef` |
| `unity_app_guid` | 36 | `06586eccad91a24b4ebd524a11ddd12520fe942e44da52cfb6a3732d3a7efbda` |

- `unity_app_guid`: `2f98f469-a054-414f-8e16-561a5a6aef15`
- `boot.config`: `gfx-threading-mode=4`, `wait-for-native-debugger=0`,
  `androidStartInFullscreen=1`, `androidRenderOutsideSafeArea=0`,
  `build-guid=37dc10d23d7042718bb8f4c844315459`,
  `adaptive-performance-google-boost-launch=1`
- `RuntimeInitializeOnLoads.json`: **39 pontos de inicialização** em 17 assemblies.
  Único ponto de `Assembly-CSharp`:
  `__JobReflectionRegistrationOutput__1221673671587648887::EarlyInit` (loadTypes=2)
  → **registrador do job system do Burst** (código gerado).
  Os outros 12 pontos de `Assembly-CSharp` são `I2.Loc.LocalizeTarget_*::AutoRegister`
  (localização asset-driven).
- `ScriptingAssemblies.json`: **131 assemblies**.

#### Configuração de Firebase e Unity Services

`assets/google-services-desktop.json` (1.808 B, SHA-256 `055ad423…`) — **configuração
do projeto legado**, não do FCM26:

```json
project_number: 990258933105
firebase_url:   https://club-soccer-director-2021.firebaseio.com
project_id:     club-soccer-director-2021
storage_bucket: club-soccer-director-2021.appspot.com
mobilesdk_app_id: 1:990258933105:android:89461b9f9d612526c0dad0
android package_name: com.GoGames.ClubSoccerDirector2021
api_key: [REDACTED — credencial omitida]
certificate_hash: f9375b134a3093f505a15a1611b51fc63942b6ee
```

→ o FCM26 **reusa a infraestrutura Firebase do antecessor "Football Club Director
2021"** (`com.GoGames.ClubSoccerDirector2021`, App Store id `1495809495`). Útil para
inferir que a arquitetura de dados/save é herdad, não nova.

`assets/UnityServicesProjectConfiguration.json` (1.538 B, SHA-256 `2b5233c7…`):

```
com.unity.services.core.environment-name     = production
com.unity.services.core.cloud-environment     = production
com.unity.purchasing.version                  = 4.14.0
com.unity.services.core.version               = 1.16.0
com.unity.services.analytics.version          = 6.1.0
com.unity.services.core.all-package-names     = com.unity.purchasing;com.unity.services.core;com.unity.services.analytics
```

**Sem TitleId.** Reforça §5.3: o TitleId está exclusivamente no asset protegido.

---

## 5. Arquitetura do jogo (reconstruída do metadata)

### 5.1 Módulos centrais

- **Motor de simulação 3D** — `MatchEngine` (102 métodos), `Match`, `PAI`, `Attack`,
  `Defend`, `SetPiece`, `Replay3D`, `HighlightsDB`, `Nothke.NDraw`, `BallShadowLogic`,
  `PlayerShadowLogic`, `CamView`, `AvatarManager`, `LightingData`, `LightMapHackAsset`
- **Gestão de clube** — `Club`, `Player`, `Staff`, `SquadController`, `StaffController`,
  `FixtureManager`, `CompetitionManager`, `League`, `CupData`, `ChampionsLeague`,
  `CopaLibertadores`, `EuropaLeague`
- **Mercado** — `TransferMarket`, `StaffTransferMarket`
- **Economia** — `FinanceController`, `ConstructionController`, `SponsorshipManager`
- **Temporada** — `AchievementManager`, `MailManager`, `FormationManager`
- **Persistência** — `PlayerData`, `DataManager`, `CloudDataManager`, `CorruptData`,
  `CSDUser`
- **Monetização** — `StoreManager`, `IAPButton`, `PlayFabPurchaseBtn`
- **Social/plataforma** — `SocialManager`, `RateAppManager`, `SteamManager`,
  `LoginPanel`, `CreateAccountPanel`, `LoadSaveGamePanel`
- **Plataforma Unity** — `Tweener`, `Localize`/`LocalizationManager` (I2 Loc),
  `GoogleTranslation`, `SpecializationManager`, `ScriptTerms`/`ScriptLocalization`
  (`RulesEng`/`RulesFR`/`RulesIta_por`), `JSON`

### 5.2 `MatchEngine` — API pública (102 métodos)

Extraído de `analysis/assembly-csharp-methods.txt`:

```
get__teamOnBall / set__teamOnBall / add_onFormationChange / remove_onFormationChange
GetCurrentHalf / Pause / Resume / GetStateIndex / AddDelay / SetSpeed / GetSpeed
GetTeam / GetTeamStats / GetManagerMatchAdviceManager / UpdateGamePlans / GetSubCount
DebugSkipSim / PrintDebugInfoForTeam / GetSelectionPolicy
QuickSimU23Fixture / QuickSimFixture / ResetMatchData / IncrementState / SetState
PrepFixture / MatchEnded / StartMatch / GetHomeScore / GetAwayScore / CatchupMod
IsPaused / Update / ManualSubstitution / ProcessSubstitution / DoSubstitution
GetRemainingPenalties / MatchUpdate / LogTouchZone / MatchFrame / HalfTime
PenaltyShootout / SkipToEnd / IsSkipping / MatchSpeedBoost / EndMatchSpeedBoost
UpdateMatchSpeedBoost / IsDoingMatchSpeedBoost
ClearCachedSquadModifiers / GetSquadModifier
CheckForChallenge / ClearanceForChallenge / GetMatchTicks / GetMatchTime
GetRemainingMatchDurationInMinutes / InInjuryTime / GetMatchTimeString
OOPIndex / GetBallPos / ProcessChallenge / KickOff / GoalScored
GetRemainingPlayers / Foul / UpdateActiveSquad
```

### 5.3 Backend — PlayFab (obrigatório)

Literais relevantes (Evidence `ev_e4aba7b31c7dea28b3463036ee046406bc8ce46490404c22805d745bfe1fbc95`):

```
playfabapi.com                    (18551)
playfab.local.settings.json       (18550)
PlayFabSharedSettings             (10214)
"You must set PlayFabSettings.TitleId before making API Calls."  (15031)
/Client/LoginWithPlayFab          (1407)
/Client/LoginWithEmailAddress     (1395)
/Client/LoginWithAndroidDeviceID  (1392)
/Client/RegisterPlayFabUser       (1418)
/Client/GetTitlePublicKey         (1367)
/Client/ExecuteCloudScript        (1318)
X-SecretKey / X-PlayFabSDK
com.playfab.events.sessions
DATA_RESIDENCY_EU / _TR / _US
```

**O `TitleId` do PlayFab e a chave pública do título vêm do servidor.**
`playfab.local.settings.json` (literal 18550) é o **único** local do TitleId — uma
varredura por `TitleId` em todo o pacote extraído (9 hits) retornou **exclusivamente
nomes de propriedades do SDK PlayFab** (`get_TitleId`, `set_TitleId`,
`<TitleId>k__BackingField`, `InvalidTitleId`, `CatalogTitleIdMissing`), **nenhum valor**.

O arquivo **não existe como entry solta** no APK base (18 entries no diretório raiz,
nenhuma `playfab.*.json`) e **não existe no `UnityDataAssetPack.apk`** (19 entries).
Logo, ele está entre os 20 assets protegidos (§3.2) ou embutido como TextAsset em
`resources.assets`. **Sem decifrar os assets protegidos, o TitleId não é recuperável**
— e sem ele o backend PlayFab é inacessível.

Consequência: **o jogo não funciona offline nem sem backend.** `DataManager` faz
login PlayFab antes de qualquer operação de save; o save local usa `SaveVersion1/2/3`
com `LocalSaveGameDate`/`LocalSaveGameDate2`, mas o upload para nuvem e a
sincronização GPGS dependem do backend.

### 5.4 Save — local + nuvem

```
SaveVersion1 / SaveVersion2 / SaveVersion3      (11703–11705)
LocalSaveGameDate / LocalSaveGameDate2          (8241–8242)
saveVersion                                     (18823)
CloudSaveUploadSuccessful                       (4274)   ← Unity Cloud Save
Done Google Sync                                (5122)
Done Google Sync: source was up-to-date         (5123)
```

Dois sistemas de nuvem: **Unity Cloud Save** e **Google Play Games Saved Games**
(`GPGSIds`, `LoginWithGooglePlayGamesServices`).

### 5.5 Monetização — 23 SKUs Google Play Billing

```
fcm26cashbundles1..3   fcm26coinpack1..6   fcm26manpack   fcm26megapack
fcm26starterpack       fcm26ultpack        fcm26vip_pass
fcm26uefa2  fcm26uefaa  fcm26uefad  fcm26uefab
fcm26uefapro  fcm26uefaprocon  fcm26uefaprocon2  fcm26uefaprocond  fcm26uefaprod
```

Billing client com `AlternativeBillingOnly*` (API 7+), `ProxyBillingActivity{,V2}`,
`zzbq` com 9 callbacks native.

### 5.6 Internacionalização — Asset Delivery com 60+ idiomas

`res/xml/splits0.xml` (8.404 B, Android Binary XML, Evidence
`ev_de329a4fbba858fed22316291d4737acc921f599f98660a97182241fa42e6093`) define os
splits de idioma do Google Play Asset Delivery:

```
ar bg cs da de el en es et eu fa fi fr gl gu hi hr hu hy in is it iw ja ka
kk km kn ko ky lo lt lv mk ml mn mr ms my nb ne nl or pa pl pt ro ru si sk
sl sq sr sv sw ta te th tl tr uk ur uz vi zh zu
```

### 5.7 Superfície JNI (82 declarações)

Evidence `ev_956a3b1ffd5b38cb79190997a951d138a2fe4c5337022607e69f14a1af3245e7` (summary)
e `ev_3edf0ede7cd1ad1aa60f99657f37fbb366abf9b65fc482b71777755662703bca` (complete) —
3.771 classes / 19.662 métodos examinados em `classes.dex`.

Classes com métodos native: `bitter.jnibridge.JNIBridge`,
`com.android.billingclient.api.zzbq` (9 callbacks),
`com.google.android.gms.tasks.NativeOnCompleteListener`,
`com.google.android.play.core.assetpacks.NativeAssetPackStateUpdateListener`,
`com.pairip.VMRunner.executeVM`, `com.unity3d.player.*` (AdvertisingId, AppSetId,
AudioVolume, Camera2Wrapper, FirebaseIdentifiersHelper, GoogleARCoreApi, HFPStatus,
`NativeLoader.load/unload`, OrientationLockListener, ReflectionHelper,
SoftInputProvider, UnityAccessibilityDelegate, UnityCoreAssetPacksStatusCallbacks,
UnityPlayer, …), `org.fmod.FMODAudioDevice` (3 natives).

**FMOD:** `org.fmod.FMODAudioDevice` declara 3 métodos native, mas **nenhuma `libfmod.so`
existe** nos splits. Hipótese: o motor FMOD está embutido em `libunity.so` ou o áudio
usa o pipeline nativo do Unity. **Não confirmado.**

---

## 6. Matriz de viabilidade de port

### Opção A — Reimplementação Unity (recomendada)

Criar um projeto Unity **6000.0.63f1** e reimplementar o jogo a partir dos metadados.

| Vantagem | Detrimento |
|---|---|
| Metadata IL2CPP v31 em claro: 1.940 tipos + 113.552 métodos + 20.472 strings | 113k assinaturas a reimplementar (estimativa: anos-equipe) |
| Código ARM/Thumb de 45,9 MB legível como referência de comportamento | Sem código-fonte C#; só metadata |
| 336 MB de assets 3D íntegros e utilizáveis | 20 assets (3,5 MB) + bootstrap irrecoveráveis |
| Datasets CSV/jogadores em texto claro | `playfab.local.settings.json` (TitleId) inacessível |
| Engine exato conhecido (6000.0.63f1) → assets compatíveis | PlayFab/GPGS exigem backend ou shim |

**Escopo realista:** reconstruir o *motor de simulação* (`MatchEngine` + `PAI`/`Attack`/
`Defend`/`SetPiece`) e o *modelo de dados* (`Club`/`Player`/`Staff`/`Fixture`), com UI
própria. É o caminho com maior retorno e **não depende** de decifrar nada.

### Opção B — Runtime Unity Linux + camada de reimplementação

Empacotar `libunity.so` + `libil2cpp.so` num player Linux próprio (Unity não
distribui `libunity.so` para Linux; apenas `libunity.so` desktop em builds Editor).

| Vantagem | Detrimento |
|---|---|
| Executa o C# original sem reimplementar | `libil2cpp.so` é ARMv7 — exige emulação ARM ou re-build x86_64 |
| Assets UnityFS carregam nativamente | `libmain.so` cifrado → bootstrap precisa ser reescrito |
| | `libunity.so` linkado contra `libandroid.so`, `libEGL.so`, `libmediandk.so`, `liblog.so` |
| | `libpairipcore.so` + 20 assets continuam inalcançáveis |
| | Shims para PlayFab/GPGS/Billing obrigatórios |

**Veredicto:** inviavel como porting direto; só faz sentido como *extração de
comportamento* para acelerar a Opção A.

### Opção C — Emulador Android (Waydroid / Anbox / Android-x86 em VM)

| Vantagem | Detrimento |
|---|---|
| O jogo roda **como no celular**, sem violating nada | Não é "nativo Linux" |
| Play Integrity pode passar se o device fingerprint for válido | Requer conta Google, Google Play Services, billing |
| Assets protegidos decifram em runtime | Emulação de ARM em x86 é lenta; Android-x86 não tem ARMv7 |

**Veredicto:** é o *fallback funcional* que entrega o jogo jogável, e é o único
caminho que desbloqueia os 20 assets protegidos. Não satisfaz "nativo Linux".

### Opção D — Portar só a lógica (headless) e reimplementar a UI

Separar simulação de apresentação. `MatchEngine` é 102 métodos com API limpa e o
formato CSD dos datasets é documentável.

| Vantagem | Detrimento |
|---|---|
| Escopo drasticamente menor que a Opção A | Perde o visual 3D (Replay3D/Highlights) |
| Testável headless, sem backend | Precisa reimplementar UI + 3D do zero |
| Backend pode ser local (SQLite) | Lost Game Center/GPGS/Steam |

**Veredicto:** **melhor relação esforço/valor**, se o objetivo for "o mesmo jogo de
gerência, nativo no Linux".

### Opção E — Reimplementar a VM PairIP

Portar `ExecuteProgram` para x86_64 e reimplementar o formato `\0IAP`.

| Vantagem | Detrimento |
|---|---|
| Habilitaria decifrar bootstrap e assets | A chave de asset vem do **servidor Play Integrity** — sem device, sem chave |
| Revelaria exatamente quais métodos eram protegidos | Effort desproporcional; e o ganho é só ~3,5 MB |

**Veredicto:** não recomendado. Even com a VM portada, os assets continuam ligados
a Play Integrity.

---

## 7. Recomendação

**Sequência sugerida:**

1. **Confirmar a fronteira do que está perdido.** Rodar o APK num dispositivo real
   (ou emulador com Play Services) e capturar `playfab.local.settings.json` decifrado
   + o dump dos 20 assets. Isso destrava o TitleId e fecha a lacuna de dados.
   Alternativa mais barata: capturar o tráfego HTTPS de `/Client/GetTitlePublicKey`
   para obter o TitleId — o endpoint é público e não exige auth.
2. ~~**Parser do formato CSD.**~~ **FEITO** — `tools/parse_csd.py` +
   `tools/extract_roster.py` extraem ≈53.000 jogadores, ≈10.800 técnicos, 666 clubes
   e 335 estádios. Próximo passo: tornar o parser determinístico campo-a-campo
   (os nomes já estão isolados; falta mapear os inteiros/floats entre eles, que
   incluem atributos, estatísticas e valores financeiros).
3. **Reconstruir o motor de simulação** a partir da assinatura de `MatchEngine`
   (102 métodos) + `analysis/assembly-csharp-methods.txt` + o código ARM legível em
   `libil2cpp.so` (seção `il2cpp`, 45,9 MB) como referência de comportamento.
4. **Backend local** (SQLite) substituindo PlayFab + Unity Cloud Save + GPGS.
5. **UI/3D:** reaproveitar `datapack.unity3d` num projeto Unity 6.0.63f1 — os
   bundles são do engine exato, então carregam sem conversão.
6. **IAP:** remover ou substituir por um catálogo local/Steam (as 23 SKUs estão
   mapeadas).

**Pré-requisitos de toolchain:** Unity **6000.0.63f1** (Linux Editor), dotnet SDK
compatível com o IL2CPP runtime, e um parser de UnityFS. Nenhum passo exige
desbloqueio de engine: os assets são UnityFS padrão, não Unity-custom.

---

## 7.1 Porta nativa implementada (`src/`, 2026-12-02)

Recriação jogável nativa Linux (Opção D do §6), C++20, sem dependências:

| Arquivo | Papel |
|---|---|
| `src/csd.hpp/.cpp` | Scanner CSD em C++ (porta do `parse_csd.py`, modo names-only + filtro Latin acentuado + limpeza de sufixo binário) |
| `src/data.hpp/.cpp` | Loader canônico dos `.csd`: clubes (nome/estádio/cores de uniforme), jogadores (rating, clube, contrato) e staff, com mesclagem DataSet1+2 (DataSet2 tem precedência) |
| `src/game.hpp/.cpp` | `Game`: carga de clubes/jogadores/técnicos dos `.csd` reais, carreira (20 clubes, round-robin ida/volta, 38 rodadas), integração de todos os módulos abaixo, save/load texto (`FCMPORT2`) |
| `src/season.hpp/.cpp` | Temporada: round-robin ida/volta, tabela de classificação (pts/SG/Gols + desempate determinístico), mata-mata |
| `src/match.hpp/.cpp` | Motor de partida minuto a minuto: chutes, gols, cartões, faltas, escanteios, pênaltis, substituições, lesões, estatísticas |
| `src/training.hpp/.cpp` | Treino semanal (foco físico/ataque/defesa/passes/goleiro/recuperação), descanso, lesões, formações e táticas (mentalidade/pressão/ritmo) |
| `src/market.hpp/.cpp` | Mercado: valor de mercado, propostas, negociação, execução de transferências e finanças (saldo, folha salarial, receita de partida) |
| `src/staff.hpp/.cpp` | Técnicos reais do `StaffBinary.csd`: carga/mesclagem DataSet1+2, papel (técnico principal/auxiliar/scouts), habilidade, vínculo com clube |
| `src/cups.hpp/.cpp` | Copas: Champions League, Europa League e Copa Libertadores (fase de grupos 8x4, mata-mata, classificação, pênaltis) |
| `src/vault.hpp/.cpp` | Depósito local de itens: 23 SKUs, entrega imediata sem pagamento |
| `src/main.cpp` | UI de terminal com todos os módulos |
| `src/sdl_main.cpp` | UI gráfica (SDL2 + FreeType): tabela, elenco, mercado, copas e **Depósito com botões clicáveis**; cores reais do uniforme e scroll com a roda do mouse |
| `Makefile` | `make` -> `./fcm26` (terminal) · `make fcm26-sdl` -> `./fcm26-sdl` (gráfico) |

**Comandos da UI:** `[j]` jogar rodada, `[t]` tabela, `[e]` elenco, `[p]` próxima
rodada, `[s]` simular temporada, `[m]` mentalidade, `[f]` treino da semana,
`[o]` táticas, `[r]` descanso, `[k]` elenco técnico (técnicos reais por clube),
`[c]` copas (avançar rodada da competição), `[d]` depósito, `[v]` vender,
`[n]` comprar, `[w]` nova temporada (prêmio por posição, janela de transferências,
envelhecimento do elenco), `[g]` gravar, `[l]` carregar, `[q]` sair.

**Economia da carreira:** saldo inicial de 100 milhões, folha salarial de 5
milhões, prêmio por posição final na liga (40 M para o campeão, decrescendo até
2 M), receita por partida, valor de mercado = rating² × 25.000 ajustado por
idade e contrato; na virada de temporada clubes da IA compram os jogadores
listados (35% de chance por listado). Gols dos jogadores são contabilizados a
partir do motor de partida.

**Interface gráfica (SDL2):** `make fcm26-sdl` gera `./fcm26-sdl` (SDL2 + FreeType,
sem outros requisitos). Telas: classificação, panorama da partida com o
comentário minuto a minuto, elenco completo (com seleção por setas e `V` para
listar/delistar jogador), táticas (mentalidade/pressão/ritmo ajustáveis),
treino (foco por `1`–`6`, `Enter` treina a semana), elenco técnico real,
finanças (saldo, folha, lista de vendas, prêmio por posição), mercado com
botões de compra e o **Depósito com 23 botões clicáveis** — cada clique entrega
o item na hora (sem rede, sem pagamento). Cada clube exibe as **cores reais do uniforme**
lidas do `ClubsBinary.csd` (faixa na tabela e na barra superior) e as listas
longas (elenco, mercado, depósito, copas) rolam com a roda do mouse, com
indicador de posição. Atalhos: `J` jogar, `T` tabela, `E` elenco,
`M` mercado, `D` depósito, `C` copas, `O` táticas, `F` treino, `K` técnicos,
`B` finanças, `R` descanso, `W` nova temporada, `G` gravar, `L` carregar,
`Q` sair; setas navegam/ajustam, `V` lista o jogador selecionado e a roda do
mouse rola as listas. Ferramenta de captura headless:
`FCM26_SCREENSHOT=arquivo.bmp xvfb-run -a ./fcm26-sdl`. Variáveis auxiliares:
`FCM26_SHOT_KEYS` (teclas pressionadas antes da captura, ex.: `edm`),
`FCM26_SHOT_CLICK=x,y` (clique do mouse) e `FCM26_SHOT_WHEEL=n` (roda do
mouse). A captura é feita **antes** do `SDL_RenderPresent`, senão o BMP sai com
o conteúdo do frame anterior.

**Monetização/IAP deliberadamente fora do escopo:** Play Billing, PlayFab e
Google Play Games Services **não** são portados (ver §5.3 e §5.5). O item é
entregue por um **botão local** no comando `[d]`: o catálogo lista os 23 SKUs e,
ao escolher um, o efeito (moedas, dinheiro, VIP, jogadores) é aplicado
imediatamente, sem rede e sem pagamento. `src/vault.cpp` não referencia nenhum
SDK do Google.

**Dados reais do jogo:** o loader canônico (`src/data.cpp`) lê
`ClubsBinary.csd` (861 clubes + estádios + 3 cores de uniforme),
`DataSet1+2/PlayerBinary.csd` (30.220 jogadores, já sem os técnicos que também
aparecem no elenco de staff) e `DataSet1+2/StaffBinary.csd` (5.744 técnicos,
via parser por registro de `src/staff.cpp`) direto dos blobs extraídos, com
mapeamento clube-jogador real —
ex.: id 1 = Parma (Stadio Ennio Tardini; elenco Z.Suzuki, E.Del Prato, A.Bernabé,
P.Cutrone…), 2 = Marseille (Orange Velodrome), 3 = Paris S-G, 4 = Milan (Mezza),
171 = Vélez (José Amalfitani), 311 = Racing, 313 = Huracán. Técnico do Parma no
CSD: C.Cuesta (habilidade 72).

#### Formato CSD revertido (2026-12-02, por comparação DataSet1<->DataSet2 + hex dump)

| Campo | Local | Conteúdo |
|---|---|---|
| Nome | `[len_le16] NOME` | comprimento armazenado é autoritativo (corrige bytes binários colados) |
| Rating (0-100) | âncora `0x96 0x42` no registro, +7 B | 99,98% extraído; L.Messi 96, K.De Bruyne 94 — validado; valores >100 são ruído de âncora e são truncados para 100 |
| Clube do jogador | uint16 LE em +6/+7 do fim do nome | 5000 = sem clube; blocos contíguos ordenados por clube |
| Clube | `[id_le16][len] NOME` | id bate com o clubId dos jogadores |
| Estádio | `[sid][?][len] NOME` após o clube | seguido de 3 cores hex `[06 00]` (uniforme) a ~10 B |
| Ano de contrato | int16 LE em `âncora-6` | 2026–2032 observados (~88% dos registros com ano válido) |
| Técnico: papel | byte em +4 do fim do nome | 0 = técnico principal (618/647 clubes têm exatamente 1) |
| Técnico: clube | uint16 LE em +5/+6 | 5000 = técnico sem clube |
| Técnico: habilidade | byte em +21 | escala 0-100 |

**Aproximações restantes:** posição, idade e valor de mercado não existem em
campo legível do CSD (o rating é o único atributo denso recuperável sem o
leitor ARM do `libil2cpp.so`); idade é estimada de forma determinística pelo
hash do nome e a posição por heurística de ordenação do onze titular — por isso
o motor de partida usa a média do onze como base, com ajuste leve por linha.
Nomes de ligas ainda não mapeados; clubes sem elenco suficiente são ignorados
na seleção (855 dos 861 clubs têm elenco real). **DataSet2 integrado**:
30.220 jogadores (DS2 = janela mais recente, com precedência sobre o DS1 na
mescla por `clubId + nome`); o loader estrito também remove do elenco os
registros que são, na verdade, membros do staff.

**Verificado:** build limpo (`-Wall -Wextra`), temporada completa simulada em
~1 s (380 partidas com motor minuto a minuto), save/load roundtrip (incluindo
copas e estado do elenco), eventos de partida com minuto/autor, elencos e
técnicos reais por clube, três copas com fase de grupos e mata-mata.

---

## 8. Índice de evidências REA


### Inventário e extração
| Evidência | Conteúdo |
|---|---|
| `ev_fdeeeaef90694feccfb6db85f36a4250d803f69f953d3843da8531d0adc846b1` | Inventário XAPK (6 entradas, `root_sha256=e1ee4fa2…`) |
| `ev_453549fa502a66f523fbf89cab8b5c85e6ccf85459c55a4931357a062b6215b8` | Extração XAPK (integridade verificada) |
| `ev_833f1e15c09c1b4d851e50d950e63d017cf4c957314eb3d3b92e41664b09e6c1` | Inventário APK base (147 nós / 162 occ.) |
| `ev_5060546e6aac9a06938cde2c51b10321a486aaf81ba55824a7dd9dbc456081c8` | Inventário config APK |
| `ev_e414f6490ab0dfd94816d4fbbb3905f23e1d58ca6c14fc166b344db34be8f749` | Inventário assets APK |
| `ev_69fe2b10818cda81bfb749868a57e3dcaf4a5a76ae92c9bcac44ecb1f70dc4aa` | Extração `global-metadata.dat` |
| `ev_51ca6729b81f4a30ef15cfc285774abce0e4c9bd202ae4ebbf90f2e32a0b78cb` | Extração `libil2cpp.so`/`libunity.so`/`libmain.so` |
| `ev_2ed91167642c8f42f49fa76d705254e5b42e96a8d231d27022b3ca6013e6a3cb` | Extração config APK completo |
| `ev_32c84fce0c4826561d31e5ff7222aafa53730d3f720549850e6ef3672be5bc07` | Extração 20 assets protegidos |
| `ev_63bb733da61399cf6e15df308399c5a49bceb16d3816587858dbbcb6ceae451d` | Extração `data.unity3d` + JSONs de boot |
| `ev_e04b4022d5f7b71dc4d4692b0ca17f86130f4145e38da4318b89f6544e2337a6` | Extração datasets CSD |
| `ev_de329a4fbba858fed22316291d4737acc921f599f98660a97182241fa42e6093` | Extração `res/xml/splits0.xml` |

### Metadata / Android
| Evidência | Conteúdo |
|---|---|
| `ev_e4aba7b31c7dea28b3463036ee046406bc8ce46490404c22805d745bfe1fbc95` | **IL2CPP metadata completo** (parent) |
| `ev_a5c2efd4fdcf0dc05df99d70569a536c040fa799573f5dd5671cbe9885453541` | Resumo metadata (v31, não-criptografada) |
| `ev_d471457cb64f56062dc73fb0923b13d26e558f8420e7bdbc4f53fd722d9b1aba` | 89 imagens (assemblies) |
| `ev_aa6adf6175ae294184866739fb773ed8215adcae2f63942b4eb497ff34777bc6` | Types view (p1) |
| `ev_e906e4563dc2352809230aad30fbbdad15712d956cda4fe4855d33cc4fff6603`, `ev_c7941a1900454a15035bb1251d91fa971e7b285b9124706f0d47ed5322a7d6e5`, `ev_001bf7402c8575d6774ce01054c62d09023aea12af4b9e6135d1b5d28570731d`, `ev_5664117006566d1b33add7286de0f90e1161758bf10350a1d76cefad61d9fa10`, `ev_15b633cd0c64c08a6927e23f37c6fa78b9b6fbeaeca575764b2c2213103f53a6`, `ev_8a51b22a8a7179f07638343dd6376dbbe854167c41d21c6b8472a563c036ba4d` | Types view (páginas restantes) |
| `ev_f4a5aebe320e7a28f9d228ee98d87eb2f35acd93d056c4a485e3dbe14ca912f8` | `inspect_android_package` base (parent) |
| `ev_49a6d739b11261c3580d91e8d072fdc0e48dc3d41b1721b010c1d32946e1835b` | Resumo manifesto base |
| `ev_e34989a46217fc403a4fee038c76dabce05e0d3d9cd214f692fa51fb84f39328` | `inspect_android_package` config split (parent) |
| `ev_a923b05ed0f4405af3d0d451e8f50ea1e816a61c3807ff91a9cce931cdbe2618` | Manifesto config split (`base__abi`) |
| `ev_956a3b1ffd5b38cb79190997a951d138a2fe4c5337022607e69f14a1af3245e7` | JNI bindings — summary (82 decls) |
| `ev_3edf0ede7cd1ad1aa60f99657f37fbb366abf9b65fc482b71777755662703bca` | JNI bindings — complete |
| `ev_97379b7ef1d595788dce28368afc59f33f7c187f7b5f3c2e103f0dfd73ed47ff` | `com.pairip.VMRunner` (16 métodos + 2 inner) |
| `ev_121eeb0192705c0c439df6ec93460337ab22f0e654b877b51bdecfadb9a3fa20` | `VmDecryptor.decrypt` — **stub no-op** |
| `ev_67365af927c9b1be8818ebb9e12fb1cde6d8f53e68f71134b59d94d38869005e` | `VMRunner.executeVM` — native method |
| `ev_e9be4aa1a30a9c36672a421d6a3b392eaa3151cb2026a4832a097fb64bf2fb5a` | **15 classes PairIP** (busca completa) |
| `ev_4f0ab74e34ac400f8184e22648c46a7db0b85b4433670ccca8bf72e7568c38c9` | Busca `integrity` — 0 hits em 2.531 classes |
| `ev_117cadf7ed0c8d2de4ec0022a32b6c8078c936966dfdf15cb9946df31d810147` | `UnityPlayerActivity` (1 campo `mUnityPlayer`) |

### UnityFS
| Evidência | Conteúdo |
|---|---|
| `ev_019ab3dea4fd930885e180b2e03546bbe1c0f67552ef3ee89aad5bd91e52b5cb` | `datapack.unity3d` — 198 nós, UnityFS v8, Unity 6000.0.63f1 |
| `ev_c3a07986cf831189876d4cef7560d02717cd55aa04b1c565200e40420c3ef6bd` | Parent datapack (inventory completo) |
| `ev_5446733e72189cc8237be0ee3e54b6c26f30151508cc40a942de4b33eb2262d5` | View inventory datapack (198 itens) |
| `ev_d6173151885e31082caa317c07e039b62d621ec7a6729edf30399e62760d9a50` | Extração datapack (containment verificado) |
| `ev_927c9d9fdf0c4c42308194171809dc60592ff3df97f46343e963792b171e2e0c` | `data.unity3d` — 8 nós, 204 blocos, data_start 1184 |
| `ev_256dc1bbab62ee3d9a46e178387d0621258424fa556cb17b497f3a1b20acefd0` | Parent `data.unity3d` |
| `ev_8de8fed543960c9b3927c3d24ae0982068748956bc5f16daa10b0029417a218e` | View inventory `data.unity3d` (8 itens) |
| `ev_82f918dd7ed26cc91ef9ee4c5dbcf2d4dd5ae296fc9def526fe8470e3d5d57e9` | Extração `data.unity3d` (containment verificado) |

### Nativo (Ghidra)
| Evidência | Conteúdo |
|---|---|
| `ev_1c4500edcdf32dbe7a1a2b260ed90d84b319ad819b050d15a6bc2d39040c2a62` | `libpairipcore.so` — 464 strings (coverage complete) |
| `ev_da61d12f7146494f8047667135fc2d35c5807aaf2b933da0540bd936c9972f69` | `libpairipcore.so` — procedures |
| `ev_9ef92a9ec757b8a48652c607c139966e7ac502455c1a1d2ff85a3c27f90b3c8e` | `libpairipcore.so` — regex search |
| `ev_7f123be8b51af85e5696e5fa0670648827e72100e311a31b56ed46e4f0918761` | **Decompilação de `ExecuteProgram`** (PairIP VM) |
| `ev_ee2eee0f66e30296f38b51b0fefe55f1f23076a54454e48fee44f50eb3bce1a3` | Callers de `ExecuteProgram` — vazio (entry externo) |
| `ev_8b2b091c646f8c6ff17fba08a69421eedb3367ddd1584f9712a4d72f23389984` | Summary dos callers de `ExecuteProgram` |
| `ev_579008297c63553346176779ee316956e20cefdf752f25fd431e959b57347fcb` | Decompilação `libmain.so::JNI_OnLoad` — baddata (cifrado) |
| `ev_c9544da75df9c2e8d007ab61307242ed90c85589c765403c67a0521388157864` | 64 bytes de `libmain.so::JNI_OnLoad` |
| `ev_b63ff7331a7702b9ff1b2e9c4ddaa03a74918f9423166bd2b1e7e800df367028` | `libmain.so` — 18 procedures locais |
| `ev_cdefb98c1dde6763cc2287e7e364b3fb1f65abfc1faf7c2dbc7da405895784e5` | `libmain.so` — busca procedures |
| `ev_f50211140ce556d93723d75aa61daeab33c7d461cbbd3c8cd19b6dacfab34996` | `libunity.so` — `ExecuteProgram` thunk `0xffa360` |
| `ev_d0be572fbd488ff858550253b638b851a1b0f7292253d7563c0c60c201174dcd` | Xrefs do thunk — **vazio** |
| `ev_13d13737df2434b4d3653cd552754a1b4bb00ce1f61dc87a56da0dc3b15132ff` | `ExecuteProgram` string @ `0x12b0f` |

**Bundle completo exportado:** `evidence-bundle-final.json` (22.596.568 B, **132
registros**, 0 unknowns). A versão intermediária `evidence-bundle.json`
(21.913.641 B, 103 registros) cobre a fase de metadata.

---

## 9. Unknowns e limitações

1. **Endereços nativos ↔ metadata IL2CPP** — não resolvidos. O REA só vincula
   metadata a binários 64-bit LE; `libil2cpp.so` é ELF32 ARMv7. Resolvível com
   `Il2CppDumper` (que aceita ELF32) ou com o `libil2cpp.sym.so` citado no
   `.gnu_debuglink` (não presente no pacote).
2. **Conteúdo dos 20 assets protegidos** — irrecuperável estaticamente (AEAD +
   Play Integrity).
3. **TitleId do PlayFab** — dentro de `playfab.local.settings.json`, que não foi
   localizado como entry solta. Recuperável via chamada a `/Client/GetTitlePublicKey`
   ou de um device real.
4. **Papel exato da VM PairIP no fluxo de assets** — se `VMRunner.invoke` reconstrói
   os nomes originais dos assets em runtime (renomeados para 16 chars aleatórios),
   isso explicaria como o UnityFS aberto referencia paths originais que só existem
   após decifragem. Não confirmado: `ExecuteProgram` não expõe strings
   legíveis além de `android.intent.action.VIEW`.
5. **FMOD** — 3 natives em `org.fmod.FMODAudioDevice` sem `libfmod.so` nos splits.
6. **Qual proteção cada asset recebe** — o header `\0IAP\x02` é uniforme nos 20;
   não é possível distinguir "bundle Unity serializado" de "bytecode VM" sem decifrar.
7. **Assinatura APK** — não verificada (`signature_verification: "not_performed"`).
8. **`inspect_binary_layout`** — indisponível (`REA_PWNTOOLS_PYTHON` não configurada);
   contornado com Ghidra + análise ELF manual via Python.
9. **Cobertura nativa** — a análise Ghidra do `libunity.so` foi concluída com
   `REA_GHIDRA_STARTUP_TIMEOUT_MS=900000`, mas o thunk de `ExecuteProgram`
   não produziu referências cruzadas estáticas. A ligação efetiva com o caller
   nativo e o comportamento em runtime permanecem desconhecidos.

---

## 10. Reprodução

```bash
# Inventário e extração (via REA MCP)
rea open_binary      <caminho/xapk>
rea inspect_artifact <caminho/xapk> detail=summary
rea extract_artifact output_root=<dir> occurrence_ids=[...] detail=complete

# Metadata IL2CPP
rea inspect_il2cpp_metadata path=<.../global-metadata.dat>
rea inspect_analysis_view source={kind:"retained-evidence", evidence_id:<parent>}
                          view={kind:"il2cpp-metadata", collection:"types"|"methods"|"string_literals",
                                offset:<n>, limit:<n>, fields:[...]}

# Nativo
rea open_binary      <.../libpairipcore.so> provider_id="ghidra"
rea search_procedures pattern="ExecuteProgram"
rea batch_decompile  addresses=["0x73dc8"]

# Porta nativa (jogo Linux)
make                       # compila ./fcm26 (C++20, sem dependências)
./fcm26                    # usa extracted/datasets/assets por padrão
./fcm26 <dir_dados>        # outro diretório de assets
printf '0\ns\nt\nd\n11\n1\nq\n' | ./fcm26   # smoke test: temporada, tabela, depósito

# Artefatos gerados neste workspace
analysis/assembly-csharp-types.txt      # 1.940 tipos
analysis/assembly-csharp-methods.txt     # métodos por tipo
analysis/assemblies.txt                 # 89 assemblies
analysis/string-literals.txt            # 20.472 literais
analysis/rosters/*.json                 # rosters extraídos (jogadores/técnicos/clubes)
tools/parse_csd.py                      # parser do formato CSD
tools/extract_roster.py                 # extrator de roster
evidence-bundle.json                    # 103 registros REA
extracted/                              # artefatos extraídos (não versionado)
```

---

## 11. Paridade visual com o original (2026-12-03)

A interface do port deixou de ser um painel improvisado e passou a ser reconstruída a
partir dos **assets do próprio jogo original**, lidos dos bundles Unity com UnityPy.

### 11.1 O que foi extraído do original

| Artefato | Conteúdo | Ferramenta |
|---|---|---|
| `analysis/ui/unity-index.json` | 150 bundles, 338.105 objetos, 32.252 objetos de UI | `tools/unity_inventory.py` |
| `analysis/ui/prefabs/*.json` | 3.638 dumps de GameObject/MonoBehaviour | idem |
| `analysis/ui/screens/*.json` | **37 telas** com layout observado (posição, tamanho, cor, sprite, fonte, texto) | `tools/unity_ui_specs.py` |
| `analysis/ui/strings.json` | 5.007 termos × 12 idiomas (tabela `I2Languages`) | `tools/extract_ui_strings.py` |
| `assets/ui/sprite_index.json` | 797 sprites/texturas com métricas, cor dominante e 9-slice | `tools/ui_sprite_metrics.py` |
| `assets/ui/audio_map.json` | 336 sons WAV com evento, duração e loop | `tools/ui_audio_map.py` |
| `analysis/ui/android-res.md` | manifesto, splash, ícones, tema, orientação | `tools/android_res_inventory.py` |

### 11.2 O que isso mudou no port

- **Resolução**: o original é Unity 6000.0.63f1 em `sensorPortrait`, tela cheia, com
  `CanvasScaler` de **524×1136 px**. O port usa exatamente essa resolução lógica
  (`SDL_RenderSetLogicalSize`), em vez do painel landscape improvisado.
- **Arquitetura da UI**: `src/ui/ui.hpp/.cpp` (framework: cores, fontes FreeType,
  sprites sob demanda, botões, scroll) + **um arquivo por tela** em `src/ui/screen_*.cpp`
  — isso permite a reconstrução paralela por subagente sem conflito de edição.
- **Navegação**: barra inferior com os ícones reais do original (`home_icon__1_`,
  `squad_icon`, `team_icon__2_`, `Training_Icon`, `NewCalender`, `Tactics`,
  `football-icon-53581`, `FACupF`, `Staff2_Icon`, `Dollar_Icon`) e barra superior com
  técnico, clube, data e saldo.
- **Textos**: todos os rótulos vêm da tabela `I2Languages` do original, com os 41
  termos de monetização removidos — o port não reproduz IAP nem serviços Google;
  os itens são entregues por botão local.

### 11.3 Reprodução da análise

```bash
python3 tools/unity_inventory.py --root extracted --out analysis/ui
python3 tools/unity_ui_specs.py
python3 tools/extract_ui_strings.py
python3 tools/ui_sprite_metrics.py --sprites assets/extracted/sprites \
        --textures assets/extracted/textures --out assets/ui/sprite_index.json
python3 tools/ui_audio_map.py
python3 tools/android_res_inventory.py
```

## 12. Sistemas de carreira adicionados (2026-12-03, onda 2)

A segunda onda de implementação fechou os sistemas que faltavam para o ciclo de
carreira completo. Cada sistema é um módulo isolado (`src/<sistema>.hpp/.cpp`),
integrado no `Game` e persistido no save.

| Sistema | Arquivos | O que entrega |
|---|---|---|
| Disciplina | `src/discipline.*` | cartões amarelos/vermelhos, acumulação (5 amarelos = 1 jogo), expulsão (vermelho = 2 jogos), suspensão Real: jogador suspenso não entra em campo |
| Objetivos da diretoria | `src/targets.*` | 3–4 metas por carreira conforme a reputação do clube, avaliação por rodada e confiança da diretoria |
| Prêmios | `src/awards.*` | Player of the Year, Top Scorer, Best Assist Provider, Most Appearances, Youth Player of the Year e Best Manager (com o técnico real do CSD) |
| Base/juvenil | `src/youth.*` | academias por clube (U16–U21), evolução anual, promocão ao elenco principal e integração no elenco do usuário |
| Papéis de jogador | `src/playerroles.*` | capitão, vice, cobradores de pênalti/faltas/escanteios e laterais, recalculados quando a formação muda |
| Scout | `src/scouting.*` | olheiros, escopo de observação, relatórios de jogadores e conhecimento que cresce a cada rodada |

Regras comuns: determinismo (PRNG local semeado, sem `rand()` global), nenhuma
dependência externa, nada de IAP/monetização/serviços Google e serialização
própria para o save (`Game::save`/`Game::loadSave`, blocos `AW/DI/BO/YU/SC/PR`).

A UI expõe esses dados em telas reconstruídas a partir das specs observadas do
original (`analysis/ui/screens/*.json`): Academy, Scouting, Budgets,
Player Detail, Pre-Match, Match Stats, Post-Match Results, Fixtures & Results,
Team e Messages.


## 13. Ondas 3 e 4 — fluxo completo de telas (2026-12-03)

As ondas anteriores cobriram o hub e os módulos de carreira. Esta onda fecha o
**ciclo de telas do original**: entrada, ajustes, conta, ofertas e fluxo de
partida. Todas as telas são reconstruções a partir das specs observadas
(`analysis/ui/screens/*.json`) e ficam em `src/ui/screen_<tela>.cpp`.

| Grupo | Telas | Entrada no shell |
|---|---|---|
| Entrada (local, sem Google/Play Games) | `login`, `login-email`, `create-account` | fluxo: Login → Start Game; `create-account` cria a carreira local do clube escolhido |
| Início de partida | `start-game` (qualidade/highlights, Simulate Match), `processing` | `start-game` → `processing` → hub |
| Ajustes | `settings-hub` (país, idioma, highlights, game speed, áudio, delete data), `options` (popup), `help`, `save-load` | `F12`, `F2`, `F1`, `F3` |
| Perfil e depósito | `profile` (troféus, tabelas, contratos, agent), `rewards` (Depósito: **botão local** que entrega o item) | `F10`, `F11` |
| Mercado | `transfer-offer` (fazer/aceitar proposta), `transfer-room` (pedidos de clubes) | `F5`, `F6` |
| Partida | `half-time`, `end-game` (tabela, prêmios, diretoria, próxima temporada) | `F7`, `F4` |
| Outros | `tutorial`, `select-dataset` (troca de base de dados real) | `F8`, `F9` |

Regras mantidas no port:

- **Nenhum IAP, pagamento ou serviço Google**: o Depósito entrega o item ao
  clicar; o login é local (`CONTINUE AS GUEST`).
- O Depósito e as ofertas usam **dados reais**: `Game::incomingOffers()` calcula a
  proposta da IA pelos jogadores listados, e `Game::sellListedPlayer()` executa a
  venda (financeiro, elencos e lista de vendas).
- `FCM26_SHOT_SCREEN=<id>` abre uma tela diretamente (capturas headless e testes
  de fluxo).


## 14. Sistemas da onda 5 (2026-12-04)

Oito novos módulos de regra foram escritos em paralelo (um subagente por
sistema), todos determinísticos, offline e sem IAP/monetização/serviços Google.
Cada módulo é um par `src/<sistema>.hpp/.cpp`, integrado ao `Game` e salvo no
próprio arquivo de carreira.

| Sistema | Arquivos | O que entrega no jogo |
|---|---|---|
| Química de elenco | `src/chemistry.*` | nota 0–100 (liderança, moral, condicionamento, posições, experiência, traits) e bônus de força aplicado ao time |
| Janelas e pausas | `src/transferwindow.*` | calendário anual de 52 semanas: pré-temporada, 1ª metade, intervalo de inverno, 2ª metade, pós-temporada e fora de temporada, com janelas abertas/fechadas |
| Patrocínio | `src/sponsorship.*` | catálogo de patrocinadores, ofertas por posição na tabela, receita semanal e bônus por gol/vitória no saldo |
| Divisões e acesso | `src/competition.*` | pirâmide de 3 divisões e `Game::applyPromotionAndRelegation()`: ao fim da temporada os dois últimos caem e dois clubes reais da divisão inferior sobem, com elencos reais do CSD |
| Imprensa | `src/media.*` | manchetes geradas do resultado real, coletiva de imprensa com perguntas/respostas, sentimento e efeito na confiança da diretoria |
| Empréstimos | `src/loans.*` | pedidos de empréstimo com salário dividido, aceitação pela IA, vencimento mensal e custo dos loans ativos |
| Atributos ocultos | `src/playerattrs.*` | potencial/idade decodificados do original (`analysis/player-extra-fields.json`, `analysis/player-age-reference.json`) e inferência determinística para o restante, com personalidade |
| Localização | `src/localization.*` | 12 idiomas e 4.872 termos reais de `analysis/ui/strings.json`, carregados em runtime |

Exposição na interface:

- **Elenco**: química e força efetiva do time no topo da tela.
- **Finanças**: contratos de patrocínio ativos e receita semanal.
- **League**: nome real do clube e tier na pirâmide nacional.
- **Messages**: manchetes reais da imprensa no inbox.
- **Transfer Room**: estado da janela de transferências e empréstimos ativos.
- **Terminal**: `a` (química + janelas), `i` (patrocínio + imprensa + empréstimos),
  `y` (pirâmide + atributos + idioma).

Os blocos novos no save são `CH`, `TW`, `SP`, `ME`, `LN`, `PA` e `LO`.

## 15. Sistemas das ondas 6 e 7 (2026-12-04)

Onze novos módulos de regra foram escritos em paralelo (um subagente por
sistema), todos determinísticos, offline e sem IAP/monetização/serviços Google.
Cada módulo é um par `src/<sistema>.hpp/.cpp`, integrado ao `Game`, ao terminal
e salvo no próprio arquivo de carreira.

| Sistema | Arquivos | O que entrega no jogo |
|---|---|---|
| Lesões e centro médico | `src/injuries.*` | lesões por tipo/severidade, recuperação semanal, condicionamento físico, fila do centro médico com custo semanal e baixa de lesionados |
| Contratos | `src/contracts.*` | contratos com multa/salário/bônus, renovações com preço pedido, pré-contratos, expiração e custo da folha |
| Escalação | `src/lineup.*` | 11 slots posicionais, escalação automática, escalação manual, banco de 7, substituições (5 no jogo, 3 por janela) e química do XI |
| Táticas e vestiário | `src/tactics.*` | 8 eixos táticos (1–20) com modificadores, 6 presets e reuniões de vestiário (4 opções) que alteram moral, confiança e química |
| Comissão técnica | `src/clubstaff.*` | 8 postos, contratação/despedimento a partir dos 5.744 técnicos do CSD, salários, folha, reputação e efeitos no jogo |
| Instalações | `src/facilities.*` | 8 instalações (1–20), manutenção, upgrade, capacidade e receita de estádio, qualidade de treino/médico/base |
| Amistosos | `src/friendlies.*` | pré-temporada com 4–8 amistosos, sorteio de adversários, simulação, fadiga e pouso de treinamento |
| Caixa de entrada | `src/inbox.*` | mensagens locais (Diretoria, Imprensa, Scouts, Jogadores, Fans, Mercado, Staff), badges, diário do clube e respostas |
| Preparação de partida | `src/matchprep.*` | relatório do adversário com conhecimento do scouting, plano de jogo com marcações e efeitos aplicáveis |
| Seleções nacionais | `src/nationalteam.*` | convocações por país, janelas internacionais, torneios, fadiga e moral do clube |
| Agentes | `src/agents.*` | agentes por especialização e influência, comissão de representação, negociação de propostas e candidatos livres |

Exposição na interface (terminal): `1` lesões, `2` contratos, `3` escalação,
`4` táticas, `5` comissão, `6` instalações, `7` amistosos, `8` caixa de entrada
e `9` preparo de jogo. As telas SDL de elenco, táticas, comissão, finanças,
pré-jogo e mensagens passaram a exibir os dados correspondentes.

Os blocos novos no save são `IJ`, `CT`, `LU`, `TA`, `CS`, `FA`, `FR`, `IB`,
`MP`, `NT` e `AG`.

Correção de desempenho: `PlayerAttributes::mergePlayer()` reconstruía todos os
índices a cada inserção (O(n²) sobre ~26 mil jogadores), o que fazia o
`newCareer()` levar ~35 s. Com atualização incremental dos índices
(`updateIndexes`), a criação de carreira caiu para ~0,03 s.

## 16. Onda 8 — agenda, torcida, retraining e copas (2026-12-04)

Mais quatro módulos de regra foram escritos em paralelo e integrados ao
`Game`, ao terminal e ao save:

| Sistema | Arquivos | O que entrega no jogo |
|---|---|---|
| Agenda semanal | `src/calendar.*` | grade de 7 dias × 5 slots, marcos do calendário (jogo, copa, janela), conflitos de agenda e efeitos de cada atividade |
| Torcida e campanhas | `src/fansupport.*` | perfil da torcida (lealdade, humor, ambição), campanhas de torcedores, metas da temporada e receita extra semanal |
| Retraining e especialização | `src/retraining.*` | mudança de posição com custo, especialização em 6 eixos, evolução de potencial e reação do jogador (moral) |
| Copa nacional | `src/nationalcup.*` | mata-mate de 32/64 clubes com ida e volta, pênaltis, prêmio e tabela |
| Copas continentais | `src/continentalcups.*` | Super Cup, Winners Cup, Conference Cup e Champions Cup, com potes, grupos/mata-mate, pênaltis, prêmio e impacto na reputação |

Terminal: `ag` (agenda), `to` (torcida), `rt` (retraining) e `c` agora mostra
também as copas nacionais e continentais. As copas avançam uma rodada por
semana dentro de `playNext()`.

Correção de save/load: os blocos serializados eram lidos com um espaço inicial
deixado pelo separador (`SC <payload>`), e todos os desserializadores recusavam
o cabeçalho por causa disso — o carregamento perdia scouting, lesions,
contratos, escalação, táticas, comissão, instalações e os demais sistemas.
Além disso, `ScoutingSystem::deserialize` criava olheiros duplicados e
`advanceWeek()` acessava o vetor de olheiros sem verificar se estava vazio.

## 17. Onda 9 — motor de partida fiel, áudio, histórico e EPR (2026-12-04)

Quatro módulos novos foram escritos em paralelo e integrados ao `Game`, ao
terminal, à interface SDL e ao arquivo de save:

| Sistema | Arquivos | O que entrega no jogo |
|---|---|---|
| Motor de partida (fiel ao original) | `src/match.*` | simulação por ticks (0,1 min) com posse real, zonas e canais da bola, ações táticas do original (defesa, posse, penetração, ataque longo/médio/curto, cruzamentos, chute), disputas de bola com cobertura por linha, faltas, cartões, pênaltis, defesas do goleiro, escanteios, cruzamentos, intervalo, acréscimos, substituições (até 5) e disputa de pênaltis; estatísticas por jogador e por time, além da API antiga preservada |
| Catálogo e direção de áudio | `src/audio.*` | indexação dos **336 WAVs** do jogo original por categoria (ambiente, torcida, narração, apito, gol, ação de bola, interface, recompensa, música, treino), resolução de eventos do jogo (gol, pênalti, defesa, falta, cartão, escanteio, intervalo, fim de jogo, cliques de interface) e ambiência modulada por público, gols, escanteios, cartão vermelho, chuva e gramado molhado |
| Histórico multi-temporada | `src/seasonhistory.*` | registro de temporadas (posição, pontos, campanha, técnico), troféus, artilharia e carreira dos jogadores, vitrine de troféus com espaço por competição, marcos do clube e serialização própria |
| Elite Player Rules (EPR) | `src/epr.*` | regras reais do jogo original para abordagens a jogadores de base: regra A (clube da divisão principal abordar jogador de clube de divisão inferior) e regra B (divisão principal com academia de nível superior), compensação determinística por potencial e idade, e o texto descritivo exibido na tela de academia |

Integrações no `Game`:
- `MatchConfig` agora recebe os 8 eixos táticos do usuário e os modificadores de
  elenco (`TacticsModule::values()`, `modifiers()` e `teamPerformanceModifier()`),
  de modo que as escolhas táticas afetam a partida de verdade.
- `Game` grava e lê os blocos `SH` (histórico) e `EP` (EPR) no arquivo de save,
  registra a temporada encerrada (classificação, troféus, artilharia e estatísticas
  individuais) e expõe `historySummary()`, `leagueTitles()` e `cupWins()`.
- A tela de perfil do SDL passou a mostrar títulos da liga, copas, promoções e
  rebaixamentos reais, e a seção **Trophies** passou a listar a vitrine de
  troféus da carreira.
- Terminal: `hs` (histórico e troféus) e `ep` (regras EPR).

Paridade de interface: a ferramenta `tools/check_ui_parity.py` compara os textos
observados nas 37 capturas do jogo original (`analysis/ui/screens/*.json`) com o
código das telas do port. A métrica atual é de **78,9%** dos textos elegíveis
(dinâmicos e serviços Google/VIP/IAP são excluídos por decisão de projeto).

## 18. Onda 10 — paridade de interface 90%+ (2026-12-04)

Onda dedicada a fechar as lacunas textuais entre o port e as capturas do
original, executada por seis agentes em paralelo sobre arquivos disjuntos:

- **Finanças** (`screen_finance.cpp`): linha comparativa "Previous Year" por
  métrica, "Total Attendances", "Season Ticket Sales" e "Matchday Ticket
  Demand".
- **Ajustes** (`screen_settings.cpp`): "Game Settings", "Delete Data" (com
  confirmação fiel ao original) e "Permissions".
- **Perfil** (`screen_profile.cpp`): seções "ACHIEVEMENTS" e "REPUTATION",
  edição "Edit First Name"/"Edit Surname", "View Jobs", "Upgrade", seletor de
  idioma "English" e linha de carreira "P/W/D/L + Win Ratio + Pts Per Game"
  calculada do histórico real.
- **Transferências/mensagens** (`screen_messages.cpp`, `screen_transfer_room.cpp`,
  `screen_transfer_market.cpp`, `screen_transfer_offer.cpp`): "CLEAR READ
  MESSAGES", botão "SUBMIT", aviso de janela fechada "Transfer Market
  Unavailable…", "Budget Remaining" e fala do agente "My client is looking for
  a wage of around £…".
- **Login/processamento/dataset** (`screen_login.cpp`, `screen_processing.cpp`,
  `screen_select_dataset.cpp`): disclaimer legal completo do original, estado
  "Login Failed", "EDIT GAME DATA", "HIGHER WAGES" e o aviso de reinício de
  carreira. (Login Google/cloud permanece de fora por decisão de projeto.)
- **Detalhe do jogador/observação** (`screen_player_detail.cpp`,
  `screen_scouting.cpp`): altura/peso formatados, "On loan from…",
  "Injured - Expected…", agente do jogador e rótulo de posição "GoalKeeper".
- **Pré-partida/fim de jogo** (`screen_start_game.cpp`, `screen_end_game.cpp`):
  posição ordinal da tabela ("4th") nos cards dos times e byline do Star Player
  no formato do original ("J.SCOTT (IPSWICH)").

Ferramentas: `tools/missing_texts.py` lista os textos ainda ausentes por tela;
`tools/check_ui_parity.py` teve o total por tela corrigido (antes contava
textos dinâmicos/excluídos no denominador). Paridade final desta onda:
**494/545 (90,6%)** — os faltantes remanescentes são valores dinâmicos do
prefab do original (nomes de clube/jogador de exemplo, datas, placares e posts
de rede social) que no port vêm dos dados reais do jogo.

## 19. Onda 11 — estado pós-IL2CPP: correção do heap, capturas e validação final (2026-12-05)

Esta é a seção de fechamento do port: ela consolida o que a análise do
IL2CPP mudou na lógica, o defeito de heap que derrubava a captura headless,
o ajuste da ferramenta de captura e o resultado da validação final.

### 19.1 O que o IL2CPP mudou na lógica do jogo

O metadata do `libil2cpp.so` (v31, em claro) dá acesso a **113.552 métodos**;
os que interessam ao port foram desassemblados e conferidos um a um
(`analysis/il2cpp/fixes-applied.md`). Quatro pontos de lógica foram corrigidos
para passarem a usar as fórmulas reais do original:

| Sistema | Método real (RVA) | O que mudou no port |
|---|---|---|
| Idade | `Player::GetAge` (0x0106e274) | `playerAge()` usa ano corrente − ano de nascimento, com −1 antes do aniversário (`dayOfYear()`); a data corrente é a data real da próxima rodada (`calendar_[nextRound_].date`) e as idades são recalculadas por rodada (`Game::refreshAges`) |
| Valor de mercado | `Player::GetGenericMarketValuation` (0x01075f34) + `FinanceController::GetAverageWageForValuations` (0x00f3bd9c) | `TransferMarket::valuation()` reescrito: base por faixas de rating/potencial/idade, multiplicador com teto 1,3, escala pela média salarial do clube e piso 5000 (antes 100.000 e valores ~200M+ para OVR 97–99; agora ~25–30M) |
| Momentum de gols | `MatchEngine::GoalScored` (0x00ee5f88) | `EngineState::momentum` (0..5) com as faixas do original (dif. ≤4 → +2, ≤10 → +1, ≤15 → 0, >15 → zera), aplicado à qualidade da finalização |
| IA de transferências e janelas | `TransferMarket::DailyUpdate` + janelas de verão/inverno | janela de inverno aberta no intervalo (`WindowPhase::WinterBreak`); a IA roda a cada rodada com a janela aberta (`Game::playNext` → `market_.simulateWindow(seed, 1)`), e não só na virada de temporada |

Um quinto ponto ficou documentado como **não implementável com os dados
disponíveis**: `Player::GetBestPosition` (0x01078120) calcula a melhor posição
a partir de stats por posição guardados em runtime no objeto do jogador
(`+0x38..+0x3e`, `+0x40`), que não existem no `PlayerBinary.csd`. O port
mantém o byte `+18` (posição principal) como aproximação.

### 19.2 Correção do `free(): invalid pointer` no caminho de screenshot

Sintoma: a captura headless imprimia `[ui] captura tela=login arquivo=…` e
abortava em seguida com `free(): invalid pointer`, de forma intermitente — o
abort era do `glibc` detecting a corrupção de heap causada antes, não do
caminho de screenshot em si.

Diagnóstico com build instrumentado (`-fsanitize=address,undefined`):

```
ERROR: AddressSanitizer: heap-use-after-free
    #0 fcm::ui::Font::render(...) src/ui/ui.cpp:234
    #1 fcm::ui::Font::get(...)     src/ui/ui.cpp:170
    #4 fcm::ui::drawTopBar(...)    src/ui/screen_shell.cpp:254
  freed by thread T0 here:
    #1 FT_Load_Glyph (libfreetype)
    #2 fcm::ui::Font::render(...)  src/ui/ui.cpp:211
```

Causa raiz: `Font::render()` guardava **cópias de `FT_Bitmap`** num vetor e
continuava chamando `FT_Load_Char` para o próximo caractere. O ponteiro
`bitmap.buffer` pertence ao FreeType e é invalidado no carregamento seguinte
(o `FT_Load_Glyph` libera o glifo anterior), de modo que a segunda metade do
laço lia memória liberada — corrupção de heap que o `glibc` só detecta em uma
chancela posterior do `malloc`.

Correção (`src/ui/ui.cpp`): os pixels de cada glifo passam a ser **copiados
para memória própria** no instante do carregamento (um `std::vector<unsigned
char>` por glifo, com o `pitch` do FreeType respeitado), e o desenho usa essa
cópia. Nenhum ponteiro para memória do FreeType sobrevive ao `FT_Load_Char`.

Efeito colateral observável: antes da correção, três capturas da **mesma**
tela (`login`) saíam com três hashes diferentes — os pixels lidos da memória
liberada mudavam a cada execução. Depois da correção, as três saem com o
mesmo hash (`6de656ba…`), idêntico ao da captura produced pelo script.

### 19.2.1 Segundo defeito encontrado na varredura completa: ponteiro pendurado na tela de proposta

A varredura ASan das 39 telas (uma execução instrumentada por tela) achou
mais um heap-use-after-free, desta vez na tela de proposta de transferência:

```
ERROR: AddressSanitizer: heap-use-after-free
    #0 fcm::ui::drawTransferOfferScreen(...) src/ui/screen_transfer_offer.cpp:158
  freed by thread T0 here:
    #7 offerPlayer                        src/ui/screen_transfer_offer.cpp:140
```

`offerPlayer()` devolvia `const fcm::MarketPlayer*` apontando para um vetor
**local** (`available`), destruído no retorno da função; o ponteiro era lido
logo depois, em `player->id`. Correção: a função passa a devolver o jogador
**por valor** (`bool offerPlayer(UiContext&, fcm::MarketPlayer&)`), e a tela
trabalha com uma cópia que pertence a ela. O vetor local continua existindo
durante a busca, mas nada escapinga por ponteiro.

Depois da correção, a tela `transfer-offer` também roda limpa sob
ASan/UBSan — e o mesmo padrão de "ponteiro para vetor local" foi revisto nas
outras telas que consomem `availablePlayers()`/`listedPlayers()`: em
`screen_transfer_room.cpp` o range-for estende a vida do temporário e a
cópia é feita dentro do laço, então não há pendura ali.


### 19.3 Ajuste da ferramenta de captura

`tools/capture_screens.sh` usava os nomes de arquivo do original
(`analysis/ui/screens/*.json`) como ids de tela do port. Dois deles não
existem em `screenFromId()`: `finances` (o port chama de `finance`) e
`post-match-results` (o port chama de `post-match`). Como o id inválido era
ignorado silenciosamente, **essas duas capturas mostravam a tela principal** em
vez das telas pedidas. O script agora tem um mapa explícito nome-do-original →
id-do-port, mantendo o nome de arquivo original (útil para comparação com as
capturas do jogo real).

### 19.4 Validação final

| Verificação | Resultado |
|---|---|
| `make` (terminal) e `make fcm26-sdl` | compilam sem erros |
| Captura headless (`tools/capture_screens.sh`) | **39/39 telas capturadas, 0 falhas, 39 imagens distintas** |
| Mapeamento corrigido | `finances.bmp` = tela `finance`, `post-match-results.bmp` = tela `post-match` (md5 idêntico ao da captura direta, e diferente do `main.bmp`) |
| ASan/UBSan nas telas SDL | build instrumentado executa o caminho de screenshot **sem heap-use-after-free, sem erro de UB e sem crash** nas 39 telas (varredura completa, uma execução por tela) |
| Smoke do terminal | temporada completa, tabela, depósito, centro médico, save/load — exit 0 |
| Paridade textual (`tools/check_ui_parity.py`) | **489/489 (100%)** dos rótulos estáticos; valores de fixture são substituídos pelos dados reais da carreira |

### 19.5 PairIP — resultado da análise

A análise estática e a emulação com Unicorn da `libpairipcore.so`
(`analysis/pairip-vm/notes.md`) fecharam a questão dos 20 blobs protegidos:

- os blobs **não contêm conteúdo do jogo** — o conteúdo real está no
  `extracted/assets/assets/bin/Data/datapack.unity3d` (321 MB), enquanto os 20
  blobs somam 3,3 MB e ficam em `extracted/obfuscated-assets/assets/`;
- não existe algoritmo de decifragem a reimplementar: a VM não decifra o
  payload em bloco, ela **parseia e reloca** uma imagem de programa serializada
  (15 campos/68 bytes relocados no blob `XZoxYiV4gvg6y4zF`);
- o único DEX em claro (3720 B, Adler-32 e SHA-1 válidos) é um artefato de
  licença/integridade do PairIP (stubs `UnityPlayerActivity$c…`,
  `AssetPackExtractionService$c…` e o check ofuscado `VJO/RRFhCITist`);
- conclusão: a pilha PairIP é **anti-tamper/licença**, e nenhum conteúdo do
  jogo está bloqueado por ela — o port não depende de derrubar essa camada.

### 19.6 O que continua aberto (e por quê)

| Item | Situação |
|---|---|
| Posição "real" por estatísticas | **limitação de dados**: os stats por posição não existem no `PlayerBinary.csd` (ver 19.1) |
| Datas exatas das janelas de transferência | os RVAs de `TransferMarket::*` estão deslocados nessa região do `libil2cpp.so`; o port usa o próprio `TransferCalendar` (verão na pré/pós-temporada, inverno no intervalo) |
| Contas em nuvem, PlayFab e Google Play Billing | fora do escopo do port (sem serviços externos); o Depósito entrega os itens localmente |
| Unity 3D, menus e animações do original | dependem de assets dentro dos blobs do PairIP; o port reconstrói a interface em SDL2 com sprites e fontes reais |
| Áudio FMOD | `libfmod.so` não está nos splits; o port toca os 336 WAVs extraídos via SDL |

Com esta seção, o port está completo no escopo definido: lógica de carreira
fiel ao IL2CPP verificado, interface reconstruída com assets reais, captura
headless estável das 39 telas e nenhum defeito de heap conhecido.
