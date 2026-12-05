import os, sys, zlib, bz2, lzma, ctypes, struct, time
BASE='../raw/assets'
files = sorted(os.listdir(BASE))

# --- native bindings ---
zstd = ctypes.CDLL('libzstd.so.1')
zstd.ZSTD_getFrameContentSize.restype = ctypes.c_ulonglong
zstd.ZSTD_decompress.restype = ctypes.c_size_t
zstd.ZSTD_isError.restype = ctypes.c_uint

lz4 = ctypes.CDLL('liblz4.so.1')
lz4.LZ4_decompress_safe.restype = ctypes.c_int
lz4.LZ4F_createDecompressionContext.restype = ctypes.c_void_p
lz4.LZ4F_freeDecompressionContext.restype = ctypes.c_size_t
lz4.LZ4F_getFrameInfo.restype = ctypes.c_size_t
lz4.LZ4F_decompress.restype = ctypes.c_size_t

br = ctypes.CDLL('libbrotlidec.so.1')
br.BrotliDecoderDecompress.restype = ctypes.c_int

def try_zstd(d, off):
    if d[off:off+4] != b'\x28\xb5\x2f\xfd': return None
    n = zstd.ZSTD_getFrameContentSize(d[off:], len(d)-off)
    if n in (0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFE) or n == 0 or n > 64<<20: return None
    out = ctypes.create_string_buffer(int(n)+64)
    r = zstd.ZSTD_decompress(out, int(n)+64, d[off:], len(d)-off)
    if zstd.ZSTD_isError(r) or r < 64: return None
    return out.raw[:r]

def try_lz4_block(d, off):
    out = ctypes.create_string_buffer(len(d)*4)
    r = lz4.LZ4_decompress_safe(d[off:], out, len(d)-off, len(d)*4)
    if r > 64:
        return out.raw[:r]
    return None

def try_lz4_frame(d, off):
    if d[off:off+4] != b'\x04\x22\x4d\x18': return None
    ctx = ctypes.c_void_p()
    if lz4.LZ4F_createDecompressionContext(ctypes.byref(ctx), 100): return None
    try:
        out = ctypes.create_string_buffer(1<<22)
        dstsz = ctypes.c_size_t(out._length_ if hasattr(out,'_length_') else len(out))
        dstsz = ctypes.c_size_t(1<<22)
        srcsz = ctypes.c_size_t(len(d)-off)
        r = lz4.LZ4F_decompress(ctx, out, ctypes.byref(dstsz), d[off:], ctypes.byref(srcsz), None)
        if r and r <= len(d)-off and dstsz.value > 64:
            return out.raw[:dstsz.value]
    finally:
        lz4.LZ4F_freeDecompressionContext(ctx)
    return None

def try_brotli(d, off):
    out = ctypes.create_string_buffer(len(d)*4)
    olen = ctypes.c_size_t(len(d)*4)
    ilen = ctypes.c_size_t(len(d)-off)
    r = br.BrotliDecoderDecompress(ilen, d[off:], ctypes.byref(olen), out)
    if r == 1 and olen.value > 64:
        return out.raw[:olen.value]
    return None

def try_lznt1(d, off):
    # LZNT1: chunked; try to decompress first chunk
    if off+2 > len(d): return None
    h = struct.unpack_from('<H', d, off)[0]
    if not (h & 0x8000): return None
    size = (h & 0x0FFF) + 1
    if size < 3 or size > 4096: return None
    # decompress chunk
    out = bytearray()
    i = off+2
    end = off+2+size
    if end > len(d): return None
    while i < end:
        f = d[i]
        if f & 0x80:
            # compressed word
            if i+2 > end: return None
            ln = (f & 0x0F) + 3
            pos = ((f >> 4) & 0x0F) | ((d[i+1] & 0xF0) >> 4)
            offb = ((d[i+1] & 0x0F) << 8) | ((f >> 4) & 0xF0) >> 0
            # proper: length bits depend on position; approximate standard
            hdr = struct.unpack_from('<H', d, i)[0]
            lbits = 0
            p = len(out)
            while (1 << (lbits+1)) - 1 < 0x1000 and p >= (1<<(lbits+4))-1: lbits += 1
            lbits = max(0, 15 - 4 - (p-1).bit_length()) if p>1 else 15-4
            ln = (hdr & ((1<<(16-4- (12-0))) -1))
            # too fiddly; use known algorithm
            return None
        else:
            out.append(d[i+1]); i += 2
    if len(out) > 64: return bytes(out)
    return None

MAGICS = {
 'zlib': lambda d,o: (d[o] & 0x0F) == 8,
 'gzip': lambda d,o: d[o:o+2]==b'\x1f\x8b',
 'bz2': lambda d,o: d[o:o+3]==b'BZh',
 'xz': lambda d,o: d[o:o+6]==b'\xfd7zXZ\x00',
 'lzma_alone': lambda d,o: d[o]==0x5d and d[o+1:o+3]==b'\x00\x00',
 'zstd': lambda d,o: d[o:o+4]==b'\x28\xb5\x2f\xfd',
 'lz4frame': lambda d,o: d[o:o+4]==b'\x04\x22\x4d\x18',
}

hits = []
t0=time.time()
for fi,f in enumerate(files):
    d = open(os.path.join(BASE,f),'rb').read()
    n = len(d)
    for off in range(0, n-8):
        # zlib
        if (d[off] & 0x0F) == 8:
            try:
                o = zlib.decompressobj(15).decompress(d[off:])
                if len(o) > 64: hits.append((f,off,'zlib',len(o),o[:64]))
            except Exception: pass
        if d[off:off+2]==b'\x1f\x8b':
            try:
                o = zlib.decompressobj(31).decompress(d[off:])
                if len(o) > 64: hits.append((f,off,'gzip',len(o),o[:64]))
            except Exception: pass
        if d[off:off+3]==b'BZh':
            try:
                dec = bz2.BZ2Decompressor(); o = dec.decompress(d[off:])
                if len(o) > 64: hits.append((f,off,'bz2',len(o),o[:64]))
            except Exception: pass
        if d[off:o6] if False else (d[off:off+6]==b'\xfd7zXZ\x00' or (d[off]==0x5d and d[off+1:off+3]==b'\x00\x00')):
            for fmt in (lzma.FORMAT_AUTO, lzma.FORMAT_ALONE):
                try:
                    dec = lzma.LZMADecompressor(fmt); o = dec.decompress(d[off:])
                    if len(o) > 64: hits.append((f,off,'lzma%d'%fmt,len(o),o[:64]))
                except Exception: pass
        r = try_zstd(d, off)
        if r: hits.append((f,off,'zstd',len(r),r[:64]))
        r = try_lz4_frame(d, off)
        if r: hits.append((f,off,'lz4frame',len(r),r[:64]))
        # raw deflate and lz4 block and brotli: every offset (no magic)
        try:
            o = zlib.decompressobj(-15).decompress(d[off:])
            if len(o) > 64: hits.append((f,off,'deflate-raw',len(o),o[:64]))
        except Exception: pass
        r = try_lz4_block(d, off)
        if r: hits.append((f,off,'lz4block',len(r),r[:64]))
        r = try_brotli(d, off)
        if r: hits.append((f,off,'brotli',len(r),r[:64]))
    print(f, 'done', round(time.time()-t0,1), 's', flush=True)

print('HITS:', len(hits))
for h in hits: print(h[0], hex(h[1]), h[2], h[3], h[4][:48])
