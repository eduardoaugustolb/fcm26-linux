---
name: fcm26-implement
description: Implemente mudanças no rebuild Unity 6 do FCM26 Linux com commits seriais, oráculo IL2CPP, testes reproduzíveis e evidência de progresso.
---

Leia `AGENTS.md`, `docs/QUALITY.md` e `.agents/skills/fcm26-roadmap-issues/SKILL.md`.

1. Vincule o trabalho a uma issue aberta do roadmap (`gh issue list`). Se descobrir um novo step, sub-step, lacuna IL2CPP ou bloqueio durante a análise, analise, valide os critérios de aceite e registre a issue ordenada antes de implementar.
2. Para lógica de gameplay (`MatchEngine`, `Player`, `TransferMarket`, `FinanceController`, parsers `.csd`), confira o endereço real em `analysis/il2cpp/` e valide a equivalência contra o `libil2cpp.so` via oráculo ARMv7 — nunca substitua por heurísticas inventadas.
3. Para mudanças no projeto Unity (`unity-project/`), valide compilação em batchmode (`-batchmode -quit`) ou smoke test no player Linux, mantendo código próprio/ferramentas testado com fixtures sintéticas no repo.
4. Mantenha cada commit dentro de uma responsabilidade (<= 400 linhas / 10 arquivos) com o trailer `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>`, confira `git diff --cached --stat`, rode `make check-fast` em cada um e `make check` antes de abrir o PR.
5. **Entrega via PR — autônoma, sem pedir confirmação ao usuário.** Nenhuma implementação nova commita direto na `main`: crie branch a partir da `main` sincronizada, trabalhe nela, abra o PR, mergeie com os gates verdes, apague a branch e sincronize a `main`. O usuário é apenas informado no relatório final:

```bash
git checkout main && git pull --ff-only
git checkout -b <tipo>/<escopo>        # ex.: feat/match-engine, fix/hub-nav, docs/pr-autonomo
# ... commits seriais na branch (make check-fast em cada um) ...
make check
gh pr create --fill                    # revisar a descrição antes
gh pr checks --watch                   # aguardar o CI verde
gh pr merge <n> --merge --delete-branch
git checkout main && git pull --ff-only
git branch -d <tipo>/<escopo>          # só se restar a branch local
```

   - **Descrição do PR:** escopo, evidência observada (`make check-fast`, `make check`, CI e oráculo quando aplicável; lacuna local declarada como "Não executado" + bloqueio), `Refs #N` da issue do roadmap e o trailer `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>`.
   - **Gates de merge:** CI verde + `make check` verde. Vermelho → novo commit serial na branch corrigindo a falha; nunca mergeie sem os gates, nunca commite na `main` para "adiantar".
   - **Pós-merge:** feche a issue do roadmap com evidência (`gh issue close <N> --comment "Mergeado no PR #<pr> (<sha>). Verificação: ..."`), conforme `fcm26-roadmap-issues`.
