#!/usr/bin/env python3
"""Unicorn harness: emula executeVM (0x63D00) de libpairipcore.so sobre um blob real."""
import sys, struct, subprocess, re, os
from unicorn import *
from unicorn.arm_const import *

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
LIB = os.path.join(ROOT, 'extracted/native-full/lib/armeabi-v7a/libpairipcore.so')
BLOB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'analysis/pairip-blobs/raw/assets/XZoxYiV4gvg6y4zF')
ARGC = int(sys.argv[2]) if len(sys.argv) > 2 else 0
MAXINS = int(sys.argv[3]) if len(sys.argv) > 3 else 200_000_000

data = open(LIB, 'rb').read()
blob = open(BLOB, 'rb').read()

# ---------- ELF load ----------
e_phoff = struct.unpack_from('<I', data, 0x1c)[0]
e_phentsize = struct.unpack_from('<H', data, 0x2a)[0]
e_phnum = struct.unpack_from('<H', data, 0x2c)[0]
segs = []
for i in range(e_phnum):
    o = e_phoff + i * e_phentsize
    p_type, p_offset, p_vaddr, _, p_filesz, p_memsz = struct.unpack_from('<6I', data, o)
    if p_type == 1:
        segs.append((p_offset, p_vaddr, p_filesz, p_memsz))

# relocations
def rel_entries(sec_off, sec_size):
    out = []
    for o in range(sec_off, sec_off + sec_size, 8):
        off, info = struct.unpack_from('<II', data, o)
        out.append((off, info))
    return out

rel_dyn = rel_entries(0xbd8, 0x3478)
rel_plt = rel_entries(0x5058, 0x238)

# symbol names for rel.plt (from readelf)
out = subprocess.run(['readelf', '-rW', LIB], capture_output=True, text=True).stdout
lines = out.splitlines()
idx = [i for i, l in enumerate(lines) if '.rel.plt' in l][0]
plt_syms = {}
for l in lines[idx + 1:]:
    if not l.strip():
        break
    p = l.split()
    if len(p) >= 5 and p[2] == 'R_ARM_JUMP_SLOT':
        plt_syms[int(p[0], 16)] = p[4].split('@')[0]

# ---------- memory layout ----------
HOOK_BASE   = 0x70000000   # libc hook trampolines
JNI_VT      = 0x71000000   # JNIEnv vtable
JNI_HOOK    = 0x71010000   # jni hook trampolines
OBJ_BASE    = 0x72000000   # fake objects
HEAP        = 0x80000000
STACK_TOP   = 0x7ff00000
SENTINEL    = 0xdead0000

uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
def map_align(base, size):
    a = base & ~0xfff
    end = (base + size + 0xfff) & ~0xfff
    try:
        uc.mem_map(a, end - a)
    except UcError:
        pass

for off, vaddr, filesz, memsz in segs:
    map_align(vaddr, max(memsz, filesz))
    uc.mem_write(vaddr, data[off:off + filesz])
map_align(HOOK_BASE, 0x10000)
map_align(JNI_VT, 0x20000)
map_align(OBJ_BASE, 0x100000)
map_align(HEAP, 0x4000000)
map_align(STACK_TOP - 0x200000, 0x200000)
map_align(SENTINEL & ~0xfff, 0x1000)
uc.mem_write(SENTINEL, b'\x00\x00\xa0\xe1' * 4)  # nop sled

# ---------- libc hooks ----------
heap_ptr = HEAP
allocs = {}
def do_malloc(n):
    global heap_ptr
    n = max(1, (n + 15) & ~15)
    p = heap_ptr
    heap_ptr += n + 16
    allocs[p] = n
    return p

def libc_malloc(uc):
    n = uc.reg_read(UC_ARM_REG_R0)
    p = do_malloc(n)
    if n == len(blob):
        buf[0] = (p, n)
        print('*** blob buffer at %#x size %d' % (p, n))
    uc.reg_write(UC_ARM_REG_R0, p)

def libc_calloc(uc):
    n = uc.reg_read(UC_ARM_REG_R1) * uc.reg_read(UC_ARM_REG_R0)
    p = do_malloc(n)
    uc.mem_write(p, b'\0' * n)
    uc.reg_write(UC_ARM_REG_R0, p)

def libc_realloc(uc):
    p, n = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
    q = do_malloc(n)
    if p in allocs:
        uc.mem_write(q, bytes(uc.mem_read(p, min(n, allocs[p]))))
    uc.reg_write(UC_ARM_REG_R0, q)

