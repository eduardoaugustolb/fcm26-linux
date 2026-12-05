#!/usr/bin/env python3
import os, collections, math, re
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}
blobs = {n: d[10:] for n, d in raw.items()}

def chi2(b):
    c = collections.Counter(b); n = len(b); e = n/256
    return sum((c.get(i,0)-e)**2/e for i in range(256))

print("=== A. block-level chi2 (1KB blocks), file 8bFb & mT57 ===")
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8"]:
    b = blobs[n]
    cs = [chi2(b[i:i+1024]) for i in range(0, len(b), 1024)]
    print(n, "1KB block chi2: mean", round(np.mean(cs)), "min", round(min(cs)), "max", round(max(cs)), "(dof 255)")
    cs4 = [chi2(b[i:i+4096]) for i in range(0, len(b), 4096)]
    print("   4KB blocks chi2: mean", round(np.mean(cs4)), "min", round(min(cs4)), "max", round(max(cs4)))

print("\n=== B. size structure ===")
for n in names:
    L = len(raw[n])
    print(f"{n}: L={L} L-10={L-10} L-44={L-44} (L-44)%16={(L-44)%16} (L-10)%16={(L-10)%16} (L-44)%4={(L-44)%4}")

print("\n=== C. zero-run structure vs random ===")
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8"]:
    b = np.frombuffer(blobs[n], np.uint8)
    z = (b == 0).astype(np.int8)
    idx = np.flatnonzero(np.diff(np.concatenate(([0], z, [0]))))
    runs = [(int(s), int(e)) for s, e in zip(idx[::2], idx[1::2]) if e-s >= 3]
    lens = collections.Counter(e-s for s, e in runs)
    starts_mod8 = collections.Counter(s % 8 for s, e in runs)
    starts_mod16 = collections.Counter(s % 16 for s, e in runs)
    print(n, "runs>=3:", len(runs), "len dist:", sorted(lens.items())[:10])
    print("   start mod8:", sorted(starts_mod8.items()))
    print("   start mod16:", sorted(starts_mod16.items()))

print("\n=== D. bit-level frequency ===")
for n in ["8bFbdtYzYSVckh2M"]:
    b = np.frombuffer(blobs[n], np.uint8)
    bits = np.unpackbits(b)
    print(n, "bit 0 fraction:", round(float((bits == 0).mean()), 4), "(expect 0.5)")

print("\n=== E. same-nonce pair: D autocorrelation + constant runs ===")
for a, b in [("mT57AE8iBQ36uqN8","nk73wqdd0PxOJbc6"), ("sdN0s03ZdRDLwFZV","SzpSEWOBqhLreMvJ")]:
    n = min(len(blobs[a]), len(blobs[b]))
    D = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
    print(f"{a} vs {b}")
    for lag in [1,2,4,8,16,32,64,128,256,512,1024]:
        if lag < n:
            print("   lag", lag, "equal-rate*256:", round(float((D[:-lag] == D[lag:]).mean()*256), 2))
    # constant-value runs in D
    for val in [0, 255, 32]:
        m = (D == val).astype(np.int8)
        idx = np.flatnonzero(np.diff(np.concatenate(([0], m, [0]))))
        rr = [(int(s), int(e)) for s, e in zip(idx[::2], idx[1::2]) if e-s >= 4]
        print(f"   runs of constant {val} len>=4:", len(rr), rr[:8])

print("\n=== F. crib drag on D of same-nonce pairs (assume P1 has known magic) ===")
cribs = [b"dex\n035\x00", b"dex\n036\x00", b"PK\x03\x04", b"\x7fELF", b"RIFF", b"{\"", b"[{",
         b"com.goplaygames", b"com.pairip", b"Lcom/", b"java/lang/Object", b"Google Play", b"APK"]
for a, b in [("mT57AE8iBQ36uqN8","nk73wqdd0PxOJbc6"), ("sdN0s03ZdRDLwFZV","SzpSEWOBqhLreMvJ")]:
    n = min(len(blobs[a]), len(blobs[b]))
    D = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b][:n], np.uint8)
    print(f"-- {a}/{b}")
    for w in cribs:
        W = np.frombuffer(w, np.uint8)
        for off in range(0, min(n, 4096)):
            seg = D[off:off+len(w)]
            if len(seg) < len(w): break
            r = bytes(seg ^ W)
            printable = sum(1 for c in r if 32 <= c < 127)
            if printable >= len(w) - 1:
                print(f"   crib {w!r} at {off} -> other plaintext {r!r}")
