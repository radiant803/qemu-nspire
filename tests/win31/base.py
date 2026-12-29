#!/usr/bin/env python3
"""base.py OUT_RAW SIZE_MB -- make a bootable FreeDOS hard disk (C:) with memory and mouse drivers, using UTM's QEMU."""
import os, shutil, struct, subprocess, sys
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); X = top + "/dl/games/x/"
out, mb = os.path.abspath(sys.argv[1]), int(sys.argv[2]); fl = out + ".flp"
cyl = mb * 2048 // (16 * 63); n = cyl * 16 * 63
m = bytearray(512)
m[446:462] = struct.pack("<B3sB3sII", 0x80, b"\x01\x01\x00", 6, bytes([15, 63 | ((cyl - 1) >> 8) << 6, (cyl - 1) & 255]), 63, n - 63)
m[510:] = b"\x55\xaa"
with open(out, "wb") as f: f.write(m); f.truncate(n * 512)
shutil.copy(top + "/dist/freedos.img.tns", fl)
def put(name, data):
    t = out + ".tmp"
    with open(t, "wb") as f: f.write(data)
    subprocess.run([sys.executable, top + "/tests/fat12.py", fl, "put", name, t], check=True); os.unlink(t)
crlf = lambda s: s.replace("\n", "\r\n").encode()
put("FDCONFIG.SYS", crlf("FILES=40\nSHELL=\\FREEDOS\\BIN\\COMMAND.COM \\FREEDOS\\BIN /E:2048 /P=\\FDAUTO.BAT\n"))
put("FDAUTO.BAT", crlf("""@echo off
SET PATH=A:\\FREEDOS\\BIN
FDISK /MBR
FORMAT C: /Q /U /V:NSPIRE < A:\\YES
SYS A: C:
MD C:\\DOS
FOR %%f IN (COMMAND.COM ATTRIB.COM FDAPM.COM MEM.EXE XCOPY.EXE MORE.EXE DELTREE.COM) DO COPY A:\\FREEDOS\\BIN\\%%f C:\\DOS
COPY A:\\HIMEMX.EXE C:\\DOS
COPY A:\\CTMOUSE.EXE C:\\DOS
COPY A:\\SHARE.COM C:\\DOS
COPY A:\\CFG C:\\FDCONFIG.SYS
COPY A:\\AUTO C:\\AUTOEXEC.BAT
DIR C:\\ > C:\\BUILD.LOG
FDAPM POWEROFF
"""))
put("YES", crlf("YES\n"))
put("CFG", crlf("""LASTDRIVE=Z
FILES=60
BUFFERS=20
STACKS=9,256
DOS=HIGH
DEVICE=C:\\DOS\\HIMEMX.EXE
SHELL=C:\\DOS\\COMMAND.COM C:\\DOS /E:1024 /P=C:\\AUTOEXEC.BAT
"""))
put("AUTO", crlf("""@echo off
SET PATH=C:\\DOS
MD C:\\TEMP > NUL
SET TEMP=C:\\TEMP
CTMOUSE > NUL
ECHO FreeDOS hard disk ready
"""))
find = lambda d, n: next(os.path.join(r, f) for r, _, fs in os.walk(X + d) for f in fs if f.upper() == n)
for d, n in (("himemx", "HIMEMX.EXE"), ("ctmouse", "CTMOUSE.EXE"), ("share", "SHARE.COM")): put(n, open(find(d, n), "rb").read())
subprocess.run([top + "/build/utmqemu", "i386", "-L", "/Applications/UTM.app/Contents/Resources/qemu", "-M", "pc", "-cpu", "pentium3", "-m", "16",
    "-display", "none", "-monitor", "none", "-net", "none", "-drive", "file=%s,format=raw,if=floppy" % fl, "-drive", "file=%s,format=raw,if=ide,index=0" % out, "-boot", "a"],
    timeout=60, stdin=subprocess.DEVNULL)
