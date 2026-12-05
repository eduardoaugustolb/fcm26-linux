#!/usr/bin/env python3
import os
from collections import Counter
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
blobs = {n: open(os.path.join(D, n), "rb").read()[10:] for n in names}

for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8", "H7CkYcD2Tb25PEow", "XZoxYiV4gvg6y4zF"]:
    b = np.frombuffer(blobs[n], np.uint8)
    L = len(b)
    print(f"\n== {n} (L={L})")
    # small-value bytes by position mod k
    for k in [2, 3, 4, 8, 16]:
        cnt = [int((b[i::k] < 8).sum()) for i in range(k)]
        tot = [len(b[i::k]) for i in range(k)]
        rates = [round(c/t*100, 1) for c, t in zip(cnt, tot)]
        print(f"  mod {k}: %bytes<8 per residue: {rates}")
    # small values by region (deciles)
    dec = np.array_split(b, 10)
    print("  %bytes<8 per decile:", [round(float((d < 8).mean()*100), 1) for d in dec])
    print("  %zeros per decile:", [round(float((d == 0).mean()*100), 1) for d in dec])
    # gaps between consecutive small values
    sv = np.flatnonzero(b < 8)
    gaps = np.diff(sv)
    print("  small-value gap hist (top):", Counter(gaps.tolist()).most_common(8))
    # value histogram of bytes at even/odd
    print("  even-pos top:", Counter(b[0::2].tolist()).most_common(5))
    print("  odd-pos top:", Counter(b[1::2].tolist()).most_common(5))

# tail comparison
A, B = blobs["mT57AE8iBQ36uqN8"], blobs["nk73wqdd0PxOJbc6"]
print("\ntails equal 12 bytes:", A[-12:] == B[-12:], A[-12:].hex())
C, Dd = blobs["sdN0s03ZdRDLwFZV"], blobs["SzpSEWOBqhLreMvJ"]
print("sdN0/Szp tails:", C[-16:].hex(), Dd[-16:].hex())
# where do mT57/nk73 differ? full diff map
n = min(len(A), len(B))
X = np.frombuffer(A[:n], np.uint8) ^ np.frombuffer(B[:n], np.uint8)
diff = np.flatnonzero(X)
print("num diff bytes:", len(diff), "first:", diff[:20].tolist(), "last:", diff[-10:].tolist())
# are diffs localized? histogram of diff positions per 10k
h = Counter((p // 10000) for p in diff.tolist())
print("diffs per 10k bucket:", sorted(h.items())[:20], "... total buckets:", len(h))
# same for sdN0/Szp
n2 = min(len(C), len(Dd))
X2 = np.frombuffer(C[:n2], np.uint8) ^ np.frombuffer(Dd[:n2], np.uint8)
diff2 = np.flatnonzero(X2)
print("sdN0/Szp num diff:", len(diff2), "first:", diff2[:20].tolist(), "last:", diff2[-10:].tolist())
h2 = Counter((p // 10000) for p in diff2.tolist())
print("sdN0/Szp diffs per 10k:", sorted(h2.items())[:15], "buckets:", len(h2))