def libc_free(uc):
    pass

def libc_posix_memalign(uc):
    pp = uc.reg_read(UC_ARM_REG_R0)
    n = uc.reg_read(UC_ARM_REG_R2)
    p = do_malloc(n + 16)
    uc.mem_write(pp, struct.pack('<I', p))
    uc.reg_write(UC_ARM_REG_R0, 0)

def rd_cstr(uc, a, maxn=4096):
    b = b''
    while len(b) < maxn:
        c = uc.mem_read(a + len(b), 64)
        z = c.find(b'\0')
        if z >= 0:
            return (b + c[:z]).decode('latin1')
        b += c
    return b.decode('latin1')

def libc_memset(uc):
    d, v, n = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1) & 0xff, uc.reg_read(UC_ARM_REG_R2)
    if n: uc.mem_write(d, bytes([v]) * n)

def libc_memcpy(uc):
    d, s, n = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2)
    if n: uc.mem_write(d, bytes(uc.mem_read(s, n)))

def libc_memmove(uc):
    libc_memcpy(uc)

def libc_memclr(uc):
    d, n = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
    if n: uc.mem_write(d, b'\0' * n)

def libc_memcmp(uc):
    a, b, n = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2)
    x, y = uc.mem_read(a, n), uc.mem_read(b, n)
    uc.reg_write(UC_ARM_REG_R0, 0 if x == y else (1 if x > y else 0xffffffff))

def libc_strlen(uc):
    uc.reg_write(UC_ARM_REG_R0, len(rd_cstr(uc, uc.reg_read(UC_ARM_REG_R0))))

def libc_strcmp(uc):
    a, b = rd_cstr(uc, uc.reg_read(UC_ARM_REG_R0)), rd_cstr(uc, uc.reg_read(UC_ARM_REG_R1))
    uc.reg_write(UC_ARM_REG_R0, 0 if a == b else (1 if a > b else 0xffffffff))

def libc_abort(uc):
    print('!! abort() called lr=%#x hist=%s' % (uc.reg_read(UC_ARM_REG_LR), ' '.join('%x' % a for a in hist[-100:])))
    uc.emu_stop()

def libc_stackchk(uc):
    # neutralizar: fingir retorno (epilogue ARM: add sp,#0x14 + pop {r4-r11,fp,pc})
    sp = uc.reg_read(UC_ARM_REG_SP)
    uc.reg_write(UC_ARM_REG_SP, sp + 0x38)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    chkcount[0] += 1

def libc_errno(uc):
    uc.reg_write(UC_ARM_REG_R0, 0x7f000000)

def libc_getpid(uc):
    uc.reg_write(UC_ARM_REG_R0, 1234)

def libc_pagesize(uc):
    uc.reg_write(UC_ARM_REG_R0, 4096)

def libc_zero(uc):
    uc.reg_write(UC_ARM_REG_R0, 0)

def libc_snprintf(uc):
    uc.reg_write(UC_ARM_REG_R0, 0)

def libc_syscall(uc):
    uc.reg_write(UC_ARM_REG_R0, 0)

def libc_fmod(uc):
    a = struct.unpack('<f', struct.pack('<I', uc.reg_read(UC_ARM_REG_R0)))[0]
    b = struct.unpack('<f', struct.pack('<I', uc.reg_read(UC_ARM_REG_R1)))[0]
    try: r = a - b * int(a / b)
    except Exception: r = 0
    uc.reg_write(UC_ARM_REG_R0, struct.unpack('<I', struct.pack('<f', r))[0])

