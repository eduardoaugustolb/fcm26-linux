# FCM26 Linux Port

Reimplementação independente e não oficial de **Football Club Manager 26** para Linux, escrita em C++20.

> [!IMPORTANT]
> **Créditos e direitos do jogo:** *Football Club Manager 26* foi criado e desenvolvido por **Gameplay Group / GoPlayGames**. Este projeto não é oficial, não possui vínculo ou endosso e não altera os direitos de propriedade intelectual do jogo original. Consulte [`CREDITS.md`](CREDITS.md) e [`NOTICE.md`](NOTICE.md).

## Estado do projeto

| Aspecto | Situação |
| --- | --- |
| **Jogável?** | Sim — temporada completa nos modos terminal e SDL2, com 39 rotas de interface cobertas por captura headless. |
| **Escopo do port** | **Concluído**: lógica de carreira, Motor de partida, mercado, academia, roupas, contratos, copas, calendário, histórico, áudio, saves e interface SDL2 funcionam localmente. |
| **Idiomas** | Os 12 idiomas da tabela `I2Languages` do original ficam disponíveis em Ajustes; a preferência é persistida entre execuções. |
| **Paridade de interface** | 489/489 rótulos estáticos (100%) e 39/39 rotas renderizadas em captura headless; a execução completa em francês também foi validada. |
| **Limites intencionais** | Contas em nuvem, Google Play, PlayFab, IAP e conteúdo online não são portados. O port é offline, determinístico e não modifica dados do usuário. |

O port cobre integralmente o escopo local definido no projeto. Não é uma distribuição do aplicativo Android nem uma reprodução dos serviços proprietary: menus Unity 3D são reconstruídos em SDL2 e o PairIP é tratado como camada de licença, não como fonte de conteúdo.

## Sobre o projeto

O objetivo é oferecer uma experiência de gerenciamento de futebol para Linux sem depender do runtime Android/Unity do aplicativo original. O port é reimplementado em código nativo e usa bancos de dados e assets do jogo apenas quando o usuário os possui localmente.

O port funciona totalmente offline. Não oferece contas em nuvem, monetização, serviços Google, Play Integrity ou conteúdo online do jogo original.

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

O alvo padrão gera o jogo textual em `fcm26`. Para compilar a nova interface Web UI (GTK3 + WebKit2GTK + Bun) ou a interface SDL2 legada:

```bash
bun run --cwd web build
make fcm26-web
make fcm26-sdl
```

Para extrair dados e assets diretamente de um `.xapk` local e compilar os binários Linux:

```bash
make build-from-xapk XAPK=com.goplaygames.fcm26-1.1.7.xapk
```

### AppImage

Para gerar um pacote gráfico autocontido para Linux x86_64:

```bash
make appimage
```

O arquivo `dist/FCM26-Linux-x86_64.AppImage` é executável diretamente. O
script baixa e reutiliza o `appimagetool` quando necessário. Databases, saves e
assets protegidos do jogo original não são incluídos; consulte
[`packaging/appimage/README.md`](packaging/appimage/README.md).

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

Escolha o clube na janela e selecione **Iniciar carreira**. A interface SDL2 aceita teclado e mouse e permite trocar o idioma em Ajustes.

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
