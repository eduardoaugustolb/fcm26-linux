---
name: fcm26-review
description: Revise a recompilação estática do FCM26 Linux, com foco na origem do código, paridade entre arquiteturas e integridade dos dados locais.
---

Leia o diff contra a base e os critérios de aceite vinculados. Para cada achado registre arquivo, cenário, impacto e comando de reprodução.

- Confira a validação de versão, limites ELF e endereços nas duas ABIs. Verifique o tratamento de intervalos truncados, instruções ausentes, saltos sem destino, símbolos não resolvidos e funções substitutas.
- Exija que o oráculo compare o método correto, retornos e efeitos de memória. Confira os números de casos por etapa e os testes negativos. Uma fixture sintética não comprova a execução do jogo real.
- Verifique que o artefato Linux usa código gerado antes da execução, sem dependência do Unicorn para rodar. Preserve a distinção entre o teste de uma rotina e o boot do aplicativo.
- Confira a limpeza da área temporária em falhas e a preservação de builds anteriores e saves. Pacotes, recursos, dados pessoais, saídas geradas e binários devem permanecer locais.
- Aplique `docs/QUALITY.md` ao orçamento dos commits, coautoria, verificações locais, CI, PR, merge e limpeza da branch. Registre novas lacunas técnicas como issues ordenadas segundo `fcm26-roadmap-issues`.
