import os, collections
BASE='../raw/assets'
files = sorted(os.listdir(BASE))
data = {f: open(os.path.join(BASE,f),'rb').read() for f in files}

# set of 16-grams per file with positions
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
print('16-grams common to all 20:', len(common))

# cluster into maximal regions using one file as reference
ref = data['XZoxYiV4gvg6y4zF']
# for each common 16-gram, positions in each file; take first occurrence
regions = []
for g in sorted(common, key=lambda g: sets['XZoxYiV4gvg6y4zF'][g][0]):
    o = sets['XZoxYiV4gvg6y4zF'][g][0]
    regions.append((o, g))
# merge consecutive
regions.sort()
merged=[]
for o,g in regions:
    if merged and o <= merged[-1][0]+merged[-1][1]:
        merged[-1] = (merged[-1][0], o+16-merged[-1][0])
    else:
        merged.append((o,16))
print('merged regions in XZox:', [(hex(a),b) for a,b in merged])
