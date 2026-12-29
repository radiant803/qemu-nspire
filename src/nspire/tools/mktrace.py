#!/usr/bin/env python3
"""trace-events -> trace.h with every trace point compiled out."""
import re, sys
out = ["#ifndef TRACE_H", "#define TRACE_H", '#include "qemu-common.h"']
for line in open(sys.argv[1]):
    line = line.strip()
    if not line or line.startswith("#"):
        continue
    m = re.match(r"(?:disable\s+)?(\w+)\(", line)
    if m:
        out.append(f"#define trace_{m.group(1)}(...) do {{ }} while (0)")
        out.append(f"#define trace_{m.group(1)}_enabled() 0")
out.append("#endif")
open(sys.argv[2], "w").write("\n".join(out) + "\n")
