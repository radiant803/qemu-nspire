#!/bin/bash
# ref.sh IMAGE OUT -- run a floppy image on UTM's QEMU, serial output to OUT
cd "$(dirname "$0")/.."; rm -f "$2"
perl -e 'alarm 50; exec @ARGV' build/utmqemu i386 -L /Applications/UTM.app/Contents/Resources/qemu -M pc -cpu pentium3 -m 16 \
  -display none -monitor none -net none -drive file="$1",format=raw,if=floppy -boot a -serial file:"$2" -device isa-debug-exit,iobase=0xf4,iosize=1
