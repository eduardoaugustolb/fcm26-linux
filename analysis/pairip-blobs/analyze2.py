#!/usr/bin/env python3
import os, itertools, re
from collections import Counter
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
blobs = {n: open(os.path.join(D, n), "rb").read()[10:] for n in names}

# Test A: per-offset count of zero bytes across all 20 files
minlen = min(map(len, blobs.values()))
M = np.stack([np.frombuffer(blobs[n][:minlen], np.uint8) for n in names])
zero_per_offset = (M == 0).sum(axis=0)
print("max files sharing byte 0 at same offset:", zero_per_offset.max(),
      "at offsets:", np.flatnonzero(zero_per_offset == zero_per_offset.max())[:20].tolist())
print("mean zeros per offset:", zero_per_offset.mean(), "(uniform expect 20/256=0.078)")
top = np.argsort(zero_per_offset)[-15:]
print("top offsets by zero count:", [(int(o), int(zero_per_offset[o])) for o in top])

# Test B: total zero count in C1^C2 for all pairs vs expected
print("\n--- zeros in pairwise XOR ---")
tot = []
for a, b in itertools.combinations(names, 2):
    n = min(len(blobs[a]), len(blobs[b]))
    X = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
    tot.append((int((X == 0).sum()), n, a, b))
tot.sort(reverse=True)
exp = 20 * 19 / 2
print("expected zeros per pair (uniform):", minlen / 256)
for t in tot[:8]: print(t)
print("median zeros per pair:", sorted(t for t, *_ in tot)[len(tot)//2])

# Test C: byte-value histogram per file — is 00 excess at fixed offsets or spread?
c0 = Counter()
for n in names:
    arr = np.frombuffer(blobs[n], np.uint8)
    c0[n] = int((arr == 0).sum())
print("\nzeros per file:", c0)

# Test D: strict crib drag on the two keystream-sharing pairs
pairs = [("mT57AE8iBQ36uqN8", "nk73wqdd0PxOJbc6"), ("sdN0s03ZdRDLwFZV", "SzpSEWOBqhLreMvJ")]
textish = np.zeros(256, bool)
textish[32:127] = True
letters = np.zeros(256, bool)
letters[65:91] = letters[97:123] = letters[48:58] = True
letters[32] = letters[95] = letters[45] = letters[46] = letters[47] = True  # space _ - . /
cribs = [b"pairip", b"license", b"signature", b"check", b"Certificate", b"com.pairip",
         b"Ljava/", b"google", b"android", b"classes", b"dex\n035\x00", b"PK\x03\x04",
         b"manifest", b"verify", b"integrity", b"licensing", b"LICENSEKEY", b"http"]
for a, b in pairs:
    n = min(len(blobs[a]), len(blobs[b]))
    X = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
    print(f"\n== pair {a} / {b} (n={n})")
    for w in cribs:
        W = np.frombuffer(w, np.uint8)
        L = len(w)
        ok = np.ones(n - L + 1, bool)
        for k in range(L):
            ok &= letters[X[k:n - L + 1 + k] ^ W[k]]
        for i in np.flatnonzero(ok):
            r = bytes(X[i:i+L] ^ W)
            print(f"  crib {w!r} @ {i} -> {r!r}")

# Test E: structure of the identical-prefix pair — dump XOR differences map
a, b = pairs[0]
n = min(len(blobs[a]), len(blobs[b]))
X = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
nz = np.flatnonzero(X)
print("\nfirst diffs positions:", nz[:30].tolist())
print("num differing bytes:", len(nz), "of", n)
# gaps between diffs
print("diff density per 10k:", [int(((nz >= i) & (nz < i+10000)).sum()) for i in range(0, 260000, 10000)])

# Test F: check last-12-bytes claim and whether suffix looks like a checksum
for nme in names:
    pass
A, B = blobs["mT57AE8iBQ36uqN8"], blobs["nk73wqdd0PxOJbc6"]
print("\nlast 16 mT57:", A[-16:].hex(), "\nlast 16 nk73:", B[-16:].hex())
print("first 32 payload mT57:", A[:32].hex())
print("first 32 payload nk73:", B[:32].hex())
