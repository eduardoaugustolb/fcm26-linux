# Arquitetura de recompilação estática

A entrada do compilador é o código ARM64 original de uma versão identificada por SHA-256. O ARMv7 fornece um segundo resultado observável. No Linux, o artefato validado executa instruções x86-64 geradas antes de iniciar o processo.

## Caminho do build

| Etapa | Implementação | Condição para avançar |
| --- | --- | --- |
| Preparação | [toolchain.ts](../recomp/toolchain.ts) | Conferir as ferramentas pelo hash, inclusive quando já estão no cache local |
| Leitura | [inputs.ts](../recomp/inputs.ts), [target.ts](../recomp/target.ts) | Confirmar as ABIs, a versão dos dois arquivos e os intervalos da seção executável |
| Inventário | [inventory.ts](../recomp/inventory.ts) | Conferir os limites com os registros de desenrolamento da pilha, o mapeamento ELF e a referência LLVM |
| Tradução | [translate.ts](../recomp/translate.ts) | Preservar bytes e distâncias, conferir os endereços emitidos e compilar uma biblioteca x86-64 sem símbolos pendentes |
| Comparação | [compare.ts](../oracle/compare.ts), [matchengine.c](../oracle/matchengine.c) | Comparar os retornos e efeitos em objetos sintéticos nas três execuções |
| Execução | [smoke.c](../native/smoke.c) | Carregar a biblioteca e reproduzir a transição medida no oráculo |
| Publicação local | [build.ts](../recomp/build.ts) | Renomear o diretório completo somente após a aprovação de todos os passos |

O diretório temporário fica em `build/`. Cada execução usa seu próprio espaço. Em caso de erro, o build descarta esse espaço e mantém intactos os resultados anteriores. Nenhuma etapa grava no pacote, no save ou na instalação Android.

## Endereços e estado

A lista de rotinas usa deslocamentos relativos à base de uma janela de código de 64 KiB por ABI. Os deslocamentos dentro do objeto também diferem entre ARMv7 e ARM64. O oráculo prepara entradas equivalentes nos layouts corretos. O tradutor recebe os intervalos ARM64 selecionados em uma seção `.text` temporária, com símbolos para delimitar cada função.

O código gerado pelo AndroidRecomp usa `Arm64Ctx` para representar registradores. O processo de comparação executa as referências originais no Unicorn e chama a biblioteca compilada. O executável final usa só o contexto, a biblioteca local e as dependências do sistema. A lógica de pausa permanece nos métodos traduzidos.

## Limites atuais

- A amostra contém quatro rotinas sem chamadas externas. O verificador chama `Pause` e depois `IsPaused` na mesma instância. O salto entre métodos em `Resume` requer trabalho adicional.
- O inventário descreve intervalos da biblioteca ARM64. Esses intervalos não identificam sozinhos a função, o nome gerenciado ou a completude da tradução.
- Os testes de referência ARMv7 em [tools](../tools/) dão contexto para conferir novas rotinas. As fórmulas sintéticas desses testes nunca entram no artefato. Apenas a comparação com os métodos nativos sustenta uma afirmação de paridade.
- O carregamento dos módulos completos, as chamadas da plataforma e a apresentação gráfica dependem das próximas [etapas](ROADMAP.md). O [protocolo do oráculo](STATIC_RECOMP.md) especifica os casos aprovados.
