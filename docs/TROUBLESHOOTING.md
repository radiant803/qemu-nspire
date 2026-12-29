# Problems and solutions

[Back to the README](../README.md) · [Installing](INSTALL.md) · [Using it](USING.md) · [Making disk images](IMAGES.md)

## Starting QEMU

| What you see | Why | What to do |
|---|---|---|
| The document type is not supported | Ndless is not running, usually after a restart | Install Ndless again |
| *This program needs a TI-Nspire CX II with Ndless r2016 or newer* | Another model, or an old Ndless | Update Ndless. Other models cannot work |
| *Not enough free memory* right at the start | Too little free RAM on the calculator | Restart the calculator, install Ndless, and start QEMU before opening documents |
| *Not enough free memory on the calculator* while starting a PC | The PC got too much RAM | Choose less RAM in the first menu, or `-m` in an options file |
| *Only ... KB of stack is available* | Another Ndless program is in the way | Restart the calculator and install Ndless again |
| My image is not in the list | Its name has the wrong ending | It must end in `.img.tns`, `.iso.tns`, `.qcow2.tns` and so on. See [the formats](IMAGES.md#which-formats-work) |

## Disk images

| What you see | Why | What to do |
|---|---|---|
| *...uses a qcow2 feature which is not supported... QCOW version 3* | The image was made with today's default settings | `qemu-img convert -O qcow2 -o compat=0.10 old.qcow2 new.qcow2.tns` |
| *This file is too small to be a disk image* | The file is empty or was cut off | Copy it again |
| *Boot failed: not a bootable disk*, *No bootable device* | The disk has no system on it, or is a `streamOptimized` VMDK | Make it startable ([steps 4 and 5](IMAGES.md#4-prepare-the-disk)), or convert it |
| *.Error!Booting from Hard Disk...* again and again | A floppy image with the wrong size, used as a hard disk | [Correct its size](EXISTING-IMAGES.md#floppy-sizes) |
| *Could not open disk image... No such file or directory* | A qcow2 that needs a second (backing) file | [Convert it](EXISTING-IMAGES.md#step-4-convert-it) on the computer |
| *Not supported image type* | A VMDK split into several files | [Convert it](EXISTING-IMAGES.md#step-4-convert-it) |
| A floppy starts as a hard disk | Its size is not exactly that of a floppy | A 1.44 MB floppy has 1,474,560 bytes |
| DOS cannot read A: after *Change floppy* | The PC started without a floppy | Start with one, using `-fda` in an [options file](USING.md#options-files) |
| *There is too little free memory to keep disk changes in memory* | "Disk changes: thrown away" needs extra memory | Choose less RAM, or let changes be saved |
| *The PC is paused. There is no room left...* | The calculator's storage is full | Free some space, press **doc** and choose **Continue**. If you cannot, quit |

## Options files

| What you see | What to do |
|---|---|
| *... asks for ... MB of RAM. This calculator can give 2 to ... MB right now* | Use a smaller `-m`, or restart the calculator |
| *A quote is not closed*, *An option is too long*, *The options file is too long* | Correct the file. See the [rules](USING.md#options-files) |
| *invalid option* | That option does not exist in QEMU 0.15, or not in this version |

## While the PC runs

**It seems to hang.** Look at the dot in the top left corner of the screen. If it is green or changes colour, the PC is working. Windows 95 takes about 3 minutes to start.

**It really hangs.** Hold **esc + del** for four seconds. If that does not work either, restart the calculator, then install Ndless again. Please report it, with a photo that shows the dot.

**The mouse pointer does not move.** Press **scratchpad** to switch the touchpad to mouse. In DOS, load a mouse driver first.

**The arrow keys do not work.** Press **scratchpad** to switch the touchpad back, or **flag** to use 8 4 6 2.

**The text is too small.** Press **menu + z**.

**Letters arrive late.** Windows 95 is behind; they appear when it catches up.

**`CHKDSK` seems to hang.** It shows nothing while it works. Our FreeDOS disk took 38 seconds in the simulator, and a real calculator is slower.

**Windows 95 offers Safe mode.** It was not shut down properly last time. Choose **1. Normal**.

**"Windows protection error" on your computer.** See [slow the PC down](WINDOWS.md#second-part-slow-the-pc-down).

## Connecting to a computer

**The calculator does not connect.** Quit QEMU first. The calculator does not answer over USB while QEMU runs. TI's screen capture does not work then either.

**The new version did not replace the old one.** TI's website saved it as `qemu (1).tns`. Delete the old file on the calculator.

## Reporting a problem

Please include:

1. The calculator model and OS version, and the Ndless version
2. Which system you ran, the image format, and the amount of RAM
3. What you did, what you expected and what happened
4. A photo of the screen, if possible with the coloured dot

Do not attach images that contain Windows or other software you may not share.
