#!/usr/bin/env python3
"""Parser/extractor dos contêineres PairIP (\x00IAP v2) do FCM26.

Observação importante (ver analysis/pairip-vm/notes.md, seção 6):
o payload dos blobs NÃO é decifrado em bloco pela libpairipcore. A VM
(0x4C540) lê o blob como uma *imagem de programa serializada e relocável*,
parseia campos/records via offsets, e reescreve in-place apenas os campos
que são ponteiros (15 campos / 68 bytes no blob XZox). Não há cifragem de
fluxo (AES/ChaCha/RC4) nem tabela de expansão de chave na biblioteca.

Por isso esta ferramenta NÃO decifra: ela documenta o formato, valida e
extrai as seções em claro (DEX embutido) e lista as regiões opacas.
"""
import argparse
import hashlib
import math
import os
import re
import struct
import sys
import zlib

MAGIC = b"\x00IAP"
HEADER_LEN = 10
# campos lidos pela própria VM (confirmados pelo trace do harness Unicorn)
FIELD_VERSION = 0x04      # u32 = 2
FIELD_U16_84 = 0x84       # u16
FIELD_U32_86 = 0x86       # u32
FIELD_U32_8A = 0x8A       # u32


def entropy(data):
    if not data:
        return 0.0
    hist = [0] * 256
    for b in data:
        hist[b] += 1
    n = len(data)
    return -sum((c / n) * math.log2(c / n) for c in hist if c)


def find_dex(data):
    """Localiza DEX íntegros em claro (magic + checksum + sha1)."""
    out = []
    for m in re.finditer(re.escape(b"dex\n"), data):
        off = m.start()
        if off + 0x70 > len(data):
            continue
        hdr = data[off:off + 0x70]
        if hdr[4:8] != b"035\x00":
            continue
        fsize, hsize, endian = struct.unpack_from("<III", hdr, 32)
        if hsize != 0x70 or endian != 0x12345678 or fsize < 0x70:
            continue
        body = data[off:off + fsize]
        stored_ck, = struct.unpack_from("<I", body, 8)
        calc_ck = zlib.adler32(body[12:]) & 0xFFFFFFFF
        sha1 = hashlib.sha1(body[32:]).digest()
        ok = (stored_ck == calc_ck) and (sha1 == body[12:32])
        out.append({
            "offset": off,
            "size": fsize,
            "adler_ok": stored_ck == calc_ck,
            "sha1_ok": sha1 == body[12:32],
            "valid": ok,
            "sha1": body[12:32].hex(),
        })
    return out


def zero_runs(data, minlen=8):
    return [(m.start(), m.end() - m.start()) for m in re.finditer(rb"\x00{%d,}" % minlen, data)]


def parse(path, verbose=False):
    data = open(path, "rb").read()
    info = {"file": os.path.basename(path), "size": len(data)}
    if data[:4] != MAGIC:
        info["error"] = "magic inválido"
        return info, data
    info["version"] = struct.unpack_from("<I", data, FIELD_VERSION)[0]
    info["flags"] = data[8:10].hex()
    info["bytes_10_17"] = data[10:18].hex()
    if len(data) > FIELD_U32_8A + 4:
        info["u16_84"] = struct.unpack_from("<H", data, FIELD_U16_84)[0]
        info["u32_86"] = struct.unpack_from("<I", data, FIELD_U32_86)[0]
        info["u32_8a"] = struct.unpack_from("<I", data, FIELD_U32_8A)[0]
    info["entropy"] = round(entropy(data), 4)
    dex = find_dex(data)
    info["dex"] = dex
    if dex:
        info["dex"] = dex
    info["zero_runs"] = zero_runs(data)
    if verbose:
        profile = []
        for off in range(0, len(data), 16384):
            profile.append((off, round(entropy(data[off:off + 16384]), 3)))
        info["entropy_profile"] = profile
    return info, data


def print_info(info):
    print(f"{info['file']}: {info['size']} B")
    if "error" in info:
        print("  erro:", info["error"])
        return
    print(f"  magic='\\0IAP' versão={info['version']} flags={info['flags']} "
          f"bytes10-17={info['bytes_10_17']}")
    if "u32_86" in info:
        print(f"  campos da VM: u16@0x84={info['u16_84']} "
              f"u32@0x86={info['u32_86']} u32@0x8A={info['u32_8a']}")
    print(f"  entropia={info['entropy']} runs>=8 zeros={len(info['zero_runs'])}")
    for d in info["dex"]:
        print(f"  DEX @0x{d['offset']:X} size={d['size']} "
              f"adler_ok={d['adler_ok']} sha1_ok={d['sha1_ok']} sha1={d['sha1']}")
    if "entropy_profile" in info:
        for off, e in info["entropy_profile"]:
            print(f"    entropia 0x{off:06X}: {e}")


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("path", nargs="+", help="blob(s) PairIP")
    ap.add_argument("--extract-dex", metavar="OUTDIR",
                    help="extrai os DEX em claro para OUTDIR")
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()

    files = []
    for p in args.path:
        if os.path.isdir(p):
            files += [os.path.join(p, f) for f in sorted(os.listdir(p))]
        else:
            files.append(p)

    if args.extract_dex:
        os.makedirs(args.extract_dex, exist_ok=True)

    for f in files:
        info, data = parse(f, args.verbose)
        print_info(info)
        if args.extract_dex:
            for d in info.get("dex", []):
                if not d["valid"]:
                    print(f"  (DEX @0x{d['offset']:X} ignorado: checksum/sha1 inválidos)")
                    continue
                out = os.path.join(args.extract_dex,
                                   f"{info['file']}.dex@0x{d['offset']:X}.dex")
                with open(out, "wb") as fh:
                    fh.write(data[d["offset"]:d["offset"] + d["size"]])
                print(f"  -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
