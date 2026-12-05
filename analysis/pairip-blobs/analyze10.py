#!/usr/bin/env python3
import os, collections
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}
blobs = {n: d[10:] for n, d in raw.items()}

def chi2(b):
    c = collections.Counter(b); n = len(b); e = n/256
    return sum((c.get(i,0)-e)**2/e for i in range(256))

print("=== A. which equal byte pairs dominate at lag 1? (8bFb) ===")
b = blobs["8bFbdtYzYSVckh2M"]
pairs = collections.Counter((b[i], b[i+1]) for i in range(len(b)-1) if b[i] == b[i+1])
print("total equal-adjacent:", sum(pairs.values()), "of", len(b)-1)
print("top equal pairs:", [(f"{a:02x}={a}", f"{c:02x}={c}", n) for (a, c), n in pairs.most_common(10)])
nz = [(a, c, n) for (a, c), n in pairs.items() if a != 0]
print("equal pairs excluding 0x00:", sorted(nz, key=lambda x: -x[2])[:10])

print("\n=== B. conditional entropy H(C[i+1]|C[i]) vs marginal ===")
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8"]:
    b = blobs[n]
    marg = collections.Counter(b); N = len(b)
    H = -sum(v/N*__import__('math').log2(v/N) for v in marg.values())
    joint = collections.Counter(zip(b[:-1], b[1:]))
    Hc = -sum(v/(N-1)*__import__('math').log2(v/(N-1)) for v in joint.values())
    print(f"{n}: H(marginal)={H:.4f} H(next|prev)={Hc:.4f} ratio={Hc/H:.4f}")

print("\n=== D. run-length of equal adjacent bytes ===")
for n in ["8bFbdtYzYSVckh2M"]:
    b = blobs[n]
    runs = collections.Counter()
    i = 0
    while i < len(b)-1:
        j = i
        while j+1 < len(b) and b[j+1] == b[i]: j += 1
        runs[j-i+1] += 1
        i = j+1
    print(n, sorted(runs.items())[:12], "total runs", len(b)-1)

print("\n=== E. sliding-window chi2 (512B windows) ===")
for n in ["8bFbdtYzYSVckh2M", "mT57AE8iBQ36uqN8", "XZoxYiV4gvg6y4zF"]:
    b = blobs[n]
    cs = np.array([chi2(b[i:i+512]) for i in range(0, len(b)-512, 512)])
    print(f"{n}: windows={len(cs)} mean={cs.mean():.0f} p10={np.percentile(cs,10):.0f} p50={np.percentile(cs,50):.0f} "
          f"p90={np.percentile(cs,90):.0f} max={cs.max():.0f} min={cs.min():.0f} (uniform: mean 255, sd 23)")
    # locate extreme windows
    hi = np.argsort(cs)[-3:]
    lo = np.argsort(cs)[:3]
    print("   most structured windows at:", [(int(i*512), int(cs[i])) for i in hi],
          " least:", [(int(i*512), int(cs[i])) for i in lo])

print("\n=== F. compare: same-nonce pair D vs individual file, lag-1 equality ===")
for a, b2 in [("mT57AE8iBQ36uqN8","nk73wqdd0PxOJbc6")]:
    n = min(len(blobs[a]), len(blobs[b2]))
    D = np.frombuffer(blobs[a][:n], np.uint8) ^ np.frombuffer(blobs[b2][:n], np.uint8)
    A = np.frombuffer(blobs[a][:n], np.uint8)
    for lag in [1, 2, 4, 16, 64, 256, 1024, 8192]:
        print(f"   lag {lag}: C={float((A[:-lag]==A[lag:]).mean()*256):.2f}  D={float((D[:-lag]==D[lag:]).mean()*256):.2f}")
