#!/usr/bin/env python3
"""link.py in.o out.bin BASE -- lay out one i386 ELF object and relocate it."""
import struct, sys
d = open(sys.argv[1], 'rb').read(); base = int(sys.argv[3], 0)
shoff, = struct.unpack_from('<I', d, 32); n, sidx = struct.unpack_from('<HH', d, 48)
S = [list(struct.unpack_from('<10I', d, shoff + i*40)) for i in range(n)]
name = lambda off, t: d[S[t][4]+off:d.index(b'\0', S[t][4]+off)].decode()
order = lambda i: (name(S[i][0], sidx) != '.start', S[i][1] == 8, i)
addr, pos = {}, base
for i in sorted((i for i in range(n) if S[i][2] & 2), key=order):
    al = max(S[i][8], 1); pos = (pos + al - 1) & -al
    addr[i] = pos; pos += S[i][5]
end_file = max(addr[i] + S[i][5] for i in addr if S[i][1] != 8)
out = bytearray(end_file - base)
for i in addr:
    if S[i][1] != 8: out[addr[i]-base:addr[i]-base+S[i][5]] = d[S[i][4]:S[i][4]+S[i][5]]
for s in S:
    if s[1] != 9 or s[7] not in addr: continue
    for o in range(0, s[5], 8):
        off, info = struct.unpack_from('<II', d, s[4]+o)
        v, size, inf, oth, shn = struct.unpack_from('<IIBBH', d, S[s[6]][4] + (info >> 8)*16 + 4)
        assert shn in addr or shn >= 0xfff1, "undefined symbol " + name(struct.unpack_from('<I', d, S[s[6]][4] + (info>>8)*16)[0], S[s[6]][6])
        sym = v + addr.get(shn, 0); p = addr[s[7]] + off; a, = struct.unpack_from('<I', (bytes(out) + bytes(4)), p-base)
        t = info & 255
        if t in (20, 21):       # 16-bit absolute / relative
            a, = struct.unpack_from('<h', out, p-base)
            struct.pack_into('<H', out, p-base, (sym + a - (p if t == 21 else 0)) & 0xffff)
            continue
        assert t in (1, 2, 4), t
        struct.pack_into('<I', out, p-base, (sym + a - (p if t != 1 else 0)) & 0xffffffff)
# bss is cleared by the loader area being zero sectors: include it when small
out += bytes(pos - end_file)
open(sys.argv[2], 'wb').write(out); print("kernel", len(out), "bytes at", hex(base))
