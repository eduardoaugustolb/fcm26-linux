# Roteiro da recompilação estática

As issues do GitHub registram o estado, os critérios de aceite e os comandos de cada etapa. A ordem segue as dependências técnicas. Um cenário herdado identifica o que precisa ser verificado novamente na arquitetura atual.

## Por onde começar

O [build local](STATIC_RECOMP.md) cobre quatro rotinas com 393.216 casos. O [inventário ARM64](https://github.com/eduardoaugustolb/fcm26-linux/issues/86) identifica os intervalos em que o tradutor pode trabalhar.

As duas próximas frentes independentes são medir a cobertura do tradutor ([#87](https://github.com/eduardoaugustolb/fcm26-linux/issues/87)) e mapear os segmentos e as relocações ELF ([#90](https://github.com/eduardoaugustolb/fcm26-linux/issues/90)). A primeira permite acompanhar chamadas entre funções. A segunda fornece dados, ponteiros e globais para essas chamadas. A retomada da partida ([#92](https://github.com/eduardoaugustolb/fcm26-linux/issues/92)) testa as duas juntas. O primeiro quadro do aplicativo tem um critério próprio em [#97](https://github.com/eduardoaugustolb/fcm26-linux/issues/97).

Os comandos futuros nos corpos das issues são critérios de entrega. Consulte o [README](../README.md) para os comandos disponíveis hoje.

## O que significa 100% da recompilação

O alvo é o **código nativo ARM64 dos pacotes da versão 1.1.7 (50)**. O percentual ainda é indeterminado. Os 261.229 intervalos de desenrolamento de pilha medidos em duas seções de uma biblioteca não representam todas as instruções dos pacotes.

A [auditoria final](https://github.com/eduardoaugustolb/fcm26-linux/issues/121) exige três verificações independentes.

1. **Cobertura estática.** Identificar cada instrução pelo módulo e pelo endereço relativo (RVA). Comparar o conjunto completo com o das instruções traduzidas, compiladas e vinculadas, incluindo os módulos de carga tardia. Só declarar 100% se os conjuntos forem idênticos e não vazios, sem faixas desconhecidas, substitutos ou emulação em produção.
2. **Paridade.** Registrar por rotina os casos comparados em ARMv7, ARM64 e x86-64. Uma referência ausente continua pendente. A validação integral exige zero divergências e zero casos ignorados.
3. **Funcionamento.** Testar os fluxos de jogo, a temporada completa e a instalação limpa. Relatar recursos, Java/DEX e serviços externos separadamente da cobertura ARM64.

## M11 — Build local

| Etapa | Entrega | Depende de | Cenários herdados |
| --- | --- | --- | --- |
| M11.1 [#83](https://github.com/eduardoaugustolb/fcm26-linux/issues/83) | Promover a recompilação ARM64 para Linux x86-64 | [#78](https://github.com/eduardoaugustolb/fcm26-linux/issues/78), [#80](https://github.com/eduardoaugustolb/fcm26-linux/issues/80) | — |
| M11.2 [#84](https://github.com/eduardoaugustolb/fcm26-linux/issues/84) | Ler o XAPK e o APK de arquitetura sem extrair assets | M11.1 | — |
| M11.3 [#85](https://github.com/eduardoaugustolb/fcm26-linux/issues/85) | Executar um teste nativo da biblioteca recompilada | M11.1 | — |

## M12 — Cobertura e chamadas ARM64

| Etapa | Entrega | Depende de | Cenários herdados |
| --- | --- | --- | --- |
| M12.1 [#86](https://github.com/eduardoaugustolb/fcm26-linux/issues/86) | Medir os intervalos executáveis e validar os limites das quatro rotinas | M11.1, M11.2 | — |
| M12.2 [#87](https://github.com/eduardoaugustolb/fcm26-linux/issues/87) | Medir a cobertura do decodificador e do emissor por intervalo | M12.1 | — |
| M12.3 [#88](https://github.com/eduardoaugustolb/fcm26-linux/issues/88) | Preservar chamadas diretas e saltos finais entre funções ARM64 | M12.2, M11.3 | — |
| M12.4 [#89](https://github.com/eduardoaugustolb/fcm26-linux/issues/89) | Resolver chamadas indiretas e callbacks por endereço da imagem | M12.3 | — |
| M12.5 [#117](https://github.com/eduardoaugustolb/fcm26-linux/issues/117) | Delimitar todo o código ARM64 da versão alvo | M12.2, M13.1 | — |
| M12.6 [#118](https://github.com/eduardoaugustolb/fcm26-linux/issues/118) | Compilar todas as instruções do inventário ARM64 para x86-64 | M12.3, M12.4, M12.5 | — |

## M13 — Carregamento e execução

| Etapa | Entrega | Depende de | Cenários herdados |
| --- | --- | --- | --- |
| M13.1 [#90](https://github.com/eduardoaugustolb/fcm26-linux/issues/90) | Carregar os segmentos ELF e aplicar as relocações necessárias | M12.1 | — |
| M13.2 [#91](https://github.com/eduardoaugustolb/fcm26-linux/issues/91) | Vincular as importações nativas de inicialização no Linux | M12.4, M13.1 | — |
| M13.3 [#92](https://github.com/eduardoaugustolb/fcm26-linux/issues/92) | Seguir o salto de Resume até o retorno ao chamador | M12.3, M13.1 | [#81](https://github.com/eduardoaugustolb/fcm26-linux/issues/81) |
| M13.4 [#93](https://github.com/eduardoaugustolb/fcm26-linux/issues/93) | Recompilar o conjunto de módulos necessário à inicialização | M12.2, M12.4, M13.1 | — |
| M13.5 [#94](https://github.com/eduardoaugustolb/fcm26-linux/issues/94) | Conectar JNI e o ciclo de vida do aplicativo ao host Linux | M13.2, M13.4 | — |
| M13.6 [#119](https://github.com/eduardoaugustolb/fcm26-linux/issues/119) | Vincular todos os módulos nativos e os caminhos de carga tardia | M13.4, M13.5, M12.6 | — |

## M14 — Integração com Linux

| Etapa | Entrega | Depende de | Cenários herdados |
| --- | --- | --- | --- |
| M14.1 [#95](https://github.com/eduardoaugustolb/fcm26-linux/issues/95) | Montar os recursos e metadados dos pacotes locais em modo de leitura | M11.2, M13.1 | — |
| M14.2 [#96](https://github.com/eduardoaugustolb/fcm26-linux/issues/96) | Apresentar uma superfície Linux pela API de renderização observada | M13.2, M13.4 | — |
| M14.3 [#97](https://github.com/eduardoaugustolb/fcm26-linux/issues/97) | Atingir o primeiro quadro do aplicativo recompilado no Linux | M13.5, M14.1, M14.2 | — |
| M14.4 [#98](https://github.com/eduardoaugustolb/fcm26-linux/issues/98) | Entregar eventos de mouse, teclado e redimensionamento ao player | M14.3 | [#48](https://github.com/eduardoaugustolb/fcm26-linux/issues/48) |
| M14.5 [#99](https://github.com/eduardoaugustolb/fcm26-linux/issues/99) | Reproduzir o fluxo de áudio do player pelo dispositivo Linux | M14.3 | [#45](https://github.com/eduardoaugustolb/fcm26-linux/issues/45) |
| M14.6 [#100](https://github.com/eduardoaugustolb/fcm26-linux/issues/100) | Validar idioma, fontes e troca de locale em execução | M14.4 | [#46](https://github.com/eduardoaugustolb/fcm26-linux/issues/46) |
| M14.7 [#101](https://github.com/eduardoaugustolb/fcm26-linux/issues/101) | Verificar o comportamento real quando a rede está indisponível | M14.4 | [#51](https://github.com/eduardoaugustolb/fcm26-linux/issues/51) |

## M15 — Verificação de jogo

| Etapa | Entrega | Depende de | Cenários herdados |
| --- | --- | --- | --- |
| M15.1 [#102](https://github.com/eduardoaugustolb/fcm26-linux/issues/102) | Salvar e recarregar uma sessão em diretório isolado | M14.4 | [#47](https://github.com/eduardoaugustolb/fcm26-linux/issues/47) |
| M15.2 [#103](https://github.com/eduardoaugustolb/fcm26-linux/issues/103) | Criar um perfil e avançar do hub até a primeira partida | M15.1 | [#71](https://github.com/eduardoaugustolb/fcm26-linux/issues/71) |
| M15.3 [#104](https://github.com/eduardoaugustolb/fcm26-linux/issues/104) | Comparar negociações e contratos com a execução Android | M15.2 | [#58](https://github.com/eduardoaugustolb/fcm26-linux/issues/58), [#60](https://github.com/eduardoaugustolb/fcm26-linux/issues/60) |
| M15.4 [#105](https://github.com/eduardoaugustolb/fcm26-linux/issues/105) | Verificar lançamentos e atualização do orçamento no código recompilado | M15.2 | [#62](https://github.com/eduardoaugustolb/fcm26-linux/issues/62) |
| M15.5 [#106](https://github.com/eduardoaugustolb/fcm26-linux/issues/106) | Verificar escalação, táticas e formação personalizada | M15.2 | [#65](https://github.com/eduardoaugustolb/fcm26-linux/issues/65) |
| M15.6 [#107](https://github.com/eduardoaugustolb/fcm26-linux/issues/107) | Validar gestão de equipe técnica, base e diretoria | M15.2 | [#67](https://github.com/eduardoaugustolb/fcm26-linux/issues/67), [#69](https://github.com/eduardoaugustolb/fcm26-linux/issues/69) |
| M15.7 [#108](https://github.com/eduardoaugustolb/fcm26-linux/issues/108) | Conferir pausa, substituições e resultado de uma partida completa | M13.3, M15.2 | [#73](https://github.com/eduardoaugustolb/fcm26-linux/issues/73), [#76](https://github.com/eduardoaugustolb/fcm26-linux/issues/76) |
| M15.8 [#109](https://github.com/eduardoaugustolb/fcm26-linux/issues/109) | Verificar cenas e replays com o renderizador original | M15.7, M14.2 | [#77](https://github.com/eduardoaugustolb/fcm26-linux/issues/77) |
| M15.9 [#110](https://github.com/eduardoaugustolb/fcm26-linux/issues/110) | Verificar personalização e persistência de avatar e estádio | M15.2, M14.2 | [#43](https://github.com/eduardoaugustolb/fcm26-linux/issues/43), [#44](https://github.com/eduardoaugustolb/fcm26-linux/issues/44) |
| M15.10 [#111](https://github.com/eduardoaugustolb/fcm26-linux/issues/111) | Verificar calendário, competições e virada de ano | M15.7 | [#54](https://github.com/eduardoaugustolb/fcm26-linux/issues/54), [#56](https://github.com/eduardoaugustolb/fcm26-linux/issues/56) |
| M15.11 [#112](https://github.com/eduardoaugustolb/fcm26-linux/issues/112) | Percorrer o modo First Team Manager no binário traduzido | M15.7 | [#50](https://github.com/eduardoaugustolb/fcm26-linux/issues/50) |
| M15.12 [#113](https://github.com/eduardoaugustolb/fcm26-linux/issues/113) | Validar edição e intercâmbio de dados no fluxo original | M15.1, M14.4 | [#49](https://github.com/eduardoaugustolb/fcm26-linux/issues/49) |

## M16 — Temporada, distribuição e auditoria

| Etapa | Entrega | Depende de | Cenários herdados |
| --- | --- | --- | --- |
| M16.1 [#114](https://github.com/eduardoaugustolb/fcm26-linux/issues/114) | Completar uma temporada em um perfil novo no Linux | M14.7, M15.3, M15.4, M15.5, M15.6, M15.10 | [#52](https://github.com/eduardoaugustolb/fcm26-linux/issues/52) |
| M16.2 [#115](https://github.com/eduardoaugustolb/fcm26-linux/issues/115) | Reproduzir a instalação local sem distribuir conteúdo do jogo | M16.1, M14.5, M14.6, M15.8, M15.9, M15.11, M15.12 | — |
| M16.3 [#120](https://github.com/eduardoaugustolb/fcm26-linux/issues/120) | Verificar a paridade das rotinas de todos os módulos recompilados | M13.3, M13.6 | — |
| M16.4 [#121](https://github.com/eduardoaugustolb/fcm26-linux/issues/121) | Auditar 100% da recompilação estática ARM64 e publicar os limites | M16.2, M12.5, M12.6, M13.6, M16.3 | — |

## Histórico

O plano do rebuild e as provas antigas permanecem na [revisão arquivada](https://github.com/eduardoaugustolb/fcm26-linux/tree/v1-unity-rebuild-archive). A migração encerra o trabalho proposto para aquele fluxo. Cada cenário acima precisa de nova evidência antes de ser considerado funcional no Linux.