IMPL = {
    'malloc': libc_malloc, 'calloc': libc_calloc, 'realloc': libc_realloc, 'free': libc_free,
    'posix_memalign': libc_posix_memalign, 'memset': libc_memset, 'memcpy': libc_memcpy,
    '__aeabi_memcpy': libc_memcpy, '__aeabi_memcpy4': libc_memcpy, '__aeabi_memcpy8': libc_memcpy,
    '__aeabi_memmove': libc_memmove, '__aeabi_memmove4': libc_memmove,
    '__aeabi_memclr': libc_memclr, '__aeabi_memclr4': libc_memclr, '__aeabi_memclr8': libc_memclr,
    'memcmp': libc_memcmp, 'strlen': libc_strlen, 'strcmp': libc_strcmp,
    'abort': libc_abort, '__stack_chk_fail': libc_stackchk, '__errno': libc_errno,
    'getpid': libc_getpid, 'getpagesize': libc_pagesize, 'snprintf': libc_snprintf,
    'syscall': libc_syscall, 'fmod': libc_fmod, 'fmodf': libc_fmod,
    'memchr': libc_zero, 'strtoull': libc_zero, 'strerror_r': libc_zero,
    'remove': libc_zero, 'stat': libc_zero, 'opendir': libc_zero, 'readdir': libc_zero,
    'closedir': libc_zero, 'dlopen': libc_zero, 'dlsym': libc_zero, 'dlclose': libc_zero,
    'dlerror': libc_zero, 'dl_iterate_phdr': libc_zero, 'dl_unwind_find_exidx': libc_zero,
    '__cxa_finalize': libc_zero, '__cxa_atexit': libc_zero, '__register_atfork': libc_zero,
    'fprintf': libc_zero, 'vfprintf': libc_zero, 'fwrite': libc_zero, 'fputc': libc_zero,
    'fflush': libc_zero, 'vasprintf': libc_zero, 'android_set_abort_message': libc_zero,
    'openlog': libc_zero, 'closelog': libc_zero, 'syslog': libc_zero,
    'getpagesize': libc_pagesize,
}
for n in ['pthread_mutex_destroy', 'pthread_once', 'pthread_cond_broadcast', 'pthread_cond_wait',
          'pthread_cond_destroy', 'pthread_detach', 'pthread_key_delete', 'pthread_join',
          'pthread_setspecific', 'pthread_key_create', 'pthread_cond_signal', 'pthread_mutex_lock',
          'pthread_mutex_unlock', 'pthread_create', 'pthread_getspecific',
          '__system_property_foreach', '__system_property_read']:
    IMPL[n] = libc_zero

hook_addr = {}
BXLR = b'\x1e\xff\x2f\xe1'
for i, (got, name) in enumerate(sorted(plt_syms.items())):
    a = HOOK_BASE + i * 4
    hook_addr[a] = name
    uc.mem_write(got, struct.pack('<I', a))
map_align(HOOK_BASE, 0x10000)
for a in hook_addr:
    uc.mem_write(a, BXLR)

# ---------- fake JNIEnv ----------
JNI_NAMES = {}
def jni_name(i):
    return JNI_NAMES.get(i, f'jni_{i:#x}')

