#!/usr/bin/env python3
import os, struct, collections, hashlib, math
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

def ent(b):
    if not b: return 0
    c = collections.Counter(b); n = len(b)
    return -sum(v/n*math.log2(v/n) for v in c.values())

# 1. region around DEX in XZox
d = raw["XZoxYiV4gvg6y4zF"]
i = d.find(b"dex\n")
fsize = struct.unpack("<I", d[i+32:i+36])[0]
print(f"XZox DEX at {i}, size {fsize}, ends {i+fsize}")
print("before (187960-188216):")
for off in range(187960, 188216, 32):
    print(f"  {off:06x} {d[off:off+32].hex()}")
print("after DEX:")
for off in range(i+fsize, i+fsize+128, 32):
    print(f"  {off:06x} {d[off:off+32].hex()}")

# 2. does the DEX plaintext appear (identical bytes) in other blobs?
print("\n=== search DEX plaintext chunks in all blobs ===")
dex = d[i:i+fsize]
for probe_off in [0, 512, 1024, 2048, 3000]:
    probe = dex[probe_off:probe_off+32]
    hits = []
    for n in names:
        p = raw[n].find(probe)
        if p >= 0: hits.append((n, p))
    print(f"DEX chunk@{probe_off}: {hits}")

# 3. ECB test: duplicate 16-byte blocks within each file
print("\n=== duplicate 16B blocks (ECB indicator) ===")
for n in names:
    b = raw[n]
    c = collections.Counter(b[j:j+16] for j in range(0, len(b)-16))
    dups = sum(v-1 for v in c.values() if v > 1)
    print(f"{n}: duplicate 16B blocks={dups} (expect ~0 for CTR/GCM)")

# 4. do the shared cross-file runs lie inside DEX/plaintext regions?
print("\n=== shared 256B runs: where do they sit? ===")
CH = 64
index = {}
for n in names:
    b = raw[n]
    for o in range(0, len(b)-CH, CH):
        index.setdefault(hashlib.sha1(b[o:o+CH]).digest()[:12], []).append((n, o))
runs = []
for h, locs in index.items():
    for a in range(len(locs)):
        for b2 in range(a+1, len(locs)):
            if locs[a][0] != locs[b2][0]:
                runs.append((locs[a], locs[b2]))
# extend
ext = []
for A, B in runs:
    la, lb = A[1], B[1]
    n = 0
    while (raw[A[0]][la+n:la+n+CH] == raw[B[0]][lb+n:lb+n+CH]) and la+n+CH <= len(raw[A[0]]) and lb+n+CH <= len(raw[B[0]]):
        n += CH
    if n >= 128: ext.append((n, A, B))
ext.sort(reverse=True)
for n, A, B in ext[:12]:
    print(f"  len={n} {A[0]}@{A[1]} == {B[0]}@{B[1]}  (XZox DEX region: {i}..{i+fsize})")
    print(f"     hex head: {raw[A[0]][A[1]:A[1]+32].hex()}")

# 5. compare the same shared-run content with XOR-of-files view: are these regions identical in *ciphertext*?
print("\n=== sanity: check if shared run is identical in both files byte-for-byte ===")
if ext:
    n, A, B = ext[0]
    same = raw[A[0]][A[1]:A[1]+n] == raw[B[0]][B[1]:B[1]+n]
    print("  identical:", same, "entropy:", round(ent(raw[A[0]][A[1]:A[1]+n]), 3))
