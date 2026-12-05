#!/usr/bin/env python3
import os, collections
import numpy as np

D = "analysis/pairip-blobs/raw/assets"
names = sorted(os.listdir(D))
raw = {n: open(os.path.join(D, n), "rb").read() for n in names}

# For each ordered pair, find best shift d (B[i] == A[i+d]) maximizing matches
print("=== sliding-window alignment test ===")
def best_shift(A, B, max_shift=4000):
    # returns (shift, matches) maximizing number of i with B[i]==A[i+shift]
    best = (0, -1)
    a = np.frombuffer(A, np.uint8)
    b = np.frombuffer(B, np.uint8)
    n = min(len(a), len(b))
    for d in range(-max_shift, max_shift+1):
        if d >= 0:
            x = a[d:d+n]; y = b[:len(x)]
        else:
            x = a[:n+d]; y = b[-d:-d+len(x)]
        if len(x) < 1000: continue
        m = int((x == y).sum())
        if m > best[1]:
            best = (d, m)
    return best

pairs = [("8bFbdtYzYSVckh2M","JvUHGWlVnJVJi8Bs"), ("mT57AE8iBQ36uqN8","Gu5McCfVYB9EXT4n"),
         ("8bFbdtYzYSVckh2M","HYzfOdKg8M8wkLGA"), ("mT57AE8iBQ36uqN8","nk73wqdd0PxOJbc6"),
         ("sdN0s03ZdRDLwFZV","SzpSEWOBqhLreMvJ"), ("8bFbdtYzYSVckh2M","CLwMKrbtqMhEgXGz"),
         ("xrsZO3PB4uX8239a","w3MZgKtNPcGtMWiw")]
for a, b in pairs:
    d, m = best_shift(raw[a][10:], raw[b][10:])
    n = min(len(raw[a]), len(raw[b])) - 10
    print(f"{a} vs {b}: best shift={d} matches={m}/{n} ({m/n*100:.1f}%)")

# full pairwise best-shift matrix (coarse, step 1, limited range) using 8-gram anchors instead (faster)
print("\n=== anchor-based global alignment (8-gram votes) ===")
anchor = collections.defaultdict(list)
for n in names:
    b = raw[n][10:]
    for i in range(0, len(b)-8, 1):
        anchor[b[i:i+8]].append((n, i))
# for each pair, histogram of offset differences
import itertools
votes = collections.defaultdict(collections.Counter)
for k, locs in anchor.items():
    if len(locs) > 60: continue
    for (na, ia), (nb, ib) in itertools.combinations(locs, 2):
        if na != nb:
            votes[(na, nb)][ia - ib] += 1
for pair in pairs:
    c = votes.get(pair) or votes.get((pair[1], pair[0]))
    if c:
        top = c.most_common(3)
        tot = sum(c.values())
        print(f"{pair}: top shifts {top} of {tot} votes; best covers {top[0][1]/tot*100:.0f}%")
    else:
        print(f"{pair}: no anchor votes")
