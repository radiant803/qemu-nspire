#!/bin/bash
# safety.sh: every case must leave the calculator exactly as it was
cd "$(dirname "$0")/.."; T=build/safety; rm -rf "$T"; mkdir -p "$T"; export T
python3 -c "open('$T/hd.img','wb').write(open('tests/guest/out/ui.img','rb').read()+bytes(29*1048576))"
one() { # name expected-pattern script extra...
  n="$1"; want="$2"; s="$3"; shift 3; R="$T/$n"; mkdir -p "$R/ndless" "$R/shots"
  cp tests/guest/out/ui.img "$R/ndless/ui.img.tns"; head -c 100 /dev/zero > "$R/ndless/tiny.img.tns"
  case $n in hdfull*) cp $T/hd.img "$R/ndless/hd.img.tns";; esac
  echo '-m 8 -bogus' > "$R/ndless/bad.qemu.tns"; echo '-m 500' > "$R/ndless/big.qemu.tns"; echo '-m 8 -fda "ui.img' > "$R/ndless/quote.qemu.tns"
  echo '-m 4 -fda nothere.img' > "$R/ndless/missing.qemu.tns"; echo '-m 8 -snapshot -fda ui.img -boot a' > "$R/ndless/snap.qemu.tns"
  sim/run.sh "$R" "$s" --shots="$R/shots" --max-ms=60000 "$@" > "$R/log" 2>&1
  c=ok; grep -q "RESULT: clean" "$R/log" || c=BAD; grep -Eq "$want" "$R/log" || c="BAD(no '$want')"; echo "$c $n"; }
export -f one
printf 'wait 2500\nshot msg\nkey enter\nwait 2000\nkey enter\n' > $T/msg.s
S=tests/scripts; I=--arg=/documents/ndless/ui.img.tns; A=--arg=/documents/ndless
{ cat <<X
one hang 'hanging now' $S/hang.txt $I
one panic 'program returned 3' $S/panic.txt $I
one snapshot 'disk write ok' $S/disk.txt $A/snap.qemu.tns
one diskfull 'disk write FAILED' $S/disk.txt $I --disk-free=0
one hdfull 'UI TEST ready' $S/full.txt $A/hd.img.tns --disk-free=0
one hdfull_retry_reset 'UI TEST ready' $S/full2.txt $A/hd.img.tns --disk-free=0
one nopad 'disk write ok' $S/disk.txt $I --no-pad
one cxii_t 'disk write ok' $S/disk.txt $I --osid=45
one cxii_cas 'disk write ok' $S/disk.txt $I --osid=46
one os64 'disk write ok' $S/disk.txt $I --osid=47
one os53 'disk write ok' $S/disk.txt $I --osid=39
one frag 'disk write ok' $S/disk.txt $I --frag=6
one badopt 'invalid option' $T/msg.s $A/bad.qemu.tns
one toomuch 'asks for 500' $T/msg.s $A/big.qemu.tns
one quote 'quote is not closed' $T/msg.s $A/quote.qemu.tns
one missing 'QEMU reported' $T/msg.s $A/missing.qemu.tns
one tiny 'too small' $T/msg.s $A/tiny.img.tns
one nofile 'Cannot open' $T/msg.s $A/none.img.tns
one lowstack 'stack is available' $T/msg.s $I --stack-used=90000
X
for h in 3 5 7 9 10 11; do echo "one heap$h 'Not enough free memory' $T/msg.s $I --heap=$h"; done
for h in 12 16 20; do echo "one heap$h 'disk write ok' $S/disk.txt $I --heap=$h"; done; } | tr '\n' '\0' | xargs -0 -n1 -P6 bash -c
grep -q 'disk write ok' $T/snapshot/log && cmp -s $T/snapshot/ndless/ui.img.tns tests/guest/out/ui.img && echo "ok snapshot left the image untouched" || echo "BAD snapshot changed the image"
