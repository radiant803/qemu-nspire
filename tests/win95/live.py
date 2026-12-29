"""live.py: a PC that keeps running between commands, driven through its monitor socket.
  start CD?   text   shot FILE.png   type TEXT   key K...   quit"""
import os, socket, struct, subprocess, sys, time, zlib
top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, top + "/tests/win31")
from vm import K
W = top + "/build/w95/"; S = "/tmp/qnsp95.sock"
def mon(*cs):
    s = socket.socket(socket.AF_UNIX); s.connect(S); s.settimeout(5)
    def rd():
        b = b""
        while not b.rstrip().endswith(b"(qemu)"): b += s.recv(65536)
        return b.decode("latin1")
    rd(); out = ""
    for c in cs: s.sendall((c + "\n").encode()); out = rd(); time.sleep(0.09 if c.startswith("sendkey") else 0)
    s.close(); return out
def keys(t): return ["sendkey " + (K.get(c) or ("shift-" + c.lower() if c.isupper() else c)) for c in t]
def text():
    f = W + "t.raw"; mon('pmemsave 0xb8000 4000 "%s"' % f); time.sleep(0.1); d = open(f, "rb").read()
    return "\n".join(l for l in (d[y*160:y*160+160:2].decode("cp437").replace("\0", " ").rstrip() for y in range(25)) if l)
def shot(png):
    f = W + "s.ppm"; mon('screendump "%s"' % f); time.sleep(0.4); d = open(f, "rb").read(); p = d.split(b"\n", 3); w, h = map(int, p[1].split()); r = p[3]
    k = lambda t, x: struct.pack(">I", len(x)) + t + x + struct.pack(">I", zlib.crc32(t + x))
    open(png, "wb").write(b"\x89PNG\r\n\x1a\n" + k(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + k(b"IDAT", zlib.compress(b"".join(b"\0" + r[y*w*3:(y+1)*w*3] for y in range(h)))) + k(b"IEND", b""))
def start(disk, *extra):
    if os.path.exists(S): os.unlink(S)
    p = subprocess.Popen([top + "/build/utmqemu", "i386", "-L", "/Applications/UTM.app/Contents/Resources/qemu", "-M", "pc", "-cpu", "pentium", "-m", "16", "-vga", "std", "-display", "none",
        "-net", "none", "-monitor", "unix:%s,server,nowait" % S, "-drive", "file=%s,format=raw,if=ide,index=0" % disk, "-boot", "c", *extra],
        stdin=subprocess.DEVNULL, stdout=open(W + "live.log", "w"), stderr=subprocess.STDOUT, start_new_session=True)
    open(W + "live.pid", "w").write(str(p.pid)); time.sleep(2)
if __name__ == "__main__":
    a = sys.argv[1:]
    if a[0] == "start": start(*a[1:])
    elif a[0] == "text": print(text())
    elif a[0] == "shot": shot(a[1])
    elif a[0] == "type": mon(*keys(a[1].replace("~n", "\n")))
    elif a[0] == "key": mon(*("sendkey " + k for k in a[1:]))
    elif a[0] == "quit": mon("quit") if False else None; s = socket.socket(socket.AF_UNIX); s.connect(S); s.sendall(b"quit\n"); time.sleep(1)
    elif a[0] == "mon": print(mon(*a[1:]))
