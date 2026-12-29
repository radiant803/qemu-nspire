# Using qemu-nspire

[Back to the README](../README.md) · [Installing](INSTALL.md) · [Making disk images](IMAGES.md) · [Problems](TROUBLESHOOTING.md)

## The start menu

| Line | What it does |
|---|---|
| **Start a disk image...** | Shows the images in the folder of `qemu.tns` and starts the one you pick |
| **RAM** | Memory of the emulated PC. Press enter to step through the amounts that fit |
| **Disk changes: saved** | The normal setting: what the PC writes goes into your image file |
| **Disk changes: thrown away** | The image file is never changed. Everything written is kept in memory and lost when you quit. Good for trying things |
| **About** | Version and a short explanation |

Move with the touchpad arrows or **8** and **2**, choose with **enter**, go back with **esc**. A letter jumps to the next line starting with it.

How an image is used depends on its name and size:

| Image | Used as | Starts from |
|---|---|---|
| Name ends in `.iso.tns` | CD | CD |
| Exactly the size of a floppy (160, 180, 320, 360, 720, 1200, 1440, 1680, 1722 or 2880 KB) | Floppy drive A: | Floppy |
| Name ends in `.qemu.tns` | [Options file](#options-files) | What the file says |
| Anything else | Hard disk C: | Hard disk |

To use two images together, such as a hard disk and a CD, write an options file.

## Keys

| Calculator key | PC |
|---|---|
| Letters, digits, **enter**, **tab**, **esc** | The same |
| **shift**, **ctrl** | Shift, Ctrl |
| **var** | Alt |
| **del** | Backspace |
| **menu** | An extra "Fn" key: hold it and press another key (below) |
| **catalog** (the book) | A list of all symbols |
| **EE**, **π**, **eˣ**, **(−)** | `:` `\` `"` `_` |
| **flag** | Turns 8 4 6 2 into arrow keys (and 7 1 9 3 into Home, End, PgUp, PgDn), and back |
| **scratchpad** (the calculator picture) | Switches the touchpad between arrow keys and mouse |
| **doc** | QEMU's own menu |

Hold **menu** and press:

| Key | PC key | Key | PC key |
|---|---|---|---|
| **1** to **9** | F1 to F9 | **h** | Home |
| **0** | F10 | **e** | End |
| **−** | F11 | **u** | Page Up |
| **+** | F12 | **d** | Page Down |
| **del** | Delete | **i** | Insert |
| **z** | Enlarge the picture | | |

Examples: Alt+F4 is **var + menu + 4**. Ctrl+Esc, which opens the Start menu in Windows 95, is **ctrl + esc**.

## Touchpad

**Arrow keys** (normal in DOS): press the edges for the arrow keys and the middle for Enter. With **menu** held, the edges are Page Up, Page Down,
Home and End.

**Mouse:** slide to move, press to click, hold **shift** and press to right-click. Drag by pressing and sliding.

QEMU switches to mouse by itself when a program shows a picture at least 640 pixels wide and uses the mouse, as Windows does. It switches back
when the PC returns to text. A message shows the change. Press **scratchpad** to choose yourself.

DOS programs need a mouse driver, such as CTMOUSE.

## Screen

The PC's picture is shrunk to the calculator's 320×240 screen. **menu + z**, or **Screen size** in the doc menu, goes through three sizes: *whole*,
*large* and *largest*. When enlarged and with the touchpad set to arrow keys, slide a finger to move around the picture.

Small coloured marks at the top of the screen show what QEMU is doing. They are meant to be one dot in the corner, but a known bug spreads it over four
places along the top edge. While the colour is changing, the marks can briefly differ:

| Dot | Meaning |
|---|---|
| Green | Running the PC |
| Yellow | Reading or writing a file |
| Blue | Drawing |
| Red | Reading the touchpad |
| White | Waiting |

## The doc menu

The PC is paused while this menu is open.

| Line | What it does |
|---|---|
| Continue | Back to the PC (also **esc**) |
| Screen size, Touchpad, 8 4 6 2 | The settings described above |
| Press Ctrl+Alt+Del | Sends that combination |
| Change floppy... / Change CD... | Puts another image in the drive. The list starts at My Documents, so open your folder first |
| Show: PC screen / QEMU monitor / serial port | Switches between the PC and QEMU's text consoles |
| Restart the PC | Like the reset button. Anything unsaved is lost |
| Quit | Switches the PC off and leaves QEMU |

**tab** shows a page with all keys.

> [!IMPORTANT]
> **Changing floppies only works if the PC started with a floppy in the drive.** Without one, the PC decides at start-up that it has no floppy
> drive, and DOS reports an error for A:. To have both a hard disk and a floppy drive, use an options file with `-hda` and `-fda`.

## Quitting safely

1. Shut down the guest first: **Start > Shut Down** in Windows 95, **File > Exit Windows** in Windows 3.1, `halt` in Linux. In DOS, just be at the prompt.
2. Press **doc** and choose **Quit**. Windows 95 can switch the PC off itself, which also closes QEMU.

**Emergency exit:** hold **esc + del** for three to four seconds. It works even if the PC is stuck, but it is like pulling the plug: unsaved work is lost and
the guest's disk may need checking.

## Options files

An options file is a text file that starts QEMU with your own settings. Its name must end in `.qemu.tns`, and it appears in the list like an
image.

```
# FreeDOS with a CD and a floppy drive
-m 8
-hda freedos.qcow2
-cdrom tools.iso
-fda blank.img
-boot c
```

Rules:

- The options are those of QEMU 0.15. They can be on one line or many.
- `#` at the start of a word begins a comment that lasts to the end of the line.
- Put names with spaces in quotes: `-hda "my disk.img"`.
- Names are looked up next to the options file, and `.tns` can be left out. Folders work: `disks/data.img`.
- The file can be up to 4 KB, one word up to 255 characters, and there can be about 60 words in all.

These have been tested:

| Option | Meaning |
|---|---|
| `-m 8` | RAM in MB, from 2 up to what the calculator can give. Without it, the suggested or chosen amount is used |
| `-hda file`, `-hdb file` | First and second hard disk |
| `-cdrom file` | CD |
| `-fda file`, `-fdb file` | Floppy drives A: and B: |
| `-boot a`, `c` or `d` | Start from floppy, hard disk or CD |
| `-snapshot` | Throw disk changes away |
| `-serial file:/documents/folder/out.txt.tns` | Save what the PC sends to its serial port. This name must be complete and end in `.tns` |
| `-tb-size 1` | MB for translated code, normally chosen for you. Smaller is slower |

Not available: network, sound, USB, KVM, 64-bit guests.
