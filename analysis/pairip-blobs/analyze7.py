#!/usr/bin/env python3
import os, collections, math
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}
blobs = {n: d[10:] for n, d in raw.items()}

def lcs(a, b):
    n = min(len(a), len(b)); i = 0
    while i < n and a[-1-i] == b[-1-i]: i += 1
    return i

print("=== top pairwise longest common suffix (payload) ===")
res = sorted(((lcs(blobs[a], blobs[b]), a, b) for a in names for b in names if a != b), reverse=True)
for r in res[:12]: print(r)

print("\n=== do last-12-byte strings appear in other files? ===")
for n in names:
    tail = raw[n][-12:]
    hits = [m for m in names if m != n and tail in raw[m]]
    if hits: print(n, tail.hex(), "->", hits)

print("\n=== do last-16 / 4-byte tails repeat anywhere? ===")
for k in [4, 6, 8]:
    seen = collections.defaultdict(list)
    for n in names:
        seen[raw[n][-k:]].append(n)
    dups = {v: kk for v, kk in seen.items() if len(kk) > 1}
    print(f"last {k}B shared groups: {len(dups)}")
    for v, kk in list(dups.items())[:6]: print("   ", v.hex(), kk)

def hist(b):
    c = collections.Counter(b); n = len(b); e = n/256
    chi = sum((c.get(i,0)-e)**2/e for i in range(256))
    return chi, c.get(0,0)/n

print("\n=== same-nonce pair: D = C1^C2 histogram & chi2 ===")
for a, b in [("mT57AE8iBQ36uqN8","nk73wqdd0PxOJbc6"), ("sdN0s03ZdRDLwFZV","SzpSEWOBqhLreMvJ")]:
    n = min(len(blobs[a]), len(blobs[b]))
    D = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
    chi, zf = hist(D.tobytes())
    print(f"{a} vs {b}: n={n} chi2={chi:.0f} zeros={zf:.4f} (uniform expect {1/256:.4f})")
    print("   D value counts top:", collections.Counter(D.tolist()).most_common(8))
    # ASCII stretches in D
    s = bytes(D)
    txt = "".join(chr(c) if 32 <= c < 127 else "." for c in s)
    import re
    runs = [(m.start(), m.group()) for m in re.finditer(r"[ -~]{8,}", txt)]
    print("   ASCII runs in D:", runs[:8], "count:", len(runs))

print("\n=== chi2 of each file's ciphertext vs uniform (uniformity test) ===")
for n in names:
    chi, zf = hist(blobs[n])
    print(f"{n}: chi2={chi:.0f} zeros={zf:.4f} len={len(blobs[n])}")

print("\n=== chi2 of D for ALL pairs (same-nonce pairs should stand out if K identical) ===")
allres = []
for i, a in enumerate(names):
    for b in names[i+1:]:
        n = min(len(blobs[a]), len(blobs[b]))
        D = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
        chi, zf = hist(D.tobytes())
        allres.append((chi, zf, a, b))
allres.sort()
for r in allres[:6]: print("  lowest chi2:", r)
for r in allres[-4:]: print("  highest chi2:", r)
