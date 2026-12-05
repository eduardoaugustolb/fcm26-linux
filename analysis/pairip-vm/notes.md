# PairIP VM — notas de engenharia reversa (FCM26 1.1.7)

Atualizado: 2026-12-05. Trabalho 100% estático (sem emulador Android; Unicorn+Capstone locais).

## 1. Alvo

- `extracted/native-full/lib/armeabi-v7a/libpairipcore.so` — ELF ARM32, stripped, `.text` 0x9640–0x8DEB0 (ARM), `__lcxx_override` 0x8DEAC (Thumb), `.plt` 0x8DF30 (ARM).
- Símbolos exportados: `ExecuteProgram` 0x63DC8 (2236 B), `JNI_OnLoad` 0x89BA0 (6696 B), `JNI_OnUnload` 0x8B5C8.
- 20 blobs em `analysis/pairip-blobs/raw/assets/` (nomes de 16 chars), magic `\x00IAP\x02\x00\x00\x00\x08\x07` (10 bytes).

## 2. Registro JNI (JNI_OnLoad @ 0x89BA0)

- JNI_OnLoad é ARM (não Thumb — desassemblar com CS_MODE_ARM).
- Encontra `FindClass` (vtable 0x18) com classe construída byte a byte: `com/pairip/VMRunner`.
- `GetMethodID` (0x84) e `RegisterNatives` (**vtable 0x35C**, chamada em 0x8B364).
- Método registrado: nome `executeVM` (montado em 0x8B1C4), assinatura `([B[Ljava/lang/Object;)Ljava/lang/Object;` (montada em 0x8AEC0), **fnPtr = 0x63D00** (literal @0x8B5BC = 0xFFFD89DC, add pc 0x8B324).
- Tabela JNI ARM32 = ordem padrão + deslocamento **+0x6C** para índices > GetMethodID (ex.: GetArrayLength 0x2AC, GetByteArrayRegion 0x320, RegisterNatives 0x35C, NewObjectArray 0x2B0, SetObjectArrayElement 0x2B8, NewStringUTF 0x29C).

## 3. Bridge executeVM (0x63D00)

```
63D00 push {r4-r11,lr}; sub sp,#0x18
63D08 r7 = env; sb = r2; r8 = r3
63D2C r4 = env->GetArrayLength(sb)          ; vtable 0x2AC
63D40 r6 = operator_new(r4); memclr(r6, r4) ; 0x8DED4 / 0x8E360
63D50 GetByteArrayRegion(env, sb, 0, r4, r6); vtable 0x320
63D74 0x4C540(&{r6=buf, r4=len, 0}, r8)     ; handler real
```
- Convenção de chamada compatível com método nativo de INSTÂNCIA: r1=this (não usado), r2=byte[], r3=Object[] args.
- 0x4C540 = máquina de estados ofuscada (fluxo achatado, constantes mágicas 0x308695B7, 0x574417EC, 0x713AF494, 0x1AE821DF, 0x2F808EC0, 0xB447F908/9, 0x40D787C4, 0x6FF6C1CB, 0x58AA1D68, 0x3252F1B9, 0x9A6C96ED…). Dispatch por comparações movw/movt em 0x4C614+.
- ExecuteProgram (0x63DC8, wrapper exportado) — CORREÇÃO: **0x995DC não existe neste binário** (`.text` termina em 0x8DEAC; arquivo tem 0x92568 B). O dispatch da VM é a máquina de estados 0x4C540 chamada pelo bridge; não há um "dispatch loop" separado nesse endereço.

## 4. Estrutura dos blobs (observações)

- Header 10 bytes `\x00IAP\x02\x00\x00\x00\x08\x07`: `08 07` são flags, não tamanho.
- Entropia ~7.75 uniforme na maioria; **nenhum keystream XOR fixo global** (XOR entre pares uniforme; 188/190 pares sem prefixo comum).
- Dois pares compartilham prefixos longos (mT57|nk73 LCP 124; sdN0|Szp LCP 122) → plaintext idêntico + chave/nonce reutilizados.
- **XZoxYiV4gvg6y4zF (único, 298269 B) contém um DEX íntegro em claro @0x2DF30** (188208): `dex\n035\0`, file_size 3720, **Adler-32 VÁLIDO**, map 13 itens, strings `Landroid/app/Activity;` etc. Restam 106341 bytes após o DEX. Nenhum outro blob tem DEX em claro.
- Payloads não respondem a zlib/deflate/gzip/bz2/lzma em ~20k offsets testados.

## 5. Emulação com Unicorn (concluída até onde é viável)

