#!/usr/bin/env python3
"""win.py DOS_RAW OUT_RAW -- run Windows 3.1 Setup unattended on the disk made by dos.py."""
import os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm import VM, top
src, out = map(os.path.abspath, sys.argv[1:3]); shutil.copy(src, out); fl = out + ".flp"; shots = os.path.dirname(out) + "/m/"
shutil.copy(top + "/dist/freedos.img.tns", fl)
def put(name, text):
    with open(out + ".t", "wb") as f: f.write(text.replace("\n", "\r\n").encode())
    subprocess.run([sys.executable, top + "/tests/fat12.py", fl, "put", name, out + ".t"], check=True); os.unlink(out + ".t")
put("CONFIG.SYS", "DEVICE=C:\\DOS\\HIMEM.SYS\nDOS=HIGH\nFILES=40\nBUFFERS=20\nSTACKS=9,256\nSHELL=C:\\DOS\\COMMAND.COM C:\\DOS\\ /E:512 /P\n")
put("AUTOEXEC.BAT", "@ECHO OFF\nPROMPT $P$G\nPATH C:\\WINDOWS;C:\\DOS\nSET TEMP=C:\\TEMP\nECHO HD-READY\n")
put("NSPIRE.SHH", """[sysinfo]
showsysinfo=no
[configuration]
machine = ibm_compatible
display = vga
mouse = ps2mouse
network = nonet
keyboard = t4s0enha
language = enu
kblayout = nodll
[windir]
c:\\windows
[userinfo]
"Nspire"
""
[dontinstall]
[options]
[printers]
[endinstall]
configfiles = save
endopt = exit
""")
v = VM(["-drive", "file=%s,format=raw,if=floppy" % fl, "-drive", "file=%s,format=raw,if=ide,index=0" % out, "-boot", "c"])
def stop(why): v.shot(shots + "stop.ppm"); print(why + "\n" + v.text()); v.quit(); sys.exit(1)
time.sleep(12); print(v.text()[-200:])
if "C:\\>" not in v.text():         # no AUTOEXEC yet: DOS asks for the date and time
    v.type("\n"); time.sleep(1); v.type("\n"); time.sleep(1)
if not v.wait("C:\\>", 20): stop("no prompt")
for c in ("copy a:\\config.sys c:\\", "copy a:\\autoexec.bat c:\\", "copy a:\\nspire.shh c:\\w31"): v.type(c + "\n"); time.sleep(3)
print(v.text()[-500:]); v.cmd("system_reset")
if not v.wait("HD-READY", 40): stop("no restart")
v.type("cd \\w31\n"); time.sleep(1); v.type("setup /h:nspire.shh\n")
for i in range(40):
    time.sleep(6); v.shot(shots + "s%02d.ppm" % i); t = v.text()
    if i > 5 and t.rstrip().endswith("C:\\W31>"): print("setup finished after", i); break
print(t); v.quit()
