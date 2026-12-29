#!/usr/bin/env python3
"""build.py PACKAGES BOOTFLOPPY OUTDIR -- make freedos.qcow2.tns, a small FreeDOS 1.4 hard disk, from the official packages.

PACKAGES:   folder with the package .zip files of FreeDOS 1.4 (PKGS below); each holds a program and its source code
            https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.4/  (base/, and util/ for fdbanner)
BOOTFLOPPY: 144m/x86BOOT.img from FD14-FloppyEdition.zip; only used to start the PC that prepares the disk
Needs a Mac with UTM, like the other scripts that use tests/win31/vm.py, and build/qimg (made by tests/media.sh)."""
import atexit, os, shutil, struct, subprocess, sys, time, zipfile
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, top + "/tests/win31")
from vm import VM
pk, boot, out = map(os.path.abspath, sys.argv[1:4]); os.makedirs(out, exist_ok=True); here = os.path.dirname(os.path.abspath(__file__))
PKGS = {"attrib": "ATTRIB.COM", "chkdsk": "CHKDSK.EXE", "choice": "CHOICE.EXE", "ctmouse": "CTMOUSE.EXE", "deltree": "DELTREE.COM", "edit": "EDIT.EXE EDIT.HLP",
        "fc": "FC.EXE", "fdapm": "FDAPM.COM", "fdbanner": "FDBANNER.COM", "fdisk": "FDISK.EXE FDISK.INI", "find": "FIND.COM", "format": "FORMAT.EXE",
        "freecom": "COMMAND.COM", "himemx": "HIMEMX.EXE", "kernel": "SYS.COM KERNL386.SYS COUNTRY.SYS SETVER.SYS", "label": "LABEL.EXE", "mem": "MEM.EXE",
        "more": "MORE.EXE", "move": "MOVE.EXE", "sort": "SORT.EXE", "tree": "TREE.COM", "xcopy": "XCOPY.EXE"}
def member(z, want):
    n = [i for i in z.namelist() if i.upper() == want]; assert len(n) == 1, (want, n); return z.read(n[0])
files, rows = {}, []
for p, names in PKGS.items():
    z = zipfile.ZipFile("%s/%s.zip" % (pk, p))
    for n in names.split(): files[n] = member(z, "BIN/" + n)
    lsm = member(z, "APPINFO/%s.LSM" % p.upper()).decode("cp437"); f = lambda k: next(l.split(":", 1)[1].strip() for l in lsm.splitlines() if l.lower().startswith(k))
    assert any("SOURCE" in i.upper() for i in z.namelist()), p + " has no source"
    rows.append("%-9s %-22s %s" % (p, f("version:"), f("copying-policy:")))
crlf = lambda s: s.replace("\r\n", "\n").replace("\n", "\r\n").encode("cp437")
root = {n: crlf(open(here + "/" + n).read()) for n in ("FDCONFIG.SYS", "AUTOEXEC.BAT", "README.TXT")}
docs = {"COPYING.TXT": crlf(open(top + "/LICENSE").read()), "PACKAGES.TXT": crlf("Package   Version                Licence\n" + "\n".join(rows) + "\n"),
        "HIMEMX.TXT": None, "FDBANNER.TXT": None}
hz = zipfile.ZipFile(pk + "/himemx.zip"); docs["HIMEMX.TXT"] = next(hz.read(i) for i in hz.namelist() if i.upper().startswith("DOC/") and "README" in i.upper())
docs["FDBANNER.TXT"] = crlf(member(zipfile.ZipFile(pk + "/fdbanner.zip"), "SOURCE/FDBANNER/LICENSE").decode())
def put(img, name, data):
    with open(out + "/t", "wb") as f: f.write(data)
    subprocess.run([sys.executable, top + "/tests/fat12.py", img, "put", name, out + "/t"], check=True); os.unlink(out + "/t")
