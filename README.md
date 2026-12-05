# FCM26 Linux Port

Reimplementação independente e não oficial de **Football Club Manager 26** para Linux, escrita em C++20.

> [!IMPORTANT]
> **Créditos e direitos do jogo:** *Football Club Manager 26* foi criado e desenvolvido por **Gameplay Group / GoPlayGames**. Este projeto não é oficial, não possui vínculo ou endosso e não altera os direitos de propriedade intelectual do jogo original. Consulte [`CREDITS.md`](CREDITS.md) e [`NOTICE.md`](NOTICE.md).

## Estado do projeto

| Aspecto | Situação |
| --- | --- |
| **Jogável?** | Sim, parcialmente — temporada completa jogável no modo terminal; interface SDL2 ainda experimental. |
| **Bugs conhecidos** | Sim. Bugs críticos de memória já corrigidos (use-after-free em `Font::render` e em `offerPlayer()`), mas a interface gráfica ainda tem falhas de paridade e polimento pendentes em relação ao original. |
| **Progresso estimado** | **~35%** do caminho até o estado final esperado (jogo completo e idêntico rodando nativamente no Linux). |

O que falta para o estado final: paridade visual e funcional da interface SDL2 com o jogo Android, áudio, saves persistentes, conteúdo online/serviços do original e cobertura completa de telas e fluxos do jogo.

## Sobre o projeto

O objetivo é oferecer uma experiência de gerenciamento de futebol para Linux sem depender do runtime Android/Unity do aplicativo original. O port é reimplementado em código nativo e usa bancos de dados e assets do jogo apenas quando o usuário os possui localmente.

O repositório está em desenvolvimento e não oferece suporte a saves, contas, monetização, serviços Google, Play Integrity ou conteúdo online do jogo original.

## Estado atual

- Simulação de temporada, calendário e competições.
- Elenco, atributos, química, treino, funcionalidades, mercado, transferências, empréstimos, comissão técnica, base, premiações, disciplina e mídia.
- Backend textual e interface gráfica experimental em SDL2.
- Parser dos formatos de dados CSD/PlayerBinary usados pelo jogo Android.
- Ferramentas de análise dos bundles UnityFS e da interface original.

Consulte [`PORTING.md`](PORTING.md) para a análise técnica completa e [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) para a organização do código.

## Requisitos

### Build mínimo (terminal)

- Linux x86_64 ou ARM64
- GCC 12+ ou Clang 15+ com suporte a C++20
- GNU Make

### Build gráfico

Além dos requisitos anteriores:

- SDL2
- SDL2_image
- FreeType2

Distribuições baseadas em Debian/Ubuntu:

```bash
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-image-dev libfreetype-dev
```

## Compilação

```bash
git clone https://github.com/eduardoaugustolb/fcm26-linux.git
cd fcm26-linux
make
```

O alvo padrão gera o jogo textual em `fcm26`. Para compilar também a interface SDL2:

```bash
make fcm26-sdl
```

Para remover os binários gerados:

```bash
make clean
```

## Como jogar

### Modo terminal (`fcm26`)

```bash
./fcm26                    # usa o diretório de dados padrão
./fcm26 caminho/para/dados # usa um diretório de dados específico
```

O jogo procura os dados em `extracted/datasets/assets`, `extracted/assets/assets` ou `extracted/rebuilt-datapack/assets` (veja [`docs/DATASETS.md`](docs/DATASETS.md)). Na inicialização, escolha o clube na lista exibida e a carreira começa.

O loop principal é textual: digite o comando e pressione Enter. Principais comandos:

| Comando | Ação |
| --- | --- |
| `j` | Jogar a próxima rodada |
| `t` / `e` | Tabela / elenco |
| `p` / `s` | Próximo adversário / simular resto da temporada |
| `m` / `f` / `o` | Mentalidade / treino / táticas |
| `r` / `k` | Descanso / comissão técnica |
| `c` / `w` | Copas / nova temporada |
| `v` / `n` / `a` | Vender / comprar / química e janela |
| `1`–`9` | Lesões, contratos, escalação, táticas, comissão, instalações, amistosos, caixa de entrada, preparo de jogo |
| `ag` / `to` / `hs` / `rt` / `ep` | Agenda, torcida, histórico, retraining, EPR |
| `g` / `l` / `q` | Gravar save / carregar save / sair |

O save é gravado em `fcm26-save.txt` no diretório atual.

### Modo gráfico (`fcm26-sdl`)

```bash
./fcm26-sdl
```

Escolha o clube na janela e selecione **Iniciar carreira**. A interface experimental em SDL2 aceita teclado e mouse. Ainda em desenvolvimento — consulte a seção [Estado do projeto](#estado-do-projeto).

## Dados e assets

**Os arquivos do jogo original não estão incluídos neste repositório.** Isso inclui o XAPK, assets extraídos, tabelas de clubes e jogadores, textos, áudio e saves. Consulte [`docs/DATASETS.md`](docs/DATASETS.md) para o procedimento local e [`docs/ASSETS.md`](docs/ASSETS.md) para a política de uso dos recursos visuais.

A reprodução e o uso desses arquivos dependem de obter uma cópia legítima e de aceitar os termos aplicáveis. O projeto não distribui conteúdo protegido nem orienta a remoção de proteções.

## Estrutura

```text
src/                 implementação C++ do motor e das telas
tools/               scripts de análise e extração local
analysis/            documentação e evidências derivadas
docs/                guias técnicos e de uso
vault/               notas locais de pesquisa (não versionadas)
assets/extracted/    assets extraídos localmente (não versionados)
```

## Documentação

- [`PORTING.md`](PORTING.md) — relatório técnico da investigação e da estratégia de portabilidade.
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — arquitetura e fronteiras dos módulos.
- [`docs/DATASETS.md`](docs/DATASETS.md) — preparação local dos dados e saves.
- [`docs/ASSETS.md`](docs/ASSETS.md) — origem, exclusão e uso dos assets.
- [`CONTRIBUTING.md`](CONTRIBUTING.md) — fluxo de contribuição.
- [`SECURITY.md`](SECURITY.md) — política de segurança.
- [`CHANGELOG.md`](CHANGELOG.md) — histórico de versões.

## Contribuição

Contribuições são bem-vindas. Leia [`CONTRIBUTING.md`](CONTRIBUTING.md) e [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md) antes de abrir uma issue ou pull request. Não inclua XAPKs, dumps de save, assets, databases do jogo ou outros materiais protegidos em issues, commits ou pull requests.

## Licença

- Código e documentação próprios do port: [MIT](LICENSE).
- Jogo original e seus componentes: © Gameplay Group / GoPlayGames e outros titulares de direitos, sob os termos aplicáveis.

## Citação

Use [`CITATION.cff`](CITATION.cff) ao referenciar este trabalho acadêmico. Ao falar sobre o jogo, cite e atribua corretamente a equipe que o criou.
