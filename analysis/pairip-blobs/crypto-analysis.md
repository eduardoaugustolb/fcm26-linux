# Criptoanálise dos blobs PairIP (FCM26)

Análise estatística/criptográfica **local** dos 20 blobs em `analysis/pairip-blobs/raw/assets/`.
Sem emulador, sem executar o APK, sem rede. Ferramentas: Python 3 stdlib + numpy.

- Matriz de similaridade: `analysis/pairip-blobs/similarity.json` (gerada por `analyze.py`; 190 pares, campos `lcp`, `lcs`, `n_identical_regions>=16`, `bytes_identical_in_overlap`, `regions`).
- Scripts de suporte: `analysis/pairip-blobs/analyze.py` … `analyze18.py` (análises incrementais; `analyze.py` regenera a matriz).

## 1. Header (10 bytes, idêntico nos 20 arquivos)

```
00 49 41 50   magic "\0IAP"
02 00 00 00   versão 2 (LE)
08 07         flags/constante
```

- `08 07` **não tem correlação com o tamanho** do arquivo (tamanhos variam 97.401–298.269 B e todos os headers são iguais). Provável flags/sub-versão.
- Bytes 10–11 (2 B) variam por arquivo e são iguais **dentro** de cada par especial (`mT57`/`nk73`: `f0fc`; `sdN0`/`Szp`: `42d5`).

## 2. Matriz de similaridade (190 pares)

- **188/190 pares têm LCP = 0** — nenhum byte em comum na mesma posição.
- Apenas dois pares compartilham prefixo longo:
  - `mT57AE8iBQ36uqN8` | `nk73wqdd0PxOJbc6`: LCP 124 (134 contando o header); LCS 12.
  - `sdN0s03ZdRDLwFZV` | `SzpSEWOBqhLreMvJ`: LCP 122; LCS 0.
- Regiões idênticas ≥16 B existem **entre todos os 20 arquivos** (193 blocos de 64 B compartilhados por todos; 457 por ≥2), em offsets arbitrários com alinhamentos distintos (mod 16 diferentes). Maior corrida: 264 B (`fT1iAlb3hO0dXKEp@60428` == `sdN0s03ZdRDLwFZV@85367`). Bloco de 256 B `771f5538eac1e31b7d989a164281536…` aparece nos 20 (às vezes 2× no mesmo arquivo).
- **Implicação:** regiões idênticas com alinhamentos diferentes são incompatíveis com keystream dependente de posição e com ECB ⇒ essas regiões estão **em claro** no contêiner.

## 3. Hipótese de keystream fixo — REFUTADA

- XOR `C1⊕C2` dos pares especiais é praticamente uniforme (χ² 516 e 440; ~0,57% de zeros vs 0,39% esperado), sem zeros longos além do prefixo (runs ≥4 de `0x00`: 9 em mT57/nk73, 3 em sdN0/Szp) e sem texto ASCII revelador.
- Crib dragging com `pairip`, `license`, `signature`, `check`, `dex\n035,`, `Ljava/` etc. não produz plaintext convincente — só falso-positivo na região do zero-run (`dex\n035\x00` @754 → `dex\n035q`).
- Por offset, os 20 arquivos têm ~19 valores distintos (máx. 6 arquivos com o mesmo byte); autocorrelação sem pico em lag 2 (2,29/256; nada de período).
- **Não há keystream global compartilhado.** A igualdade dos prefixos dos 2 pares especiais explica-se por *plaintext idêntico + nonce/chave iguais* (reuso), não por keystream fixo.
  - Nota: o vault (`vault/10 - REA/REA - Pilha de Proteção.md`) chama os bytes 12–27 de "nonce" e fala em "pares de nonce colidido". A leitura correta: esses bytes variam por arquivo; os "pares" são coincidências de **conteúdo compartilhado em claro**, não colisão de nonce. O blob `assets/8bFbdtYzYSVckh2M` (offset 49094 do APK) armazena esse bloco de 256 B sem compressão — não é texto plano do APK.

## 4. Estrutura do payload

- `len − 10` **não é múltiplo de 16 nem de 4** (mod 16 varia 0–15; mod 4, 0–3); `len − 44` também não. ⇒ stream cipher/AEAD sem padding; não CBC/ECB com padding.
- **Contêiner com seções em claro:** além dos chunks compartilhados, `XZoxYiV4gvg6y4zF` contém um **DEX íntegro em texto plano** no offset 188208: magic `dex\n035\0`, checksum Adler-32 `0xe2e3ccac` **válido**, SHA-1 `f0fc02d1b90dd1614731530f810d3f57ac07a`, file_size 3720, header_size 112, endian_tag 0x12345678, map_off 3560, string_ids 70 @112. Strings reais: `Landroid/app/Activity;`, `Landroid/content/Context;`, `Landroid/os/Bundle;`, `IQaSfySBHrP`, trechos `...e/android/play/c...` e `...ity3d/player/a/V...`. Entropia da região 4,967 (vs 7,936 do arquivo). Antes do DEX há uma **tabela de offsets LE32 crescentes** (0x64b, 0x69d, 0x6e3, … 0x967) em ~188124–188208. Nenhum outro blob contém `dex\n` nem strings do DEX.
- **Bulk de alta entropia não é uniforme:** χ² dos ciphertexts individuais = 31,3–80,2 (dof 255) — muito acima do uniforme. Byte 0 = 3,4% (8,7× o uniforme); excesso de 1–4 (~1% cada), 7,8, 120–128; runs de 3–8 zeros consecutivos muito acima do acaso (41 runs de 8 zeros em 128 KB), **sem alinhamento mod 8/16**. χ² do XOR entre pares: 258–5172. Igualdade byte-a-byte em lag 1 = 2,11× (8bFb) e 2,61× (mT57) — correlação no payload; XOR cai para 1,17/1,30.
- Descompressão do bulk (zlib, raw-deflate, gzip, bz2, lzma em ~20.000 offsets) falhou; `zstandard` não instalado; `lz4`/`brotli`/`lzham` não testados. O bloco compartilhado de 256 B tem razão zlib 1,043 (não comprimível).
- **Hipótese de contêiner (não confirmada):** header fixo de 10 B + seções majoritariamente de alta entropia (possivelmente transformadas por stream cipher não uniforme ou codificação própria) + seções em claro (chunks compartilhados, tabela de offsets, o DEX de XZox, rodapé de 12 B em mT57/nk73).

## 5. Conclusões

1. **Keystream fixo/global: não existe.** Refutado por XOR, crib dragging, autocorrelação e por regiões idênticas com alinhamentos diferentes entre arquivos.
2. **Plaintext cifrado não recuperável sem a chave:** os payloads não são saída uniforme de AEAD (χ² elevado, runs anômalos), mas não há plaintext conhecido nem keystream observável; crib dragging não produziu nada.
3. **Formato aparente:** contêiner `\0IAP` v2 — header fixo de 10 B (`08 07` = flags, não tamanho) + seções; parte em claro (chunks compartilhados por todos os blobs, tabela de offsets, um DEX completo em XZox), parte de alta entropia **não uniforme** (incompatível com AEAD/keystream padrão — provável codificação/compressão própria do PairIP).
4. A leitura de "nonce colidido" do vault está **incorreta**: os bytes 12–27 variam por arquivo; as igualdades vêm de conteúdo compartilhado em claro.
