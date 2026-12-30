#!/usr/bin/env python3
"""games.py SYSTEM_PACKAGES GAME_PACKAGES BOOTFLOPPY OUTDIR -- make games.img.tns, a 1.44 MB FreeDOS floppy with small free games.

SYSTEM_PACKAGES, GAME_PACKAGES: folders with the unpacked contents of the two freedos-*-sources.zip files (official FreeDOS 1.4 packages)
BOOTFLOPPY: 144m/x86BOOT.img from FD14-FloppyEdition.zip; only its boot sector is used (made by SYS from the kernel package)
Needs Python 3 only."""
import io, os, struct, subprocess, sys, zipfile
top = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sysp, gamep, boot, out = map(os.path.abspath, sys.argv[1:5]); os.makedirs(out, exist_ok=True)
def rd(d, p, want):
    z = zipfile.ZipFile("%s/%s.zip" % (d, p)); n = [i for i in z.namelist() if i.upper() == want]; assert len(n) == 1, (p, want); return z.read(n[0])
def src(p, want):
    z = zipfile.ZipFile(io.BytesIO(rd(gamep, p, "SOURCE/%s/SOURCES.ZIP" % p.upper()))); return z.read(want)
def tail(b, mark): t = b.decode("cp437").replace("\r\n", "\n"); return t[t.index(mark):]
crlf = lambda s: s.replace("\r\n", "\n").replace("\n", "\r\n").encode("cp437", "replace")
S = {"KERNEL.SYS": ("kernel", "BIN/KERNL86.SYS"), "COMMAND.COM": ("freecom", "BIN/COMMAND.COM"), "FDAPM.COM": ("fdapm", "BIN/FDAPM.COM"),
     "FDBANNER.COM": ("fdbanner", "BIN/FDBANNER.COM"), "CTMOUSE.EXE": ("ctmouse", "BIN/CTMOUSE.EXE")}
G = {"NANSI.SYS": ("nansi", "BIN/NANSI.SYS"), "SNAKE.EXE": ("zmiy", "GAMES/ZMIY/ZMIY.EXE"), "VITETRIS.EXE": ("vitetris", "GAMES/VITETRIS/TETRIS16.EXE"),
     "ROW4.COM": ("row4", "GAMES/ROW4/ROW4T.COM"), "SENET.EXE": ("senet", "GAMES/SENET/SENET.EXE"), "HANGMAN.EXE": ("hangman", "GAMES/HANGMAN/HANGMAN.EXE"),
     "HANGMAN.CFG": ("hangman", "GAMES/HANGMAN/HANGMAN.CFG"), "SAYSWHO.EXE": ("sayswho", "GAMES/SAYSWHO/SAYSWHO.EXE"),
     "ELIZA.EXE": ("eliza", "GAMES/ELIZA/ELIZA.EXE"), "RESPONSE.DAT": ("eliza", "GAMES/ELIZA/RESPONSE.DAT"), "BLKDROP.EXE": ("blkdrop", "GAMES/BLKDROP/BLKDROP.EXE"),
     "SUDOKU86.EXE": ("sudoku86", "GAMES/SUDOKU86/SUDOKU86.EXE"), "SUDOKU86.DAT": ("sudoku86", "GAMES/SUDOKU86/SUDOKU86.DAT"),
     "SUDOKU86.LEV": ("sudoku86", "GAMES/SUDOKU86/SUDOKU86.LEV")}
