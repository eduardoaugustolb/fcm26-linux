---
name: fcm26-review
description: Revise de forma independente uma mudança no FCM26 Linux, com foco em regressões, custo de execução e evidência verificável.
---

Leia o diff contra a base e confirme que os testes realmente exercitam os caminhos afetados. Procure estados legados, falhas parciais, trabalho repetido por frame e recursos que precisam de encerramento. Em SDL, verifique rota, interação e apresentação nos idiomas afetados.

Reporte cada achado com arquivo, cenário, impacto e modo de reproduzir. Inspeção por modelo complementa os testes. Registre separadamente os cenários que dependem de julgamento visual ou hardware.