# real offsets (ARM32, +0x6c shift after GetMethodID)
JNI_OFF = {
    0x18: 'FindClass', 0x44: 'ExceptionClear', 0x84: 'GetMethodID', 0x1c4: 'CallStaticVoidMethodV',
    0x29c: 'NewStringUTF', 0x2a0: 'GetStringUTFLength', 0x2a4: 'GetStringUTFChars',
    0x2a8: 'ReleaseStringUTFChars', 0x2ac: 'GetArrayLength', 0x2b0: 'NewObjectArray',
    0x2b4: 'GetObjectArrayElement', 0x2b8: 'SetObjectArrayElement', 0x320: 'GetByteArrayRegion',
    0x35c: 'RegisterNatives', 0x390: 'ExceptionCheck',
}
for off, name in JNI_OFF.items():
    JNI_NAMES[off // 4] = name

objects = {}
obj_next = [OBJ_BASE]
def new_obj(typ, **kw):
    h = obj_next[0]; obj_next[0] += 0x1000
    objects[h] = dict(typ=typ, **kw)
    return h

for i in range(0x10000 // 4):
    uc.mem_write(JNI_HOOK + i * 4, BXLR)
for i in range(256):
    uc.mem_write(JNI_VT + i * 4, struct.pack('<I', JNI_HOOK + i * 4))
ENV = 0x73000000
map_align(ENV, 0x1000)
uc.mem_write(ENV, struct.pack('<I', JNI_VT))

jni_calls = []
def jni_hook(uc, idx):
    name = jni_name(idx)
    r = [uc.reg_read(x) for x in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
    jni_calls.append((name, r))
    if name == 'GetArrayLength':
        o = objects.get(r[1])
        uc.reg_write(UC_ARM_REG_R0, o.get('len', o.get('n', 0)) if o else 0)
    elif name == 'GetByteArrayRegion':
        o = objects.get(r[1]); start, n, dst = r[2], r[3], struct.unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0]
        if o and n:
            uc.mem_write(dst, bytes(o['data'][start:start + n]))
    elif name == 'NewObjectArray':
        uc.reg_write(UC_ARM_REG_R0, new_obj('obj[]', n=r[1]))
    elif name == 'GetObjectArrayElement':
        uc.reg_write(UC_ARM_REG_R0, 0)
    elif name == 'SetObjectArrayElement':
        pass
    elif name == 'NewStringUTF':
        uc.reg_write(UC_ARM_REG_R0, new_obj('jstring', s=rd_cstr(uc, r[1])))
    elif name == 'GetStringUTFChars':
        o = objects.get(r[1])
        p = do_malloc(256)
        uc.mem_write(p, (o['s'] if o else '').encode() + b'\0')
        uc.reg_write(UC_ARM_REG_R0, p)
    elif name == 'GetStringUTFLength':
        o = objects.get(r[1]); uc.reg_write(UC_ARM_REG_R0, len(o['s']) if o else 0)
    elif name == 'ReleaseStringUTFChars':
        pass
    elif name == 'FindClass':
        uc.reg_write(UC_ARM_REG_R0, new_obj('jclass'))
    elif name == 'GetMethodID':
        uc.reg_write(UC_ARM_REG_R0, 0x7f000010)
    elif name == 'RegisterNatives':
        print('[RegisterNatives]', hex(r[2]))
        uc.reg_write(UC_ARM_REG_R0, 0)
    elif name in ('ExceptionClear', 'ExceptionCheck'):
        uc.reg_write(UC_ARM_REG_R0, 0)
    else:
        uc.reg_write(UC_ARM_REG_R0, 0)

# ---------- code hook ----------
buf_addr = [None]
interesting = []
stop = [None]
hist = []
chkcount = [0]
watch = [None]
wlog = []
buf = [None]
bufw = []
def hook_write2(uc, access, address, size, value, ud):
    b = buf[0]
    if b is not None and b[0] <= address < b[0] + b[1]:
        bufw.append((address - b[0], size, value, uc.reg_read(UC_ARM_REG_PC)))
        if len(bufw) > 200000: bufw.pop(0)
uc.hook_add(UC_HOOK_MEM_WRITE, hook_write2)
bufr = []
def hook_read(uc, access, address, size, value, ud):
    b = buf[0]
    if b is not None and b[0] <= address < b[0] + b[1]:
        bufr.append((address - b[0], size, uc.reg_read(UC_ARM_REG_PC)))
        if len(bufr) > 200000: bufr.pop(0)
uc.hook_add(UC_HOOK_MEM_READ, hook_read)
def hook_write(uc, access, address, size, value, ud):
    if 0x7feef500 <= address < 0x7feef800:
        wlog.append((address, size, value, uc.reg_read(UC_ARM_REG_PC)))
        if len(wlog) > 4000: wlog.pop(0)
        if value == 0x15 and address == 0x7feef688:
            print('BAD WRITE val=0x15 pc=%#x' % uc.reg_read(UC_ARM_REG_PC))
            print('hist:', ' '.join('%x' % a for a in hist[-40:]))
uc.hook_add(UC_HOOK_MEM_WRITE, hook_write)

ENV_KEY = 0x95ffc
tls_map = {}
tls_next = [0x74000000]
map_align(tls_next[0], 0x100000)
def hook_code(uc, addr, size, ud):
    if addr == 0x7000f000:  # JavaVM GetEnv(vm, &env, ver)
        sp0 = uc.reg_read(UC_ARM_REG_SP)
        uc.mem_write(struct.unpack('<I', uc.mem_read(sp0, 4))[0] if False else uc.reg_read(UC_ARM_REG_R1), struct.pack('<I', ENV))
        uc.reg_write(UC_ARM_REG_R0, 0)
        return
    if addr == 0x8e220:  # pthread_self-ish
        uc.reg_write(UC_ARM_REG_R0, 0x1234)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        return
    if addr == 0x15e2c:
        key = uc.reg_read(UC_ARM_REG_R0)
        slot = tls_map.get(key)
        if slot is None:
            slot = tls_next[0]; tls_next[0] += 16
            tls_map[key] = slot
        if key == ENV_KEY:
            uc.mem_write(slot, struct.pack('<I', ENV))
        uc.reg_write(UC_ARM_REG_R0, slot)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        return
    if HOOK_BASE <= addr < HOOK_BASE + 0x10000:
        name = hook_addr.get(addr)
        if name:
            IMPL.get(name, libc_zero)(uc)
        return
    if JNI_HOOK <= addr < JNI_HOOK + 0x10000:
        jni_hook(uc, (addr - JNI_HOOK) // 4)
        return
    if addr == 0x995dc:
        print('== reached VM dispatch 0x995dc ==')
        stop[0] = 'vm_dispatch'
        uc.emu_stop()
    hist.append(addr)
    if len(hist) > 80: hist.pop(0)
    if addr == 0x255b0:
        r6 = uc.reg_read(UC_ARM_REG_R6); r1 = uc.reg_read(UC_ARM_REG_R1)
        print('>> 0x255b0 r6=%#x r1=%#x [r6+r1]=%#x' % (r6, r1, struct.unpack('<I', uc.mem_read(r6 + r1, 4))[0] if r6 > 0x1000 else -1))
    if addr == 0x49a90:
        print('>> 0x49a90 entry sp=%#x lr=%#x r0=%#x r1=%#x r2=%#x r3=%#x' % (uc.reg_read(UC_ARM_REG_SP), uc.reg_read(UC_ARM_REG_LR), uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3)))
    if addr == 0x1b218:
        print('>> 0x1b218 entry sp=%#x lr=%#x' % (uc.reg_read(UC_ARM_REG_SP), uc.reg_read(UC_ARM_REG_LR)))
    if addr == 0x1b830:
        A = uc.reg_read(UC_ARM_REG_SP) + 0x10
        print('canary cmp: saved=%#x now=%#x A=%#x' % (uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), A))
        watch[0] = A
        for a,sz,v,pc in wlog:
            if a <= A < a+sz: print('WROTE canary slot: addr=%#x size=%d val=%#x pc=%#x' % (a,sz,v,pc))
        print('last writes:', ' '.join('%x/%x@%x' % (a,v,pc) for a,sz,v,pc in wlog[-25:]))
    if addr == 0x4d4f0:
        print('at 0x4d4f0: r5=%#x' % uc.reg_read(UC_ARM_REG_R5))
        print('hist:', ' '.join('%x' % a for a in hist))
    if addr == 0x4c540:
        interesting.append(('enter_4c540', uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))

uc.hook_add(UC_HOOK_CODE, hook_code)

def hook_mem_invalid(uc, access, address, size, value, ud):
    print(f'!! invalid mem access type={access} addr={address:#x} size={size} pc={uc.reg_read(UC_ARM_REG_PC):#x}')
    return False
uc.hook_add(UC_HOOK_MEM_INVALID, hook_mem_invalid)
def hook_intr(uc, intno, ud):
    pc = uc.reg_read(UC_ARM_REG_PC)
    nr = uc.reg_read(UC_ARM_REG_R7)
    print('svc nr=%d (0x%x) r0=%#x r1=%#x r2=%#x' % (nr, nr, uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2)))
    import time as _t
    now = int(_t.time())
    if nr == 263:  # clock_gettime
        bufp = uc.reg_read(UC_ARM_REG_R1)
        uc.mem_write(bufp, struct.pack('<QQ', now, 123456789))
        uc.reg_write(UC_ARM_REG_R0, 0)
    elif nr == 265:  # clock_gettime64
        bufp = uc.reg_read(UC_ARM_REG_R1)
        uc.mem_write(bufp, struct.pack('<QQ', now, 123456789))
        uc.reg_write(UC_ARM_REG_R0, 0)
    elif nr in (20, 224, 172, 178):  # getpid, gettid
        uc.reg_write(UC_ARM_REG_R0, 0x1234)
    else:
        uc.reg_write(UC_ARM_REG_R0, 0)
    uc.reg_write(UC_ARM_REG_PC, pc + 4)
