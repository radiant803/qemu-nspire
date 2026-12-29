# Windows 3.1, Windows 95 and MS-DOS

[Back to the README](../README.md) · [Making disk images](IMAGES.md) · [Using it](USING.md) · [Problems](TROUBLESHOOTING.md)

> [!IMPORTANT]
> Windows and MS-DOS 6.22 belong to Microsoft. **You need your own copy.** This project contains none, does not link to any, and cannot help
> you find one. Do not share images that contain them.

You install on a computer and copy the finished image to the calculator. Read [Making disk images](IMAGES.md) first: this page uses its tools and words.

**How this was tested:** we installed MS-DOS 6.22, Windows 3.1 and Windows 95 (4.00.950, floppy version) with QEMU 10.0.2 on a Mac, mostly by script. Both
Windows disks run on a real CX II. Your version may show slightly different screens.

| | Windows 3.1 | Windows 95 |
|---|---|---|
| Disk size used | 60 MB | 400 MB |
| Image on the calculator, new | 5.6 MB | 15.8 MB |
| RAM | 12 MB on a real CX II | 8 or 12 MB in the simulator |
| Time to the desktop | About 20 seconds in the simulator | About 3 minutes on a real CX II |

## Part 1: a hard disk with MS-DOS 6.22

You need images of the MS-DOS disks: [how to copy floppies](IMAGES.md#copy-a-real-floppy).

1. Make an empty disk of 60 MB for Windows 3.1, or 400 MB for Windows 95:
   ```sh
   qemu-img create -f raw disk.img 60M
   ```
2. Make the partition with the FreeDOS floppy: do [steps 3 and 4 there](IMAGES.md#3-start-a-pc-with-both), but **only up to `fdisk /auto`**. Close QEMU.
3. Start with MS-DOS disk 1 instead:
   ```sh
   qemu-system-i386 -M pc -cpu pentium -m 16 -vga std -net none -monitor stdio \
     -drive file=dos1.img,format=raw,if=floppy \
     -drive file=disk.img,format=raw -boot a
   ```
4. When *Welcome to Setup* appears, press **F3 twice** to leave it. You get `A:\>`.
5. Format the disk (this erases `disk.img`), and copy the tools:
   ```bat
   format c: /s
   md c:\dos
   md c:\temp
   copy a:*.exe c:\dos
   copy a:*.com c:\dos
   ```
6. Change to MS-DOS disk 2. In the terminal where you started QEMU, type at the `(qemu)` prompt:
   ```
   change floppy0 dos2.img raw
   ```
   Then, in the PC:
   ```bat
   c:\dos\expand a:himem.sy_ c:\dos\himem.sys
   c:\dos\expand a:smartdrv.ex_ c:\dos\smartdrv.exe
   c:\dos\expand a:deltree.ex_ c:\dos\deltree.exe
   copy a:choice.com c:\dos
   ```

You change disks the same way whenever these instructions ask for another floppy.

## Part 2a: Windows 3.1

### Copy the setup files

Having all files on the hard disk saves changing floppies during Setup:

```bat
md c:\w31
copy a:*.* c:\w31
```

Repeat the `copy` for each of the Windows disks (six in our set).

### Start-up files

Create these two files, for example by [adding them from your computer](IMAGES.md#adding-files-to-a-hard-disk-image).

`C:\CONFIG.SYS`:
```bat
DEVICE=C:\DOS\HIMEM.SYS /TESTMEM:OFF
DOS=HIGH
FILES=40
BUFFERS=20
STACKS=9,256
SHELL=C:\DOS\COMMAND.COM C:\DOS\ /E:512 /P
```

`C:\AUTOEXEC.BAT`. It starts Windows after 4 seconds unless you press D:
```bat
@ECHO OFF
PROMPT $P$G
PATH C:\WINDOWS;C:\DOS
SET TEMP=C:\TEMP
CHOICE /C:WD /T:W,4 Start Windows, or stay in DOS
IF ERRORLEVEL 2 GOTO DOS
WIN /S
CLS
ECHO It is now safe to quit QEMU.
:DOS
ECHO Type WIN /S to start Windows (WIN alone for 386 enhanced mode).
```

### Run Setup

Start from the hard disk (`-boot c`), press **D** if asked, and type:

```bat
cd \w31
setup
```

Choose **VGA** as the display and **Microsoft, or IBM PS/2** as the mouse. Do not install a network. If Setup offers to change `CONFIG.SYS` or `AUTOEXEC.BAT`, refuse, so that
yours are kept.

We ran Setup without questions, using an answer file saved as `C:\W31\NSPIRE.SHH` and the command `setup /h:nspire.shh`:

```ini
[sysinfo]
showsysinfo=no
[configuration]
machine = ibm_compatible
display = vga
mouse = ps2mouse
network = nonet
keyboard = t4s0enha
language = enu
kblayout = nodll
[windir]
c:\windows
[userinfo]
"Nspire"
""
[dontinstall]
[options]
[printers]
[endinstall]
configfiles = save
endopt = exit
```

### Finish

Check that Windows starts with `win /s`, leave it with **File > Exit Windows**, and delete the setup files with `deltree /y c:\w31`. Go on with [Part 3](#part-3-copy-it-to-the-calculator).

**`WIN /S` or `WIN`?** `/S` is standard mode. Both work in the simulator; we use standard mode because it asks less of the PC.

## Part 2b: Windows 95

### Copy the setup files

Put everything from the `WIN95` folder of the CD, or from **all** floppies, into one folder `C:\WIN95`. The easiest ways are
[from your computer](IMAGES.md#adding-files-to-a-hard-disk-image) or with a [CD image](IMAGES.md#cd-images). `C:\CONFIG.SYS` needs at least:

```bat
DEVICE=C:\DOS\HIMEM.SYS /TESTMEM:OFF
DOS=HIGH
FILES=60
BUFFERS=30
STACKS=9,256
```

The floppies of many Windows 95 sets use a special 1.7 MB format that normal copying cannot read. Ours were normal 1.44 MB disks.

### First part of Setup

Start from the hard disk and type:

```bat
cd \win95
setup /is
```

`/is` skips the disk check. Then:

| Screen | What we chose |
|---|---|
| Licence agreement | Read it. Setup only continues if you accept |
| Directory | `C:\WINDOWS` |
| Setup options | **Compact**, the smallest |
| Product key, if asked | The one that came with your copy |
| Analyzing your computer | Tick nothing |
| Get Connected | Tick nothing |
| Startup disk | **No.** Check that "No" is really selected before you go on |

When it says it is ready to restart, let it restart, then **close QEMU**.

### Second part: slow the PC down

On a fast computer, Windows 95 stops with **"Windows protection error"** when it starts. Its timing code cannot cope with the speed. Add `-icount shift=5,sleep=off`, and use this command from now on:

```sh
qemu-system-i386 -M pc -cpu pentium -m 16 -vga std -net none -icount shift=5,sleep=off \
  -drive file=disk.img,format=raw -boot c
```

The calculator does not need this.

- If a start-up menu suggests **Safe mode** after a failed start, choose **1. Normal**. Setup cannot finish in Safe mode.
- Choose your time zone, and cancel the printer.
- After one more restart you reach the desktop. Use **Start > Shut Down**.

Keep a copy of `disk.img` now, before changing more.

### Make it fit the calculator

Do these from the command prompt of Windows 95: start the PC, press **F8** several times at *"Starting Windows 95..."*, and choose
**Command prompt only**. Do all three steps in one go, because step 3 removes the waiting time in which F8 works.

If a command answers *"Incorrect DOS version"*, the old MS-DOS copy was found first. Use the one that belongs to Windows, for example `c:\windows\command\attrib`.
`edit c:\file` opens a file for editing.

1. Delete the setup files, about 24 MB: `deltree /y c:\win95`
2. **Limit the swap file**, or it can fill the calculator's storage. In `C:\WINDOWS\SYSTEM.INI`, add under `[386Enh]`:
   ```ini
   PagingDrive=C:
   MinPagingFileSize=0
   MaxPagingFileSize=24576
   ```
   and under `[vcache]`:
   ```ini
   MinFileCache=256
   MaxFileCache=1024
   ```
3. Skip the start-up picture and waiting time. `C:\MSDOS.SYS` is hidden, so first type `attrib -r -h -s c:\msdos.sys`. Under `[Options]` add:
   ```ini
   BootDelay=0
   Logo=0
   ```
   Do not remove the lines of `x` characters in that file. Then hide it again with `attrib +r +h +s c:\msdos.sys`.

Start Windows once more to check it, and shut it down.

## Part 3: copy it to the calculator

```sh
qemu-img convert -c -f raw -O qcow2 -o compat=0.10 disk.img windows.qcow2.tns
qemu-img check windows.qcow2.tns
```

If the file is much bigger than the sizes at the top of this page, deleted files are still inside: see [Making an image small](IMAGES.md#making-an-image-small).

Leave free storage on the calculator for growth: about 10 MB for Windows 3.1 and **45 MB in total for Windows 95** (the image, plus up to 24 MB of swap file, plus your files).

## On the calculator

- Keep the suggested RAM.
- **Be patient with Windows 95.** The screen is mostly black for the first minute. The first time you open a menu or a program can take 5 to 20 seconds.
- The touchpad becomes the mouse by itself.
- Always shut Windows down before quitting QEMU.

## Notes for this project's scripts

`tests/win31/` and `tests/win95/` contain the scripts we used. They need a Mac with UTM, and the disk images in folders that are not part of the repository.
