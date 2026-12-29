#!/bin/bash
# media.sh: other image types, cache pressure, restart, soak
cd "$(dirname "$0")/.."; W=build/media; rm -rf $W; mkdir -p $W/ndless $W/iso; G=tests/guest/out; D=$W/ndless
python3 -c "
d=bytearray(open('$G/ui.img','rb').read()); d+=bytes(30*1024*1024-len(d)); open('$D/hd.img.tns','wb').write(d)"
cp $G/ui.img $W/iso/ui.img; hdiutil makehybrid -quiet -iso -joliet -eltorito-boot $W/iso/ui.img -no-emul-boot -boot-load-size 9 -o $W/cd.iso $W/iso 2>/dev/null || hdiutil makehybrid -quiet -iso -eltorito-boot $W/iso/ui.img -o $W/cd.iso $W/iso; mv $W/cd.iso $D/cd.iso.tns
cat > build/qimg.c <<'C'
#include <dlfcn.h>
#include <stdio.h>
int main(int c,char**v){void*h=dlopen("/Applications/UTM.app/Contents/Frameworks/qemu-img.framework/qemu-img",RTLD_NOW);if(!h){puts(dlerror());return 1;}int(*m)(int,char**)=dlsym(h,"main");if(!m)m=dlsym(h,"qemu_img_main");if(!m){puts("no main");return 1;}return m(c,v);}
C
clang -w -o build/qimg build/qimg.c -Wl,-rpath,/Applications/UTM.app/Contents/Frameworks
build/qimg convert -f raw -O qcow2 -o compat=0.10 $D/hd.img.tns $D/hd.qcow2.tns && build/qimg convert -f raw -O vmdk $D/hd.img.tns $D/hd.vmdk.tns && build/qimg convert -f raw -O vdi $D/hd.img.tns $D/hd.vdi.tns
cp $G/cputest.img $D/cpu.img.tns; echo '-m 8 -tb-size 1 -fda cpu.img -boot a -serial file:/documents/ndless/ser.tns' > $D/tb.qemu.tns
printf 'expect 20000 UI TEST ready\ntype typing works~n\nexpect 3000 typing works\nquit\n' > $W/cd.s
{ echo 'expect 20000 UI TEST ready'; for i in $(seq 12); do printf 'key doc\nwait 300\nkey r\nwait 100\nkey enter\nwait 300\nkey enter\nwait 400\nexpect 20000 UI TEST ready\n'; done; echo 'wait 3000'; echo 'type still alive~n'; echo 'expect 3000 still alive'; echo 'wait 3600000'; echo 'type one hour later~n'; echo 'expect 3000 one hour later'; echo quit; } > $W/soak.s
printf 'expect 200000 CPU TEST done\nquit\n' > $W/tb.s
r() { sim/run.sh $W $2 --arg=/documents/ndless/$3 > $W/$1.log 2>&1; echo "$1: $(grep -E 'found|FAIL|RESULT|STOP' $W/$1.log | tail -3 | tr '\n' ' ')"; }
cp dist/qemu.tns $D/; S=tests/scripts/disk.txt
r hdd $S hd.img.tns & r qcow2 $S hd.qcow2.tns & r vmdk $S hd.vmdk.tns & r vdi $S hd.vdi.tns & wait
r cd $W/cd.s cd.iso.tns & r smalltb $W/tb.s tb.qemu.tns & r soak $W/soak.s ../ndless/hd.img.tns & wait
cmp tests/cpu-reference.txt $D/ser.tns && echo "CPU test with a 1 MB code cache: identical"
build/qimg check $D/hd.qcow2.tns | tail -2
