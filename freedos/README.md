# The FreeDOS disk

**Looking for the disk itself?** It is [`freedos.qcow2.tns`](../freedos.qcow2.tns), at the top of this repository. You do not need anything in this folder to use it.

| File | What it is |
|---|---|
| `freedos-packages-and-sources.zip` | The official FreeDOS 1.4 packages the disk was made from. Each holds a program and its source code |
| `build.py` | The script that makes the disk from those packages |
| `AUTOEXEC.BAT`, `FDCONFIG.SYS`, `README.TXT` | The start-up files and the help text on the disk |

Most of the programs are under the GNU GPL version 2. `PACKAGES.TXT` in the zip file, and in `C:\FREEDOS\DOC` on the disk, lists each one with its licence. Everything comes
with no warranty.

To build it again (needs a Mac with UTM), unpack the zip file into a folder and get `x86BOOT.img` from the `144m` folder of the
[FreeDOS 1.4 Floppy Edition](https://www.freedos.org/download/):

```sh
python3 freedos/build.py PACKAGES_FOLDER x86BOOT.img OUTPUT_FOLDER
```
