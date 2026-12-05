---
name: fcm26-implement
description: Implemente mudanças no FCM26 Linux com commits seriais, testes reproduzíveis e evidência de progresso.
---

Leia AGENTS.md e docs/QUALITY.md. Identifique o ponto de entrada real e o cenário que deve mudar. Rode o check relevante na base quando possível. Para UI, prove a ação e o resultado em execução. Para desempenho, compare o mesmo cenário e a mesma carga antes e depois. Use recursos sintéticos nos testes automatizados.

Mantenha cada commit dentro de uma responsabilidade. Inspecione o staged, rode o gate rápido e verifique a revisão final com o harness. Registre hipótese, comando, resultado observado e próxima ação quando o aprendizado evitar trabalho repetido.
