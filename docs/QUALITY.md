# Qualidade do Rebuild Unity 6

Use `make check-fast` antes de cada commit e `make check` na revisão final. Para ativar os hooks locais: se você já usa `core.hooksPath` global (ex.: `~/.config/git/hooks` para `Co-authored-by`), **não** defina `core.hooksPath` local (isso sobrescreve e desativa os hooks globais) — em vez disso, crie wrappers executáveis em `.git/hooks/{pre-commit,commit-msg}` que chamem `.githooks/<hook>`. Sem `core.hooksPath` global, use `git config --local core.hooksPath .githooks`.

| Estado | Evidência exigida |
| --- | --- |
| Verificado | Revisão, comando executado e saída observada comprovando todos os critérios |
| Falhou | Comando, código de saída, log ou passos reproduzíveis |
| Não executado | Cenário pendente e bloqueio registrado (ex.: dependência de Unity Editor local) |

## Regras de verificação

1. **Testes automatizados independentes do XAPK:** todos os testes em `tools/test_*.py` devem usar fixtures sintéticas (`TemporaryDirectory`) e passar em CI sem `unity-project/`, `extracted/` ou `.xapk`.
2. **Auditoria de projeto local:** `make audit` valida o grafo de cenas, GUIDs de `m_Script`, shaders e plugins em `unity-project/` e grava `.quality/unity-audit.json`.
3. **Oráculo diferencial (anti-drift):** nenhuma fórmula de gameplay reconstruída em C# é aceita sem comparação reproduzível contra o método correspondente de `libil2cpp.so` (ou evidência explícita de impossibilidade de dados).
4. **Orçamento serial:** até 400 linhas alteradas em 10 arquivos por commit (`tools/check_changes.py`). Use `Quality-Exception: <motivo>` apenas quando justificado. Nunca versione `unity-project/`, `unity-build/`, `.tools/`, `*.unity`, `*.prefab`, `*.asset` ou `*.xapk`. Inclua `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>` em **todos os commits**.
5. **Roadmap em GitHub Issues:** todo novo step técnico, sub-step ou bloqueio detectado deve virar issue padronizada seguindo [`.agents/skills/fcm26-roadmap-issues/SKILL.md`](../.agents/skills/fcm26-roadmap-issues/SKILL.md) antes de fechar o ciclo.
6. **Pull Request + merge autônomo pelo agente:** toda implementação nova entra via PR — commit direto na `main` está proibido, sem exceção. Sequência obrigatória, executada pelo agente por conta própria, sem aguardar aprovação manual do usuário: (a) branch dedicada a partir da `main` sincronizada (`git pull --ff-only`); (b) commits seriais na branch (regra 4); (c) PR via `gh pr create` com descrição contendo escopo, evidência dos comandos executados, `Refs #N` da issue do roadmap (quando aplicável) e o trailer `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>`; (d) gates de merge — CI verde **e** `make check` verde (evidência local impossível no momento é declarada no PR como "Não executado" + bloqueio/issue registrada, nunca omitida); (e) merge com `gh pr merge --merge --delete-branch`; (f) apagar a branch local residual, sincronizar a `main` (`git checkout main && git pull --ff-only`) e fechar a issue com evidência (regra 5). Com CI vermelho ou evidência faltando, o agente corrige na branch (novo commit serial) ou registra o bloqueio — nunca mergeia um PR sem os gates verdes.