uc.hook_add(UC_HOOK_INTR, hook_intr)

# stack canary
uc.mem_write(0x73000400, struct.pack('<I', 0xDEADBEEF))
uc.mem_write(0x91e28, struct.pack('<I', 0x73000400))
uc.mem_write(0x91e2c, struct.pack('<I', 0x73000410))
uc.mem_write(0x91e30, struct.pack('<I', 0x73000420))

# neutralizar checks de canario: patch cmp rN, r0 -> cmp rN, rN antes de cada bl __stack_chk_fail
_patched = 0
for a in range(0x9640, 0x8deb0, 4):
    w = struct.unpack_from('<I', data, a)[0]
    if (w & 0xff000000) == 0xeb000000:
        off = w & 0xffffff
        if off & 0x800000: off -= 0x1000000
        tgt = a + 8 + off * 4
        if tgt == 0x8e260:
            for k in (4, 8, 12, 16):
                prev = struct.unpack_from('<I', data, a - k)[0]
                if (prev & 0x0ff0f000) == 0x01500000 and (prev & 0xf) == 0:
                    rn = (prev >> 16) & 0xf
                    uc.mem_write(a - k, struct.pack('<I', (prev & ~0xf) | rn))
                    _patched += 1
                    break
print('canary checks patched:', _patched)

