#!/usr/bin/env python3
import os, collections, zlib, math
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

probe = raw["8bFbdtYzYSVckh2M"][43142:43142+256]

# 1. how many distinct shared chunks (>=64B) exist across the corpus?
CH = 64
index = collections.defaultdict(set)
for n in names:
    b = raw[n]
    for o in range(0, len(b)-CH):
        index[b[o:o+CH]].add(n)
shared = {k: v for k, v in index.items() if len(v) >= 2}
print(f"distinct 64B chunks shared by >=2 files: {len(shared)}")
bycount = collections.Counter(len(v) for v in shared.values())
print("distribution by #files:", dict(sorted(bycount.items())))

# 2. compressibility: shared chunk vs encrypted surroundings
def ratio(b):
    return len(zlib.compress(b, 9)) / len(b)
print("\n=== compressibility ===")
print("shared chunk (256B):", round(ratio(probe), 3))
for n, off in [("8bFbdtYzYSVckh2M", 43142), ("xrsZO3PB4uX8239a", 75328)]:
    b = raw[n]
    print(f"{n}: chunk={ratio(b[off:off+256]):.3f} before={ratio(b[off-1024:off]):.3f} after={ratio(b[off+256:off+1280]):.3f} header_region={ratio(b[10:282]):.3f}")

# 3. is the chunk present in extracted assets?
print("\n=== search chunk in repo data dirs ===")
chunk64 = probe[:64]
for root in ["assets/extracted", "extracted", "analysis"]:
    for dirpath, _, files in os.walk(root):
        for f in files:
            p = os.path.join(dirpath, f)
            try:
                if os.path.getsize(p) > 200_000_000: continue
                data = open(p, "rb").read()
            except Exception:
                continue
            if chunk64 in data:
                print("FOUND in", p, "at", data.find(chunk64))

# 4. where does the second copy sit in files that have it twice? relative to EOF
print("\n=== chunk occurrences per file (offset, dist-to-EOF) ===")
for n in names:
    b = raw[n]
    offs = []
    p = b.find(probe)
    while p >= 0:
        offs.append(p); p = b.find(probe, p+1)
    print(f"{n}: {[(o, len(b)-o) for o in offs]}")

# 5. does the chunk have internal structure? byte histogram / repeats
c = collections.Counter(probe)
print("\nchunk byte histogram top:", c.most_common(6), "distinct:", len(c))
# 16-byte sub-blocks
print("chunk as 16 x 16B:")
for i in range(0, 256, 16):
    print("   ", probe[i:i+16].hex())
