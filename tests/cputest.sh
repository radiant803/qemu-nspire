#!/bin/bash
# cputest.sh: CPU test floppy in the simulator, compared with UTM's QEMU (tests/cpu-reference.txt)
cd "$(dirname "$0")/.."; W=build/cputest; mkdir -p $W/ndless; cp tests/guest/out/cputest.img $W/ndless/cputest.img.tns
printf -- '-m 8 -fda cputest.img -boot a -serial file:/documents/ndless/serial.txt.tns\n' > $W/ndless/cputest.qemu.tns
printf 'expect 100000 CPU TEST done\nquit\n' > $W/s.txt; rm -f $W/ndless/serial.txt.tns
sim/run.sh $W $W/s.txt --arg=/documents/ndless/cputest.qemu.tns --max-ms=120000 "$@" > $W/log.txt 2>&1; tail -4 $W/log.txt
diff tests/cpu-reference.txt $W/ndless/serial.txt.tns > $W/diff.txt && echo "CPU TEST: identical to reference ($(grep -c . tests/cpu-reference.txt) lines)" || { echo "CPU TEST: differences"; cat $W/diff.txt; exit 1; }
