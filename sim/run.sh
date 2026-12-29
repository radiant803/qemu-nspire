#!/bin/bash
# run.sh ROOTDIR SCRIPT [nsim options] -- runs the built qemu.tns in the simulator
H="$(cd "$(dirname "$0")/.." && pwd)"; R="$1"; X="$2"; shift 2
mkdir -p "$R/ndless"; cp "$H/dist/qemu.tns" "$R/ndless/qemu.tns"
exec "$H/sim/nsim" --elf="$H/build/qemu.elf" --root="$R" --script="$X" "$@" "$R/ndless/qemu.tns"
