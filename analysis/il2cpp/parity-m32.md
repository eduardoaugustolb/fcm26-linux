# Paridade M3.2 (#7, #17, #18) — inventário de rotinas e evidências

Cada rotina incorporada ao rebuild Unity 6 tem RVA documentado no corpo
C# (`tools/patches/bodies/`) e artefato de comparação versionado.
Verificação: `make check` (oráculo Unicorn ARMv7 quando o
`libil2cpp.so` está presente; testes são pulados sem `extracted/`).

## Incorporadas e verificadas

| Rotina | RVA | Corpo C# | Artefato de comparação |
| --- | --- | --- | --- |
| `Player.GetAge` | 0x0106e274 | `Player.GetAge.csbody` | `tools/test_player_age_reference.py` |
| `Player.GetBestPosition` | 0x01078120 | `Player.GetBestPosition.csbody` | `tools/test_bestposition_oracle.py` — oráculo bit-exato (138 casos) |
| `Player.GetBestPositionFromStats` | 0x010785c0 | `Player.GetBestPositionFromStats.csbody` | `tools/test_bestfromstats_oracle.py` — oráculo bit-exato (115 casos) |
| `Player.GetPotential` | 0x0106d814 | `Player.GetPotential.csbody` | `tools/test_ratingposition_reference.py` (ramo GK + tabela) |
| `Player.GetRatingForPositionFromStats` | 0x0106d948 | idem | idem (coords canônicas; CAM usa zona CM no binário) |
| `Player.GetRatingForLocationFromStats` | 0x0107b628 | idem | `tools/test_ratinglocation_reference.py` (pesos por posição + cauda crossing) |
| `FormationManager.GetPosForPitchCoord` | 0x015acdb4 | `FormationManager.GetPosForPitchCoord.csbody` | `tools/test_getpos_reference.py` (grade 21×29) |
| `Player.GetRoundedOverallRating` | 0x01071184 | `Player.GetRoundedOverallRating.csbody` | `tools/test_isstar_reference.py` (floorf via GOT) |
| `Player.IsStarPlayer` | 0x01075acc | `Player.IsStarPlayer.csbody` | idem (>84 ou ≥ clube+5) |
| `Player.GetGenericMarketValuation` | 0x01075f34 | `Player.GetGenericMarketValuation.csbody` | `tools/test_marketvaluation_reference.py` (faixas + multiplicador) |
| `Player.GetGenericPlayerValuation` | 0x01075584 | `Player.GetGenericPlayerValuation.csbody` | `tools/test_genericvaluation_reference.py` (ramos por status + star) |
| `Club.GetClubRating` | 0x01035d7c | `Club.GetClubRating.csbody` | wrapper cache/memória (usado pelas valuations) |
| `Utils.RoundToShortFigure` | 0x013ce538 (+0x13ce414/0x13ce5b0) | `Utils.RoundToShortFigure.csbody` | `tools/test_roundtoshort_reference.py` (divisor por magnitude, banker) |
| `FinanceController.GetAverageWage` | 0x00f3bd50 | `FinanceController.GetAverageWage.csbody` | `tools/test_finance_wage_oracle.py` — oráculo bit-exato |
| `FinanceController.GetAverageWageForValuations` | 0x00f3bd9c | idem | idem (teto 200000, NaN, saturação) |
| `MatchEngine.IsPaused` | 0x00edc990 | `MatchEngine.IsPaused.csbody` (`_matchPaused > 0`) | `tools/test_quicksim_oracle.py` e [oráculo estático](../../docs/STATIC_RECOMP.md) |
| `MatchEngine.SwitchPossession` | 0x00ee5f88 | `MatchEngine.SwitchPossession.csbody` | `tools/test_switchpossession_reference.py` (momentum/tabela {1,1,1,2}/tiers) |
| `MatchEngine.GoalScored` | 0x00edabc8 | `MatchEngine.GoalScored.csbody` | `tools/test_goalscored_reference.py` (placar, assist, behind quirk) |
| Tweener (polinomiais/transcendentais) | 0x013b68dc | `tools/patches/Tweener.cs` | oráculo + referência (pré-existentes) |
| Serialize/Deserialize (Player/Staff/Club/Finance) | clusters | corpos no pipeline | Parse EOF-exato dos `.csd` reais (comentários da #7) |

Notas de campo (âncoras verificadas por getters/call sites):

- Player: `_clubID` short @+0x14, `_position` @+0x18, `_baseLevel` @+0x2d,
  atributos byte @+0x38..+0x3e, `_cumulativeGrowth` @+0x40, `_overall`
  float @+0x50, `_squadStatus` @+0x58, `_dominantFoot` @+0x7c,
  `_squadRef` @+0x9c, `_dob` @+0xa8, `_currentClub` @+0xb0.
- FinanceController: `_parentClub` @+0x8, `_financialHealth` sbyte @+0xc,
  `_balance` @+0x10, `_wageBudget` @+0x14; callee @0xf98870 = `29 - health`.
- MatchEngine (base MonoBehaviour +0x10): `_teams`@+0x24, `_lastPlayer`@+0x28,
  `_currentPlayer`@+0x2c, `_teamOnBall`@+0x30, `_ballLoc`@+0x34,
  `_activeCounter`@+0x38, placar @+0x3c/0x3d, eventos @+0x54..,
  `GoalScored_Event`@+0x7c, `_matchPaused`@+0xbc, `_activeFixture`@+0xd8.
- GameController: `_myClub` @+0x18 (via `Instance.GetMyClub()`).

## Desvios documentados (decodificado do binário, não “corrigido”)

- Faixa D da valuation de mercado: `min(5000, …)` (guarda `movlt`).
- `GoalScored`: ramo away da flag `playerClubWasBehind` invertido no binário.
- CAM avaliada na zona CM (`GetPosForPitchCoord(10,16) = CM`).
- Chamadas com resultado descartado omitidas com nota no corpo:
  helper @0xf90a28 (IsStarPlayer/GetGenericPlayerValuation), print de
  debug em SwitchPossession, log do caminho frio em GoalScored e os
  callees @0xee6248/@0xee685c (rótulos deslocados sem assinatura no stub).

## Comandos de verificação

```bash
make check
python3 -m unittest discover -s tools -p 'test_*.py'
bun test tools/rebuild.test.ts
```
