#!/usr/bin/env python3
"""ppm2png.py SCALE IN.ppm OUT.png ... -- simulator screenshots to PNG, enlarged without smoothing."""
import struct, sys, zlib
z = int(sys.argv[1]); k = lambda t, x: struct.pack(">I", len(x)) + t + x + struct.pack(">I", zlib.crc32(t + x))
for a, b in zip(sys.argv[2::2], sys.argv[3::2]):
    d = open(a, "rb").read(); v = d.split(None, 4)[:4]; w, h = int(v[1]), int(v[2]); r = d[-w*h*3:]; o = b""
    for y in range(h):
        l = b"\0" + b"".join(r[(y*w+x)*3:(y*w+x)*3+3] * z for x in range(w)); o += l * z
    open(b, "wb").write(b"\x89PNG\r\n\x1a\n" + k(b"IHDR", struct.pack(">IIBBBBB", w*z, h*z, 8, 2, 0, 0, 0)) + k(b"IDAT", zlib.compress(o, 9)) + k(b"IEND", b""))
