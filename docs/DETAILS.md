# Technical notes

[Back to the README](../README.md)

These are working notes from development. **The FreeDOS, games and Arch Linux images they mention are not in this repository.** The FreeDOS disk in this repository is a newer one; see [`freedos/`](../freedos).

Emulates an x86 PC (VGA, PS/2 keyboard and mouse, floppy, hard disk, CD) with QEMU's own
just-in-time translator generating ARM code on the calculator.

**Status: boots FreeDOS on a real CX II (2026-12-28, under about 30 s from opening the app to the prompt, menus included; not timed exactly). Windows 3.1 runs there too, with the touchpad as mouse (2026-12-29). Windows 95 reaches its desktop there in about 3 minutes (2026-12-29). Arch Linux is tested in simulation only.**

## Install
1. Back up your documents.
2. Copy `qemu.tns` and your disk images into the `ndless` folder. Image names must end in `.tns`:
   `dos.img.tns`, `tools.iso.tns`, `disk.qcow2.tns` (also vmdk, vdi, vhd).
3. Open `qemu.tns`. Needs Ndless r2016 or newer.

First run: open `cputest.qemu.tns` from QEMU's file list (copy `cputest.img.tns` and `cputest.qemu.tns` from `tests/cputest/` too).
It should show "CPU TEST done"; `cpuresult.txt.tns` should equal `tests/cpu-reference.txt`.

## FreeDOS
`freedos.img.tns` is the FreeDOS 1.4 boot floppy with one change: it goes to the `A:\>` prompt instead of
the installer (type `SETUP` for that). Tested in the simulator: boots, runs commands, and a saved file is still
there after quitting and starting again. `freedos-installer/` has the unchanged 1.44 MB disks;
installing to a hard disk image has not been tried. Source: freedos.org, checksum verified.

`games.img.tns` is the same disk with ten small free games from the official FreeDOS 1.4 collection (packages with sources and
licences in `dl/games/zip`): Zmiy (SNAKE), vitetris (TETRIS), INVADERS, ROW4, SENET, HANGMAN, SAYSWHO, ELIZA, and with the mouse BLKDROP
and SUDOKU86. It also loads CTMOUSE and NANSI. All start in the simulator, and the touchpad works as a mouse there.

## Arch Linux
`arch.qcow2.tns` (18 MB, grows as you save) is Arch Linux 0.5 (2003, Linux 2.4.21), installed with Arch's own `pacman` from
the official CD: 45 packages with bash, vim and pacman. Log in as `root`, no password. **Always type `halt` and wait for
"Power down" before quitting.** Works with 8 MB of RAM, better with 16. To save room it leaves out compilers, perl, man pages,
translations and unused drivers; there is no network. Rebuild it with `tests/arch/build.py`.

Also tried in the simulator (CDs from archive.archlinux.org): the 0.5 CD reaches a shell with 12 MB; the 0.1 CD reaches its login
with 16 MB; the 13 MB 0.7.2 "ftp" CD (Linux 2.6.16) needs 24 MB and `arch BOOTMEDIA=x norandmaps` at `boot:`.
Kernels from 2.6.12 on move libraries around for every program, which makes QEMU translate them again; `norandmaps` stops that.
Not possible: current Arch (64-bit only, hundreds of MB of RAM), and any ARM system (this build emulates x86 only).

## Windows 3.1 and 95
Installed on a computer from the owner's own disks and copied over finished. They contain Microsoft software, so the images are not in this repository. See [WINDOWS.md](WINDOWS.md).

## If it freezes
2026-12-28: the first version froze on a real CX II at an idle DOS prompt, and esc + del did nothing. A stopped hardware timer gives the
same symptoms in the simulator, but the real cause is not confirmed. This version survives that fault, and its first session on the CX II ran without a freeze (length not timed). A dot in a corner of the screen
shows what it is doing (visible in a photo): green = running the PC, red = reading the touchpad, blue = drawing, yellow = using a file,
white = waiting. The doc menu can turn the touchpad off.

## Keys
| Key | PC |
|---|---|
| doc | menu: zoom, touchpad mode, Ctrl+Alt+Del, change disks, monitor, restart, quit |
| ctrl, shift, var | Ctrl, Shift, Alt |
| menu (held) | Fn: 1..9 0 - + = F1..F12, del = Delete, h e u d i = Home End PgUp PgDn Insert, z = zoom |
| catalog (book) | pick any symbol |
| scratchpad | touchpad: arrows / mouse (set to mouse by itself when Windows starts) |
| flag | 8 4 6 2 as arrow keys |
| EE, pi, e^x, (-) | `:` `\` `"` `_` |
| **esc + del for 3 s** | emergency exit (unsaved guest data is lost) |

## Options file
A file named `something.qemu.tns` holds a normal QEMU command line, for example
`-m 8 -hda dos.img -cdrom tools.iso -boot c`. Names are looked up next to the file; `#` starts a comment.

## Limits
- No network, sound, USB, or KVM. x86 32-bit guests only. Files up to 2 GB.
- Guest RAM: 2 to 32 MB, depending on free memory (up to 16 MB suggested, less if QEMU itself needs the room to run well).
- An old QEMU, because later ones need threads (which Ndless lacks) and dropped ARMv5 code generation.
- Speed on a real CX II has not been measured properly yet. Expect DOS, Windows 3.1 and very old, small Linux systems; Windows 95 is slow.

## Safety measures
- Refuses to start on other models, or with too little memory or stack. Always leaves the OS 1.5 MB.
- All memory comes from a private heap that is returned in one go; files, timer and screen mode are restored.
- Writes only to images you open (or nothing, with "Disk changes: thrown away") and to files named in options.
- Ndless programs run without memory protection. An undiscovered bug can still force a restart.

## Tests (`tests/`)
| Script | Checks |
|---|---|
| `cputest.sh` | 120 x86 instruction groups, paging, traps, timer: identical to UTM's modern QEMU |
| `armtest.sh` | the simulator's ARM core against UTM's ARM926: identical |
| `safety.sh` | 30 cases: hangs, low/fragmented memory, full storage, bad input, OS variants |
| `keys.py` | types 391 letters into Notepad and compares the saved file; `nsim --key-gaps=MS` reports how long the keypad goes unread |
| `media.sh`, `sweep.sh` | hdd, cd, qcow2, vmdk, vdi, 1 MB code cache, restarts, one simulated hour, memory edge |

`sim/nsim` runs the real `.tns` and stops on misaligned access, foreign memory, stale code cache, leaks, or
anything not restored.

## Build
`make -j8` with the Ndless SDK's tools on the `PATH` (`source env.sh` does that if the SDK is in `.sdk`); `sim/build.sh` for the simulator.
`src/nspire/` is the platform layer, `src/qemu/` the modified source, `src/qemu-0.15.1-nspire.patch` the changes.

QEMU is GPLv2; pass on the source together with the program.