a, b, raw = out + "/a.img", out + "/b.img", out + "/disk.raw"
shutil.copy(boot, a); os.chmod(a, 0o644)
put(a, "FDCONFIG.SYS", b"LASTDRIVE=Z\r\nFILES=30\r\nBUFFERS=20\r\nSHELL=\\FREEDOS\\BIN\\COMMAND.COM \\FREEDOS\\BIN /E:1024 /P=\\FDAUTO.BAT\r\n")
put(a, "FDAUTO.BAT", b"@ECHO OFF\r\nPATH A:\\;A:\\FREEDOS\\BIN\r\nECHO BOOT-OK\r\n")
for n in ("FDISK.EXE", "FDISK.INI"): put(a, n, files[n])
d = bytearray(1474560); d[:512] = open(boot, "rb").read(512); spf, = struct.unpack_from("<H", d, 22)
for i in range(d[16]): d[512 * (1 + i * spf):512 * (1 + i * spf) + 3] = bytes([d[21], 255, 255])
open(b, "wb").write(d)
for g in (files, root, docs):
    for n, x in g.items(): put(b, n, x)
go = ["@echo off", "md c:\\freedos", "md c:\\freedos\\bin", "md c:\\freedos\\doc"]
for g, where in ((files, "freedos\\bin"), (root, ""), (docs, "freedos\\doc")): go += ["copy /y b:\\%s c:\\%s" % (n, where) for n in g]
put(b, "GO.BAT", crlf("\n".join(go) + "\necho ALL-COPIED\n"))
subprocess.run([top + "/build/qimg", "create", "-f", "raw", raw, "100M"], check=True, stdout=subprocess.DEVNULL)
def pc():
    v = VM(["-drive", "file=%s,format=raw,if=floppy,index=0" % a, "-drive", "file=%s,format=raw,if=floppy,index=1" % b, "-drive", "file=%s,format=raw,if=ide,index=0" % raw, "-boot", "a"]); atexit.register(v.p.kill); assert v.wait("BOOT-OK", 30), v.text(); return v
k = 0
def run(v, c, ok="", secs=40, answer=None):
    global k; k += 1; v.type("cls\n" + c + "\n")
    if answer: assert v.wait(answer[0], secs), v.text(); v.type(answer[1] + "\n")
    v.type("echo done%d-\n" % k); end = time.time() + secs
    while time.time() < end:
        t = v.text()
        if any(l.strip() == "done%d-" % k for l in t.split("\n")): assert ok in t, t; print("ok", c, flush=True); return
        time.sleep(.2)
    v.quit(); sys.exit("stuck: " + c + "\n" + t)
v = pc(); run(v, "a:\\fdisk /auto"); v.quit()
v = pc(); run(v, "format c: /q /v:FREEDOS", "", 60, ("YES", "YES")); run(v, "sys c:", "System transferred"); run(v, "a:\\fdisk /mbr")
run(v, "b:go.bat", "ALL-COPIED", 90)
v.quit()
# every file on the disk must be exactly the one from the packages
fat = [sys.executable, "-I", top + "/tests/win95/fat16.py", raw, "cat"]; chk = {"FREEDOS/BIN/" + n: x for n, x in files.items()}
chk.update(root); chk.update({"FREEDOS/DOC/" + n: x for n, x in docs.items()})
kz = zipfile.ZipFile(pk + "/kernel.zip"); chk["KERNEL.SYS"] = member(kz, "BIN/KERNL86.SYS"); chk["COMMAND.COM"] = files["COMMAND.COM"]
for n, x in chk.items(): assert subprocess.run(fat + [n], check=True, capture_output=True).stdout == x, n + " differs"
print(len(chk), "files checked")
subprocess.run([top + "/build/qimg", "convert", "-c", "-f", "raw", "-O", "qcow2", "-o", "compat=0.10", raw, out + "/freedos.qcow2.tns"], check=True)
with zipfile.ZipFile(out + "/freedos-packages-and-sources.zip", "w") as z:
    for p in PKGS: z.write("%s/%s.zip" % (pk, p), p + ".zip")
    z.writestr("PACKAGES.TXT", docs["PACKAGES.TXT"]); z.writestr("COPYING.TXT", docs["COPYING.TXT"]); z.write(os.path.abspath(__file__), "build.py")
    for n in root: z.write(here + "/" + n, "disk-files/" + n)
for f in ("t", "a.img", "b.img"):
    if os.path.exists(out + "/" + f): os.unlink(out + "/" + f)
for f in ("freedos.qcow2.tns", "freedos-packages-and-sources.zip"): print(os.path.getsize(out + "/" + f), f)
