# FCM26 Linux — recompilação estática ARM64 para Linux x86-64

O objetivo é executar no Linux o código traduzido dos binários locais do FCM26. A entrada ativa é `bun run build`. O rebuild Unity está preservado em `archive/unity-rebuild` e `v1-unity-rebuild-archive`. O port C++ anterior está em `archive/cpp-port` e `v0-cpp-port-archive`.

- Leia [arquitetura](docs/ARCHITECTURE.md), [qualidade](docs/QUALITY.md), [implementação](.agents/skills/fcm26-implement/SKILL.md), [revisão](.agents/skills/fcm26-review/SKILL.md) e [governança de issues](.agents/skills/fcm26-roadmap-issues/SKILL.md).
- Use Bun como runtime e gerenciador de pacotes. Prepare as dependências fixadas com `bun run setup`. O build chama Clang, Python e o verificador em C.
- Trate cada nova etapa técnica, subetapa ou bloqueio como uma issue ordenada no GitHub via `gh`, com evidência e critérios objetivos. Siga o [roteiro](docs/ROADMAP.md).
- Preserve os arquivos do usuário e saves. Nunca versione o jogo, pacotes, código gerado, binários, dados, cenas, `build/`, `.tools/`, `.quality/`, `extracted/`, `unity-project/`, `unity-build/` ou `fcm26-save.txt`.
- A lógica de jogo vem das instruções verificadas. Não invente fórmulas ou resultados. Confirme a identidade e compare o comportamento de cada rotina promovida em ARMv7 e ARM64 no Unicorn e na saída x86-64, com entradas sintéticas e testes negativos.
- Faça commits seriais de uma responsabilidade, até 400 linhas alteradas em 10 arquivos. Rode `make check-fast` no staged antes de cada commit e `make check` na revisão final. Justifique exceções de tamanho com `Quality-Exception: <motivo>`. Inclua `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>` em todos os commits e na descrição do PR.
- Nunca implemente diretamente na `main`. O agente cria uma branch dedicada a partir da `main` sincronizada, abre o PR e faz o merge autônomo após CI e `make check` verdes. Corrija falhas na branch. Registre evidências pendentes como “Não executado” com o bloqueio correspondente. Após o merge, remova a branch remota e local, sincronize a `main` por fast-forward e encerre as issues com evidência.
