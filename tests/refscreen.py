#!/usr/bin/env python3
"""refscreen.py ISO RAM_MB SECONDS [TEXT...] -- boot a CD on UTM's QEMU, type each TEXT after SECONDS, print the text screen."""
import os, subprocess, sys, time
top = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
iso, ram, wait, texts = os.path.abspath(sys.argv[1]), sys.argv[2], float(sys.argv[3]), sys.argv[4:]
raw = "%s/build/ref-%d.raw" % (top, os.getpid())
p = subprocess.Popen([top + "/build/utmqemu", "i386", "-L", "/Applications/UTM.app/Contents/Resources/qemu", "-M", "pc",
    "-cpu", "pentium3", "-m", ram, "-display", "none", "-monitor", "stdio", "-net", "none", *(["-cdrom", iso, "-boot", "d"] if iso.endswith(".iso") else ["-snapshot", "-hda", iso])],
    stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
def cmd(s): p.stdin.write((s + "\n").encode()); p.stdin.flush()
NAMES = {";": "semicolon", "|": "shift-backslash", " ": "spc", "\n": "ret", "-": "minus", "/": "slash", "=": "equal", ".": "dot", ",": "comma"}
def show():
    cmd('pmemsave 0xb8000 32768 "%s"' % raw); time.sleep(1)
    d = open(raw, "rb").read(); os.unlink(raw)
    # Linux scrolls by moving the start address, so show the last lines in use
    rows = [d[y * 160:y * 160 + 160:2].decode("cp437").replace("\0", " ").rstrip() for y in range(len(d) // 160)]
    print("\n".join([r for r in rows if r][-90:]))
    print("---", flush=True)
time.sleep(wait); show()
for t in texts:
    for c in t.replace("~n", "\n"):
        cmd("sendkey " + (NAMES.get(c) or ("shift-" + c.lower() if c.isupper() else c))); time.sleep(0.12)
    time.sleep(wait); show()
cmd("quit"); p.wait()
