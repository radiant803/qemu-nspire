#!/usr/bin/env python3
"""fat16.py RAW ls DIR | cat PATH -- read files (8.3 names) from the FAT16 partition at sector 63."""
import struct, sys
f = open(sys.argv[1], "rb"); B = 63 * 512; f.seek(B); b = f.read(512)
bps, spc, res, nf, nr, _, _, spf = struct.unpack_from("<HBHBHHBH", b, 11); cs = bps * spc
f.seek(B + res * bps); fat = struct.unpack("<%dH" % (spf * 256), f.read(spf * 512)); R = B + (res + nf * spf) * bps; D = R + nr * 32
def chain(c):
    o = b""
    while 2 <= c < 0xfff0: f.seek(D + (c - 2) * cs); o += f.read(cs); c = fat[c]
    return o
def ents(d):
    for i in range(0, len(d), 32):
        e = d[i:i+32]
        if not e[0]: break
        if e[0] == 0xe5 or e[11] & 8: continue
        yield (e[:8].decode("cp437").strip() + "." + e[8:11].decode("cp437").strip()).strip("."), e[11], *struct.unpack_from("<HI", e, 26)
f.seek(R); cur = f.read(nr * 32); parts = [p for p in (sys.argv[3] if len(sys.argv) > 3 else "").upper().split("/") if p]
for i, p in enumerate(parts):
    n, a, c, s = next(x for x in ents(cur) if x[0] == p); cur = chain(c)
if sys.argv[2] == "ls":
    for n, a, c, s in ents(cur): print("%10d %s%s" % (s, n, "/" if a & 16 else ""))
else: sys.stdout.buffer.write(cur[:s])
