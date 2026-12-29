# qemu-nspire: QEMU for the TI-Nspire CX II

A PC emulator that runs on a graphing calculator. It is a port of [QEMU](https://www.qemu.org) 0.15.1 to the
TI-Nspire CX II, as an [Ndless](https://ndless.me) program. It boots DOS, Windows 3.1 and even Windows 95.

<img src="screenshots/calculator-win95.jpg" width="480" alt="Windows 95 with My Computer and the Start menu open, running on a real TI-Nspire CX II">

*Windows 95 running on a real TI-Nspire CX II. The small square in the top left corner is QEMU's [status dot](docs/USING.md#screen).*

## Download

Both files are at the top of this repository. Click to download:

| File | What it is |
|---|---|
| **[`qemu.tns`](https://github.com/radiant803/qemu-nspire/raw/main/qemu.tns)** | The app (0.7 MB) |
| **[`freedos.qcow2.tns`](https://github.com/radiant803/qemu-nspire/raw/main/freedos.qcow2.tns)** | A ready-made FreeDOS disk to try it with (0.9 MB) |

Then follow [Install](#install). They are also on the [releases page](https://github.com/radiant803/qemu-nspire/releases/latest).

## Screenshots

| | |
|---|---|
| ![Windows 95 with the Start menu open](screenshots/win95-start.png) | ![Notepad in Windows 95](screenshots/win95-notepad.png) |
| ![Windows 3.1 Program Manager](screenshots/win31-desktop.png) | ![Solitaire in Windows 3.1](screenshots/win31-solitaire.png) |
| ![FreeDOS](screenshots/freedos.png) | ![Choosing a disk image](screenshots/qemu-files.png) |

**The pictures in this table were taken in a simulator**, not on a calculator. They show what the same `qemu.tns` draws on its 320×240 screen, enlarged 2×
([simulator specs](#the-simulator)). TI's screen capture cannot be used, because the calculator
does not answer over USB while QEMU runs.

## What works

| System | On a real CX II | In the simulator |
|---|---|---|
| FreeDOS 1.4 | Yes | Yes |
| Windows 3.1 (on MS-DOS 6.22) | Yes, with the touchpad as mouse | Yes |
| Windows 95 | Yes, about 3 minutes to the desktop | Yes, with 8 or 12 MB of RAM |
| Arch Linux 0.5 (2003) | Not tried | Yes |

The emulated PC has a 32-bit x86 processor, 2 to 32 MB of RAM (as much as the calculator can spare), VGA graphics, a PS/2 keyboard and
mouse, a floppy drive, a hard disk and a CD drive. x86 code is translated to ARM code on the calculator by QEMU's own
just-in-time compiler.

## Install

`qemu.tns` is a normal Ndless app, installed like any other. You do not have to build anything.

1. Have a **TI-Nspire CX II** with [Ndless](https://ndless.me) r2016 or newer installed and running.
2. **Back up your calculator.** Ndless apps run without memory protection, so a bug can force a restart. Do not use this in an exam.
3. [Download](#download) `qemu.tns` and `freedos.qcow2.tns`.
4. Copy both to the calculator like any document, for example with [TI's website](https://nspireconnect.ti.com). Leave about 5 MB free, because the disk grows
   as you save files.
5. Open `qemu.tns` from My Documents, choose **Start a disk image** and pick `freedos.qcow2`. Keep the suggested RAM.

**doc** opens QEMU's menu, and **scratchpad** switches the touchpad between arrow keys and mouse. Shut the system down before you quit. If the PC is stuck, hold **esc + del** for
four seconds.

## The FreeDOS disk

`freedos.qcow2.tns` is a 100 MB hard disk with FreeDOS 1.4, compressed to 0.9 MB. It has the usual DOS commands, a text editor (`EDIT`), and drivers for memory and mouse. Type
`EDIT README.TXT` for help, and `HALT` to switch off.

- **Tested in the simulator:** starting, restarting, saving files, the editor, `CHKDSK` and switching off, with 4, 12 and 16 MB of RAM. It has not been tried on a real calculator yet.
- **Based on what ran on a real CX II:** it uses the same kernel, command shell and most of the same programs as the FreeDOS floppy we tested there.
- **Free software:** every program comes unchanged from the official FreeDOS packages. They are in the [`freedos`](freedos) folder with their source code.

## Disk images are prepared on a computer

**We did not install Windows on the calculator.** Each system was installed on a computer first and copied over ready to use:

1. Install the system into a disk image with QEMU on a Mac.
2. Set it up there: drivers, start-up files, and removing the setup files.
3. Compress the image. Windows 95 came to 15.8 MB and Windows 3.1 to 5.6 MB.
4. Test it in the simulator.
5. Copy the finished image to the calculator and start it.

So the times on this page are for **starting** an installed system, not for installing one. Running a Windows installer on the calculator itself has not been tried and would be very slow.

**Have an image already?** Not every `.img` or `.qcow2` works, and most new `.qcow2` files must be converted first. See
[Can I use an image I already have?](docs/IMAGES.md#can-i-use-an-image-i-already-have)

[Making disk images](docs/IMAGES.md) shows how to do the same with your own.

## Documentation

| Page | What is in it |
|---|---|
| [Installing](docs/INSTALL.md) | Ndless, copying files, first start, updating |
| [Using it](docs/USING.md) | All keys, touchpad and mouse, menus, options files |
| [Making disk images](docs/IMAGES.md) | Floppies, CDs and hard disks step by step, formats that work, making images small |
| [Windows and MS-DOS](docs/WINDOWS.md) | Installing Windows 3.1 and 95 from your own disks |
| [Problems and solutions](docs/TROUBLESHOOTING.md) | Error messages and what to do |
| [Building and testing](docs/BUILDING.md) | Compiling, the simulator, the tests |
| [Technical notes](docs/DETAILS.md) | How the port was tested, Arch Linux, safety measures |

**No Microsoft software is included here, and it will not be.** You need your own copy of Windows or MS-DOS.

## Testing

The app was tested and debugged on a **real TI-Nspire CX II** as well as in the simulator. Most of the serious problems during development were found by using it on the calculator:

| Problem | Found on | Status |
|---|---|---|
| Froze at an idle DOS prompt after a minute or two | Calculator | Not seen again since the fix |
| Suggested more RAM than would fit | Calculator | Fixed |
| Mouse pointer did not move in Windows | Calculator | Fixed, confirmed on the calculator |
| Status dot drawn as four marks along the top edge | Calculator photo | Fixed, confirmed on the calculator |
| Letters lost while Windows 95 was busy | Simulator | Fixed, confirmed on the calculator |

The simulator was then used to repeat a problem, find its cause and check the fix, and for automatic tests: the processor, disk formats, full storage, little memory, and a simulated hour
of running.

### The simulator

`sim/nsim` was written for this project. It runs the real `qemu.tns`, instruction by instruction. These are the specs used:

| | Simulated |
|---|---|
| Processor | ARM926EJ-S (ARMv5), running at **120 million instructions per second** |
| Memory | 64 MB, with 30 MB free for apps by default. The Windows pictures used 22 or 26 MB free, which gives the PC 8 or 12 MB of RAM |
| Screen | 320×240, 16-bit colour |
| Input | CX II keypad, and a touchpad of 2328×1691 units |
| Clocks | The calculator's 32 kHz timers and real-time clock |
| System | The CX II system calls that QEMU uses, with Ndless r2023 |
| Storage | A folder on the computer. Reading and writing take no time |
| Not simulated | Delays from the processor's cache and memory, USB, and the rest of the calculator's software |
| Computer used | Mac with Apple M2 and 8 GB of memory |

**The real calculator is slower than the simulator.** Windows 95 reached its desktop in 2 to 2.5 minutes there, but in about 3 minutes on a real CX II (396 MHz). That suggests the
calculator behaves like roughly 80 to 100 million instructions per second. This comes from one rough measurement.

## Known issues

### Planned fixes

We plan to work on these. There are no dates yet.

- [ ] **Changing floppies** only works if the PC started with a floppy in the drive.
- [ ] **Windows 95 is slow.** Menus and programs can take 5 to 20 seconds to open the first time.
- [ ] **Fast typing gets ahead of Windows 95.** The letters are kept, but appear late.
- [ ] **Newer qcow2 images do not open.** They must be converted with `compat=0.10`.
- [ ] **`streamOptimized` VMDK images** open, but the PC cannot start from them.
- [ ] **The early freeze** at an idle DOS prompt has not come back, but its cause was never proven.
- [ ] **Changing CDs** from the menu, and hard disks above 504 MB, still need testing.
- [ ] **CX II-T and CX II CAS** still need testing on real calculators.
- [ ] **Building** has only been tested on an Apple Silicon Mac.

### Limits that will probably stay

- 640×480 is shrunk to 320×240, so small text is hard to read. **menu + z** enlarges the picture.
- No sound, network or USB, and no 64-bit systems.
- The calculator does not answer over USB while QEMU is running.

## What is in this repository

| | |
|---|---|
| [`qemu.tns`](qemu.tns) | **The app** |
| [`freedos.qcow2.tns`](freedos.qcow2.tns) | **The FreeDOS disk** |
| [`docs/`](docs) | The guides |
| [`freedos/`](freedos) | How the FreeDOS disk is made, and the source code of its programs |
| [`src/nspire/`](src/nspire) | The calculator side of the port |
| [`src/qemu/`](src/qemu) | QEMU 0.15.1 with the changes for the calculator |
| [`sim/`](sim) | The simulator |
| [`tests/`](tests) | Automatic tests, and the processor test for the calculator |
| [`screenshots/`](screenshots) | Pictures |

## Build

You only need this to change the code.

```sh
make -j8        # writes qemu.tns; needs the Ndless SDK and Python 3
```

See [Building and testing](docs/BUILDING.md). QEMU 0.15.1 is old on purpose: later versions need threads, which Ndless does not have.

## Similar projects

[nBox](https://github.com/Ziyang-Bai/nBox) brings DOSBox to the TI-Nspire CX and CX II, and also runs Windows 3.1.

## Licence

QEMU as a whole is released under the GNU General Public License, version 2; some parts have other compatible licences. See
`src/qemu/LICENSE` and `src/qemu/COPYING`. The files in `src/nspire/` are under the GPL, version 2 or later.

This project is not connected to Texas Instruments, Microsoft or the QEMU project. Their names and trademarks belong to them.
