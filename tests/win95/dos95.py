#!/usr/bin/env python3
"""dos95.py OUT_RAW SIZE_MB -- MS-DOS 6.22 hard disk (one FAT16 partition) ready for Windows 95 Setup."""
import os, shutil, struct, subprocess, sys, time
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, top + "/tests/win31")
from vm import VM
out, mb = os.path.abspath(sys.argv[1]), int(sys.argv[2])
cyl = mb * 2048 // (16 * 63); n = cyl * 16 * 63; assert cyl <= 1023, "past the 504 MB BIOS limit"
m = bytearray(512)
m[446:462] = struct.pack("<B3sB3sII", 0x80, b"\x01\x01\x00", 6, bytes([15, 63 | ((cyl - 1) >> 8) << 6, (cyl - 1) & 255]), 63, n - 63)
m[510:] = b"\x55\xaa"
with open(out, "wb") as f: f.write(m); f.truncate(n * 512)
tmp = out + ".d"; os.makedirs(tmp, exist_ok=True)
def copy(src, name): shutil.copy(src, tmp + "/" + name); os.chmod(tmp + "/" + name, 0o644); return tmp + "/" + name
boot = copy(top + "/win31/dos622/dos-622-disk1.img", "boot.img"); d2 = copy(top + "/win31/dos622/dos-622-disk2.img", "d2.img"); fd = copy(top + "/dist/freedos.img.tns", "fd.img")
def put(img, name, data):
    with open(tmp + "/t", "wb") as f: f.write(data if isinstance(data, bytes) else data.replace("\n", "\r\n").encode())
    subprocess.run([sys.executable, top + "/tests/fat12.py", img, "put", name, tmp + "/t"], check=True)
put(boot, "AUTOEXEC.BAT", "@ECHO OFF\nPROMPT $P$G\nECHO BOOT-OK\n"); put(boot, "CONFIG.SYS", "FILES=30\nBUFFERS=30\n")
udvd = next(os.path.join(r, f) for r, _, fs in os.walk(top + "/dl/games/x/udvd2") for f in fs if f.upper() == "UDVD2.SYS")
put(fd, "UDVD2.SYS", open(udvd, "rb").read())
put(fd, "CONFIG.SYS", """[MENU]
MENUITEM=HD,Hard disk only
MENUITEM=CD,With CD drive
MENUDEFAULT=HD,4
[COMMON]
DEVICE=C:\\DOS\\HIMEM.SYS /TESTMEM:OFF
DOS=HIGH
FILES=60
BUFFERS=30
STACKS=9,256
LASTDRIVE=Z
SHELL=C:\\DOS\\COMMAND.COM C:\\DOS\\ /E:512 /P
[HD]
[CD]
DEVICE=C:\\DOS\\UDVD2.SYS /D:NSPCD
""")
put(fd, "AUTOEXEC.BAT", """@ECHO OFF
PROMPT $P$G
PATH C:\\DOS
SET TEMP=C:\\TEMP
IF "%CONFIG%"=="CD" C:\\DOS\\MSCDEX.EXE /D:NSPCD /L:D
ECHO MS-DOS READY
""")
v = VM(["-drive", "file=%s,format=raw,if=floppy" % boot, "-drive", "file=%s,format=raw,if=ide,index=0" % out, "-boot", "a"])
step = 0
def run(c, secs=60):
    global step; step += 1; tag = "DONE%d-" % step
    v.type("cls\n"); time.sleep(0.3); v.type(c + "\n"); v.type("echo done%d-\n" % step); end = time.time() + secs
    while time.time() < end:
        t = v.text()
        if any(l.strip().lower() == tag.lower() for l in t.split("\n")): print("ok  ", c, "|", " / ".join(l.strip() for l in t.split("\n") if l.strip() and ">" not in l)[-110:], flush=True); return
        time.sleep(0.3)
    print("STUCK", c, "\n" + v.text()); v.quit(); sys.exit(1)
if not v.wait("BOOT-OK", 40): print(v.text()); v.quit(); sys.exit(1)
run("fdisk /mbr"); run("format c: /u /s /v:NSPIRE95 /autotest", 400)
for d in ("dos", "temp", "win95"): run("md c:\\" + d)
run("copy a:*.exe c:\\dos"); run("copy a:*.com c:\\dos"); run("del c:\\dos\\setup.exe")
run("expand a:mem.ex_ c:\\dos\\mem.exe"); run("expand a:xcopy.ex_ c:\\dos\\xcopy.exe"); run("expand a:emm386.ex_ c:\\dos\\emm386.exe"); run("copy a:scandisk.ini c:\\dos")
run("set path=c:\\dos"); run("c:"); v.floppy(d2)
for a, b in (("himem.sy_", "himem.sys"), ("smartdrv.ex_", "smartdrv.exe"), ("doskey.co_", "doskey.com"), ("find.ex_", "find.exe"), ("move.ex_", "move.exe"), ("deltree.ex_", "deltree.exe"), ("setver.ex_", "setver.exe")): run("expand a:%s c:\\dos\\%s" % (a, b))
run("copy a:more.com c:\\dos"); run("copy a:choice.com c:\\dos")
v.floppy(fd); run("copy a:\\udvd2.sys c:\\dos"); run("copy a:\\config.sys c:\\"); run("copy a:\\autoexec.bat c:\\"); run("dir c:\\"); run("chkdsk c:"); v.quit(); shutil.rmtree(tmp)
