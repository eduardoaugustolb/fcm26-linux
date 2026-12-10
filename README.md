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

## Requisitos e ferramentas no repositório

- Python 3.10+ (stdlib para auditoria/testes; `unicorn` + `capstone` para o oráculo IL2CPP)
- Unity Hub + Unity Editor `6000.0.63f1` com **Linux Build Support (IL2CPP/Mono)** (instalado localmente pelo usuário)
- `gh` CLI autenticado para rastreamento ordenado do roadmap

## Comandos principais

```bash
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
