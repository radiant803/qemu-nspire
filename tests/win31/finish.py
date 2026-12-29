#!/usr/bin/env python3
"""finish.py RAW -- final CONFIG.SYS and AUTOEXEC.BAT for the calculator."""
import os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm import VM, top
raw = os.path.abspath(sys.argv[1]); fl = raw + ".flp"; shutil.copy(top + "/dist/freedos.img.tns", fl)
for name, text in (("CONFIG.SYS", "DEVICE=C:\\DOS\\HIMEM.SYS /TESTMEM:OFF\nDOS=HIGH\nFILES=40\nBUFFERS=20\nSTACKS=9,256\nSHELL=C:\\DOS\\COMMAND.COM C:\\DOS\\ /E:512 /P\n"),
    ("AUTOEXEC.BAT", """@ECHO OFF
PROMPT $P$G
PATH C:\\WINDOWS;C:\\DOS
SET TEMP=C:\\TEMP
CHOICE /C:WD /T:W,4 Start Windows, or stay in DOS
IF ERRORLEVEL 2 GOTO DOS
WIN /S
CLS
ECHO It is now safe to quit QEMU.
:DOS
ECHO Type WIN /S to start Windows (WIN alone for 386 enhanced mode).
""")):
    with open(raw + ".t", "wb") as f: f.write(text.replace("\n", "\r\n").encode())
    subprocess.run([sys.executable, top + "/tests/fat12.py", fl, "put", name, raw + ".t"], check=True)
v = VM(["-drive", "file=%s,format=raw,if=floppy" % fl, "-drive", "file=%s,format=raw,if=ide,index=0" % raw, "-boot", "c"])
assert v.wait("C:\\>", 40); v.type("copy /y a:\\config.sys c:\\\n"); time.sleep(3); v.type("copy /y a:\\autoexec.bat c:\\\n"); time.sleep(3); print(v.text()[-160:]); v.quit(); os.unlink(fl); os.unlink(raw + ".t")
