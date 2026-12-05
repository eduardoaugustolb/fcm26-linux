#!/usr/bin/env python3
import os, hashlib, zlib, gzip, bz2, lzma, collections
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}
blobs = {n: d[10:] for n, d in raw.items()}

NONCES = {"a17052a97fdf50a95a6269c8b79af3d2", "c5c14e47efb59703829730338a502130"}

print("=== nonce locations ===")
for n in names:
    d = raw[n]
    for off in range(0, 24):
        h = d[off:off+16].hex()
        if h in NONCES:
            print(f"  {n}: nonce {h} at file offset {off}")

print("\n=== file layout ===")
for n in names:
    d = raw[n]
    nonce = None
    for off in range(0, 24):
        if d[off:off+16].hex() in NONCES:
            nonce = off
    print(f"{n}: size={len(d)} hdr={d[:10].hex()} bytes10_11={d[10:12].hex()} nonce_at={nonce} "
          f"tail16={d[-16:].hex()}")

print("\n=== tails of colliding pairs ===")
for a, b in [("sdN0s03ZdRDLwFZV", "SzpSEWOBqhLreMvJ"), ("mT57AE8iBQ36uqN8", "nk73wqdd0PxOJbc6")]:
    ta, tb = raw[a][-16:], raw[b][-16:]
    print(f"{a} tail {ta.hex()}\n{b} tail {tb.hex()}\n  equal bytes: {[i for i in range(16) if ta[i]==tb[i]]}")

print("\n=== is tail a hash of nonce/prefix? ===")
for n in names:
    d = raw[n]
    nonce = None
    for off in range(0, 24):
        if d[off:off+16].hex() in NONCES:
            nonce = d[off:off+16]
    if nonce is None: continue
    cands = {
        "md5(nonce)": hashlib.md5(nonce).digest(),
        "sha1(nonce)[:16]": hashlib.sha1(nonce).digest()[:16],
        "sha256(nonce)[:16]": hashlib.sha256(nonce).digest()[:16],
        "md5(prefix)": hashlib.md5(d[:-16]).digest(),
    }
    print(n, "tail:", d[-16:].hex(), {k: v.hex() for k, v in cands.items() if v == d[-16:]})

print("\n=== decompression attempts on payload (offsets 0..32) ===")
for n in names[:6]:
    p = blobs[n]
    found = []
    for off in range(0, 33):
        for fn, label in [(lambda b: zlib.decompress(b), "zlib"), (lambda b: zlib.decompress(b, -15), "raw-deflate"),
                          (lambda b: gzip.decompress(b), "gzip"), (lambda b: bz2.decompress(b), "bz2"),
                          (lambda b: lzma.decompress(b), "lzma")]:
            try:
                out = fn(p[off:])
                found.append((off, label, len(out)))
            except Exception:
                pass
    print(n, found or "none")

print("\n=== full byte histogram, 8bFb (payload) ===")
h = collections.Counter(blobs["8bFbdtYzYSVckh2M"])
for lo in range(0, 256, 16):
    print(" ".join(f"{v:5d}" for v in [h.get(i, 0) for i in range(lo, lo+16)]))
print("expected uniform:", len(blobs["8bFbdtYzYSVckh2M"])//256)

print("\n=== histogram symmetry check (excess vs uniform) ===")
ex = len(blobs["8bFbdtYzYSVckh2M"])/256
exs = [(i, round(h.get(i,0)-ex,1)) for i in range(256)]
print("top excess:", sorted(exs, key=lambda x: -x[1])[:15])
print("bottom excess:", sorted(exs, key=lambda x: x[1])[:15])
print("chi2 vs uniform:", round(sum((h.get(i,0)-ex)**2/ex for i in range(256)),1), "dof 255")