for v in "ANIML BASE CITIE COLRS COMPS LOTR NES NORSE STATS".split(): G["EN_%s.VOC" % v] = ("hangman", "GAMES/HANGMAN/EN_%s.VOC" % v)
files = {n: rd(sysp, *w) for n, w in S.items()}; files.update({n: rd(gamep, *w) for n, w in G.items()})
menu = """Type a name and press enter:
 SNAKE     VITETRIS  ROW4      SENET
 HANGMAN   SAYSWHO   ELIZA (a chat program)
 With the mouse: BLKDROP  SUDOKU86
Type GAMES to see this list again, HALT to switch off.
"""
files["GAMES.TXT"] = crlf(menu); files["GAMES.BAT"] = crlf("@type \\GAMES.TXT\n")
files["FDCONFIG.SYS"] = crlf("LASTDRIVE=Z\nBUFFERS=20\nFILES=40\nDEVICE=\\NANSI.SYS\nSHELL=\\COMMAND.COM \\ /E:1024 /P=\\AUTOEXEC.BAT\n")
files["AUTOEXEC.BAT"] = crlf("@ECHO OFF\nPATH A:\\\nPROMPT $P$G\nSET DIRCMD=/P /OGN /Y\nALIAS HALT=FDAPM POWEROFF\nALIAS REBOOT=FDAPM WARMBOOT\n\\CTMOUSE.EXE > NUL\n\\FDBANNER.COM\nTYPE \\GAMES.TXT\n")
info, rows = {}, []
for d, w in ((sysp, S), (gamep, G)):
    for p in dict.fromkeys(x[0] for x in w.values()):
        lsm = rd(d, p, "APPINFO/%s.LSM" % p.upper()).decode("cp437"); f = lambda k: next(l.split(":", 1)[1].strip() for l in lsm.splitlines() if l.lower().startswith(k))
        rows.append("%-9s %-10s %s\n%20s by %s" % (p, f("version:"), f("copying-policy:"), "", f("author:")[:58]))
head = lambda t: "\n\n" + "=" * 70 + "\n" + t + "\n" + "=" * 70 + "\n\n"
files["LICENCES.TXT"] = crlf("""Programs on this disk. All are unchanged, from the official FreeDOS 1.4
packages (SNAKE is Zmiy, renamed). The packages, with the source code, are in
https://github.com/radiant803/qemu-nspire (folder freedos). NO WARRANTY.

""" + "\n".join(rows) + head("Zmiy (SNAKE): BSD 2-clause") + tail(rd(gamep, "zmiy", "GAMES/ZMIY/ZMIY.TXT"), " Copyright (C)")
    + head("sudoku86: BSD 2-clause") + tail(rd(gamep, "sudoku86", "GAMES/SUDOKU86/README.TXT"), "Copyright (C)")
    + head("vitetris: BSD 2-clause") + rd(gamep, "vitetris", "GAMES/VITETRIS/LICENCE.TXT").decode("cp437")
    + head("BlockDrop and SaysWho: BSD 3-clause") + src("blkdrop", "LICENSE").decode() + head("FDBANNER: MIT") + rd(sysp, "fdbanner", "SOURCE/FDBANNER/LICENSE").decode()
    + head("ROW4: GNU Affero General Public License") + rd(gamep, "row4", "GAMES/ROW4/COPYING.TXT").decode("utf-8", "replace")
    + head("kernel, freecom, fdapm, ctmouse, nansi, senet, hangman:\nGNU General Public License, version 2") + open(top + "/LICENSE").read())
d = bytearray(1474560); d[:512] = open(boot, "rb").read(512); spf, = struct.unpack_from("<H", d, 22); d[43:54] = b"GAMES      "
for i in range(d[16]): d[512 * (1 + i * spf):512 * (1 + i * spf) + 3] = bytes([d[21], 255, 255])
img = out + "/games.img.tns"; open(img, "wb").write(d); fat = [sys.executable, top + "/tests/fat12.py", img]
for n, x in files.items():
    with open(out + "/t", "wb") as f: f.write(x)
    subprocess.run(fat + ["put", n, out + "/t"], check=True)
os.unlink(out + "/t")
for n, x in files.items(): assert subprocess.run(fat + ["cat", n], check=True, capture_output=True).stdout == x, n
print(len(files), "files checked;", subprocess.run(fat + ["ls"], capture_output=True, text=True).stdout.splitlines()[-1])
with zipfile.ZipFile(out + "/freedos-games-and-sources.zip", "w") as z:
    for p in dict.fromkeys(x[0] for x in G.values()): z.write("%s/%s.zip" % (gamep, p), p + ".zip")
    z.writestr("LICENCES.TXT", files["LICENCES.TXT"])
for f in ("games.img.tns", "freedos-games-and-sources.zip"): print(os.path.getsize(out + "/" + f), f)
