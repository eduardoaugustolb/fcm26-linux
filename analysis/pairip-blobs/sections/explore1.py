import os, struct, collections, hashlib, zlib

BASE = os.path.join(os.path.dirname(__file__), '..', 'raw', 'assets')
P = os.path.join(BASE, 'XZoxYiV4gvg6y4zF')
d = open(P,'rb').read()
print('len', len(d))
print('header', d[:10].hex(' '))

dex = d.find(b'dex\n035\x00')
print('dex at', dex, hex(dex))
# dex header file_size
fs, hs = struct.unpack_from('<II', d, dex+32)
print('dex file_size', fs, 'header_size', hs, 'dex end', dex+fs)

# table of offsets before dex: scan backwards looking for increasing LE32
# find candidate region
for back in range(4, 4000):
    start = dex - back
    vals = [struct.unpack_from('<I', d, start+i*4)[0] for i in range(back//4)]
    # increasing?
    if all(vals[i] < vals[i+1] for i in range(len(vals)-1)):
        pass
# Let's just dump LE32 values from dex-2000 to dex
base = dex - 2000
for off in range(0, 2000, 4):
    v = struct.unpack_from('<I', d, base+off)[0]
    if off % 64 == 0:
        print('---', hex(base+off))
    print(hex(base+off), hex(v))
EOF_MARK = None
