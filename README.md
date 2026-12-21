# FCM26 Linux — Rebuild Nativo Unity 6

Reconstrução nativa para Linux de **Football Club Manager 26** em **Unity `6000.0.63f1`**, combinando os assets e cenas originais extraídos localmente com verificação diferencial contra `libil2cpp.so` via oráculo ARMv7 (Unicorn).

> [!NOTE]
> O port anterior em C++20 / SDL2 / WebKit2GTK foi congelado e arquivado na branch `archive/cpp-port` e na tag `v0-cpp-port-archive`.

> [!IMPORTANT]
> **Créditos e direitos do jogo:** *Football Club Manager 26* foi criado por **Gameplay Group / GoPlayGames**. Este repositório não é oficial, não distribui o `.xapk`, `unity-project/`, builds ou bancos de dados do jogo original. Consulte [`CREDITS.md`](CREDITS.md) e [`NOTICE.md`](NOTICE.md).

## Estratégia de reconstrução

1. **Extração com AssetRipper (`unity-project/`):** importa `data.unity3d`, `datapack.unity3d`, `global-metadata.dat` (v31.1) e `libil2cpp.so` (ARMv7), preservando cenas, prefabs, materiais, sprites, áudio e campos serializados.
2. **Isolamento Linux offline:** neutralização de plugins Android e serviços online/monetização (`PlayFab`, `Unity.Services`, `Purchasing`, `GPGS`, `PairIP`, `AndroidJNI`).
3. **Paridade 1:1 com oráculo ARMv7:** fórmulas de gameplay (`MatchEngine`, `Player`, `TransferMarket`, `FinanceController`, parsers `.csd`) são validadas contra `libil2cpp.so` em emulador Unicorn ARMv7 para eliminar *drift*.

O [experimento de recompilação estática](docs/STATIC_RECOMP.md) gera uma biblioteca x86-64 diretamente de quatro rotinas ARM64 e compara retornos e alterações de memória com os originais ARMv7 e ARM64. Ele roda separado do player Unity.

## Requisitos e ferramentas no repositório

- Python 3.10+ (stdlib para auditoria/testes; `unicorn` + `capstone` para o oráculo IL2CPP)
- Bun para executar o pipeline de recomp e os testes sintéticos
- AssetRipper GUI Free em `.tools/assetripper/AssetRipper.GUI.Free`
- Unity Hub + Unity Editor `6000.0.63f1` com **Linux Build Support (IL2CPP/Mono)** (instalado localmente pelo usuário)
- `gh` CLI autenticado para rastreamento ordenado do roadmap

## Comandos principais

```bash
bun tools/rebuild.ts /caminho/jogo.xapk
bun tools/rebuild.ts /caminho/jogo.apk
bun tools/rebuild.ts --export-only /caminho/jogo.xapk
bun tools/rebuild.ts --incremental /caminho/jogo.xapk
```

Use um XAPK ou APK completo com os cinco datasets Unity. O rebuild frio continua criando um diretório em `unity-build/rebuild-*/`, com o projeto em `export/ExportedProject/` e o player, quando aprovado, em `linux/FCM26.x86_64`. Defina `ASSETRIPPER` ou `UNITY` para escolher outras instalações. O pipeline corrige ciclos de cena, rebind do uGUI e o atributo DOTS antes do build.

`--incremental` reaproveita o projeto gerado, o `Library/` e a mesma saída Linux. Edite os patches em `tools/patches/`. O próximo build reaplica o conjunto a partir dos stubs originais e atualiza apenas os scripts alterados. Cada execução tem um diretório de logs, `timings.json` por etapa e `build.json` quando aprovada. Os caminhos impressos por `Player Linux` e o `latest.json` do workspace são atualizados depois do gate do Unity. Use o rebuild frio para release ou para repetir a validação desde o pacote.

### Smoke Linux

O player gerado registra eventos de observação quando chamado pelos smokes. A máquina precisa de Xvfb, `xauth`, Pillow e `python-xlib`. Cada chamada cria um subdiretório de evidências com display e perfil próprios.

```bash
make smoke SMOKE_PLAYER="$PLAYER"
make smoke-release SMOKE_PLAYER="$PLAYER" SMOKE_OUT=.quality/smoke-release
bash tools/smoke_m23.sh "$PLAYER"
bash tools/smoke_m42.sh "$PLAYER" .quality/m42 "$PROFILE_SRC"
bash tools/smoke_m42.sh "$PLAYER" .quality/prepare "$PROFILE_SRC" --prepare-fast
bash tools/smoke_m42.sh "$PLAYER" .quality/fast "$NEAR_MATCH_PROFILE" --fast
```

`PLAYER` é o caminho emitido pelo rebuild. `PROFILE_SRC` é uma cópia local de uma carreira criada no slot 1, com `prefs` e os arquivos binários de clube, jogadores, staff e usuário. O caminho histórico padrão é `.quality/career-boot87/before-reload`. O percurso completo rege a validação de partida e reload. `--prepare-fast` usa os mesmos cliques de avanço e grava um `next-match-profile` imediatamente antes do Match Day. Passe o caminho emitido como `NEAR_MATCH_PROFILE`. `--fast` retoma esse save, observa o início da partida na cadência normal e acelera o tempo após 50 ticks, com menos frames renderizados durante o restante da partida. Os checkpoints mantêm a resolução e a configuração gráfica do player. Ambos conferem o placar do fixture no save e no player reiniciado.

Guarde fora de `.quality/` os perfis de teste que pretende reutilizar após `make clean`.

```bash
bun test tools/rebuild.test.ts
make check-fast   # valida regras de staged/commit e roda os testes Python
make check        # suíte completa de testes unitários com Fixtures sintéticas
make audit        # audita cenas, scripts, shaders e plugins em unity-project/
make clean        # remove relatórios temporários em .quality/
```

## Documentação e governança

- [`AGENTS.md`](AGENTS.md) — regras do repositório, anti-drift e versionamento serial
- [`docs/UNITY_REBUILD_PLAN.md`](docs/UNITY_REBUILD_PLAN.md) — resultado da auditoria M0 e roadmap M0–M5
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — arquitetura da reconstrução Unity 6 + oráculo IL2CPP
- [`docs/QUALITY.md`](docs/QUALITY.md) — protocolo de qualidade e critérios de verificação
- [`.agents/skills/fcm26-roadmap-issues/SKILL.md`](.agents/skills/fcm26-roadmap-issues/SKILL.md) — padrão obrigatório para abertura e ordenação de issues de roadmap no GitHub
