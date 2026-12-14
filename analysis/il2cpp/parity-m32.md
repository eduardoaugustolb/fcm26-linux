# Paridade M3.2 (#7) — inventário de rotinas e evidências

Cada rotina incorporada ao rebuild Unity 6 tem RVA documentado no corpo
C# (`tools/patches/bodies/`) e artefato de comparação versionado.
Verificação: `make check` (oráculo Unicorn ARMv7 quando o
`libil2cpp.so` está presente; testes são pulados sem `extracted/`).

## Incorporadas e verificadas

| Rotina | RVA | Corpo C# | Artefato de comparação |
| --- | --- | --- | --- |
| `Player.GetAge` | 0x0106e274 | `Player.GetAge.csbody` | `tools/test_player_age_reference.py` (datas de referência + borda bissexta) |
| `Player.GetBestPosition` | 0x01078120 | `Player.GetBestPosition.csbody` | `tools/test_bestposition_oracle.py` — oráculo bit-exato, 18 dirigidos + 120 aleatórios (raiz fixa) |
| `FinanceController.GetAverageWage` | 0x00f3bd50 | `FinanceController.GetAverageWage.csbody` | `tools/test_finance_wage_oracle.py` — oráculo bit-exato (cadeia sintética no heap, divisor zero, sinal) |
| `FinanceController.GetAverageWageForValuations` | 0x00f3bd9c | `FinanceController.GetAverageWageForValuations.csbody` | idem (teto 200000, NaN, saturação) |
| `MatchEngine.QuickSimFixture` (só binário) | 0x00edc990 | — (ver #18) | `tools/test_quicksim_oracle.py` — oráculo bit-exato do corpo de 6 instruções (`[this+0xbc] > 0`) |
| Tweener (polinomiais) | 0x013b68dc | `tools/patches/Tweener.cs` | `tools/test_tweener_oracle.py` (pré-existente) |
| Tweener (transcendentais) | cluster Circ/Expo/Sine | `tools/patches/Tweener.cs` | `tools/test_tweener_transcendental.py` (referência por desassembly) |
| `Player.Serialize/Deserialize` | 0x0106c8b4/0x0106b3e8 | corpos no pipeline | Parse EOF-exato dos `.csd` reais: 25999 (DataSet1) / 27083 (DataSet2) registros (evidência nos comentários da #7) |
| `Staff.Serialize/Deserialize` | cluster Staff | idem | Parse EOF-exato: 5361 / 5453 registros (idem) |
| `Club.Serialize/Deserialize` | 0x010324b4 | idem | Parse EOF-exato: 865 clubes (idem) |
| `FinanceController.Serialize/Deserialize` | 0x00f39598 | idem | Idem (clusters de serialização validados nos comentários da #7) |

Notas de campo (âncoras verificadas por getters/disassembly):

- Player: `_clubID` short @+0x14, `_position` @+0x18, `_baseLevel` @+0x2d,
  atributos byte @+0x38..+0x3e, `_cumulativeGrowth` @+0x40, `_overall`
  float @+0x50, `_dominantFoot` @+0x7c, `_dob` @+0xa8.
- FinanceController: `_parentClub` @+0x8, `_financialHealth` sbyte @+0xc,
  `_balance` @+0x10, `_wageBudget` @+0x14. O callee compartilhado
  @0xf98870 retorna `29 - health` via
  `_parentClub._squadController._parentClub._financeController._financialHealth`.

## Não incorporadas — sub-steps abertos (critério de bloqueio da #7)

- **[M3.2b #17] Mercado:** `GetGenericMarketValuation` (0x01075f34),
  `GetGenericPlayerValuation` (0x01075584) e `GetBestPositionFromStats`
  (0x010785c0). Faixas da valuation decodificadas por desassembly
  (literais 81/69/59/46/45, escala 10000000/1000000/50000, multiplicador
  0.05/0.15 com teto 1.3, piso 5000), mas a cauda exige `GetPotential`,
  a resolução de clube via estáticos do DataManager e o arredondamento
  final @0x013ce538; o oráculo direto é bloqueado pelas guardas de
  inicialização de tipos IL2CPP.
- **[M3.2c #18] Partida:** `GoalScored` (0x00ee5f88, placar @+0x34/+0x35,
  momentum @+0x38 com faixas <=4:+2, <=10:+1, <=15:0, clamp [0,5]) e o
  corpo C# de `QuickSimFixture` (nome do campo +0xbc sem âncora
  independente no cluster com rótulos deslocados).

## Comandos de verificação

```bash
make check
python3 -m unittest tools.test_bestposition_oracle tools.test_finance_wage_oracle tools.test_quicksim_oracle
bun test tools/rebuild.test.ts
```
