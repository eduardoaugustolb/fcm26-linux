import os, struct
BASE = os.path.join(os.path.dirname(__file__), '..', 'raw', 'assets')
d = open(os.path.join(BASE,'XZoxYiV4gvg6y4zF'),'rb').read()
# find sequences of >=8 increasing small LE32 values (< 0x100000)
n = len(d)//4
vals = struct.unpack_from('<%dI'%n, d, 0)
runs = []
i = 0
while i < n:
    j = i
    while j+1 < n and vals[j] < vals[j+1] and vals[j+1] < 0x200000 and vals[j] > 0:
        j += 1
    if j - i >= 8:
        runs.append((i*4, j*4, j-i))
        i = j
    i += 1
for r in runs:
    print(hex(r[0]), hex(r[1]), r[2], 'entries', [hex(v) for v in vals[r[0]//4:r[0]//4+12]], '...')
