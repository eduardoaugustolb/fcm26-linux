# Qualidade do Rebuild Unity 6

Use `make check-fast` antes de cada commit e `make check` na revisão final. Instale os hooks locais com `git config --local core.hooksPath .githooks`.

| Estado | Evidência exigida |
| --- | --- |
| Verificado | Revisão, comando executado e saída observada comprovando todos os critérios |
| Falhou | Comando, código de saída, log ou passos reproduzíveis |
| Não executado | Cenário pendente e bloqueio registrado (ex.: dependência de Unity Editor local) |

## Regras de verificação

1. **Testes automatizados independentes do XAPK:** todos os testes em `tools/test_*.py` devem usar fixtures sintéticas (`TemporaryDirectory`) e passar em CI sem `unity-project/`, `extracted/` ou `.xapk`.
2. **Auditoria de projeto local:** `make audit` valida o grafo de cenas, GUIDs de `m_Script`, shaders e plugins em `unity-project/` e grava `.quality/unity-audit.json`.
3. **Oráculo diferencial (anti-drift):** nenhuma fórmula de gameplay reconstruída em C# é aceita sem comparação reproduzível contra o método correspondente de `libil2cpp.so` (ou evidência explícita de impossibilidade de dados).
4. **Orçamento serial:** até 400 linhas alteradas em 10 arquivos por commit (`tools/check_changes.py`). Use `Quality-Exception: <motivo>` apenas quando justificado. Nunca versione `unity-project/`, `unity-build/`, `.tools/`, `*.unity`, `*.prefab`, `*.asset` ou `*.xapk`.
5. **Roadmap em GitHub Issues:** todo novo step técnico, sub-step ou bloqueio detectado deve virar issue padronizada seguindo [`.agents/skills/fcm26-roadmap-issues/SKILL.md`](../.agents/skills/fcm26-roadmap-issues/SKILL.md) antes de fechar o ciclo.
