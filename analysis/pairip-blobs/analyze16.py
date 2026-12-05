#!/usr/bin/env python3
import os, struct, collections
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

# the universal shared chunk
probe = raw["8bFbdtYzYSVckh2M"][43142:43142+32]
print("=== context around shared chunk in each file ===")
for n in names:
    b = raw[n]
    p = b.find(probe)
    while p >= 0:
        pre = b[p-16:p]
        post = b[p+256:p+272]
        print(f"{n}@{p}: pre={pre.hex()} post={post.hex()}")
        p = b.find(probe, p+1)

# check if pre-16 is identical across files (record nonce?)
print("\n=== do pre/post 16B match across files? ===")
pres, posts = collections.Counter(), collections.Counter()
for n in names:
    b = raw[n]
    p = b.find(probe)
    while p >= 0:
        pres[b[p-16:p]] += 1
        posts[b[p+256:p+272]] += 1
        p = b.find(probe, p+1)
print("distinct pre values:", len(pres), pres.most_common(3))
print("distinct post values:", len(posts), posts.most_common(3))

# scan for record structure: look for 16-byte values that repeat across files at many offsets
print("\n=== 16-byte values shared across >=10 files (candidate record nonces) ===")
idx = collections.defaultdict(set)
for n in names:
    b = raw[n]
    for o in range(0, len(b)-16):
        idx[b[o:o+16]].add(n)
shared = [(k, v) for k, v in idx.items() if len(v) >= 10]
print("count:", len(shared))
for k, v in sorted(shared, key=lambda kv: -len(kv[1]))[:10]:
    offs = {n: raw[n].find(k) for n in v}
    print(f"  {k.hex()} in {len(v)} files; sample offsets: {list(offs.items())[:6]}")

# tail structure: last 64 bytes of each file
print("\n=== last 64 bytes of each file ===")
for n in names:
    print(f"{n}: {raw[n][-64:].hex()}")

# first 48 bytes after header (offset 10) of each file
print("\n=== bytes 10..58 of each file ===")
for n in names:
    print(f"{n}: {raw[n][10:58].hex()}")
