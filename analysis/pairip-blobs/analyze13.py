#!/usr/bin/env python3
import os, struct, collections, hashlib, math
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

# exact-position shared blocks: use 32-byte probes at every byte offset
print("=== exact offsets of long shared blocks (>=64B) ===")
PROBE = 32
index = collections.defaultdict(list)
for n in names:
    b = raw[n]
    for o in range(0, len(b)-PROBE):
        index[b[o:o+PROBE]].append((n, o))
cands = {k: v for k, v in index.items() if len(set(x[0] for x in v)) > 1}
print("32B probes shared across files:", len(cands))

# build extended matches
matches = []
for k, v in cands.items():
    for a in range(len(v)):
        for b2 in range(a+1, len(v)):
            (na, oa), (nb, ob) = v[a], v[b2]
            if na == nb: continue
            # extend forward
            L = 0
            while oa+L < len(raw[na]) and ob+L < len(raw[nb]) and raw[na][oa+L] == raw[nb][ob+L]:
                L += 1
            matches.append((L, na, oa, nb, ob))
matches.sort(reverse=True)
seen = set()
for L, na, oa, nb, ob in matches:
    if L < 48: break
    key = (na, oa, nb, ob)
    if key in seen: continue
    seen.add(key)
    print(f"  len={L} {na}@{oa} (mod16={oa%16}) == {nb}@{ob} (mod16={ob%16})")

# how many distinct "families" (by 32B prefix) and their spread
fam = collections.defaultdict(list)
for k, v in cands.items():
    fams = sorted(set(x[0] for x in v))
    fam[k[:8]].append((tuple(fams), v))
big = sorted(fam.items(), key=lambda kv: -len(kv[1]))
print("\ntop shared 8-byte families by occurrence count:")
for k, lst in big[:10]:
    files = collections.Counter()
    for fs, v in lst:
        for f, o in v: files[f] += 1
    print("  ", k.hex(), "files:", len(files), "total hits:", sum(files.values()))

# duplicate 16B blocks within a single file: offsets and alignment
print("\n=== within-file duplicate 16B blocks: alignment ===")
for n in ["8bFbdtYzYSVckh2M", "XZoxYiV4gvg6y4zF", "mT57AE8iBQ36uqN8"]:
    b = raw[n]
    pos = collections.defaultdict(list)
    for o in range(len(b)-16):
        pos[b[o:o+16]].append(o)
    dups = [(v[0], v[1:]) for v in pos.values() if len(v) > 1]
    offs = [o for v in pos.values() for o in v[1:]]
    print(f"{n}: {len(dups)} repeated 16B blocks, {len(offs)} extra copies")
    print("   extra-copy offsets mod16:", collections.Counter(o % 16 for o in offs).most_common())
    print("   example offsets:", sorted(offs)[:20])

# are duplicated 16B blocks forming runs (ECB of repeated plaintext) ?
print("\n=== where are the repeats concentrated? (8bFb) ===")
b = raw["8bFbdtYzYSVckh2M"]
pos = collections.defaultdict(list)
for o in range(len(b)-16):
    pos[b[o:o+16]].append(o)
offs = sorted(o for v in pos.values() for o in v[1:])
buckets = collections.Counter(o // 4096 for o in offs)
print("extra copies per 4KB bucket:", sorted(buckets.items())[:40])
