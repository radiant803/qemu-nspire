#!/usr/bin/env python3
"""keys.py win31|win95|dos IMAGE [PRESS_MS] [GAP_MS] [nsim options] -- type a known text in the simulator and compare the saved file."""
import os, re, shutil, subprocess, sys
top = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(top)
kind, img, on, off = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]); sim = os.environ.get("NSIM", "sim/nsim")
mips = float(os.environ.get("MIPS", 120)); W = "build/keys/%s-%d-%d-%g-%s" % (kind, on, off, mips, os.path.basename(os.environ.get("QTNS", "new"))); shutil.rmtree(W, 1); os.makedirs(W + "/ndless"); shutil.copy(img, W + "/ndless/d.qcow2.tns"); shutil.copy(os.environ.get("QTNS", "dist") + "/qemu.tns", W + "/ndless/qemu.tns")
text = ("The quick brown fox jumps over the lazy dog. TI-Nspire CX II, Sphinx of black quartz: judge my vow! " * 4).strip().replace(":", "").replace("!", "")
def key(k, a=on, b=off): return ["down " + k, "wait %d" % a, "up " + k, "wait %d" % b]
def typ(t):
    o = []
    for c in t:
        k = {" ": "space", ".": ".", ",": ",", "-": "-"}.get(c, c.lower())
        o += ["down shift", "down " + k, "wait %d" % on, "up " + k, "up shift", "wait %d" % off] if c.isupper() else key(k)
    return o
alt = lambda k: ["down var", "wait 200", "key " + k, "wait 200", "up var"]
if kind == "win31": s = ["expect 60000 Start Windows", "wait 300", "type w", "wait 22000"] + alt("f") + ["wait 1500", "type r", "wait 3500", "type notepad c:\\k.txt~n", "wait 8000", "type y", "wait 4000"]; end = alt("f") + ["wait 2500", "type s", "wait 5000", "quit"]
else: s = ["wait 185000", "down ctrl", "wait 200", "key esc", "wait 200", "up ctrl", "wait 14000", "type r", "wait 20000", "shot run", "type notepad c:\\k.txt", "wait 2500", "type ~n", "wait 30000", "shot ask", "type y", "wait 12000", "shot open"]; end = alt("f") + ["wait 9000", "type s", "wait 15000", "quit"]
slow = lambda l: ["wait %d" % (int(x.split()[1]) * 120 / mips) if x.startswith("wait ") and int(x.split()[1]) > 1000 else x for x in l]
open(W + "/s", "w").write("\n".join(slow(s) + ["echo TYPING"] + typ(text) + ["echo TYPED", "wait 45000", "shot end"] + slow(end)) + "\n")
r = subprocess.run([sim, "--elf=" + ("build" if "QTNS" not in os.environ else os.environ["QTNS"]) + "/qemu.elf", "--mips=%g" % mips, "--root=" + W, "--script=" + W + "/s", "--shots=" + W, "--heap=26", "--key-gaps=25", "--arg=/documents/ndless/d.qcow2.tns", *sys.argv[5:], W + "/ndless/qemu.tns"], capture_output=True, text=True).stdout
open(W + "/log", "w").write(r); subprocess.run(["build/qimg", "convert", "-O", "raw", W + "/ndless/d.qcow2.tns", W + "/d.raw"], check=True)
got = subprocess.run([sys.executable, "-I", "tests/win95/fat16.py", W + "/d.raw", "cat", "K.TXT"], capture_output=True).stdout.decode("cp437"); os.unlink(W + "/d.raw")
import difflib
bad = [(text[a:b], got[c:d], a) for t, a, b, c, d in difflib.SequenceMatcher(None, text, got, False).get_opcodes() if t != "equal"]
part = r[r.find("TYPING"):r.find("TYPED")]; g = sorted((float(x) for x in re.findall(r"KEYGAP (\d+)", part)), reverse=True)
print((os.environ.get("QTNS") or "new") + " " + "%s press %d gap %d: sent %d, saved %d, differences %s; gaps while typing: %d, longest %s; %s" % (kind, on, off, len(text), len(got), bad[:12], len(g), g[:6], re.findall("RESULT.*", r)))
print("\n".join(sorted(re.findall("KEYGAP.*", part), key=lambda x: -float(x.split()[1]))[:4]))
