#!/bin/bash
# builds out/cputest.img (1.44 MB floppy) using clang only
set -e
cd "$(dirname "$0")"; L=/opt/homebrew/opt/llvm/bin; mkdir -p out
python3 gen.py; mv kernel.c out/
$L/clang -target i386-unknown-none-elf -march=i686 -ffreestanding -fno-pic -fno-stack-protector -fno-omit-frame-pointer \
  -mno-sse -mno-mmx -O1 -fno-strict-aliasing -fno-builtin -w -c out/kernel.c -o out/kernel.o
python3 link.py out/kernel.o out/kernel.bin 0x10000
N=$(( ($(stat -f %z out/kernel.bin) + 511) / 512 ))
$L/clang -target i386-unknown-none-elf -c -Wa,-defsym,SECTORS=$N boot.S -o out/boot.o
python3 link.py out/boot.o out/boot.bin 0x7c00
python3 - "$N" <<'P'
b=open('out/boot.bin','rb').read(); k=open('out/kernel.bin','rb').read()
assert len(b)==512 and len(k)<0x80000-0x10000+0x10000
open('out/cputest.img','wb').write((b+k).ljust(1474560,b'\0'))
P
ls -l out/cputest.img
/opt/homebrew/opt/llvm/bin/clang -target i386-unknown-none-elf -c ui.S -o out/ui.o && python3 link.py out/ui.o out/ui.bin 0x7c00 && python3 -c "open('out/ui.img','wb').write(open('out/ui.bin','rb').read().ljust(1474560,b'\0'))"
