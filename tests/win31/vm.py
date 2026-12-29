"""vm.py: drive a PC on UTM's QEMU: text screen, keys, screenshots, floppy changes."""
import os, subprocess, time
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
K = {" ": "spc", "\n": "ret", "\t": "tab", "-": "minus", "/": "slash", "=": "equal", ".": "dot", ",": "comma", ";": "semicolon", "\\": "backslash",
     ":": "shift-semicolon", "*": "shift-8", ">": "shift-dot", "_": "shift-minus", '"': "shift-apostrophe", "|": "shift-backslash", "[": "bracket_left", "]": "bracket_right"}
class VM:
    def __init__(s, args, mem="16"):
        s.raw = "%s/build/vm-%d.raw" % (top, os.getpid())
        s.p = subprocess.Popen([top + "/build/utmqemu", "i386", "-L", "/Applications/UTM.app/Contents/Resources/qemu", "-M", "pc", "-cpu", "pentium", "-m", mem,
            "-vga", "std", "-display", "none", "-monitor", "stdio", "-net", "none"] + args, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
    def cmd(s, c): s.p.stdin.write((c + "\n").encode()); s.p.stdin.flush()
    def text(s):
        s.cmd('pmemsave 0xb8000 4000 "%s"' % s.raw)
        for _ in range(50):
            time.sleep(0.05)
            if os.path.exists(s.raw) and os.path.getsize(s.raw) == 4000: break
        else: return ""
        d = open(s.raw, "rb").read(); os.unlink(s.raw)
        return "\n".join(d[y*160:y*160+160:2].decode("cp437").replace("\0", " ").rstrip() for y in range(25)).strip("\n")
    def key(s, k): s.cmd("sendkey " + k); time.sleep(0.12)
    def type(s, t):
        for c in t: s.key(K.get(c) or ("shift-" + c.lower() if c.isupper() else c))
    def wait(s, what, secs):
        end = time.time() + secs
        while time.time() < end:
            if s.p.poll() is not None: return None
            if what in s.text(): return True
            time.sleep(0.3)
        return False
    def shot(s, f): s.cmd('screendump "%s"' % f); time.sleep(0.5)
    def floppy(s, f): s.cmd('change floppy0 "%s" raw' % f); time.sleep(0.5)
    def quit(s):
        if s.p.poll() is None: s.cmd("quit")
        s.p.wait()