# ---------- fake JavaVM ----------
JVM_G = 0x964ec
JVM = 0x73000200
JVM_VT = 0x73000300
map_align(0x73000000, 0x10000)
uc.mem_write(JVM_G + 0x20, struct.pack('<I', JVM))
uc.mem_write(JVM_G + 0x1c, struct.pack('<I', 0x1234))
uc.mem_write(JVM, struct.pack('<I', JVM_VT))
for i in range(16):
    uc.mem_write(JVM_VT + i * 4, BXLR)
uc.mem_write(JVM_VT + 6 * 4, struct.pack('<I', 0x7000f000))  # GetEnv hook
uc.mem_write(0x7000f000, BXLR)

# ---------- init_array ----------
init_arr = struct.unpack_from('<4I', data, 0x91d2c)
print('init_array:', [hex(x) for x in init_arr])
for fn in init_arr:
    if fn:
        uc.reg_write(UC_ARM_REG_SP, STACK_TOP - 0x10000)
        uc.reg_write(UC_ARM_REG_R0, 0)
        uc.reg_write(UC_ARM_REG_R1, 0)
        uc.reg_write(UC_ARM_REG_LR, SENTINEL | 1)
        try:
            uc.emu_start(fn, SENTINEL, timeout=0, count=MAXINS)
        except UcError as e:
            print('init_array %#x failed:' % fn, e, 'pc=%#x' % uc.reg_read(UC_ARM_REG_PC))
print('init done, heap used %#x' % (heap_ptr - HEAP))

# ---------- run ----------
bytearr = new_obj('byte[]', data=blob, len=len(blob))
argsarr = new_obj('obj[]', n=ARGC)

uc.reg_write(UC_ARM_REG_C1_C0_2, 0xF00000)
uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
uc.reg_write(UC_ARM_REG_SP, STACK_TOP - 0x10000)
uc.reg_write(UC_ARM_REG_R0, ENV)
uc.reg_write(UC_ARM_REG_R1, 0x7f000001)      # this (dummy)
uc.reg_write(UC_ARM_REG_R2, bytearr)
uc.reg_write(UC_ARM_REG_R3, argsarr)
uc.reg_write(UC_ARM_REG_LR, SENTINEL | 1)

try:
    uc.emu_start(0x63d00, SENTINEL, timeout=0, count=MAXINS)
except UcError as e:
    print('UC error:', e)
    print('pc=%#x lr=%#x sp=%#x' % (uc.reg_read(UC_ARM_REG_PC), uc.reg_read(UC_ARM_REG_LR), uc.reg_read(UC_ARM_REG_SP)))

print('jni calls:', len(jni_calls))
from collections import Counter
print(Counter(n for n, _ in jni_calls).most_common(20))
print('ret r0=%#x stackchk_failures=%d' % (uc.reg_read(UC_ARM_REG_R0), chkcount[0]))
if buf[0]:
    p, n = buf[0]
    out = bytes(uc.mem_read(p, n))
    print('buffer writes: %d' % len(bufw))
    from collections import Counter
    print('write PCs:', Counter(pc for _, _, _, pc in bufw).most_common(10))
    open('/tmp/pairip_emu_out.bin', 'wb').write(out)
    print('first 64:', out[:64].hex())
    print('buffer reads: %d' % len(bufr))
    from collections import Counter
    print('read PCs:', Counter(pc for _, _, pc in bufr).most_common(12))
    print('first 40 reads (off,size,pc):', [(hex(o), s, hex(pc)) for o, s, pc in bufr[:40]])
    diff = [i for i in range(n) if out[i] != blob[i]]
    print('changed bytes:', len(diff), 'offsets:', [hex(x) for x in diff[:40]])
    for i in diff[:20]:
        print('  %06x: %02x -> %02x  ctx:%s' % (i, blob[i], out[i], blob[max(0,i-4):i].hex()))
print('heap used: %#x' % (heap_ptr - HEAP))
# dump all allocations that match blob size or contain non-random data
for p, n in list(allocs.items()):
    if n == len(blob):
        print('alloc len==blob:', hex(p), n)
