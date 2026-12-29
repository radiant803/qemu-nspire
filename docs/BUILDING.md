# Building and testing

[Back to the README](../README.md) · [Technical notes](DETAILS.md)

## What you need

- The **Ndless SDK**. See the [SDK introduction](https://hackspire.org/index.php/C_and_assembly_development_introduction) and the
  [Ndless releases](https://github.com/ndless-nspire/Ndless/releases). `nspire-gcc`, `nspire-ld`, `genzehn` and `make-prg` must be on your `PATH`.
- **GNU make** and **Python 3**
- For the simulator: **clang** and zlib

Tested on an Apple Silicon Mac with GCC 14.2 from the SDK. Other computers have not been tried.

If your SDK is in a folder `.sdk` inside the project, `source env.sh` sets the `PATH` for you.

## Build

```sh
make -j8            # qemu.tns
sim/build.sh        # sim/nsim
```

A full build takes well under a minute on a recent computer.

## Test

```sh
tests/cputest.sh    # the emulated processor, compared with a modern QEMU
tests/safety.sh     # 29 checks: hangs, little memory, full storage, wrong input
```

`cputest.sh` should end with *identical to reference (124 lines)*, and every line of `safety.sh` should start with *ok*.

These need a Mac with [UTM](https://mac.getutm.app) in `/Applications`, whose QEMU they use for comparison and for converting images: `media.sh` (disk formats, and a simulated hour), `armtest.sh`,
`ref.sh`, `keys.py` and the scripts in `win31/`, `win95/` and `arch/`, as well as `freedos/build.py`.

## The simulator

`sim/nsim` runs the real `qemu.tns` on your computer. It imitates the ARM processor, the screen, keys, touchpad, timers, files and the calculator's system calls that QEMU uses. It stops
if the program touches memory that is not its own, and checks at the end that everything was restored.

```sh
mkdir -p test/ndless
cp freedos.qcow2.tns test/ndless/
printf '%s\n' 'wait 12000' 'type dir~n' 'wait 3000' 'text' 'shot screen' 'quit' > script.txt
sim/run.sh test script.txt --shots=. --arg=/documents/ndless/freedos.qcow2.tns
python3 tests/ppm2png.py 2 screen.ppm screen.png
```

| Script line | Meaning |
|---|---|
| `wait MS` | Wait that many milliseconds of calculator time |
| `type TEXT` | Type; `~n` is enter |
| `key NAME`, `down NAME`, `up NAME` | Press a key, or hold and release it |
| `pad X Y TOUCH PRESS` | Touchpad position, and 0 or 1 for touching and pressing |
| `expect MS TEXT` | Wait until the text is on the screen, or fail |
| `text`, `shot NAME` | Print the text screen, or save a picture |
| `quit` | Leave through QEMU's menu |

| Option | Meaning |
|---|---|
| `--arg=FILE` | Open this image straight away |
| `--heap=MB` | Free memory of the calculator |
| `--mips=N` | Speed in million instructions per second. The default is 120. A real CX II behaved like 80 to 100 in one rough measurement |
| `--key-gaps=MS` | Report every time the keys were not read for longer than this |
| `--disk-free=BYTES` | Free storage |

## Source code

| Folder | Contents |
|---|---|
| `src/nspire/` | The calculator side |
| `src/qemu/` | QEMU 0.15.1 with this port's changes |
| `src/qemu-0.15.1-nspire.patch` | The same changes as a patch. Applied to the official QEMU 0.15.1 source with `patch -p1`, it gives exactly `src/qemu/` |
