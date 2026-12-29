#!/bin/bash
# armtest.sh: nsim's ARM interpreter against UTM's ARM926 on random instructions
cd "$(dirname "$0")/.."; . ./env.sh; mkdir -p build/arm; cd build/arm; rm -f u.txt n.txt
python3 ../../tests/arm/gen.py > armtest.S
nspire-gcc -marm -O1 -w -c armtest.S 2>&1 | head -5; nspire-gcc -marm -O1 -w ../../tests/arm/main.c armtest.o -o arm.elf && genzehn --input arm.elf --output arm.tns --uses-lcd-blit true
printf '.arm\n.globl _start\n_start: ldr sp, =0x200000\n b main\n' > s.S
arm-none-eabi-gcc -mcpu=arm926ej-s -marm -O1 -w -DBARE -nostdlib -Wl,-Ttext=0x10000 -fuse-ld=bfd s.S ../../tests/arm/main.c armtest.S -lgcc -o bare.elf 2>&1 | grep -i error | head -3
../../sim/nsim --elf=arm.elf arm.tns > n.txt 2>&1; tail -2 n.txt; grep -o 'puts: .*' n.txt | sed 's/puts: //' > n1.txt
perl -e 'alarm 15; exec @ARGV' ../utmqemu arm -M versatilepb -cpu arm926 -m 64 -display none -monitor none -serial file:u.txt -kernel bare.elf -net none -no-reboot 2>&1 | tail -3
tr -d '\r' < u.txt > u1.txt; wc -l < u1.txt
if [ -s n1.txt ] && cmp n1.txt u1.txt; then echo "ARM TEST: nsim identical to UTM's arm926"; else echo "ARM TEST: differences"; diff n1.txt u1.txt | head -8; fi
