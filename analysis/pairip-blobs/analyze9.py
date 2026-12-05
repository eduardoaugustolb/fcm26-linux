#!/usr/bin/env python3
import os, collections, zlib, itertools
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}
blobs = {n: d[10:] for n, d in raw.items()}

print("=== bytes[10:12] vs nonce relation ===")
for n in names:
    d = raw[n]
    f = d[10:12]; nonce = d[12:28]
    x = bytes(a ^ b for a, b in zip(f, nonce[:2]))
    s = sum(nonce) & 0xFFFF
    crc = zlib.crc32(nonce) & 0xFFFF
    print(f"{n}: f={f.hex()} f^nonce[:2]={x.hex()} sum16={s:04x} crc16={crc:04x} xor_all={eval('0') if False else __import__('functools').reduce(int.__xor__, nonce, 0):02x}")

print("\n=== autocorrelation scan all lags 1..8192 (8bFb) ===")
b = np.frombuffer(blobs["8bFbdtYzYSVckh2M"], np.uint8).astype(np.int16)
best = []
for lag in range(1, 8193):
    r = float((b[:-lag] == b[lag:]).mean())
    best.append((r, lag))
best.sort(reverse=True)
print("top lags by equal-rate:", [(l, round(r*256, 2)) for r, l in best[:10]])

print("\n=== exact identical-region numbers for the two special pairs ===")
def regions(a, b, minrun=4):
    n = min(len(a), len(b))
    eq = (np.frombuffer(a[:n], np.uint8) == np.frombuffer(b[:n], np.uint8))
    idx = np.flatnonzero(np.diff(np.concatenate(([0], eq.view(np.int8), [0]))))
    return [(int(s), int(e)) for s, e in zip(idx[::2], idx[1::2]) if e-s >= minrun]
for a, b in [("mT57AE8iBQ36uqN8","nk73wqdd0PxOJbc6"), ("sdN0s03ZdRDLwFZV","SzpSEWOBqhLreMvJ")]:
    A, B = blobs[a], blobs[b]
    rr = regions(A, B)
    n = min(len(A), len(B))
    eq = (np.frombuffer(A[:n], np.uint8) == np.frombuffer(B[:n], np.uint8))
    print(f"{a}|{b}: n_identical_bytes={int(eq.sum())} of {n} ({eq.mean()*100:.2f}%), regions>=4: {rr}")
    # tail
    ta, tb = A[-16:], B[-16:]
    print("   tail16:", ta.hex(), "|", tb.hex(), "equal idx:", [i for i in range(16) if ta[i]==tb[i]])

print("\n=== global stats for similarity.json summary ===")
import json
sim = json.load(open("analysis/pairip-blobs/similarity.json"))
tot = len(sim)
zero_lcp = sum(1 for v in sim.values() if v["lcp"] == 0)
print("pairs:", tot, "pairs with lcp==0:", zero_lcp)
print("pairs with lcp>0:", [(k, v["lcp"]) for k, v in sim.items() if v["lcp"] > 0])
