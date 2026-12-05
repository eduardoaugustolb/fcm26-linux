#!/usr/bin/env python3
import os, struct, collections, math
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

def ent(b):
    if not b: return 0.0
    c = collections.Counter(b); n = len(b)
    return -sum(v/n*math.log2(v/n) for v in c.values())

W = 256
print("=== low-entropy 256B windows per file (ent < 7.2) ===")
for n in names:
    b = raw[n]
    es = [(ent(b[i:i+W]), i) for i in range(0, len(b)-W, W)]
    low = [(round(e,2), i) for e, i in es if e < 7.2]
    # merge consecutive
    regions = []
    for e, i in low:
        if regions and i - regions[-1][1] <= W: regions[-1][1] = i+W; regions[-1][0]=min(regions[-1][0], e)
        else: regions.append([e, i, i+W])
    print(f"{n}: {len(regions)} low-ent regions:", [(r[1], r[2], r[0]) for r in regions[:8]])

print("\n=== XZox fine entropy map 187000..193500 (512B) ===")
xz = raw["XZoxYiV4gvg6y4zF"]
for i in range(187000, 193500, 512):
    print(f"  {i}: ent={ent(xz[i:i+512]):.2f}  head={xz[i:i+16].hex()}")

print("\n=== duplicate 16B blocks: what are they? ===")
for n in ["8bFbdtYzYSVckh2M", "XZoxYiV4gvg6y4zF"]:
    b = raw[n]
    pos = collections.defaultdict(list)
    for o in range(len(b)-16):
        pos[b[o:o+16]].append(o)
    reps = sorted([(v[0], v[1:]) for v in pos.values() if len(v) > 1], key=lambda t: t[0])
    print(f"\n{n}: {len(reps)} repeated 16B values")
    for first, others in reps[:12]:
        print(f"   first@{first} others={others[:5]} bytes={b[first:first+16].hex()}")
    # contiguous?
    print("   example: bytes at first:", raw[n][reps[0][0]:reps[0][0]+64].hex() if reps else "-")

print("\n=== search 16-byte duplicated value across files ===")
b = raw["8bFbdtYzYSVckh2M"]
pos = collections.defaultdict(list)
for o in range(len(b)-16):
    pos[b[o:o+16]].append(o)
for blk, offs in sorted(pos.items(), key=lambda kv: -len(kv[1]))[:8]:
    others = {m: raw[m].find(blk) for m in names}
    others = {m: o for m, o in others.items() if o >= 0}
    print(f"  {blk.hex()} in {len(offs)} places in 8bFb (e.g. {offs[:4]}); found in files: {list(others.items())[:6]}")
