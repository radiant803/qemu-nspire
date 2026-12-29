#!/usr/bin/env python3
"""tidy.py RAW -- slim an installed Windows 95 disk for the calculator (removes C:\\WIN95 and the DOS menu, caps the swap file)."""
import os, shutil, subprocess, sys, time
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, top + "/tests/win31")
from vm import VM
raw = os.path.abspath(sys.argv[1]); fl = raw + ".flp"; shutil.copy(top + "/win31/dos622/dos-622-disk1.img", fl); os.chmod(fl, 0o644)
cat = lambda p: subprocess.run([sys.executable, "-I", top + "/tests/win95/fat16.py", raw, "cat", p], check=True, capture_output=True).stdout.decode("cp437")
def put(name, text):
    with open(raw + ".t", "wb") as f: f.write(text.replace("\r\n", "\n").replace("\n", "\r\n").encode("cp437"))
    subprocess.run([sys.executable, top + "/tests/fat12.py", fl, "put", name, raw + ".t"], check=True)
ms = cat("MSDOS.SYS"); assert ms.count("BootGUI=1") == 1
fin = ms.replace("BootGUI=1", "BootGUI=1\r\nBootDelay=0\r\nLogo=0")
put("MS1.TXT", fin); put("MS0.TXT", fin.replace("BootGUI=1", "BootGUI=0"))
si = cat("WINDOWS/SYSTEM.INI"); assert si.count("[386Enh]\r\n") == 1 and si.count("[vcache]\r\n") == 1
put("SYS.TXT", si.replace("[386Enh]\r\n", "[386Enh]\r\nPagingDrive=C:\r\nMinPagingFileSize=0\r\nMaxPagingFileSize=24576\r\n").replace("[vcache]\r\n", "[vcache]\r\nMinFileCache=256\r\nMaxFileCache=1024\r\n"))
put("CFG.TXT", "DEVICE=C:\\WINDOWS\\HIMEM.SYS /TESTMEM:OFF\nDOS=HIGH\nFILES=60\nSHELL=C:\\COMMAND.COM C:\\ /E:512 /P\n")
put("AUT.TXT", "@ECHO OFF\nPROMPT $P$G\nPATH C:\\WINDOWS;C:\\WINDOWS\\COMMAND;C:\\DOS\nSET TEMP=C:\\TEMP\n")
put("T.REG", 'REGEDIT4\n\n[HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Tips]\n"Show"=hex:00,00,00,00\n\n[HKEY_CURRENT_USER\\Control Panel\\Desktop\\WindowMetrics]\n"MinAnimate"="0"\n\n')
put("CONFIG.SYS", "FILES=30\nBUFFERS=30\n"); put("AUTOEXEC.BAT", "@ECHO OFF\nPROMPT $P$G\nPATH C:\\DOS\nECHO BOOT-OK\n")
v = VM(["-drive", "file=%s,format=raw,if=floppy" % fl, "-drive", "file=%s,format=raw,if=ide,index=0" % raw, "-boot", "a"]); n = 0
def run(c, secs=40):
    global n; n += 1; v.type("cls\n"); time.sleep(.2); v.type(c + "\necho done%d-\n" % n); end = time.time() + secs
    while time.time() < end:
        t = v.text()
        if any(l.strip().lower() == "done%d-" % n for l in t.split("\n")): print("ok", c, "|", " / ".join(l.strip() for l in t.split("\n") if l.strip() and ">" not in l)[-90:], flush=True); return
        time.sleep(.2)
    print("STUCK", c, v.text()); v.quit(); sys.exit(1)
assert v.wait("BOOT-OK", 30), v.text()
run("deltree /y c:\\win95"); run("attrib -r -h -s c:\\msdos.sys"); run("copy /y a:\\ms0.txt c:\\msdos.sys"); run("copy /y a:\\sys.txt c:\\windows\\system.ini")
run("copy /y a:\\cfg.txt c:\\config.sys"); run("copy /y a:\\aut.txt c:\\autoexec.bat"); run("copy /y a:\\t.reg c:\\temp"); run("copy /y a:\\ms1.txt c:\\temp"); v.quit()
v = VM(["-drive", "file=%s,format=raw,if=ide,index=0" % raw, "-boot", "c"])
assert v.wait("C:\\>", 30), v.text()
run("regedit /l:c:\\windows\\system.dat /r:c:\\windows\\user.dat c:\\temp\\t.reg"); run("copy /y c:\\temp\\ms1.txt c:\\msdos.sys"); run("attrib +r +h +s c:\\msdos.sys"); run("del c:\\temp\\t.reg"); run("del c:\\temp\\ms1.txt"); run("dir c:\\"); v.quit()
os.unlink(fl); os.unlink(raw + ".t")
