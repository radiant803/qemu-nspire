#!/usr/bin/env python3
"""pack.py RAW QCOW2 -- clear free FAT16 clusters, then write a compressed image."""
import os, struct, subprocess, sys
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
d = bytearray(open(sys.argv[1], "rb").read()); b = 63 * 512
bps, spc, res, nf, nroot, t16, _, spf = struct.unpack_from("<HBHBHHBH", d, b + 11); tot = t16 or struct.unpack_from("<I", d, b + 32)[0]
fat = b + res * bps; data = fat + nf * spf * bps + nroot * 32; cs = spc * bps; free = 0
for c in range(2, (b + tot * bps - data) // cs + 2):
    if not struct.unpack_from("<H", d, fat + c * 2)[0]: d[data + (c - 2) * cs:data + (c - 1) * cs] = bytes(cs); free += 1
open(sys.argv[1], "wb").write(d); print("free", free * cs // 1024, "KB, cluster", cs)
if os.path.exists(sys.argv[2]): os.unlink(sys.argv[2])
subprocess.run([top + "/build/qimg", "convert", "-c", "-f", "raw", "-O", "qcow2", "-o", "compat=0.10", sys.argv[1], sys.argv[2]], check=True); print(os.path.getsize(sys.argv[2]))
