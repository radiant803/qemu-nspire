#!/usr/bin/env python3
"""fat12.py IMG ls | cat NAME | put NAME HOSTFILE  -- root directory of a FAT12 floppy"""
import struct, sys
p = sys.argv[1]; d = bytearray(open(p, 'rb').read())
bps, spc, res, nf, nroot, tot, _, spf = struct.unpack_from('<HBHBHHBH', d, 11)
fat = res*bps; root = (res + nf*spf)*bps; data = root + nroot*32; cs = spc*bps; nclus = (tot*bps - data)//cs
def get(c): v, = struct.unpack_from('<H', d, fat + c*3//2); return v >> 4 if c & 1 else v & 0xfff
def put(c, x):
    for f in range(nf):
        o = fat + f*spf*bps + c*3//2; v, = struct.unpack_from('<H', d, o)
        struct.pack_into('<H', d, o, (v & 0xf | x << 4) if c & 1 else (v & 0xf000 | x))
def ents():
    for i in range(nroot):
        o = root + i*32
        if d[o] == 0: return
        if d[o] != 0xe5 and d[o+11] != 15: yield o, d[o:o+8].decode('cp437').strip() + ('.' + d[o+8:o+11].decode('cp437').strip()).rstrip('.'), d[o+11], *struct.unpack_from('<HI', d, o+26)
def chain(c):
    while 2 <= c < 0xff0: yield c; c = get(c)
op = sys.argv[2]
if op == 'ls':
    for _, n, a, c, s in ents(): print(f'{n:13}{a:3} {s}')
    print('free', sum(get(c) == 0 for c in range(2, nclus+2))*cs)
elif op == 'cat':
    for _, n, a, c, s in ents():
        if n == sys.argv[3].upper(): sys.stdout.buffer.write(b''.join(d[data+(k-2)*cs:data+(k-1)*cs] for k in chain(c))[:s])
elif op == 'put':
    new = open(sys.argv[4], 'rb').read()
    name = sys.argv[3].upper()
    o, c = next(((o, c) for o, n, a, c, s in ents() if n == name), (0, 0))
    if not o:       # a new file: take the first free directory slot
        o = next(root + i*32 for i in range(nroot) if d[root + i*32] in (0, 0xe5))
        b, _, e = name.partition('.'); assert 0 < len(b) <= 8 and len(e) <= 3, name
        d[o:o+32] = (b.ljust(8) + e.ljust(3)).encode() + bytes([32]) + bytes(12) + struct.pack('<H', (2026-1980) << 9 | 12 << 5 | 28) + bytes(6)
    for k in list(chain(c)): put(k, 0)
    need = max(1, -(-len(new)//cs)); free = [k for k in range(2, nclus+2) if get(k) == 0][:need]; assert len(free) == need, 'full'
    for i, k in enumerate(free):
        put(k, free[i+1] if i+1 < need else 0xfff); d[data+(k-2)*cs:data+(k-1)*cs] = new[i*cs:(i+1)*cs].ljust(cs, b'\0')
    struct.pack_into('<HI', d, o+26, free[0], len(new)); open(p, 'wb').write(d)
