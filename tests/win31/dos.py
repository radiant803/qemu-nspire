#!/usr/bin/env python3
"""dos.py OUT_RAW SIZE_MB -- MS-DOS 6.22 hard disk with the Windows 3.1 setup files in C:\\W31 (needs win31/disks and win31/dos622)."""
import glob, os, shutil, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm import VM, top
out, mb = os.path.abspath(sys.argv[1]), int(sys.argv[2])
cyl = mb * 2048 // (16 * 63); n = cyl * 16 * 63
m = bytearray(512)
m[446:462] = struct.pack("<B3sB3sII", 0x80, b"\x01\x01\x00", 6, bytes([15, 63 | ((cyl - 1) >> 8) << 6, (cyl - 1) & 255]), 63, n - 63)
m[510:] = b"\x55\xaa"
with open(out, "wb") as f: f.write(m); f.truncate(n * 512)
tmp = out + ".d"; os.makedirs(tmp, exist_ok=True)
def copy(src, name): shutil.copy(src, tmp + "/" + name); os.chmod(tmp + "/" + name, 0o644); return tmp + "/" + name
boot = copy(top + "/win31/dos622/dos-622-disk1.img", "boot.img"); d2 = copy(top + "/win31/dos622/dos-622-disk2.img", "d2.img")
w = [copy(f, "w%d.img" % i) for i, f in enumerate(sorted(glob.glob(top + "/win31/disks/*.img")))]; assert len(w) == 6
def put(img, name, text):
    with open(tmp + "/t", "wb") as f: f.write(text.replace("\n", "\r\n").encode())
    subprocess.run([sys.executable, top + "/tests/fat12.py", img, "put", name, tmp + "/t"], check=True)
put(boot, "AUTOEXEC.BAT", "@ECHO OFF\nPROMPT $P$G\nECHO BOOT-OK\n"); put(boot, "CONFIG.SYS", "FILES=30\nBUFFERS=30\n")
v = VM(["-drive", "file=%s,format=raw,if=floppy" % boot, "-drive", "file=%s,format=raw,if=ide,index=0" % out, "-boot", "a"])
step = 0
def run(c, secs=60):
    global step; step += 1; tag = "DONE%d-" % step
    v.type("cls\n"); time.sleep(0.3); v.type(c + "\n"); v.type("echo done%d-\n" % step)
    end = time.time() + secs
    while time.time() < end:
        t = v.text()
        if any(l.strip().lower() == tag.lower() for l in t.split("\n")): print("ok  ", c, "|", " / ".join(l for l in t.split("\n") if l.strip() and ">" not in l)[-160:], flush=True); return
        time.sleep(0.3)
    print("STUCK", c, "\n" + v.text()); v.quit(); sys.exit(1)
if not v.wait("BOOT-OK", 40): print(v.text()); v.quit(); sys.exit(1)
run("fdisk /mbr"); run("format c: /u /s /v:NSPIRE /autotest", 120)
run("md c:\\dos"); run("md c:\\w31"); run("md c:\\temp"); run("copy a:*.exe c:\\dos"); run("copy a:*.com c:\\dos"); run("expand a:mem.ex_ c:\\dos\\mem.exe"); run("expand a:xcopy.ex_ c:\\dos\\xcopy.exe"); run("expand a:emm386.ex_ c:\\dos\\emm386.exe")
run("del c:\\dos\\setup.exe"); run("set path=c:\\dos"); run("c:")
v.floppy(d2)
for a, b in (("himem.sy_", "himem.sys"), ("smartdrv.ex_", "smartdrv.exe"), ("share.ex_", "share.exe"), ("doskey.co_", "doskey.com"), ("find.ex_", "find.exe"), ("move.ex_", "move.exe"), ("deltree.ex_", "deltree.exe"), ("setver.ex_", "setver.exe")): run("expand a:%s c:\\dos\\%s" % (a, b))
run("copy a:more.com c:\\dos"); run("copy a:choice.com c:\\dos")
for f in w: v.floppy(f); run("copy a:*.* c:\\w31", 90)
run("dir c:\\w31"); v.quit(); shutil.rmtree(tmp)
