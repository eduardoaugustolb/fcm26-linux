---
name: fcm26-implement
description: Implemente etapas de recompilação estática e integração Linux com oráculo diferencial, commits seriais e evidência reproduzível.
---

Leia `AGENTS.md`, `docs/QUALITY.md`, `docs/ARCHITECTURE.md` e `.agents/skills/fcm26-roadmap-issues/SKILL.md`.

1. Vincule a mudança a uma issue do roteiro. Ao descobrir uma etapa, subetapa ou bloqueio, consulte as issues existentes e registre o novo escopo verificável antes de implementá-lo.
2. Trabalhe em uma branch dedicada baseada na `main` atualizada. Use `bun run setup` para preparar o tradutor fixado. Preserve todos os dados do usuário.
3. No tradutor, confira hashes, seções, intervalos e a emissão de cada instrução. No runtime, identifique a ABI e o efeito observado antes de vincular uma chamada. Mantenha fórmulas de gameplay fora do host e respeite os requisitos dos serviços externos.
4. Use testes sintéticos e pelo menos um controle negativo. Para as rotinas reais, siga `docs/STATIC_RECOMP.md` e compare os resultados e a memória nas três execuções. Registre as lacunas com a referência precisa e uma forma de reproduzir.
5. Siga os limites e a coautoria em `docs/QUALITY.md`. Rode `make check-fast` com o staged de cada commit e `make check` na revisão final. Confira o diff de artefatos adicionados e modificados.
6. Abra PR com escopo, `Refs #N`, evidência, bloqueios e trailer. O agente integra por merge autônomo somente após CI e testes locais verdes. Corrija falhas na branch. Apague a branch remota e local, sincronize a `main` por fast-forward e encerre cada issue entregue com a evidência do merge.
