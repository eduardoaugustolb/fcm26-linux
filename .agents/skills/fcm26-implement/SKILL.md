---
name: fcm26-implement
description: Implemente mudanças no rebuild Unity 6 do FCM26 Linux com commits seriais, oráculo IL2CPP, testes reproduzíveis e evidência de progresso.
---

Leia `AGENTS.md`, `docs/QUALITY.md` e `.agents/skills/fcm26-roadmap-issues/SKILL.md`.

1. Vincule o trabalho a uma issue aberta do roadmap (`gh issue list`). Se descobrir um novo step, sub-step, lacuna IL2CPP ou bloqueio durante a análise, analise, valide os critérios de aceite e registre a issue ordenada antes de implementar.
2. Para lógica de gameplay (`MatchEngine`, `Player`, `TransferMarket`, `FinanceController`, parsers `.csd`), confira o endereço real em `analysis/il2cpp/` e valide a equivalência contra o `libil2cpp.so` via oráculo ARMv7 — nunca substitua por heurísticas inventadas.
3. Para mudanças no projeto Unity (`unity-project/`), valide compilação em batchmode (`-batchmode -quit`) ou smoke test no player Linux, mantendo código próprio/ferramentas testado com fixtures sintéticas no repo.
4. Mantenha cada commit dentro de uma responsabilidade (<= 400 linhas / 10 arquivos), confira `git diff --cached --stat`, rode `make check-fast` e só feche a issue após evidência verificada em `make check`.
