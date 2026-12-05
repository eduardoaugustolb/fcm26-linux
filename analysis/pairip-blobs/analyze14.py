#!/usr/bin/env python3
import os, struct, collections, zlib, lzma, bz2, math
try:
    import zstandard as zstd
    HAVE_ZSTD = True
except Exception:
    HAVE_ZSTD = False

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

MAGICS = {
    b"\x28\xb5\x2f\xfd": "zstd", b"\x1f\x8b": "gzip", b"\xfd7zXZ\x00": "xz",
    b"PK\x03\x04": "zip", b"\x78\x9c": "zlib", b"\x78\x01": "zlib-low",
    b"\x78\xda": "zlib-best", b"BZh": "bz2", b"\x04\x22\x4d\x18": "lz4",
    b"dex\n": "dex", b"\x7fELF": "elf", b"\x89PNG": "png", b"RIFF": "riff",
}
print("=== magic scan ===")
for n in names:
    hits = collections.Counter()
    b = raw[n]
    for m, label in MAGICS.items():
        c = b.count(m)
        if c: hits[label] = c
    print(f"{n}: {dict(hits)}")

# try decompressing the shared 256B block region from various offsets
print("\n=== decompress attempts around shared block in several files ===")
block = raw["xrsZO3PB4uX8239a"][75328:75328+256]
targets = [("xrsZO3PB4uX8239a", 75328), ("w3MZgKtNPcGtMWiw", 85598), ("oisM10VN95ladqit", 2123),
           ("sdN0s03ZdRDLwFZV", 13955), ("mT57AE8iBQ36uqN8", 45398)]
for n, off in targets:
    b = raw[n]
    got = []
    for start in range(max(0, off-4096), off+16):
        chunk = b[start:start+200000]
        for fn, label in [(lambda x: zlib.decompress(x), "zlib"), (lambda x: zlib.decompress(x, -15), "deflate"),
                          (lambda x: lzma.decompress(x), "lzma"), (lambda x: bz2.decompress(x), "bz2")]:
            try:
                out = fn(chunk); got.append((start, label, len(out)))
            except Exception: pass
        if HAVE_ZSTD:
            try:
                out = zstd.ZstdDecompressor().decompress(chunk); got.append((start, "zstd", len(out)))
            except Exception: pass
    print(f"{n}@{off}: {got[:6] if got else 'no decompression'}")

# does XZox's DEX-adjacent offset table appear in other files?
print("\n=== search XZox DEX-neighbour table in other blobs ===")
xz = raw["XZoxYiV4gvg6y4zF"]
table = xz[188108:188208]
print("table hex:", table[:64].hex())
for n in names:
    p = raw[n].find(table)
    if p >= 0: print(f"   found in {n} at {p}")
# also first 32 bytes of the table only
t16 = table[:32]
for n in names:
    p = raw[n].find(t16)
    if p >= 0: print(f"   [32B] found in {n} at {p}")

# is the shared 256B block present inside XZox's plaintext DEX?
print("\n=== shared block inside XZox DEX? ===")
print("   ", raw["XZoxYiV4gvg6y4zF"].find(block))

# entropy of the shared block region and its surroundings in each holder
def ent(b):
    if not b: return 0
    c = collections.Counter(b); n = len(b)
    return -sum(v/n*math.log2(v/n) for v in c.values())
print("\n=== entropy around shared block ===")
for n, off in targets:
    b = raw[n]
    print(f"{n}@{off}: before={ent(b[off-1024:off]):.2f} block={ent(b[off:off+256]):.2f} after={ent(b[off+256:off+1280]):.2f}")

# does the shared block look like a compressed sub-stream? check for internal structure
print("\n=== shared block content ===")
print(block.hex())
print("printable fraction:", sum(1 for c in block if 32 <= c < 127)/256)
