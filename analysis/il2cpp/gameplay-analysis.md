# FCM26 — Lógica real extraída do IL2CPP (metadata v31 + libil2cpp.so)

Fontes: `extracted/base-key/assets/bin/Data/Managed/Metadata/global-metadata.dat`
(v31, 14,2 MB) e `extracted/native-full/lib/armeabi-v7a/libil2cpp.so`
(ELF ARM32, 62 MB, NDK r27c). Ferramentas: `tools/il2cpp_metadata.py`
(parser), `tools/il2cpp_codemap.py` (nome→RVA), `tools/il2cpp_disasm.py`
(Capstone ARM32).

## 1. Metadata

| Tabela | Registros |
|---|---|
| Tipos | 14.538 |
| Métodos | 113.552 |
| Campos | 74.852 |
| Parâmetros | 123.917 |
| Literais de string | 20.472 (527 KB) |
| Imagens (assemblies) | 89 |

Dumps: `analysis/il2cpp/types.txt`, `methods.txt`, `fields.txt`,
`parameters.txt`, `strings.txt`, `method-rvas.tsv`.

## 2. Mapeamento nome → endereço

O mapeamento usa os módulos `Il2CppCodeGenModule` do ELF (localizados pelo
ponteiro `moduleName` → string `*.dll` em `.rodata`). Para
`Assembly-CSharp.dll` o módulo tem 17.876 ponteiros, exatamente o número de
métodos metadata da imagem. A ordem do array de ponteiros segue a ordem dos
tipos (e métodos dentro do tipo) na metadata, **não** o índice global do
método — o `method_start` de um tipo não é igual à soma cumulativa de métodos
dos tipos anteriores (ex.: `Club` tem `method_start` 4384 mas começa na
posição 4481 do array). O mapeamento em `method-rvas.tsv` já usa a ordem
correta e foi validado por desmontagem em múltiplos métodos independentes:

| Método | RVA | Evidência |
|---|---|---|
| `Player::get__pID` | 0x0106b120 | `ldrsh r0,[r0,#8]` (getter) |
| `Player::set__pID` | 0x0106b128 | `strh r1,[r0,#8]` (setter) |
| `Player::GetAge` | 0x0106e274 | chama `DateTime::get_DayOfYear`/`get_Year` |
| `MatchEngine::get__teamOnBall` | 0x00ed1490 | `ldr r0,[r0,#0xe4]` |
| `LeagueInfo::.ctor` | 0x0107de74 | `b System.Object::.ctor` |

113.549/113.552 métodos mapeados (3 sem módulo correspondente: `UnityEngine`,
`UnityEngine.TilemapModule`, `UnityEngine.GridModule`, `__Generated`).

## 3. Gameplay real (Capstone)

### 3.1 Idade — `Player::GetAge` (0x0106e274)

```
now   = DateTime.Now
dob   = campo do jogador (offset +0xa8, 8 bytes = DateTime)
idade = year(now) - year(dob)
if (now.DayOfYear < dob.DayOfYear) --idade
```

Não há clamp nem fallback: a idade é a diferença de anos entre a data atual e
a data de nascimento, ajustada em −1 quando o aniversário ainda não ocorreu
no ano corrente.

**Port** (`src/game.cpp:90` `playerAge`): usa ano fixo `seasonYear = 2026` e
subtrai 1 quando `birthMonth > 1` (aproximação de 1º de janeiro). A data de
nascimento já vem do `PlayerBinary.csd` (`src/data.cpp:225`), então a
diferença real é só a âncora de data (o jogo usa a data corrente do
dispositivo, não 1º de janeiro de 2026).

### 3.2 Posição — `Player::GetBestPosition` (0x01078120)

Calcula um score ponderado por posição a partir de bytes do objeto
(`+0x38`…`+0x3e`, `+0x40`) com pesos `7.0` e um divisor constante do literal
pool; escolhe a posição de maior score, com faixas de desempate (constantes
`0xa`, `6`, `7`, `5`) e um limite `0x4b` (75) para aplicar bônus. Ou seja: a
posição "real" é derivada de estatísticas por posição, não de um campo único.

**Port** (`src/data.cpp:202`): usa o byte `+18` do registro do jogador como
posição única e `coarsePosition()` para agrupar. O byte `+18` é a posição
principal; o jogo real recalcula a melhor posição a partir dos stats por
posição — o port não tem esses stats por posição.

### 3.3 Valor de mercado — `Player::GetGenericPlayerValuation` (0x01075584)

Fórmula observada (ARM):

1. Base = `(rating + potencial/2)` ou `(2*potencial + 4*rating)/6`
   dependendo da posição (`+0x58`) e do rating (`+0x50`).
2. Ajuste de idade: `1 + (31 - idade) * k1`, com piso `k2` (constantes do
   literal pool); para jogadores jovens usa `1 + (29 - idade) * k3`.
3. Multiplicador de "star player": `2.0` se `IsStarPlayer()` e `idade < 30`;
   senão `1 + (30 - idade) * k4` com teto.
