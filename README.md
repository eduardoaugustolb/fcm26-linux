# FCM26 Linux

Recompilador estático experimental para **Football Club Manager 26**. O build traduz instruções ARM64 de `libil2cpp.so` para C, compila o resultado com Clang para Linux x86-64 e verifica o comportamento com os binários ARM64 e ARMv7 da versão 1.1.7 (50).

**Ainda não dá para jogar.** A saída atual é uma biblioteca nativa com quatro rotinas do MatchEngine e um executável que testa a pausa. O carregamento do aplicativo, a janela e a partida completa estão no [roteiro](docs/ROADMAP.md).

## Testar sem o jogo

Use Linux x86-64 com glibc, Bun, Python 3.10+, Git, Make, `unzip` e Clang com suporte a ARM, AArch64 e x86-64. O CI usa Bun 1.4.2 e Python 3.12.

```bash
bun run setup
make check
```

O primeiro comando baixa ferramentas com versões e hashes fixados. Depois disso, os testes sintéticos funcionam sem rede, Editor Unity ou instalação Android. Os testes de referência que exigem o arquivo ARMv7 são identificados como ignorados quando ele está ausente.

## Recompilar a partir dos seus arquivos

Use cópias locais autorizadas da **mesma versão**. São necessárias as duas arquiteturas. O XAPK testado contém apenas ARMv7. O segundo arquivo vem do pacote ARM64 da instalação correspondente.

| Argumento | Entrada local | Função |
| --- | --- | --- |
| 1 | XAPK com `config.armeabi_v7a.apk`, APK ARMv7 ou `libil2cpp.so` ARMv7 | Referência independente |
| 2 | APK com `lib/arm64-v8a/libil2cpp.so`, XAPK com o split ARM64 ou `libil2cpp.so` ARM64 | Código de origem e segunda referência |

```bash
export FCM26_XAPK="/caminho/local/FCM26.xapk"
export FCM26_ARM64_APK="/caminho/local/split_config.arm64_v8a.apk"
BUILD_DIR=$(bun run build "$FCM26_XAPK" "$FCM26_ARM64_APK") &&
  make smoke BUILD_DIR="$BUILD_DIR"
```

Com as duas bibliotecas já extraídas, também é possível exportar `FCM26_ARMV7_SO` e `FCM26_ARM64_SO` e rodar `bun run build` sem argumentos. O build valida os arquivos antes de usar o tradutor. Um XAPK com apenas uma arquitetura é insuficiente.

Um resultado aprovado em `build/linux-x86_64-*/` contém `libmatchengine.so`, `fcm26-smoke`, a licença do AndroidRecomp e `report.json`. O processo de teste imprime `IsPaused 0 -> 1, contador 1`. Ele roda com a biblioteca ao lado, sem Unicorn ou os pacotes.

## O que foi verificado

| Medição | Resultado na versão 1.1.7 (50) |
| --- | ---: |
| Intervalos não vazios na seção `il2cpp` | 195.306 |
| Rotinas traduzidas, compiladas e comparadas | 4 |
| Instruções ARM64 traduzidas nessas rotinas | 47 |
| Leituras individuais em objetos sintéticos | 327.680 |
| Sequências de escrita e leitura da pausa | 65.536 |

O build exige zero divergências nos 393.216 casos. A quantidade de intervalos de código não indica quanto do jogo já funciona. Consulte a [arquitetura](docs/ARCHITECTURE.md), os [limites da verificação](docs/STATIC_RECOMP.md) e as [regras de contribuição](CONTRIBUTING.md).

## Histórico e atribuição

O rebuild Unity e seus patches C# estão preservados na [tag `v1-unity-rebuild-archive`](https://github.com/eduardoaugustolb/fcm26-linux/tree/v1-unity-rebuild-archive) e na branch `archive/unity-rebuild`. Mantenha os saves e diretórios de trabalho antigos intactos. A recompilação estática usa uma pasta nova por execução.

O jogo original é de **Gameplay Group / GoPlayGames**. Este projeto independente distribui apenas ferramentas e testes. Mantenha pacotes, dados, saves, código gerado e binários de saída em sua máquina. Veja [créditos](CREDITS.md), [aviso](NOTICE.md) e [licença](LICENSE).
