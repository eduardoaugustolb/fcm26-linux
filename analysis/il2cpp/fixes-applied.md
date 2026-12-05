# Correções de lógica real aplicadas ao port (IL2CPP -> FCM26 Linux)

Data: 2026-12-05. Sem commit (working tree apenas).

## Fontes verificadas por desassembly

| Real | RVA | Verificado |
|---|---|---|
| `Player::GetAge` | 0x0106e274 | sim: `DateTime::get_DayOfYear` nos dois lados, `-1` quando `now.DayOfYear < dob.DayOfYear` |
| `Player::GetBestPosition` | 0x01078120 | sim: score ponderado (pesos 7.0), bytes `+0x38..+0x3e`, `+0x40`, limiar `0x4b` (75), desempates `0xa/6/7/5` |
| `MatchEngine::GoalScored` | 0x00ee5f88 | sim: `MatchSquad::ClearCachedRatings`, `GetAgressionTactic`, momentum em `+0x38` com faixas `<=4 -> +2`, `<=10 -> +1`, `<=15 -> 0`, clamp `[0,5]` |
| `Player::GetGenericMarketValuation` | 0x01075f34 | sim (parcial): faixas de base por rating/potencial/idade, multiplicador com teto `1.3`, piso `0x1388` (5000) |
| `FinanceController::GetAverageWageForValuations` | 0x00f3bd9c | sim: `folha / ((elenco + 20) * 52)`, teto `200000` |

### Ressalva sobre `method-rvas.tsv` (TransferMarket)

Os RVAs de `TransferMarket::*` em `analysis/il2cpp/method-rvas.tsv` estão **deslocados**
nessa região: `GetSummerWindowStartDate` (0x01008194) desassembla como predicado de
idade (`GetAge` + comparações `0x1c`/`0x1d`/`0x15`), e `GetGenericBidAmount`
(0x0100e8b4) desassembla como thunk de construtor. `Player::*` e `MatchEngine::*`
foram conferidos e estão corretos. Consequência: as datas exatas das janelas de
verão/inverno do original não foram recuperadas — o port usa o calendário de
rodadas já existente (`TransferCalendar`), com a janela de inverno aberta no
intervalo e a de verão na pré/pós-temporada.

## 1. Idade (`src/game.cpp`)

- `playerAge()` reescrito: `ano_corrente - ano_nascimento`, `-1` se o dia do ano
  corrente é anterior ao dia do ano do nascimento (igual ao original), com
  helper `dayOfYear()`.
- `Player` ganhou `birthYear/birthMonth/birthDay` (dados já vinham do
  `PlayerBinary.csd`, ver `src/data.cpp:225`).
- `Game::currentInGameDate()` usa a data real da próxima rodada do calendário
  da temporada (`calendar_[nextRound_].date`, rodada 1 = 2026-01-24, 7 dias
  entre rodadas).
- `Game::refreshAges()` recalcula as idades a cada rodada e na virada de
  temporada; o `++p.age` manual foi removido.

## 2. Valor de mercado (`src/market.cpp`)

`TransferMarket::valuation()` reescrito com a estrutura de
`GetGenericMarketValuation`:

- Base por faixas: idade < 22 usa `(rating + potencial)/2` com cortes em
  81/69/59; idade >= 22 usa o rating com cortes em 69/59.
- Multiplicador `1 + 0.05*((rating + 2*potencial)/3 - qualidade_do_clube) +
  0.15*(potencial se idade <= 30, 30 - idade se veterano)`, teto `1.3`.
- Escala final pela média salarial do clube
  (`GetAverageWageForValuations`: folha / (elenco + 20), teto 200000
  semanal => 10.400.000 anual), com fator limitado a `[0.25, 3.0]` e
  referência de calibracao `kReferenceAverageWage = 65000` (escala monetaria
  do port difere da do original).
- Piso de valor: **5000** (antes 100.000).

## 3. Posicao (`src/data.cpp`)

**Nao implementavel com os dados atuais**: `GetBestPosition` (0x01078120)
calcula score por posicao a partir de bytes do objeto `Player` em runtime
(`+0x38..+0x3e`, `+0x40`), que nao existem no `PlayerBinary.csd`. O port
mantem o byte `+18` (posicao principal) como aproximacao, agora documentada
como limitacao de dados (ver `vault/30 - Port/Port - Pendências.md`).

## 4. Momentum (`src/match.cpp`)

- `EngineState::momentum` (0..5), igual a variavel de fluxo `+0x38` do original.
- `goalScored()`: diferenca de gols `<= 4 -> +2`, `<= 10 -> +1`,
  `<= 15 -> mantem`, `> 15 -> zera`, clamp `[0, 5]`.
- O momentum entra na qualidade do chute (`+0.012` por ponto).

## 5. IA de transferencias e janelas

- `src/transferwindow.cpp`: janela de **inverno aberta** durante o intervalo
  (`WindowPhase::WinterBreak`); verao permanece na pre-/pos-temporada.
- `src/game.cpp`: `playNext()` agora roda `market_.simulateWindow(seed, 1)` a
  cada rodada enquanto a janela estiver aberta (atualizacao diaria do
  original, rodada no port) e aplica as negociacoes via
  `Game::applyMarketTransfers()`; `advanceToNextSeason()` usa o mesmo helper.
- `Game::refreshAges()` tambem roda a cada rodada.
