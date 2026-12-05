#!/usr/bin/env python3
import os, itertools
from collections import Counter
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
blobs = {n: open(os.path.join(D, n), "rb").read()[10:] for n in names}
L = min(map(len, blobs.values()))
M = np.stack([np.frombuffer(blobs[n][:L], np.uint8) for n in names])

# 1) per-offset: how many distinct byte values across the 20 files
distinct = np.array([len(set(M[:, i].tolist())) for i in range(L)])
print("mean distinct values per offset:", distinct.mean(), "(uniform-ish expect ~20)")
print("offsets where ALL 20 files agree:", int((distinct == 1).sum()))
print("offsets where >=15 agree:", int((distinct <= 5).sum()))
print("offsets where <=5 distinct:", int((distinct <= 5).sum()))
agree_all = np.flatnonzero(distinct == 1)
print("first such offsets:", agree_all[:30].tolist())
if len(agree_all):
    vals = Counter(int(M[0, i]) for i in agree_all)
    print("common values at those offsets:", vals.most_common(10))

# 2) XOR of ALL files together (pairwise) — under global K, XOR of all should be P1^P2^...^P20
xor_all = np.bitwise_xor.reduce(M.astype(np.uint8))
print("\nXOR-all zeros:", int((xor_all == 0).sum()), "of", L, "(expected", L/256, ")")
print("value histogram of xor_all top:", Counter(xor_all.tolist()).most_common(8))

# 3) full byte histogram of one file
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8"]:
    h = Counter(blobs[n])
    print(f"\nhist {n}: top {h.most_common(10)}")
    print("  zeros fraction", h[0]/len(blobs[n]), "uniform would be", 1/256)

# 4) hexdump first 160 bytes of 4 files to eyeball structure
for n in ["mT57AE8iBQ36uqN8", "nk73wqdd0PxOJbc6", "sdN0s03ZdRDLwFZV", "SzpSEWOBqhLreMvJ", "8bFbdtYzYSVckh2M"]:
    print(f"\n{n}:")
    b = blobs[n][:160]
    for i in range(0, 160, 32):
        print(f"  {i:04x} {b[i:i+32].hex()}")

# 5) where are the zeros located in one file? by 4KB block
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8", "H7CkYcD2Tb25PEow"]:
    z = (np.frombuffer(blobs[n], np.uint8) == 0)
    blocks = [int(z[i:i+4096].sum()) for i in range(0, len(z), 4096)]
    print(f"\nzero/4KB blocks {n}:", blocks)
