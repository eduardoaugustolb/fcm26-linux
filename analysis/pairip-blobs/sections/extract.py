import os, collections, math, zlib
BASE='../raw/assets'
files = sorted(os.listdir(BASE))
data = {f: open(os.path.join(BASE,f),'rb').read() for f in files}
sets = {}
for f,d in data.items():
    s = collections.defaultdict(list)
    for i in range(len(d)-16):
        s[d[i:i+16]].append(i)
    sets[f]=s
common = None
for f in files:
    ks = set(sets[f].keys())
    common = ks if common is None else (common & ks)
# the 256-byte block: take the 16-gram with most neighbors; find in each file the occurrence that has 241 consecutive grams
# reconstruct: the block is 256 bytes; its 16-grams at offsets 0..240 within block = 241 grams. Good.
# find block start in each file: pick a gram, try each occurrence, check that gram at +16 also matches block continuity
# simpler: take any common gram g0; block bytes = data[f][p-?]. Use reference file XZox
ref='XZoxYiV4gvg6y4zF'
g0 = sorted(common, key=lambda g: sets[ref][g][0])[0]
p0 = sets[ref][g0][0]
# block start: find min offset o such that all 241 grams occur at o..o+240
# candidate starts: p0 - k for k in 0..240
for k in range(241):
    st = p0 - k
    blk = data[ref][st:st+256]
    if all(blk[i:i+16] in common for i in range(241)):
        break
print('block start in XZox:', hex(st))
block = data[ref][st:st+256]
open('shared-256.bin','wb').write(block)
print(block.hex(' ')[:200])
# locate in every file
for f in files:
    occs=[]
    g = block[:16]
    for p in sets[f].get(g,[]):
        if data[f][p:p+256]==block:
            occs.append(p)
    print(f, [hex(o) for o in occs])
# entropy/compressibility of block
c=collections.Counter(block); n=256
h=-sum((v/n)*math.log2(v/n) for v in c.values())
print('entropy', round(h,3), 'distinct bytes', len(c), 'zlib', len(zlib.compress(block,9)), 'ratio', round(len(zlib.compress(block,9))/256,3))
