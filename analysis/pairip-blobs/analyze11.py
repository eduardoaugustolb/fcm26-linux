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

# 1. DEX in XZox
d = raw["XZoxYiV4gvg6y4zF"]
i = d.find(b"dex\n")
print("XZox dex magic at", i)
hdr = d[i:i+0x70]
magic = hdr[:8]
checksum = struct.unpack("<I", hdr[8:12])[0]
sig = hdr[12:32].hex()
fsize, hsize, endian = struct.unpack("<III", hdr[32:44])
link_size, link_off, map_off = struct.unpack("<III", hdr[44:56])
string_ids_size, string_ids_off = struct.unpack("<II", hdr[56:64])
print(f"  magic={magic!r} checksum={checksum:08x} sig={sig}")
print(f"  file_size={fsize} header_size={hsize} endian={endian:08x} map_off={map_off}")
print(f"  string_ids={string_ids_size} @ {string_ids_off}")
dex = d[i:i+fsize]
print("  DEX region entropy:", round(ent(dex), 3), " vs file:", round(ent(d), 3))
print("  adler32 check:", hex(__import__('zlib').adler32(dex[12:]) & 0xffffffff), "expected", hex(checksum))
# strings
strs = []
off = string_ids_off
for k in range(min(string_ids_size, 12)):
    so = struct.unpack("<I", dex[off+4*k:off+4*k+4])[0]
    end = dex.index(b"\x00", so)
    strs.append(dex[so:end].decode('utf-8', 'replace'))
print("  first strings:", strs)

# 2. find long common substrings across files at different offsets (chunk hashing)
print("\n=== longest shared chunk runs between different files (64B chunks) ===")
CH = 64
index = {}
for n in names:
    b = raw[n]
    for o in range(0, len(b)-CH, CH):
        index.setdefault(hashlib.sha1(b[o:o+CH]).digest()[:12], []).append((n, o))
runs = collections.defaultdict(list)
for h, locs in index.items():
    fs = set(x[0] for x in locs)
    if len(fs) > 1:
        for a in range(len(locs)):
            for b2 in range(a+1, len(locs)):
                if locs[a][0] != locs[b2][0]:
                    runs[(locs[a], locs[b2])].append(1)
# merge into longer runs per file pair
best = collections.defaultdict(list)
for h, locs in index.items():
    for a in range(len(locs)):
        for b2 in range(a+1, len(locs)):
            if locs[a][0] != locs[b2][0]:
                key = (locs[a][0], locs[b2][0])
                best[key].append((locs[a][1], locs[b2][1]))
merged = []
for key, offs in best.items():
    offs.sort()
    cur = [offs[0][0], offs[0][1], 1]
    for x, y in offs:
        if x - cur[0] == (y - cur[1]) and x == cur[0] + cur[2]*CH:
            cur[2] += 1
        else:
            if cur[2] > 1: merged.append((key, cur[0], cur[1], cur[2]*CH))
            cur = [x, y, 1]
    if cur[2] > 1: merged.append((key, cur[0], cur[1], cur[2]*CH))
merged.sort(key=lambda t: -t[3])
print("top shared runs (file, offsetA, offsetB, length):")
for m in merged[:20]: print("   ", m)

# 3. where does the shared chunk of 8bFb@162 live in XZox?
print("\n=== is the 8bFb@162 chunk inside XZox's plaintext DEX? ===")
chunk = raw["8bFbdtYzYSVckh2M"][162:162+32]
print("chunk hex:", chunk.hex())
for n in names:
    p = raw[n].find(chunk)
    if p >= 0:
        print(f"   found in {n} at {p} (inside DEX region: {i <= p < i+fsize if n=='XZoxYiV4gvg6y4zF' else 'n/a'})")

# 4. per-file entropy map in 4KB blocks (encrypted vs plaintext regions)
print("\n=== per-4KB-block entropy: lowest blocks per file ===")
for n in names:
    b = raw[n]
    es = [(round(ent(b[i:i+4096]), 3), i) for i in range(0, len(b)-4096, 4096)]
    es.sort()
    print(f"{n}: min {es[:3]} max {es[-2:]}")
