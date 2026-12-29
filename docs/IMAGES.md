# Making disk images

[Back to the README](../README.md) · [Installing](INSTALL.md) · [Using it](USING.md) · [Windows](WINDOWS.md) · [Problems](TROUBLESHOOTING.md)

A disk image is one file that holds a whole floppy, hard disk or CD. This page shows how to make your own on a computer and use them on the calculator.

**[Can I use an image I already have?](#can-i-use-an-image-i-already-have)**

1. [Quick start](#quick-start) · 2. [Tools](#tools) · 3. [Formats](#which-formats-work) · 4. [Floppies](#floppy-images) · 5. [CDs](#cd-images)
· 6. [Hard disks](#hard-disk-images) · 7. [Adding files](#adding-files-to-a-hard-disk-image) · 8. [Making it small](#making-an-image-small)
· 9. [Other systems](#other-operating-systems) · 10. [Checklist](#checklist)

**How this page was tested:** the commands were run on a Mac with the QEMU 10.0.2 that is part of UTM, and the results were started in this project's
simulator. Parts marked *(not tested by us)* come from the tools' own documentation.

## Can I use an image I already have?

**Often, but not every image works.** Two things have to be right.

**1. QEMU must be able to open the file**

| You have | What to do |
|---|---|
| `.img`, a floppy | Add `.tns` to the name. Do not convert it |
| `.img`, a hard disk | Add `.tns` to the name. Better: [convert it](#quick-start), because an `.img` takes up its full size on the calculator |
| `.qcow2` | Usually [convert it](#quick-start). Images made with today's QEMU settings do not open |
| `.iso`, `.vdi`, `.vhd`, most `.vmdk` | Add `.tns` to the name |

To see which kind of qcow2 you have, run `qemu-img info disk.qcow2`. `compat: 0.10` works, `compat: 1.1` must be converted.

**2. The system inside must suit this PC**

It must be bootable (already installed, or a disk that starts by itself), made for 32-bit x86 PCs, and happy with about 16 MB of RAM or less.

| System | Works? |
|---|---|
| FreeDOS, MS-DOS 6.22, Windows 3.1, Windows 95 | Yes, tested on a real CX II or in the simulator |
| Arch Linux 0.5 (2003) | Yes, in the simulator |
| Other DOS floppies and DOS programs | Many should. Not all tested |
| Windows 98 | Not tested. It needs more memory than Windows 95 |
| Windows XP and newer, today's Linux | No, they need far more memory |
| Anything 64-bit, or for ARM (Raspberry Pi, phones) | No |

You do not have to prepare DOS floppies. **Install bigger systems on a computer first,** because installing on the calculator would be very slow.

## Quick start

**Just want to try it?** Download the ready-made [`freedos.qcow2.tns`](https://github.com/radiant803/qemu-nspire/raw/main/freedos.qcow2.tns) and copy it to the calculator. The rest of this page is for making your own.

Your computer needs QEMU ([Tools](#tools)). To turn any disk image you have into one for the calculator:

```sh
qemu-img convert -c -O qcow2 -o compat=0.10 mydisk.img mydisk.qcow2.tns
```

**Do not leave out `-o compat=0.10`.** Without it, today's QEMU makes a newer kind of qcow2 that this version cannot open.

Floppies and CDs need no conversion. Just add `.tns` to the name.

## Tools

You need two programs from [QEMU](https://www.qemu.org/download/): `qemu-img` makes and converts images, and `qemu-system-i386` runs a PC on your
computer, where installing a system is far quicker than on the calculator.

| Computer | Install QEMU *(not tested by us)* |
|---|---|
| macOS | `brew install qemu` with [Homebrew](https://brew.sh) |
| Debian, Ubuntu | `sudo apt install qemu-system-x86 qemu-utils` |
| Windows | An installer linked from the QEMU download page |

## Which formats work

| Format | Name on the calculator | Works | Notes |
|---|---|---|---|
| Raw | `.img.tns` | Yes | Simple, but as big as the whole disk. Also `.ima`, `.flp`, `.vfd`, `.dsk`, `.hdd`, `.raw` |
| **qcow2, `compat=0.10`** | `.qcow2.tns` | **Yes, recommended for hard disks** | Small, and can be compressed |
| qcow2, normal settings | | **No** | *"QCOW version 3"*. Convert it with `-o compat=0.10` |
| qcow (version 1) | `.qcow.tns` | Yes | |
| VMDK, normal | `.vmdk.tns` | Yes | |
| VMDK, `streamOptimized` | | **No** | Opens, but the PC cannot start from it |
| VDI | `.vdi.tns` | Yes | VirtualBox |
| VHD, dynamic or fixed | `.vhd.tns` | Yes | `qemu-img` calls this format `vpc` |
| ISO | `.iso.tns` | Yes | CDs |

Any image file must be **smaller than 2 GB**. The practical limit is much lower: the free storage of your calculator.

The same 60 MB disk with FreeDOS on it, as an example of the sizes:

| Raw | VHD (dynamic) | VDI | qcow2 | qcow2, compressed |
|---|---|---|---|---|
| 62.4 MB | 2.1 MB | 1.0 MB | 0.85 MB | **0.56 MB** |

## Floppy images

A 1.44 MB floppy image is **exactly 1,474,560 bytes**. QEMU recognises floppies by their exact size, so do not cut them short or
compress them.

### Copy a real floppy

With a USB floppy drive, on macOS or Linux *(not tested by us)*:

```sh
# macOS: find the drive with "diskutil list", then
diskutil unmountDisk /dev/diskN
sudo dd if=/dev/rdiskN of=mydisk.img bs=512

# Linux: find the drive with "lsblk", then
sudo dd if=/dev/sdX of=mydisk.img bs=512
```

`if=` is what is read and `of=` what is written. **Mixing them up overwrites the floppy or another disk**, so check the name twice.

### Make an empty floppy

```sh
qemu-img create -f raw blank.img 1440K
```

Format it inside the PC with `format a:`.

### Add files to a floppy

**macOS** (tested; a warning that `hdiutil attach` is deprecated can be ignored):

```sh
hdiutil attach -imagekey diskimage-class=CRawDiskImage mydisk.img
cp PROGRAM.EXE /Volumes/NAME/        # NAME is printed by the command above
hdiutil detach /Volumes/NAME
```

macOS adds a few hidden files such as `.fseventsd` and `._PROGRAM.EXE`. They take some space but do no harm.

**Linux** *(not tested by us)*, with the `mtools` package:

```sh
mcopy -i mydisk.img PROGRAM.EXE ::
mdir -i mydisk.img
```

**From this project** (Python 3, works anywhere, top folder of the floppy only):

```sh
python3 tests/fat12.py mydisk.img put PROGRAM.EXE path/to/program.exe
python3 tests/fat12.py mydisk.img ls
```

**File names:** DOS needs names of up to 8 characters, plus an ending of up to 3, like `README.TXT`. Text files for DOS need Windows-style line endings (CR LF).

## CD images

A CD is a good way to bring many files into a PC at once, because it can be any size.

**macOS** (tested):

```sh
hdiutil makehybrid -iso -joliet -o files.iso myfolder
```

**Linux** *(not tested by us)*:

```sh
genisoimage -J -r -o files.iso myfolder
```

Copy it to the calculator as `files.iso.tns`. DOS cannot read CDs by itself. It needs two programs:

1. A CD driver in `CONFIG.SYS`, such as `UDVD2.SYS` from
   [FreeDOS](https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.4/drivers/).
2. `MSCDEX.EXE` (part of MS-DOS 6.22) in `AUTOEXEC.BAT`.

```bat
REM in CONFIG.SYS
DEVICE=C:\DOS\UDVD2.SYS /D:MYCD

REM in AUTOEXEC.BAT
C:\DOS\MSCDEX.EXE /D:MYCD /L:D
```

The CD is then drive D:. The message *"BAD Controller at I-O address..."* from UDVD2 is harmless here.

## Hard disk images

This makes a hard disk that starts FreeDOS, a free system that runs most DOS programs. Every step was tested as written.

Our ready-made FreeDOS disk was built in a similar way by a script, [`freedos/build.py`](../freedos/build.py).

### 1. Get FreeDOS

Download the **Floppy Edition** of FreeDOS 1.4 from [freedos.org](https://www.freedos.org/download/) and unpack it. You need `x86BOOT.img`
from the `144m` folder. Work on a copy named `boot.img`.

### 2. Make an empty disk

```sh
qemu-img create -f raw disk.img 100M
```

60 to 400 MB are sizes we have used. Stay **below 504 MB**: larger disks need special handling in old systems and have not been tested here. The size costs nothing on the
calculator, because empty space is not stored in the final file.

### 3. Start a PC with both

```sh
qemu-system-i386 -m 16 -vga std -net none \
  -drive file=boot.img,format=raw,if=floppy \
  -drive file=disk.img,format=raw \
  -boot a
```

Choose your language. When it asks *"Do you want to proceed"* with the installation, answer **N**. You get the prompt `A:\>`.

### 4. Prepare the disk

These commands erase `C:`, which here is your empty `disk.img` and not the disk of your computer.

```bat
fdisk /auto
```

Close QEMU and start it again with the same command (step 3), so that DOS sees the new partition. Then:

```bat
format c: /q /v:MYDISK
```

Type `YES` in full when asked. Then make it startable and copy the DOS programs:

```bat
sys c:
fdisk /mbr
md c:\dos
copy a:\freedos\bin\*.* c:\dos
```

`sys` first says *"failed to open A:COMMAND.COM"* and then finds it elsewhere. That is normal if it ends with *"System transferred"*.

### 5. Add start-up files

The disk works now, but asks for the date and time at every start and does not use memory above 1 MB. To fix that, download
[himemx.zip and ctmouse.zip](https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.4/base/) and
[add these files to the disk](#adding-files-to-a-hard-disk-image):

- `C:\DOS\HIMEMX.EXE` (in the package as `BIN/HimemX.exe`)
- `C:\DOS\CTMOUSE.EXE` (in the package's `BIN` folder), for the mouse
- `C:\FDCONFIG.SYS`:
  ```bat
  LASTDRIVE=Z
  FILES=40
  BUFFERS=20
  DOS=HIGH
  DEVICE=C:\DOS\HIMEMX.EXE
  SHELL=C:\DOS\COMMAND.COM C:\DOS /E:1024 /P=C:\AUTOEXEC.BAT
  ```
- `C:\AUTOEXEC.BAT`:
  ```bat
  @ECHO OFF
  PATH C:\DOS
  PROMPT $P$G
  CTMOUSE
  ECHO Ready.
  ```

Save both text files with CR LF line endings.

### 6. Copy it to the calculator

```sh
qemu-img convert -c -f raw -O qcow2 -o compat=0.10 disk.img freedos.qcow2.tns
```

The result is under 1 MB. In the simulator it starts in about 8 seconds and leaves 612 KB of main memory free.

## Adding files to a hard disk image

Close QEMU first. Two programs must never use the same image at once.

**macOS** (tested, for **raw** images with a FAT partition):

```sh
hdiutil attach -imagekey diskimage-class=CRawDiskImage disk.img
cp GAME.EXE /Volumes/MYDISK/
hdiutil detach /Volumes/MYDISK
```

**Linux** *(not tested by us)*. The partition made above starts at sector 63, which is byte 32256:

```sh
sudo mount -o loop,offset=32256 disk.img /mnt
sudo cp GAME.EXE /mnt/
sudo umount /mnt
```

**Any computer:** put the files on a [floppy](#floppy-images) or [CD image](#cd-images) and copy them inside the PC.

**An image that has been on the calculator** must be made raw first, and converted back afterwards:

```sh
qemu-img convert -O raw freedos.qcow2.tns disk.img
```

## Making an image small

- **Use `-c`.** It compresses the image, and the calculator unpacks it while reading. Windows 3.1 goes down to 5.6 MB and Windows 95 to 15.8 MB.
- **Images grow.** What the PC writes is stored uncompressed, and deleting files does not make the image smaller. Leave room on the calculator.
- **To shrink it again,** convert it to raw and back with `-c`.
- **Deleted files still take space** in the image, because their old contents stay on the disk. For a disk with one FAT16 partition, made as above,
  `python3 tests/win31/pack.py disk.img disk.qcow2` clears that space and converts it in one go. It changes `disk.img`, so keep a copy. At the moment this script expects a Mac with
  UTM.

Check an image before copying it:

```sh
qemu-img check freedos.qcow2.tns
```

## Other operating systems

The general way is the same: install on the computer, then convert with `compat=0.10`. Use a PC like the one on the calculator:

```sh
qemu-system-i386 -M pc -cpu pentium -m 16 -vga std -net none -drive file=disk.img,format=raw -cdrom install.iso -boot d
```

| Need | Because |
|---|---|
| 32-bit x86 (386 to Pentium class) | There is no 64-bit or ARM support |
| Runs in 16 MB of RAM or less | 24 or 32 MB may fit, but not on every calculator |
| VGA graphics, or text | The graphics card is QEMU's standard VGA |
| IDE disk, PS/2 keyboard and mouse | No USB or SCSI |
| No need for network or sound | There is none |

**Linux:** Arch Linux 0.5 from 2003 works in the simulator with 8 MB. Kernels from 2.6.12 on should be started with `norandmaps`, or every program start becomes slow. See
[DETAILS.md](DETAILS.md#arch-linux) and `tests/arch/`.

**Windows:** see [Windows and MS-DOS](WINDOWS.md).

**Shared images:** if you give an image to others, everything in it needs a licence that allows that, and open-source programs usually have to come with their source
code. Images with Windows or MS-DOS 6.22 must not be shared.

## Checklist

- [ ] The name ends in `.tns`, after the real ending
- [ ] qcow2 images were made with `-o compat=0.10`
- [ ] A floppy image has exactly the right size
- [ ] The file is smaller than 2 GB, and the calculator has room for it to grow
- [ ] It starts on your computer with `-m 8` or the amount your calculator suggests
- [ ] You kept a copy of the image on your computer
