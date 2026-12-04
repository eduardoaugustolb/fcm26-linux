# Arquitetura

O port separa a simulação do jogo, a leitura dos dados e a apresentação. O núcleo é C++20 sem dependência de runtime Unity.

## Visão geral

```text
Dados CSD locais ──> data/csd ──> estado do jogo ──> terminal
                                        │
                                        └──> camada SDL2
```

- `src/data.*` e `src/csd.*` carregam clubes, jogadores, commissions e tabelas binárias.
- `src/game.*` mantém o estado da temporada e coordena as operações do domínio.
- `src/season.*`, `src/match.*`, `src/training.*`, `src/market.*` e módulos afins implementam regras da simulação.
- `src/competition.*`, `src/cups.*` e `src/transferwindow.*` tratam calendários, competições e janelas.
- `src/ui/*` contém as telas da interface SDL2.
- `src/main.cpp` e `src/sdl_main.cpp` são os pontos de entrada terminal e gráfico.

## Estado do jogo

O estado é atualizado por operações de domínio, não diretamente pelas telas. Assim, a interface terminal e a SDL2 podem compartilhar as mesmas regras.

A persistência ainda está em evolução. Arquivos de save existentes pertencem ao jogo original e não fazem parte da licença deste projeto.

## Dados

Os loaders procure arquivos CSD nos diretórios locais esperados. O código não depende de um caminho absoluto e registra mensagens de erro claras quando o dataset não está presente.

Formato e detalhes de placement estão documentados em [`DATASETS.md`](DATASETS.md).

## Interface

A camada SDL2 é organizada por telas. Cada módulo expõe funções de criação, atualização, entrada e desenho. A navegação e o estado compartilhado ficam fora das telas para reduzir dependências entre elas.

## Ferramentas

`tools/` contém utilitários Python para:

- inventariar e extrair bundles UnityFS;
- decodificar campos e registros de jogadores;
- mapear sprites, strings e recursos de interface;
- produzir os índices de análise usados durante o desenvolvimento.

Os scripts esperam arquivos locais e não devem ser usados para distribuir conteúdo original.

## Limites atuais

- Não há servidor, contas, nuvem ou sincronização.
- Não há integração com Google Play, PlayFab ou compras.
- Não há suporte a save oficial.
- A interface gráfica ainda é experimental.
- O dataset original é uma dependência local opcional.
