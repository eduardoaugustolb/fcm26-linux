# Changelog

Todas as mudanças relevantes deste projeto são registradas neste arquivo.

O formato segue [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/) e o versionamento segue [Semantic Versioning](https://semver.org/lang/pt-BR/).

## [Não publicado]

### Recompilação estática

- O build com Bun recebe os pacotes ou as bibliotecas locais das duas ABIs, mede os intervalos ARM64 e compila quatro rotinas em uma biblioteca Linux x86-64.
- O teste nativo usa os resultados verificados por comparação diferencial. O relatório local registra 47 instruções e 393.216 casos, com limites explícitos.
- O fluxo do Editor Unity e os patches C# ficaram preservados em [v1-unity-rebuild-archive](https://github.com/eduardoaugustolb/fcm26-linux/tree/v1-unity-rebuild-archive). A nova saída ainda não inicia o aplicativo.

## Histórico do port C++ arquivado

### Adicionado

- Os 12 idiomas da tabela `I2Languages` do original ficam disponíveis em Ajustes, com preferência persistida entre execuções.
- Estrutura inicial do repositório e documentação de manutenção.
- Integração contínua para builds terminal e SDL2.
- Política explícita de exclusão de artefatos e dados do jogo original.
- Atribuição e créditos à equipe criadora e desenvolvedora de Football Club Manager 26.

### Corrigido

- Heap corrompido na renderização de texto da interface SDL: `Font::render`
  mantinha ponteiros para os glifos do FreeType, invalidados pelo
  `FT_Load_Char` seguinte (heap-use-after-free que abortava a captura
  headless com `free(): invalid pointer`).
- Ponteiro pendurado na tela de proposta de transferência: `offerPlayer()`
  devolvia um ponteiro para um vetor local destruído no retorno
  (heap-use-after-free).
- `tools/capture_screens.sh` capturava a tela principal em vez de `finance` e
  `post-match`, porque os ids do original não existiam em `screenFromId()`.


## [0.1.0] — 2026-12-04

### Adicionado

- Primeira base pública da reimplementação nativa para Linux.
- Motor de simulação, calendário, competições, elenco e gestão de clubes.
- Interface textual e interface gráfica experimental em SDL2.
- Ferramentas de análise dos formatos de dados e bundles do jogo Android.

[Não publicado]: https://github.com/eduardoaugustolb/fcm26-linux/compare/v1-unity-rebuild-archive...HEAD
[0.1.0]: https://github.com/eduardoaugustolb/fcm26-linux/releases/tag/v0.1.0
