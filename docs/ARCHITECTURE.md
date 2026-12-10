# Arquitetura — Rebuild Unity 6 + Oráculo IL2CPP

A reconstrução separa o **projeto Unity local (`unity-project/`, não versionado)** das **ferramentas de análise, auditoria, oráculo e governança (versionadas no Git)**.

```text
XAPK local ──> AssetRipper ──> unity-project/ (cenas, prefabs, scripts C# locais)
                                      ▲
                                      │ valida fórmulas 1:1
libil2cpp.so + global-metadata.dat ──> Oráculo ARMv7 (Unicorn) + tools/il2cpp_*.py
```

## Camadas do repositório

- `tools/unity_audit.py`: audita `ProjectVersion.txt`, `EditorBuildSettings.asset`, `.cs.meta` GUIDs, cenas `.unity` (referências `m_Script` válidas vs ausentes), shaders e plugins.
- `tools/fix_scene_ref_cycles.py`: repara o ciclo de importação do AssetRipper reintegrando componentes extraídos (`LocalizeTarget`) que apontam para objetos de cena de volta para a cena que os possuía.
- `tools/il2cpp_metadata.py`, `tools/il2cpp_codemap.py`, `tools/il2cpp_disasm.py`: inspeção de `global-metadata.dat` v31 e mapeamento/desassembly ARMv7 de `libil2cpp.so`.
- `tools/parse_csd.py`, `tools/csd_dump.py`, `tools/decode_*.py`: leitura e verificação dos bancos binários locais (`ClubsBinary.csd`, `PlayerBinary.csd`, `StaffBinary.csd`).
- `analysis/il2cpp/`: inventário de RVAs verificados, lacunas e referências de comportamento.
- `docs/` e `.agents/skills/`: protocolo de qualidade, plano de reconstrução (`UNITY_REBUILD_PLAN.md`) e governança de roadmap via GitHub Issues (`fcm26-roadmap-issues`).

## Limites intencionais

- Nuvem, PlayFab, Google Play Games, IAP e verificações Android/PairIP não são portados e são substituídos por implementações locais/offline ou stubs compiláveis no Linux.
- Nenhum conteúdo protegido ou gerado a partir do `.xapk` é versionado no Git.
