import os, collections, struct
BASE='../raw/assets'
files = sorted(os.listdir(BASE))
data = {f: open(os.path.join(BASE,f),'rb').read() for f in files}

# index 64-byte blocks (step 16) -> files+offsets
idx = collections.defaultdict(list)
for f,d in data.items():
    for off in range(0, len(d)-64, 16):
        idx[d[off:off+64]].append((f,off))

shared = {h:locs for h,locs in idx.items() if len(locs)>1}
print('num shared 64B blocks:', len(shared))
# blocks shared by ALL
allshared = {h:locs for h,locs in shared.items() if len(set(f for f,_ in locs))==len(files)}
print('shared by all 20:', len(allshared))
per_file = collections.Counter()
for h,locs in sorted(allshared.items(), key=lambda kv: kv[1][0]):
    fs = sorted(set(l[0] for l in locs))
    for f,off in locs:
        per_file[f]+=1
    print(locs[0][0], hex(locs[0][1]), 'nfiles', len(fs), 'occurrences', len(locs), h[:16].hex())
print(per_file)
