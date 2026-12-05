import os, sys, math
BASE = os.path.join(os.path.dirname(__file__), '..', 'raw', 'assets')
def ent(b):
    c = [0]*256
    for x in b: c[x]+=1
    n=len(b); h=0.0
    for v in c:
        if v:
            p=v/n; h-=p*math.log2(p)
    return h
for f in sorted(os.listdir(BASE)):
    d = open(os.path.join(BASE,f),'rb').read()
    n=len(d)
    # print windows of 512B below 4.5 entropy
    lows=[]
    for off in range(10, n-64, 256):
        w = d[off:off+512]
        h = ent(w)
        if h < 4.5:
            lows.append((off, round(h,2)))
    print(f, n, 'low-entropy windows:', lows[:40])
