#!/usr/bin/env python3
import os, json, itertools, re
from collections import Counter
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
blobs = {n: open(os.path.join(D, n), "rb").read() for n in sorted(os.listdir(D))}

def regions(a, b, minrun=16):
    n = min(len(a), len(b))
    eq = np.frombuffer(a[:n], np.uint8) == np.frombuffer(b[:n], np.uint8)
    out, i, n = [], 0, len(eq)
    idx = np.flatnonzero(np.diff(np.concatenate(([0], eq.view(np.int8), [0]))))
    for s, e in zip(idx[::2], idx[1::2]):
        if e - s >= minrun:
            out.append([int(s), int(e)])
    return out

def lcp(a, b):
    n = min(len(a), len(b))
    eq = np.frombuffer(a[:n], np.uint8) == np.frombuffer(b[:n], np.uint8)
    z = np.flatnonzero(~eq)
    return int(z[0]) if len(z) else len(eq)

def lcs(a, b):
    n = min(len(a), len(b))
    i = 0
    while i < n and a[-1 - i] == b[-1 - i]:
        i += 1
    return i

sim = {}
for a, b in itertools.combinations(sorted(blobs), 2):
    A, B = blobs[a][10:], blobs[b][10:]
    r = regions(A, B)
    sim[f"{a}|{b}"] = {
        "lcp": lcp(A, B), "lcs": lcs(A, B),
        "n_identical_regions>=16": len(r),
        "bytes_identical_in_overlap": sum(e - s for s, e in r),
        "regions": r[:100],
    }
json.dump(sim, open("analysis/pairip-blobs/similarity.json", "w"), indent=1)

def xorarr(a, b):
    n = min(len(a), len(b))
    return np.frombuffer(a[:n], np.uint8) ^ np.frombuffer(b[:n], np.uint8)

def zero_runs(x, minrun=8):
    eq = x == 0
    idx = np.flatnonzero(np.diff(np.concatenate(([0], eq.view(np.int8), [0]))))
    return [(int(s), int(e)) for s, e in zip(idx[::2], idx[1::2]) if e - s >= minrun]

print("=== top overlap pairs: XOR zero runs ===")
best = sorted(sim.items(), key=lambda kv: -kv[1]["bytes_identical_in_overlap"])[:8]
for key, info in best:
    a, b = key.split("|")
    X = xorarr(blobs[a][10:], blobs[b][10:])
    runs = zero_runs(X)
    print(f"{key}: lcp={info['lcp']} lcs={info['lcs']} overlap_bytes={info['bytes_identical_in_overlap']} nruns>=8={len(runs)}")
    print("  runs:", runs[:12])
    # printable stretches in XOR
    pr = (X >= 32) & (X < 127)
    idx = np.flatnonzero(np.diff(np.concatenate(([0], pr.view(np.int8), [0]))))
    hits = [(int(s), bytes(X[s:e]).decode('latin1')) for s, e in zip(idx[::2], idx[1::2]) if e - s >= 8]
    for h in hits[:10]:
        print("  ASCII-in-XOR:", h)

print("\n=== crib dragging (numpy, all pairs, words) ===")
words = [b"pairip", b"license", b"signature", b"check", b"Certificate",
         b"com/", b"Ljava/", b"google", b"android", b"dex\n", b"PK\x03\x04",
         b"classes", b"manifest", b"verify", b"integrity"]
printable = np.zeros(256, bool); printable[32:127] = True; printable[9:14] = True
hits = []
for key in sim:
    a, b = key.split("|")
    X = xorarr(blobs[a][10:], blobs[b][10:])
    Xp = printable[X]
    for w in words:
        W = np.frombuffer(w, np.uint8)
        # positions where X^w all printable
        ok = np.ones(len(X) - len(w) + 1, bool)
        for k in range(len(w)):
            ok &= Xp[k:len(X) - len(w) + 1 + k] if False else printable[X[k:len(X) - len(w) + 1 + k] ^ W[k]]
        for i in np.flatnonzero(ok):
            r = bytes(X[i:i+len(w)] ^ W)
            hits.append((key, w.decode('latin1'), int(i), r))
print(f"total hits: {len(hits)}")
for h in hits[:60]:
    print(h)

print("\n=== headers vs size ===")
for name, d in blobs.items():
    p = len(d) - 10
    print(f"{name} hdr={d[:10].hex()} size={len(d)} payload={p} %16={p%16} %4={p%4} %8={p%8}")

import math
def ent(b):
    c = Counter(b); n = len(b)
    return -sum(v/n*math.log2(v/n) for v in c.values())
print("\nentropy:", {n: round(ent(d[10:]), 3) for n, d in list(blobs.items())[:4]})
c = Counter(blobs["8bFbdtYzYSVckh2M"][10:])
print("freq top/bottom:", c.most_common(3), c.most_common()[-3:])