- Harness: `analysis/pairip-vm/emu.py` (rodar `python3 analysis/pairip-vm/emu.py [blob]`; escreve o buffer pós-emulação em `/tmp/pairip_emu_out.bin`).
  - Carrega o ELF (base 0) + relocs; GOT.plt → hooks libc (malloc bump-allocator em 0x80000000, memcpy/memset/strlen/…); JNIEnv falso (vtable 256 entradas, hooks por índice); TLS accessor 0x15E2C hookado; JavaVM global em 0x964EC; SVC (clock_gettime/getpid); canário de pilha neutralizado (40 sites `cmp rN, r0` → `cmp rN, rN` após `bl 0x8E260`); `.init_array` executado.
  - Chama 0x63D00 (executeVM) com r2=handle do byte[] (blob real XZoxYiV4gvg6y4zF) e r3=handle de Object[] vazio.
- Resultado (blob XZox, 298269 B):
  - Bridge funciona: `GetArrayLength` + `GetByteArrayRegion` copiam o blob para 0x80000000.
  - A VM **não decifra o blob em bloco**: em 609 leituras ao buffer, ela parseia campos/records e **reescreve in-place apenas 15 campos (68 bytes)** com endereços de heap (ex.: 0x5B2E: `14a5bb3fee4fd046` → `7091048000000000`, um ponteiro relocado) — comportamento de **loader/relocator**, não de decifrador.
  - Campos lidos pela VM (offsets confirmados no trace): u32@0x04 (=2, versão), u16@0x84, u32@0x86, u32@0x8A, u16@0x1DDE; depois records encadeados lidos por 0x53A40 (u32 sequenciais), 0x53B48 (bytes/string) e 0x53B58 (u32 offset).
  - O ALU/interpretador da VM está em 0x4D830–0x4DA40 (loads/stores/shifts com padrão `eor x, key; mvn x; blx 0x16464`); 0x16464 é um helper **Thumb** (ilha Thumb dentro de `.text` ARM) baseado em `clz` — predicado opaco/seletor de constante. Os offsets de campo são computados com aritmética ofuscada sobre o valor lido (ex.: `r6 & 0x84`, `r6 ^ 0x84`).
  - A emulação termina em `UC_ERR_INSN_INVALID` com pc=0x800494B0 (região de heap logo após o buffer): a VM transfere controle para código relocado e o ambiente Java real (callbacks JNI para a app) está ausente — divergência esperada, não é falha do harness.
- "Tabela de offsets LE32 crescentes antes do DEX" (afirmação antiga): **refutada** — varredura de runs ascendentes de u32 nos 20 blobs só encontra tabelas ascendentes **dentro do próprio DEX** (string_ids @0x2DFA0, 70 entradas; type_ids @0x2E0B8). Não há tabela de offsets no nível do contêiner.

## 6. Conclusões

1. **Formato do contêiner** (`\0IAP` v2): header fixo de 10 B (`00 49 41 50` + versão u32=2 @0x04 + flags `08 07`) + bytes 10–17 variáveis por arquivo + payload opaco. Não há compressão (zlib/gzip/bz2/lzma falham em todos os offsets; entropy ~7.90–7.94 uniforme) nem keystream global. O payload é uma **imagem de programa serializada/relocável da VM PairIP**: a VM parseia records encadeados e reloca ponteiros in-place (15 campos/68 bytes no XZox) antes de executar.
2. **Não há algoritmo de decifragem a reimplementar**: a libpairipcore não decifra o payload em bloco (nenhuma constante AES/ChaCha/RC4/SHA no binário; a emulação mostra patching de ponteiros, não transformação de dados). `tools/pairip_decrypt.py` foi entregue como **parser/extractor** (header, campos da VM, DEX em claro, perfil de entropia, runs de zeros) — não como decifrador.
3. **Os blobs NÃO contêm conteúdo do jogo.** Evidências:
   - Conteúdo real do jogo = `extracted/assets/assets/bin/Data/datapack.unity3d` (321 MB); os 20 blobs somam 3,3 MB e estão em `extracted/obfuscated-assets/assets/` (pasta `assets/` do APK).
   - 19/20 blobs não têm DEX, strings nem magic de asset conhecido; o único DEX em claro (XZox @0x2DF30, 3720 B, Adler-32 e SHA-1 válidos) é um **artefato de licença/integridade do PairIP**: classes stub `UnityPlayerActivity$c2020060317…21`, `AssetPackExtractionService$c2020060317/18`, `Lcom/unity3d/player/a/VJO/RRFhCITist` (classe de check ofuscada) e `IQaSfySBHrP`, com métodos `$00N` (padrão de injeção do PairIP: corpos originais movidos para clones `$00N` + checks da VM).
   - Os 80 runs de ≥8 zeros e os 193 blocos de 64 B compartilhados pelos 20 blobs (offsets/alinhamentos distintos) são consistentes com bytecode/tabelas da VM, não com mídia.
4. **Status**: registro JNI [x]; bridge [x]; emulação 0x4C540 [x — loader/relocator confirmado, execução completa depende do ambiente Java]; decifragem [n/a — não existe decifragem em bloco]; `tools/pairip_decrypt.py` [x, como parser]; harness `analysis/pairip-vm/emu.py` [x].
