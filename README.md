# qemu-nspire: QEMU for the TI-Nspire CX II

A PC emulator that runs on a graphing calculator. It is a port of [QEMU](https://www.qemu.org) 0.15.1 to the
TI-Nspire CX II, as an [Ndless](https://ndless.me) program. It boots DOS, Windows 3.1 and even Windows 95.

<img src="screenshots/calculator-win95.jpg" width="480" alt="Windows 95 with My Computer and the Start menu open, running on a real TI-Nspire CX II">

*Windows 95 (Compact installation) running on a real TI-Nspire CX II. The small square in the top left corner is QEMU's [status dot](docs/USING.md#screen).*

## Download

These files are at the top of this repository. Click to download:

| File | What it is |
|---|---|
| **[`qemu.tns`](https://github.com/radiant803/qemu-nspire/raw/main/qemu.tns)** | The app (0.7 MB) |
| **[`freedos.qcow2.tns`](https://github.com/radiant803/qemu-nspire/raw/main/freedos.qcow2.tns)** | A ready-made FreeDOS disk to try it with (0.9 MB) |
| **[`games.img.tns`](https://github.com/radiant803/qemu-nspire/raw/main/games.img.tns)** | Optional: a floppy with nine small free DOS games (1.5 MB) |

Then follow [the steps below](#step-by-step). They are also on the [releases page](https://github.com/radiant803/qemu-nspire/releases/latest).

## Screenshots

| | |
|---|---|
| ![Windows 95 with the Start menu open](screenshots/win95-start.png) | ![Notepad in Windows 95](screenshots/win95-notepad.png) |
| ![Windows 3.1 Program Manager](screenshots/win31-desktop.png) | ![Solitaire in Windows 3.1](screenshots/win31-solitaire.png) |
| ![Snake](screenshots/games-snake.png) | ![Sudoku](screenshots/games-sudoku.png) |
| ![FreeDOS](screenshots/freedos.png) | ![Choosing a disk image](screenshots/qemu-files.png) |

**The pictures in this table were taken in a simulator**, not on a calculator. They show what the same `qemu.tns` draws on its 320×240 screen, enlarged 2×
([simulator specs](#the-simulator)). TI's screen capture cannot be used, because the calculator
does not answer over USB while QEMU runs.

## What works

| System | On a real CX II | In the simulator |
|---|---|---|
| FreeDOS 1.4 | Yes | Yes |
| Windows 3.1 (on MS-DOS 6.22) | Yes, with the touchpad as mouse | Yes |
| Windows 95 (Compact installation) | Yes, about 3 minutes to the desktop | Yes, with 8 or 12 MB of RAM |
| Arch Linux 0.5 (2003) | Not tried | Yes |

The Windows 95 we booted is the original release (4.00.950), installed with Setup's **Compact** option, the smallest one. It has Explorer, Notepad, the MS-DOS prompt
and Control Panel, but not Paint, WordPad, Calculator or the games. We have not tried a Typical or full installation.

The emulated PC has a 32-bit x86 processor, 2 to 32 MB of RAM (as much as the calculator can spare), VGA graphics, a PS/2 keyboard and
mouse, a floppy drive, a hard disk and a CD drive. x86 code is translated to ARM code on the calculator by QEMU's own
just-in-time compiler.

## Step by step

1. [Install it](#1-install-it) · 2. [Start your first PC](#2-start-your-first-pc) · 3. [Use the PC](#3-use-the-pc) · 4. [Switch off safely](#4-switch-off-safely)
· 5. [Use an image you already have](#5-use-an-image-you-already-have) · 6. [Create your own image](#6-create-your-own-image) · 7. [Install Windows](#7-install-windows)
· 8. [Combine disks and change settings](#8-combine-disks-and-change-settings) · 9. [Solve problems](#9-solve-problems)

Each step explains the basics. **In depth** links to the full guide.

### 1. Install it

`qemu.tns` is a normal Ndless app, installed like any other. You do not have to build anything.

1. **Check your calculator.** It must be a **TI-Nspire CX II**. Older models do not work.
2. **Back it up.** Ndless apps run without memory protection, so a bug can force a restart. Do not use this in an exam.
3. **Install [Ndless](https://ndless.me)** r2016 or newer. With the standard installer, you repeat this after every restart of the calculator.
4. **[Download](#download)** `qemu.tns` and `freedos.qcow2.tns`.
5. **Copy both** to the calculator like any document. With [TI's website](https://nspireconnect.ti.com) in Chrome: *Connect to Calculator*, *Transfer File*, *To Calculator*. Leave about 5 MB free,
   because the disk grows as you save files.

**In depth:** [Installing](docs/INSTALL.md), with supported calculator versions, updating and removing.

### 2. Start your first PC

1. Open `qemu.tns` from My Documents.
2. Choose **Start a disk image...** and pick `freedos.qcow2`.
3. Keep the suggested RAM. QEMU picks an amount that fits your calculator.
4. After a short while you see the FreeDOS logo and the prompt `C:\>`.

Try `DIR` to list files, `MEM` to show the memory, and `EDIT README.TXT` for the help text.

The disk has 100 MB of space, the usual DOS commands, a text editor, and drivers for memory and mouse. It is tested in the simulator, but has not been tried on a real calculator yet. It uses the same kernel and
command shell as the FreeDOS floppy we ran on a real CX II. All programs come unchanged from the official FreeDOS packages, which are in the [`freedos`](freedos) folder with their source code.

**Want games?** Copy `games.img.tns` too and pick `games.img` from the list. It starts by itself and shows its menu. Type a name and press enter:

| Type | Game | Played with |
|---|---|---|
| `SNAKE` | Zmiy, a snake game | Arrow keys |
| `VITETRIS` | Falling blocks | Arrow keys |
| `ROW4` | Four in a row | Keys |
| `SENET` | An ancient Egyptian board game | Keys |
| `HANGMAN` | Guess the word | Letters |
| `SAYSWHO` | Repeat the colours | Arrow keys or mouse |
| `ELIZA` | A famous early chat program | Letters |
| `BLKDROP` | Click groups of blocks | Mouse |
| `SUDOKU86` | Sudoku | Mouse. **menu + 5** saves, **menu + 7** loads |

**For the mouse games, press scratchpad first,** so that the touchpad works as a mouse. Press it again to get the arrow keys back.

Tested in the simulator: all nine start, Four in a Row, BlockDrop and Sudoku were played for a few moves, and a saved Sudoku was still there after a restart. This disk has not been tried on a real calculator yet.

**In depth:** [First start](docs/INSTALL.md#4-first-start) · [The start menu](docs/USING.md#the-start-menu)

### 3. Use the PC

| Calculator | PC |
|---|---|
| Letters, digits, **enter**, **esc**, **tab**, **shift**, **ctrl** | The same |
| **var** | Alt |
| **del** | Backspace |
| **menu** held, plus **1** to **9** | F1 to F9 |
| **catalog** (the book) | List of all symbols |
| Touchpad | Arrow keys in DOS, mouse in Windows. **scratchpad** switches |
| **doc** | QEMU's own menu: screen size, Ctrl+Alt+Del, change disks, restart, quit |
| **menu + z** | Enlarge the picture |

The small dot in the top left corner shows what QEMU is doing. Green means the PC is running, even if nothing moves.

**In depth:** [Using it](docs/USING.md), with every key, the touchpad, the menus and the screen.

### 4. Switch off safely

1. Shut down the system first: type `HALT` in our FreeDOS disk, or use **Start > Shut Down** in Windows 95. Both also close QEMU.
2. In other systems, go back to the prompt or shut down, press **doc** and choose **Quit**.

What the PC saves stays in the image file. If the PC is stuck, hold **esc + del** for four seconds. That is like pulling the plug, so unsaved work is lost.

**In depth:** [Quitting safely](docs/USING.md#quitting-safely)

### 5. Use an image you already have

Not every `.img` or `.qcow2` works. The **file** must be a type QEMU 0.15.1 can open, and the **system inside** must suit a PC from the 1990s: 32-bit x86, about 16 MB of RAM or less.

| You have | Do this |
|---|---|
| A floppy (`.img`) or CD (`.iso`) | Add `.tns` to the name: `game.img.tns` |
| Any hard disk image (`.img`, `.qcow2`, `.vdi`, `.vhd`, `.vmdk`) | Convert it with the command below |

```sh
qemu-img convert -c -O qcow2 -o compat=0.10 mydisk.qcow2 newdisk.qcow2.tns
```

`qemu-img` comes with [QEMU](https://www.qemu.org/download/) for your computer. The part `compat=0.10` is needed because today's `.qcow2` files are too new for this version. `-c` compresses the disk.

DOS, Windows 3.1 and Windows 95 work. Windows XP and newer, today's Linux, and anything 64-bit or for ARM does not.

**In depth:** [Using an image you already have](docs/EXISTING-IMAGES.md), with every file type, which systems run, examples and error messages.

### 6. Create your own image

**Prepare it on a computer, not on the calculator.** Installing a system takes a lot of work from the processor, and a computer does it far faster. All our disks were made this way, including Windows:

1. **Make an empty disk:** `qemu-img create -f raw disk.img 100M`
2. **Install the system** in QEMU on the computer, starting from its floppy or CD.
3. **Set it up:** drivers, start-up files, your own programs.
4. **Remove what you do not need,** such as setup files, to keep it small.
5. **Convert and compress it** with the command from [step 5](#5-use-an-image-you-already-have).
6. **Test it on the computer** with little memory, then copy it over.

A finished FreeDOS disk is about 0.9 MB, Windows 3.1 5.6 MB, and Windows 95 15.8 MB. The disk inside can be much bigger, because empty space is not stored.

**In depth:** [Making disk images](docs/IMAGES.md), with a complete FreeDOS example, floppies, CDs, adding files, and making images small.

### 7. Install Windows

**No Microsoft software is included here, and it will not be.** You need your own copy of Windows and MS-DOS.

1. Make a hard disk with MS-DOS 6.22 on your computer.
2. Copy the Windows setup files onto it and run Setup there. Choose standard VGA and a PS/2 mouse.
3. For Windows 95, choose the *Compact* setup and limit the swap file, so that it cannot fill the calculator.
4. Convert the disk and copy it to the calculator.

On a real CX II, Windows 95 takes about 3 minutes to **start**. That is an already installed system. Running a Windows installer on the calculator itself has not been tried and would be very slow.

**In depth:** [Windows 3.1, Windows 95 and MS-DOS](docs/WINDOWS.md)

### 8. Combine disks and change settings

To use a hard disk with a floppy or CD, or to set the memory yourself, write a small text file whose name ends in `.qemu.tns`:

```
# FreeDOS with a floppy in drive A:
-hda freedos.qcow2
-fda games.img
-boot c
```

It appears in the list like an image. The options are those of QEMU 0.15.

**In depth:** [Options files](docs/USING.md#options-files)

### 9. Solve problems

| What you see | What to do |
|---|---|
| "Not supported document type" | Ndless is not running. Install it again |
| Not enough free memory | Restart the calculator, install Ndless, and start QEMU first |
| *QCOW version 3* | [Convert the image](#5-use-an-image-you-already-have) |
| *No bootable device* | There is no system on this disk, or it has the wrong type |
| The mouse pointer does not move | Press **scratchpad** |
| It seems to hang | Look at the dot. Green means it is working |
| The calculator does not connect to the computer | Quit QEMU first |

**In depth:** [Problems and solutions](docs/TROUBLESHOOTING.md)

## All guides

| Page | What is in it |
|---|---|
| [Installing](docs/INSTALL.md) | Ndless, copying files, first start, updating |
| [Using it](docs/USING.md) | All keys, touchpad and mouse, menus, options files |
| [Using an image you already have](docs/EXISTING-IMAGES.md) | Which images work, converting, examples |
| [Making disk images](docs/IMAGES.md) | Floppies, CDs and hard disks step by step, making images small |
| [Windows and MS-DOS](docs/WINDOWS.md) | Installing Windows 3.1 and 95 from your own disks |
| [Problems and solutions](docs/TROUBLESHOOTING.md) | Error messages and what to do |
| [Building and testing](docs/BUILDING.md) | Compiling, the simulator, the tests |
| [Technical notes](docs/DETAILS.md) | How the port was tested, Arch Linux, safety measures |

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
- [ ] **Some VMware disks** (`streamOptimized`, or split into several files) must be converted too.
- [ ] **The early freeze** at an idle DOS prompt has not come back, but its cause was never proven.
- [ ] **Changing CDs** from the menu still needs testing.
- [ ] **Hard disks above 504 MB** work with FreeDOS in the simulator (up to 1.9 GB), but are not tested on a real calculator.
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
| [`games.img.tns`](games.img.tns) | **The games floppy** |
| [`docs/`](docs) | The guides |
| [`freedos/`](freedos) | How the FreeDOS and games disks are made, and the source code of their programs |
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

## Credits

- **[QEMU](https://www.qemu.org)** by Fabrice Bellard and the QEMU developers, which this is a port of
- **[Ndless](https://ndless.me)** by its developers, which makes programs like this possible on the calculator
- **[FreeDOS](https://www.freedos.org)** by Jim Hall and the FreeDOS contributors, used for the ready-made disk

AI was used during development.

## Licence

QEMU as a whole is released under the GNU General Public License, version 2; some parts have other compatible licences. See
`src/qemu/LICENSE` and `src/qemu/COPYING`. The files in `src/nspire/` are under the GPL, version 2 or later.

This project is not connected to Texas Instruments, Microsoft or the QEMU project. Their names and trademarks belong to them.
