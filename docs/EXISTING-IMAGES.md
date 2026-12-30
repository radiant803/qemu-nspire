# Using an image you already have

[Back to the README](../README.md) · [Making disk images](IMAGES.md) · [Using it](USING.md) · [Windows](WINDOWS.md) · [Problems](TROUBLESHOOTING.md)

You have a `.img`, `.qcow2`, `.iso` or another disk image, and want to know if it runs on the calculator. This page takes you from the file on your computer to a
running PC.

1. [The short answer](#the-short-answer) · 2. [Look at the image](#step-1-look-at-the-image) · 3. [Will the system run?](#step-2-will-the-system-run)
· 4. [Try it on your computer](#step-3-try-it-on-your-computer) · 5. [Convert it](#step-4-convert-it) · 6. [Name and copy it](#step-5-name-it-and-copy-it)
· 7. [Start it](#step-6-start-it) · 8. [Examples](#examples) · 9. [When it does not work](#when-it-does-not-work)

**How this was tested:** every result marked *tested* was tried with the same FreeDOS system in different image types, made with QEMU 10.0.2 and started in this project's simulator.

## The short answer

**Many images work, but not all.** Two separate things must be right:

1. **The file:** QEMU 0.15.1 must be able to open this type of image. If it cannot, converting nearly always helps.
2. **The system inside:** it must be bootable, made for 32-bit x86 PCs, and need no more than about 16 MB of RAM. Converting cannot change this.

| You have | Do this |
|---|---|
| A floppy image (`.img`, `.ima`, 1.44 MB or smaller) | [Add `.tns` to the name](#step-5-name-it-and-copy-it). Do **not** convert it |
| A CD image (`.iso`) | Add `.tns` to the name |
| Any hard disk image (`.img`, `.qcow2`, `.vmdk`, `.vdi`, `.vhd`, `.vhdx`) | [Convert it](#step-4-convert-it) with one command. This works for all of them and makes the file small |

If you are not sure, convert it. The only images you should not convert are floppies and CDs.

## Step 1: look at the image

You need `qemu-img`, which comes with [QEMU](https://www.qemu.org/download/); see [Tools](IMAGES.md#tools).

```sh
qemu-img info mydisk.qcow2
```

| Line | What it tells you |
|---|---|
| `file format` | The real type of the image, whatever the name says |
| `virtual size` | How big the disk is for the PC |
| `disk size` | How much storage the file takes |
| `compat: 0.10` | A qcow2 that works as it is |
| `compat: 1.1` | A newer qcow2 that must be converted |
| `backing file` | This is only **half a disk**: the rest is in another file. [Convert it](#step-4-convert-it) with both files in place |

### Does this type open directly?

| Type | Opens without converting? | Tested |
|---|---|---|
| Raw floppy, exact floppy size | Yes | Yes |
| Raw hard disk (`.img`) | Yes, but takes its full size on the calculator | Yes |
| qcow2, `compat: 0.10` | Yes, also with compression or snapshots inside | Yes |
| qcow2, `compat: 1.1` | **No:** *QCOW version 3* | Yes |
| qcow2 with a backing file | **No:** *No such file or directory* | Yes |
| VDI (VirtualBox) | Yes | Yes |
| VHD (Virtual PC) | Yes | Yes |
| VHDX (Hyper-V) | **No,** it does not appear in the list | Converting is tested |
| VMDK in one file (`monolithicSparse`) | Yes | Yes |
| VMDK in several files (`twoGbMaxExtentSparse`) | **No:** *Not supported image type* | Yes |
| VMDK, `streamOptimized` (often inside `.ova` files) | **No,** the PC cannot start from it | Yes |
| A zipped image (`.zip`, `.gz`, `.7z`, `.xz`) | **No.** Unpack it first | Yes, with `.gz` |

"No" is not the end: apart from zipped files, everything in this table works after [converting](#step-4-convert-it).

## Step 2: will the system run?

The calculator pretends to be a PC from the 1990s:

| Part | What there is | What that rules out |
|---|---|---|
| Processor | 32-bit x86 | 64-bit systems, and anything for ARM such as Raspberry Pi or phone images |
| Memory | Usually up to 16 MB, sometimes 24 or 32 MB | Windows 2000, XP and newer, and today's Linux |
| Start-up | An old-style BIOS | Disks that only start with UEFI |
| Graphics | Standard VGA | Programs that need 3D or a special graphics card |
| Disks | IDE hard disks and CD, floppies | SCSI, SATA and USB disks |
| Keyboard, mouse | PS/2 | USB and serial mice |
| Sound, network | None | Programs that cannot run without them |

| System | Result |
|---|---|
| FreeDOS 1.4 | Works on a real CX II |
| MS-DOS 6.22 with Windows 3.1 | Works on a real CX II |
| Windows 95 | Works on a real CX II, slowly |
| Arch Linux 0.5 (2003) | Works in the simulator |
| Other DOS versions, DOS programs, DOS boot floppies | Many should work. Not all tested |
| Windows 98, Windows NT 4 | Not tested. They need more memory than Windows 95, so expect them to be very slow or not to start |
| Windows 2000, XP and newer | No |
| Current Linux distributions | No |

### Is it bootable?

An image starts only if a system is installed on it, or if it is a disk that starts by itself. These do **not** start:

- An empty disk, or one that only holds files. You can still use it as a second disk next to a system, with an [options file](USING.md#options-files).
- Most of the later floppies in a set, such as "Disk 2". Start with disk 1.
- A copy of a single partition. The image must be of the whole disk.

### Images from another virtual PC

A disk from VirtualBox, VMware or Virtual PC has drivers for that program's hardware. DOS usually does not mind. Windows may look for new hardware on its first start, or need its graphics card set
back to **standard VGA**. Do this on your computer (next step), where it is much faster. *(Not tested by us.)*

Shut the system down properly in the old program before you copy its disk. A paused or "saved" virtual PC keeps part of its data outside the disk.

## Step 3: try it on your computer

This saves a lot of time: if it does not start here, it will not start on the calculator. Use the same kind of PC and little memory:

```sh
qemu-system-i386 -M pc -m 12 -vga std -net none -snapshot -hda mydisk.qcow2
```

`-snapshot` means your image is not changed. For a floppy use `-fda` instead of `-hda`, and for a CD `-cdrom`. Newer QEMU versions may print a warning about the format of raw images, which you can ignore here.

- Try `-m 8` too. If it still works, it is a good choice for the calculator.
- Windows 95 can stop with *"Windows protection error"* on fast computers. That is a problem of the computer, not of your image: add
  [`-icount shift=5,sleep=off`](WINDOWS.md#second-part-slow-the-pc-down).
- Your computer is much faster than the calculator. Something that takes 5 seconds here can take minutes there.

## Step 4: convert it

**Skip this for floppies and CDs.** For every hard disk image, whatever its type:

```sh
qemu-img convert -c -O qcow2 -o compat=0.10 INPUT OUTPUT.qcow2.tns
```

| Part | Meaning |
|---|---|
| `-c` | Compress. The calculator unpacks it while reading |
| `-O qcow2` | The type to make |
| `-o compat=0.10` | The older kind of qcow2, which this version can open. **Never leave this out** |
| `INPUT` | Your image. It is only read, not changed |
| `OUTPUT.qcow2.tns` | The new file for the calculator |

`qemu-img` recognises the type of the input by itself. We converted these and started each result: qcow2 (`compat: 1.1`), VDI, VHD, VHDX, and VMDK as `streamOptimized`, in several files, and with a separate `-flat` file.

### Special cases

**A VMDK in several files.** Give `qemu-img` the small main file, and keep the others (`-s001.vmdk`, `-flat.vmdk`) next to it:

```sh
qemu-img convert -c -O qcow2 -o compat=0.10 mydisk.vmdk mydisk.qcow2.tns
```

**An `.ova` file.** This is a `.tar` archive with the disk inside. Unpack it, then convert the `.vmdk` *(unpacking not tested by us)*:

```sh
tar -xf machine.ova
```

**A qcow2 with a backing file.** Convert the newest file while the other one is still in its place. The result is one complete disk.

**A qcow2 with snapshots.** Converting keeps the current state and leaves the snapshots out, which also saves space.

**A raw image that is not recognised,** or that prints a warning. Say what it is with `-f raw`:

```sh
qemu-img convert -c -f raw -O qcow2 -o compat=0.10 mydisk.img mydisk.qcow2.tns
```

**Changing a qcow2 without copying it.** `qemu-img amend -f qcow2 -o compat=0.10 mydisk.qcow2` changes the file itself. It works, but does not compress, so converting is usually better. Keep a copy first.

### Check the result

```sh
qemu-img info mydisk.qcow2.tns       # should say compat: 0.10
qemu-img check mydisk.qcow2.tns      # should find no errors
qemu-img compare mydisk.vmdk mydisk.qcow2.tns
```

`compare` should answer *Images are identical*.

### Is it still too big?

- Only parts of the disk that were ever used take space. **Deleted files count too,** because their old contents are still there: see [Making an image small](IMAGES.md#making-an-image-small).
- Delete what you do not need inside the system first: setup files, temporary files, swap files.
- The virtual size hardly matters. An empty 1.9 GB disk and a 600 MB disk with FreeDOS both came to 1.2 MB.
- The image grows as the PC writes to it, so leave free storage on the calculator.
- The file must stay below 2 GB. Disks with a virtual size above 1.9 GB are not tested.

## Step 5: name it and copy it

QEMU decides from the **name and size** how to use an image, so the name matters.

| Kind | Name | Used as |
|---|---|---|
| Floppy | `game.img.tns` | Drive A:, **if the size is exactly right** |
| Hard disk | `disk.qcow2.tns` | Drive C: |
| CD | `tools.iso.tns` | CD, and the PC starts from it |

Rules:

- The name must end in `.tns`, after the real ending. `disk.tns` alone does not appear in the list.
- These endings are listed: `.img` `.ima` `.flp` `.vfd` `.dsk` `.hdd` `.raw` `.iso` `.qcow2` `.qcow` `.vmdk` `.vdi` `.vhd`, each followed by `.tns`.
- Keep the whole name under 72 characters, and do not start it with a dot.
- Use an ending that fits the type. QEMU looks inside the file to find the type, but `.iso` always means a CD.

### Floppy sizes

A floppy image must have **exactly** one of these sizes, or it is treated as a hard disk and will not start:

| Floppy | Bytes | Floppy | Bytes |
|---|---|---|---|
| 160 KB | 163,840 | 1.2 MB | 1,228,800 |
| 180 KB | 184,320 | **1.44 MB** | **1,474,560** |
| 320 KB | 327,680 | 1.68 MB | 1,720,320 |
| 360 KB | 368,640 | 1.72 MB | 1,763,328 |
| 720 KB | 737,280 | 2.88 MB | 2,949,120 |

Some programs add a few bytes at the end. If a 1.44 MB image is slightly too big, cut it to size (macOS and Linux). This gave back the original floppy in our test:

```sh
head -c 1474560 toobig.img > fixed.img.tns
```

If it is too small, it is probably damaged or in a special format of another program. Look for a better copy.

### Copy it

[Copy the file](INSTALL.md#3-copy-the-files) like any document. **Keep the original on your computer:** the PC changes the copy on the calculator.

## Step 6: start it

1. Open `qemu.tns` and choose **Start a disk image...**
2. Pick your image. If it is in another folder, open that folder.
3. Keep the suggested RAM at first.

To try an image without changing it, set **Disk changes: thrown away** in the first menu.

### More than one image

To use a hard disk together with a floppy or CD, write an [options file](USING.md#options-files). This one was tested. It starts [our FreeDOS disk](../freedos.qcow2.tns) with [our games floppy](../games.img.tns) in drive A:, and is called `games.qemu.tns`:

```
# FreeDOS with a floppy in drive A:
-hda freedos.qcow2
-fda games.img
-boot c
```

Start `games.qemu` from the list instead of the disk. Then type `A:` and, for example, `SNAKE`. This is also the way to **use files from an old floppy**, or a floppy that cannot start by itself.

## Examples

**An old DOS game on a boot floppy, `game.img`**
1. Check that it has 1,474,560 bytes.
2. Rename it to `game.img.tns` and copy it.
3. Start it. If the arrow keys do not work, press **flag** to use 8 4 6 2.

**A VirtualBox disk with Windows 95, `Win95.vdi`**
1. In VirtualBox, [limit the swap file](WINDOWS.md#make-it-fit-the-calculator), or it can fill the calculator's storage. Then shut Windows down.
2. Try it: `qemu-system-i386 -M pc -m 12 -vga std -net none -snapshot -icount shift=5,sleep=off -hda Win95.vdi`
3. Convert it: `qemu-img convert -c -O qcow2 -o compat=0.10 Win95.vdi win95.qcow2.tns`
4. Copy it and start it. *(We tested VDI disks with FreeDOS, not with Windows 95.)*

**A qcow2 you made with today's QEMU, `dos.qcow2`**
1. `qemu-img info dos.qcow2` says `compat: 1.1`.
2. `qemu-img convert -c -O qcow2 -o compat=0.10 dos.qcow2 dos-small.qcow2.tns`
3. Copy `dos-small.qcow2.tns` and start it.

**A Raspberry Pi or Ubuntu image**

These cannot work. Raspberry Pi systems are for ARM processors, and Ubuntu needs a 64-bit processor and far more memory.

## When it does not work

| What you see | Most likely reason | What to do |
|---|---|---|
| The image is not in the list | Wrong ending, or `.tns` missing | [Rename it](#step-5-name-it-and-copy-it) |
| *...QCOW version 3* | A newer qcow2 | [Convert it](#step-4-convert-it) |
| *Could not open disk image... No such file or directory* | A qcow2 whose backing file is missing | Convert it on the computer, where both files are |
| *Not supported image type* | A VMDK in several files | Convert it |
| *Boot failed: not a bootable disk*, *No bootable device* | No system on the disk, a `streamOptimized` VMDK, or a file that is still zipped | Unpack it, convert it, and [check that it is bootable](#is-it-bootable) |
| *.Error!Booting from Hard Disk...* again and again | A floppy image with the wrong size | [Correct its size](#floppy-sizes) |
| *This file is too small to be a disk image* | An empty or cut-off file | Copy it again |
| It stops, or says there is not enough memory | The system needs more than the PC has | Choose more RAM if the menu offers it, or use a smaller system |
| It starts on the computer but not here | Often the memory: your computer gave it more | Try it on the computer with the same `-m` |
| It is black for a long time | It may just be slow | Look at the [status dot](USING.md#screen), and give Windows 95 at least 5 minutes |

More messages are explained in [Problems and solutions](TROUBLESHOOTING.md).

**Sharing:** only use and share images you have the right to. Images with Windows or MS-DOS 6.22 must not be shared.
