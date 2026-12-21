# Divergências reais (IL2CPP) vs port — FCM26

Cada item: regra real (origem: método/RVA) vs port atual (arquivo:linha).

1. **Idade usa a data corrente, não 1º de janeiro de 2026**
   - Real: `Player::GetAge` (0x0106e274) — `year(now) - year(dob)`, −1 se
     `now.DayOfYear < dob.DayOfYear`.
   - Port: `src/game.cpp:90` `playerAge` — ano fixo `seasonYear = 2026` e
     ajuste apenas por `birthMonth > 1`.

2. **Valor de mercado é relativo ao salário médio do clube**
   - Real: `Player::GetGenericPlayerValuation` (0x01075584) — escala final por
     `FinanceController::GetAverageWageForValuations()`; piso 5000 em
     `GetGenericMarketValuation` (0x01075f34).
   - Port: `src/market.cpp:135` `valuation` — fórmula absoluta
     `rating² * 25000 * ...`, piso 100.000, sem média salarial do clube.

3. **Posição "real" é recalculada por estatísticas por posição**
   - Real: `Player::GetBestPosition` (0x01078120) — score ponderado
     (`+0x38`…`+0x3e`, `+0x40`) com pesos 7.0 e faixas de desempate
     (`0xa`, `6`, `7`, `5`).
   - Port: `src/data.cpp:202` — usa apenas o byte `+18` do registro como
     posição única; não há stats por posição.

4. **Motor de partida tem "momentum" por diferença de gols**
   - Real: `MatchEngine::GoalScored` (0x00ee5f88) — variável de fluxo
     (`+0x38`) ajustada por faixas: diferença ≤4 → +2, ≤10 → +1, ≤15 → 0;
     além de limpar ratings em cache e ajustar agressividade.
   - Port: `src/match.cpp` — simulação probabilística sem essa variável de
     momentum.

5. **IA de transferências roda diariamente, com janelas explícitas**
   - Real: `TransferMarket::DailyUpdate` (0x0100ff44),
     `TransferWindowUpdate` (0x0100a09c),
     `GetSummerWindowStartDate/EndDate` (0x01008194/0x010081c8),
     `GetWinterWindowStartDate/EndDate` (0x0100825c/0x01008290).
   - Port: `src/market.cpp` — IA só compra na virada de temporada; sem
     janelas de verão/inverno modeladas.

6. **Rótulo deslocado de `QuickSimFixture`**
   - O getter em 0x00edc990 consulta a pausa (`IsPaused`). O oráculo
     desse endereço só verifica `[this+0xbc] > 0`.
   - A entrada da simulação rápida foi identificada em 0x00ed9f8c
     pelo chamador `ProcessMatches` em 0x00facf50.

7. **Nota desatualizada na documentação do port**
   - Real: idade vem de data de nascimento decodificada
     (`src/data.cpp:225`), não de hash.
   - Doc: `vault/30 - Port/Port - Pendências.md` ainda afirma "Idade é
     estimada pelo hash do nome".
