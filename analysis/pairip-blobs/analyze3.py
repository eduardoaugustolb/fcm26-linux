#!/usr/bin/env python3
import os, itertools
from collections import Counter
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
blobs = {n: open(os.path.join(D, n), "rb").read()[10:] for n in names}
L = min(map(len, blobs.values()))
M = np.stack([np.frombuffer(blobs[n][:L], np.uint8) for n in names]).astype(np.int16)

Z = (M == 0)
print("zeros per file (truncated to L):", {n: int(Z[i].sum()) for i, n in enumerate(names)})

# pair co-zero count vs expected
exp = (Z.sum(axis=1)[:, None] * Z.sum(axis=1)[None, :] / L)
print("\nco-zero counts (actual / expected) top 25:")
rows = []
for i in range(len(names)):
    for j in range(i+1, len(names)):
        a = int((Z[i] & Z[j]).sum())
        rows.append((a, round(a/exp[i,j], 2), names[i], names[j]))
rows.sort(reverse=True)
for r in rows[:25]: print(r)
print("\nmedian ratio:", sorted(x[1] for x in rows)[len(rows)//2])

# zero run structure inside one file
def runs(mask):
    idx = np.flatnonzero(np.diff(np.concatenate(([0], mask.view(np.int8), [0]))))
    return [(int(s), int(e)) for s, e in zip(idx[::2], idx[1::2]) if e - s >= 4]
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8", "H7CkYcD2Tb25PEow"]:
    z = (np.frombuffer(blobs[n], np.uint8) == 0)
    rr = runs(z)
    print(f"\n{n}: zero-runs>=4: {len(rr)} total zeros {int(z.sum())} largest {sorted((e-s for s,e in rr), reverse=True)[:10]}")
    print("  first runs:", rr[:15])

# periodicity check (Kasiski): repeated 4-grams distances in ciphertext
print("\n--- periodicity ---")
for n in names[:6]:
    b = blobs[n]
    pos = {}
    for i in range(len(b)-3):
        pos.setdefault(b[i:i+4], []).append(i)
    dists = Counter()
    for k, v in pos.items():
        if 1 < len(v) <= 20:
            for a, c in zip(v, v[1:]):
                dists[c-a] += 1
    common = dists.most_common(8)
    g = Counter()
    for dd, _ in common:
        for f in range(2, 33):
            if dd % f == 0: g[f] += 1
    print(n, "top distances:", common[:5], "divisor scores:", g.most_common(5))

# autocorrelation of byte equality at lag d (Hamming)
print("\n--- lag correlation (equal-byte rate vs expected 1/256) ---")
for n in names[:4]:
    b = np.frombuffer(blobs[n], np.uint8)
    rates = []
    for lag in [1,2,4,8,16,32,64,128,256,512,1024]:
        if lag < len(b):
            r = float((b[:-lag] == b[lag:]).mean())
            rates.append((lag, round(r*256, 2)))
    print(n, rates)
