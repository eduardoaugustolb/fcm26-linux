import os, math, collections, struct, zlib
BASE='../raw/assets'
d = open(os.path.join(BASE,'XZoxYiV4gvg6y4zF'),'rb').read()
n=len(d)
dex=188208; dexend=191928

def ent(b):
    c=[0]*256
    for x in b: c[x]+=1
    N=len(b); return -sum((v/N)*math.log2(v/N) for v in c if v)

# entropy profile in 1KB windows
print('== entropy 1KB windows (XZox) ==')
for off in range(0, n, 4096):
    w=d[off:off+4096]
    print(hex(off), round(ent(w),3))

# zero runs in high-entropy regions
def runs_of(b, val=0, minlen=4):
    out=[]; i=0
    while i < len(b):
        if b[i]==val:
            j=i
            while j<len(b) and b[j]==val: j+=1
            if j-i>=minlen: out.append((i,j-i))
            i=j
        else: i+=1
    return out

for name,a,b in [('pre-dex',10,188208),('dex',dex,dexend),('post-dex',dexend,n)]:
    r=runs_of(d[a:b],0,6)
    print(name, 'zero-runs>=6:', len(r), r[:10])

# byte histogram top
c=collections.Counter(d[10:188208])
print('top bytes pre-dex:', c.most_common(10))
c2=collections.Counter(d[dexend:])
print('top bytes post-dex:', c2.most_common(10))
# chi2
def chi2(b):
    c=collections.Counter(b); N=len(b); e=N/256
    return sum((c.get(i,0)-e)**2/e for i in range(256))
print('chi2 pre-dex', round(chi2(d[10:188208]),1), 'post-dex', round(chi2(d[dexend:]),1))

# lag-1 equality
def lag1(b):
    eq=sum(1 for i in range(len(b)-1) if b[i]==b[i+1])
    return eq/(len(b)-1)*256
print('lag1 ratio pre-dex', round(lag1(d[10:188208]),3), 'post-dex', round(lag1(d[dexend:]),3))

# periodicity: autocorrelation of byte equality at lags 1..64 on post-dex
b=d[dexend:]
print('== autocorr post-dex ==')
for lag in range(1,65):
    eq=sum(1 for i in range(len(b)-lag) if b[i]==b[i+lag])
    r=eq/(len(b)-lag)*256
    if r>1.15: print('lag',lag,'ratio',round(r,3))

# compressibility of regions
for name,a,bb in [('pre-dex',10,188208),('post-dex',dexend,n)]:
    seg=d[a:bb]
    print(name,'zlib9',len(zlib.compress(seg,9)),'ratio',round(len(zlib.compress(seg,9))/len(seg),4))
