import os, collections, struct
BASE='../raw/assets'
files = sorted(os.listdir(BASE))
data = {f: open(os.path.join(BASE,f),'rb').read() for f in files}

# Task 5: same-position comparison between blobs
import itertools
for a,b in [('XZoxYiV4gvg6y4zF','Gu5McCfVYB9EXT4n'),('mT57AE8iBQ36uqN8','nk73wqdd0PxOJbc6'),('8bFbdtYzYSVckh2M','H7CkYcD2Tb25PEow')]:
    da,db=data[a],data[b]
    m=min(len(da),len(db))
    eq=sum(1 for i in range(m) if da[i]==db[i])
    # runs of equality >=8
    runs=[];i=0
    while i<m:
        if da[i]==db[i]:
            j=i
            while j<m and da[j]==db[j]: j+=1
            if j-i>=8: runs.append((i,j-i))
            i=j
        else: i+=1
    print(a,b,'same-pos equal:',eq,eq/m,'runs>=8:',len(runs), runs[:15])

# LEB128 test on pre-dex region of XZox
d=data['XZoxYiV4gvg6y4zF']
seg=d[10:188208]
vals=[];cur=0;sh=0;ok=0;tot=0
for x in seg:
    tot+=1
    cur |= (x&0x7f)<<sh
    if x&0x80: sh+=7
    else:
        vals.append(cur); cur=0; sh=0; ok+=1
print('LEB128: values',ok,'avg bits', sum(v.bit_length() for v in vals)/max(1,len(vals)))
c=collections.Counter(v for v in vals if v<32)
print('small values dist:', sorted(c.items())[:20])

# check 2-byte little-endian value distribution (is data u16 stream?)
u16=struct.unpack('<%dH'%(len(seg)//2), seg[:len(seg)//2*2])
c2=collections.Counter(v<256 for v in u16)
print('u16 low-byte fraction:', c2[True]/len(u16))

# divergence points of pairs
for a,b in [('mT57AE8iBQ36uqN8','nk73wqdd0PxOJbc6'),('sdN0s03ZdRDLwFZV','SzpSEWOBqhLreMvJ')]:
    da,db=data[a],data[b]
    i=0
    while i<min(len(da),len(db)) and da[i]==db[i]: i+=1
    print(a,b,'first divergence at',i,hex(i))
    # count total equal bytes in first 512
    eq=sum(1 for j in range(512) if da[j]==db[j])
    print(' equal in first 512:',eq)
