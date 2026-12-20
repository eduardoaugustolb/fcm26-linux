---
name: fcm26-review
description: Revise de forma independente uma mudança no rebuild Unity 6 do FCM26 Linux, com foco em regressões, anti-drift IL2CPP e evidência verificável.
---

Leia o diff contra a base e confirme que os testes e verificações realmente exercitam o caminho afetado sem depender de arquivos protegidos ou dados ausentes em CI.

- Verifique risco de **drift**: fórmulas alteradas sem referência a `libil2cpp.so`/oráculo ARMv7, testes tautológicos ou stubs que silenciosamente quebram fluxo de cena.
- Verifique **segurança de repositório**: nenhum asset, cena, prefab ou binário do XAPK vazou para o staged.
- Verifique **governança de roadmap**: novos steps ou bloqueios descobertos na revisão devem virar issues padronizadas via `fcm26-roadmap-issues`.
- Verifique **fluxo de PR**: a mudança entrou via Pull Request (nunca commit direto na `main`), todos os commits e a descrição do PR trazem o trailer `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>`, a descrição traz escopo + evidência dos comandos + `Refs #N`, os gates (CI verde + `make check` verde, ou "Não executado" declarado com bloqueio registrado) precederam o merge e a branch foi apagada (remota e local) após o merge.

Reporte cada achado com arquivo, cenário, impacto e comando para reproduzir.