4. Multiplicador por posição (switch em `+0x58`, 5 casos).
5. Escala pelo salário médio do clube:
   `FinanceController::GetAverageWageForValuations()` — o valor final é
   proporcional ao `(rating + potencial/2) * média_salarial_do_clube`.

`Player::GetGenericMarketValuation` (0x01075f34) usa as mesmas ideias com
faixas de idade `16`/`22` (0x10/0x16) e um piso de `0x1388` = 5000.

**Port** (`src/market.cpp:135` `valuation`): `rating² * 25000 * ageMultiplier
* potencial * posição * reputação_do_clube * contrato`, piso 100.000. Não usa
a média salarial do clube como escala — é a maior divergência estrutural: no
jogo real o valor é relativo ao mercado salarial do clube, não absoluto.

### 3.4 Motor de partida — `MatchEngine`

- `QuickSimFixture` (0x00edc990): trivial — retorna 1 se `[this+0xbc] > 0`.
  A simulação rápida não tem lógica própria aqui; o resultado vem do estado
  do jogo já preparado.
- `GoalScored` (0x00ee5f88): incrementa o placar (bytes em `+0x34`/`+0x35`),
  limpa ratings em cache do elenco (`MatchSquad::ClearCachedRatings`),
  ajusta a agressividade (`MatchSquad::GetAgressionTactic`) e move uma
  variável de "fluxo de partida" (`+0x38`) por faixas de diferença de gols:
  `≤4 → +2`, `≤10 → +1`, `≤15 → 0`. Ou seja, o jogo real modela "momentum"
  por diferença de placar.
- `MatchFrame`/`Update` (0x00ee2004/0x00ee1ef8) orquestram o loop; a lógica
  de chute/passe está em `Shoot` (0x00ee1490), `Cross` (0x00ee1364),
  `Corner` (0x00ee1228) etc.

**Port** (`src/match.cpp`): simulação probabilística por rodada sem a
variável de momentum por diferença de gols.

### 3.5 Liga/copas — `League` / `CupData` / `FixtureManager`

- `League::ReportMatchResult` (0x0158bc3c) e `League::HandlePromotionRelegation`
  (0x0158bd74) são acessores triviais (retornam bytes/campos); a lógica real
  de tabela está em `League::Sort` (0x0158bcac),
  `League::GetLeagueTable` (0x0158bcc8) e `League::SetClubRanks`
  (0x0158bcec).
- `FixtureManager::GenerateLeagueFixtures` (0x00f68728),
  `GenerateChampionsLeagueFixtures` (0x00f68638),
  `GenerateEuropaFixtures` (0x00f68668),
  `GenerateEuropaConferenceFixtures` (0x00f68698),
  `GenerateCopaLiberatoresFixtures` (0x00f68630) — o jogo tem as quatro
  competições continentais nomeadas, mais `WinnersCup` e `SuperCup`.
- `CupData` (tipo 256) tem 17 métodos incluindo `GoToExtraTime`,
  `RoundComplete`, `GetCupWinner`.

**Port** (`src/competition.cpp`, `src/continentalcups.cpp`): já modela
grupos + mata-mata, mas os nomes/quantidades de competições e a geração de
calendário (`FixtureManager::GetTargetDates`, `CheckForConsecutiveMatchDays`)
não foram comparados campo a campo.

### 3.6 IA de transferências — `TransferMarket`

129 métodos. Pontos-chave:

- `GetBidAmount` (0x0100e8bc) é trivial (compara um `short`); a lógica de
  valor de proposta está em `GetGenericBidAmount` (0x0100e8b4) e nos métodos
  adjacentes que usam `Player::GetAge` com limiar `22` (0x16) e rating
  `0x9f` (159? — provavelmente 0x9F é um teto de rating interno).
- `ProcessOffers` (0x0100e128), `UpdatePlayerBids` (0x0100d41c),
  `DailyUpdate` (0x0100ff44), `TransferWindowUpdate` (0x0100a09c),
  `OutOfTransferWindowUpdate` (0x0100dff8) — a IA roda diariamente, não só
  na virada de temporada.
- Janelas: `GetSummerWindowStartDate/EndDate`,
  `GetWinterWindowStartDate/EndDate`, `DaysIntoWindow`, `IsOpen`.

**Port** (`src/market.cpp`): a IA só compra na virada de temporada
(documentado em `vault/30 - Port/Port - Pendências.md`); o jogo real tem
atualização diária e janelas de verão/inverno explícitas.

## 4. Observações sobre o port

- A idade **não** é mais estimada por hash: `src/data.cpp:225` já decodifica
  a data de nascimento do `PlayerBinary.csd` e `src/game.cpp:90` calcula a
  idade a partir dela. A nota em `vault/30 - Port/Port - Pendências.md`
  ("Idade é estimada pelo hash do nome") está desatualizada.
- `hashName` ainda é usado para orçamento de clube fallback
  (`src/game.cpp:937`) e rating de jogadores gerados
  (`src/game.cpp:2031`), não para idade/posição.
