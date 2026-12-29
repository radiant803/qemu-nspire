#!/usr/bin/env python3
"""Turn firmware images into a C header."""
import os, re, sys
o = open(sys.argv[1], "w")
names = []
for p in sys.argv[2:]:
    d = open(p, "rb").read()
    n = os.path.basename(p)
    s = "rom_" + re.sub(r"\W", "_", n)
    o.write(f"static const uint8_t {s}[{len(d)}] __attribute__((aligned(4))) = {{\n")
    for i in range(0, len(d), 24):
        o.write(",".join(str(b) for b in d[i:i+24]) + ",\n")
    o.write("};\n")
    names.append((n, s, len(d)))
o.write("static const struct { const char *name; const uint8_t *data; uint32_t size; } nsp_rom_table[] = {\n")
for n, s, l in names:
    o.write(f'  {{ "{n}", {s}, {l} }},\n')
o.write("};\n")
