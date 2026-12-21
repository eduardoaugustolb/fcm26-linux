# Recompilação estática de quatro rotinas do MatchEngine

O [primeiro marco](https://github.com/eduardoaugustolb/fcm26-linux/issues/78) produz uma biblioteca Linux x86-64 a partir de instruções ARM64 do FCM26 1.1.7 (versão 50). Cada função recebe o contexto de registradores `Arm64Ctx` do [AndroidRecomp](https://github.com/sp00nznet/androidrecomp/tree/4a2004953e396fca04e940c300cad7c9f5fa77f3). O Unicorn executa as referências ARM em um processo de teste. A biblioteca gerada pode ser carregada sem o emulador.

## Executar

Use Linux x86-64 com glibc, Bun, Clang com suporte a ARM e AArch64, Python 3.10+ e `unzip`. Prepare as ferramentas uma vez com rede e execute os testes sintéticos sem dados do jogo.

```bash
bun run setup
make check
```

O primeiro comando baixa o tradutor e seu cabeçalho, Capstone 5.0.9, pyelftools 0.32 e Unicorn 2.1.4 em `.tools/static-oracle/`. Os hashes estão fixados em [toolchain.ts](../recomp/toolchain.ts) e são conferidos a cada uso. Os demais comandos funcionam offline.

Para a comparação real, use os dois pacotes locais da versão 1.1.7 (50). O XAPK testado forneceu apenas `armeabi-v7a`. A segunda biblioteca veio de `lib/arm64-v8a/` do APK de arquitetura da instalação local.

```bash
bun run build "$FCM26_XAPK" "$FCM26_ARM64_APK"
```

O build lê o split `config.armeabi_v7a.apk` do XAPK e a biblioteca de cada ABI nos APKs. A leitura tem limite de 80 MiB por entrada. O comando rejeita entradas ausentes, duplicadas e hashes desconhecidos antes da tradução. Também aceita os dois arquivos `libil2cpp.so` extraídos localmente.

```bash
export FCM26_ARMV7_SO="$PWD/extracted/native-full/lib/armeabi-v7a/libil2cpp.so"
export FCM26_ARM64_SO="/caminho/local/arm64-v8a/libil2cpp.so"
bun run build "$FCM26_ARMV7_SO" "$FCM26_ARM64_SO"
```

O build verifica o executável antes de publicar a saída privada em `build/linux-x86_64-*/`. A saída padrão contém apenas o caminho do diretório. Para repetir o teste em outro processo, mantenha `fcm26-smoke` e `libmatchengine.so` lado a lado em um Linux com glibc e `/proc` montado.

```bash
BUILD_DIR=$(bun run build "$FCM26_ARMV7_SO" "$FCM26_ARM64_SO")
"$BUILD_DIR/fcm26-smoke"
```

O teste confere a transição de pausa com os três valores medidos no oráculo. Não precisa de APK, Python, rede ou Unicorn em tempo de execução. O relatório `report.json` identifica os insumos, a revisão do tradutor, o compilador, os símbolos e as contagens por etapa. O C gerado e as cópias temporárias são descartados. Mantenha os resultados fora do Git.

## Limites de código ARM64

O [inventário](../recomp/inventory.ts) confere o endereço virtual e o offset de cada seção em um segmento `PT_LOAD` executável. Para a versão fixada, percorre os registros FDE de `.eh_frame`, que descrevem intervalos para o desenrolamento da pilha. O índice `.eh_frame_hdr` omite um intervalo de 4 bytes que começa no mesmo endereço de um registro vazio. O build descarta o registro vazio, ordena os demais e rejeita sobreposição ou limite divergente nas rotinas selecionadas.

| Seção | Intervalos não vazios | Bytes sem FDE | Rotinas recompiladas |
| --- | ---: | ---: | ---: |
| `.text` | 65.923 | 404 | 0 |
| `il2cpp` | 195.306 | 1.192 | 4 |

Os 261.229 intervalos são candidatos para análise. Um método pode abranger mais de um intervalo. A contagem não mede o percentual jogável. A seção `.plt` e segmentos sem essas seções ficam fora do levantamento.

Para reproduzir a referência independente de `frames.sha256` com LLVM, ordene os pares de RVA e tamanho como inteiros de 32 bits em little-endian. A verificação abaixo é opcional e usa somente o arquivo ARM64 local.

```bash
llvm-dwarfdump --eh-frame "$FCM26_ARM64_SO" | awk '/ FDE cie=/ {print $NF}' | bun -e '
const rows = (await Bun.stdin.text()).trim().split("\n")
  .map(row => row.slice(3).split("...").map(n => parseInt(n, 16)))
  .filter(([a,b]) => b > a).sort((a,b) => a[0] - b[0])
const pairs = Buffer.alloc(rows.length * 8)
rows.forEach(([a,b],i) => {
  pairs.writeUInt32LE(a, 8*i)
  pairs.writeUInt32LE(b-a, 8*i+4)
})
console.log(rows.length, Bun.SHA256.hash(pairs, "hex"))'
```

## O que a comparação prova

Os nomes são associações por comportamento e chamadas. Os endereços e tamanhos em [target.ts](../recomp/target.ts) valem somente para os dois binários identificados por SHA-256.

| Rotina | RVA ARMv7 | RVA ARM64 | Entradas sintéticas | Casos |
| --- | --- | --- | --- | ---: |
| GetMatchTime | `0xedc848` | `0x1e802f4` | Todos os padrões de 16 bits do contador e os dois estados de acréscimos | 131.072 |
| CatchupMod | `0xedc918` | `0x1e803c8` | Todos os pares de bytes do placar e os dois lados | 131.072 |
| IsPaused | `0xedc990` | `0x1e8040c` | Amostra de palavras distintas de 32 bits | 65.536 |
| Pause → IsPaused | `0xed12a0` | `0x1e7a834` | Escrita seguida de leitura na mesma instância, incluindo 0, 1, −1 e os extremos de 32 bits com sinal | 65.536 |

O [teste histórico](../tools/test_quicksim_oracle.py) usa o rótulo deslocado `QuickSimFixture` para o getter de pausa. A entrada de simulação chamada em `0xfacf50` fica em `0xed9f8c` no ARMv7 e está fora da amostra.

1. A ferramenta confere o hash de cada arquivo e o dos intervalos selecionados na seção executável `il2cpp`. O trecho ARMv7 de `CatchupMod` inclui o literal lido via PC. Os quatro intervalos ARM64 seguem os limites de `.eh_frame`.
2. O tradutor procura código em `.text` e `.plt`. A ferramenta cria um ELF temporário com os intervalos em `.text`, preserva as distâncias e confere cada byte. Exige tradução dos 47 endereços de instrução, sem funções substitutas, antes de compilar com Clang.
3. O [verificador](../oracle/matchengine.c) preenche os campos nos offsets de cada arquitetura. Compara os 16 bits de `GetMatchTime` entre ARMv7 e ARM64, os bits de ponto flutuante de `CatchupMod` em R0 e S0 e a palavra de `IsPaused`. O x86-64 precisa reproduzir os 32 bits de W0 ou S0 do ARM64.
4. Na [sequência de estado](https://github.com/eduardoaugustolb/fcm26-linux/issues/80), cada execução usa um objeto de 4 KiB. O teste compara a palavra gravada por `Pause` (ARMv7 em +0xbc e ARM64 em +0x144), confere os bytes vizinhos e chama `IsPaused` sem reinicializar a memória. Cada par de chamadas conta uma vez.
5. Uma divergência, um retorno ausente, uma alteração inesperada, um resultado constante ou uma contagem incompleta encerra a execução com erro. A aprovação exige 327.680 leituras independentes e 65.536 sequências de estado, com zero casos ignorados.

O verificador chama as funções em sequência. Ainda falta validar saltos entre métodos. A candidata a `Resume`, por exemplo, transfere controle para outra rotina após escrever no contador. Cenas, inicialização Android, saves e uma partida completa ficam fora da medição.
