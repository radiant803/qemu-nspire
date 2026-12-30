# Installing qemu-nspire

[Back to the README](../README.md) · Next: [Using it](USING.md)

## 1. What you need

| | |
|---|---|
| Calculator | A **TI-Nspire CX II**. The older CX, CM, Clickpad and Touchpad models will not work: the program checks and refuses to start |
| Ndless | **r2016 or newer** (made and tested with r2023) |
| Free storage | About 0.7 MB for QEMU, plus your disk images, plus room for them to grow |
| Computer | To copy files, with a USB cable |

The CX II-T and CX II CAS should work too. They have been simulated, not tried on real ones.

> [!WARNING]
> - **Back up your documents first.** Ndless programs run without memory protection, so a bug can force the calculator to restart.
> - **Do not use this in an exam** or when you rely on the calculator for one.

## 2. Install Ndless

Ndless is a separate project that lets the calculator run programs like this one. Follow the instructions on
[ndless.me](https://ndless.me) or in the [Ndless README](https://github.com/ndless-nspire/Ndless), because they change with each version.

What its pages said in December 2026, for the CX II:

- Supported calculator software (OS): **5.2.0.771, 5.3.0.564, 6.2.0.333 and 6.4.0.74**.
- OS 6.3 is not supported directly; update to 6.4.0.74 first.
- With the **standard** installer you run the installer again after every restart of the calculator.
- There is a **persistent** installer for 6.2.0.333 and 6.4.0.74 that loads Ndless by itself. Read the Ndless warnings about data loss
  and restart loops before choosing it.

Check your OS version on the calculator before you start. Do not update the OS without checking that Ndless supports the new one.

## 3. Copy the files

You need:

1. [`qemu.tns`](https://github.com/radiant803/qemu-nspire/raw/main/qemu.tns), the app. It is ready to use, so you do not have to build anything. It is a normal Ndless app: copy it to the calculator and open it
2. At least one disk image. The easiest is our ready-made [`freedos.qcow2.tns`](https://github.com/radiant803/qemu-nspire/raw/main/freedos.qcow2.tns). To use other systems, see [Making disk images](IMAGES.md)
3. Optional: [`games.img.tns`](https://github.com/radiant803/qemu-nspire/raw/main/games.img.tns), a floppy with nine small free games. It starts by itself

All are at the top of this repository, and on the [releases page](https://github.com/radiant803/qemu-nspire/releases/latest). To check a file from the releases page, compare it with
`SHA256SUMS.txt` there.

**Every file name must end in `.tns`**, or the calculator will not accept it. Add it to the full name:

| On your computer | On the calculator |
|---|---|
| `freedos.img` | `freedos.img.tns` |
| `tools.iso` | `tools.iso.tns` |
| `windows.qcow2` | `windows.qcow2.tns` |

Keep the first ending (`.img`, `.iso`, `.qcow2`...). QEMU uses it to find the file and to tell CDs from disks.

### With TI's website

This is the way we tested. It needs a browser that supports WebUSB, such as Chrome.

1. **Close QEMU on the calculator.** The calculator does not answer over USB while QEMU is running.
2. Connect the calculator and turn it on.
3. Open [nspireconnect.ti.com](https://nspireconnect.ti.com), click **Connect to Calculator**, choose **TI-Nspire CX II Handheld** and
   click **Connect**.
4. Choose **Transfer File**, then **To Calculator**, and pick your files.

Good to know:

- Files arrive in the top level of **My Documents**. The website cannot put them in folders. That is fine for QEMU.
- The website cannot delete or rename files. Do that on the calculator.
- **It does not replace files.** Sending `qemu.tns` again creates `qemu (1).tns`. Delete the old file first, or give the new one another name.
- A 5.6 MB image took about 12 seconds, and a 15.8 MB image 74 seconds.

Other programs that copy files to the TI-Nspire CX II should work as well.

### Where to put them

Anywhere in My Documents. QEMU's list of disk images opens in the folder that `qemu.tns` is in, so keeping everything together is easiest.
Folders are supported.

## 4. First start

1. Open `qemu.tns` from My Documents.
2. Choose **Start a disk image...**, then your image. If it is in another folder, open the folder, or choose **[..] up one folder**.
3. Wait for the PC to start.

**The PC's memory (RAM):** the menu suggests an amount that suits the free memory of your calculator. Keep it unless you have a reason to change
it. To change it, move to the **RAM** line and press enter to step through 2, 4, 6, 8, 12, 16, 24 and 32 MB. Amounts that do not fit are
left out.

If you see *"This document type is not supported"* or something similar, Ndless is not running. Install it again (step 2).

## 5. Optional: check that everything works

`cputest.img.tns` and `cputest.qemu.tns` from the [`tests/cputest`](../tests/cputest) folder test the emulated processor on your calculator. This test expects its files in a folder called `ndless`:

1. Put both files in a folder named `ndless` in My Documents. Open `qemu.tns`, choose **Start a disk image...** and pick `cputest.qemu`.
2. Wait for **CPU TEST done**, then quit.
3. Copy `cpuresult.txt.tns` from the `ndless` folder back to your computer. TI's website only shows the top level of My Documents, so move the file
   there first. It should be the same as
   [`tests/cpu-reference.txt`](../tests/cpu-reference.txt).

## Updating

1. Shut down the system inside QEMU and quit.
2. Delete the old `qemu.tns` on the calculator, then copy the new one.

Your disk images are separate files, so updating does not touch them.

## Uninstalling

Delete `qemu.tns` and your images. QEMU changes no calculator settings, and it never starts by itself.
