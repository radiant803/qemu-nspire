#!/usr/bin/env python3
"""scan.py IMG... -- check FAT12 floppy images: geometry, label, files, unreadable chains."""
import struct, sys
for p in sys.argv[1:]:
    d = open(p, 'rb').read(); print('==', p, len(d), 'boot sig', d[510:512].hex(), 'OEM', d[3:11])
    try:
        bps, spc, res, nf, nroot, tot, media, spf = struct.unpack_from('<HBHBHHBH', d, 11)
        if bps != 512 or not spc: print('  not a plain FAT floppy'); continue
        fat = res*bps; root = (res+nf*spf)*bps; data = root+nroot*32; cs = spc*bps
        get = lambda c: (lambda v: v >> 4 if c & 1 else v & 0xfff)(struct.unpack_from('<H', d, fat+c*3//2)[0])
        print('  sectors', tot, 'image matches' if tot*bps == len(d) else 'IMAGE SIZE DIFFERS', '| FAT copies agree' if d[fat:fat+spf*bps] == d[fat+spf*bps:fat+2*spf*bps] else '| FAT COPIES DIFFER')
        out = []; bad = []
        for i in range(nroot):
            e = d[root+i*32:root+i*32+32]
            if not e[0]: break
            if e[0] == 0xe5 or e[11] == 15: continue
            n = e[:8].decode('cp437').strip() + ('.' + e[8:11].decode('cp437').strip()).rstrip('.'); c, s = struct.unpack_from('<HI', e, 26)
            if e[11] & 8: print('  label', e[:11]); continue
            k = 0; q = c
            while 2 <= q < 0xff0 and k < 3000: k += 1; q = get(q)
            if not e[11] & 16 and k != -(-s//cs): bad.append(n)
            out.append(n)
        print('  files', len(out), 'broken', bad, '|', ' '.join(out[:400]))
    except Exception as x: print('  error', x)
