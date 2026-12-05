# FCM26 Linux

- Use Make para compilar C++ e Bun para ferramentas JavaScript. Use fixtures próprias nos testes e preserve saves e dados locais.
- Leia [o protocolo de qualidade](docs/QUALITY.md) e a skill de [implementação](.agents/skills/fcm26-implement/SKILL.md). Para revisar, use a skill de [revisão](.agents/skills/fcm26-review/SKILL.md).
- **Versionamento serial obrigatório.** Faça um commit por responsabilidade, na ordem de dependência, com até 400 linhas alteradas em 10 arquivos. Execute `make check-fast` no staged. Use a exceção `Quality-Exception: <motivo>` apenas com justificativa e revisão explícita. Preserve alterações de terceiros e confira o staged antes de cada commit.
- Rode `make check` na revisão final. Vincule progresso ao resultado observado. Informe etapas que falharam ou ficaram sem execução. Leia o histórico antes de repetir uma tentativa.
