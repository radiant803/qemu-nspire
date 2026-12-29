#!/usr/bin/env python3
"""build.py ARCH05_ISO OUT_RAW SIZE_MB -- install Arch 0.5 from its CD onto a raw disk image, using UTM's QEMU."""
import os, struct, subprocess, sys, time
here = os.path.dirname(os.path.abspath(__file__)); top = os.path.dirname(os.path.dirname(here))
iso, out, mb = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3])
cyl = mb * 2048 // (16 * 63); n = cyl * 16 * 63
m = bytearray(512)
m[446:462] = struct.pack("<B3sB3sII", 0x80, b"\x01\x01\x00", 0x83, bytes([15, 63 | ((cyl - 1) >> 8) << 6, (cyl - 1) & 255]), 63, n - 63)
m[510:] = b"\x55\xaa"
with open(out, "wb") as f: f.write(m); f.truncate(n * 512)
scr = out + ".sh"; s = open(here + "/install.sh", "rb").read()
with open(scr, "wb") as f: f.write(s + b"\n" * (64 * 1024 - len(s)))
log = out + ".log"; open(log, "w").close()
p = subprocess.Popen([top + "/build/utmqemu", "i386", "-L", "/Applications/UTM.app/Contents/Resources/qemu", "-M", "pc", "-cpu", "pentium3",
    "-m", "192", "-display", "none", "-monitor", "stdio", "-net", "none", "-drive", "file=%s,format=raw,if=ide,index=0" % out,
    "-drive", "file=%s,format=raw,if=ide,index=1" % scr, "-cdrom", iso, "-boot", "d", "-serial", "file:" + log], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
def cmd(c): p.stdin.write((c + "\n").encode()); p.stdin.flush()
K = {" ": "spc", "\n": "ret", "/": "slash", "=": "equal", "|": "shift-backslash"}
def typ(t):
    for c in t: cmd("sendkey " + K.get(c, c)); time.sleep(0.12)
time.sleep(8); typ("\n"); time.sleep(30); typ("\n"); typ("dd if=/dev/discs/disc1/disc bs=1k count=64 | sh\n")
t = time.time()
while time.time() - t < 420 and b"INSTALL-DONE\n" not in open(log, "rb").read().replace(b"\r", b"").replace(b"echo INSTALL-DONE", b""): time.sleep(2)
time.sleep(2); cmd("quit"); p.wait(); os.unlink(scr)
