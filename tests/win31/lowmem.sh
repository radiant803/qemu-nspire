#!/bin/bash
# lowmem.sh IMAGE HEAP_MB... : start Windows with less and less free calculator memory
cd "$(dirname "$0")/../.."; I="$1"; shift; T=build/lowmem; rm -rf $T; mkdir -p $T; export T I
printf '%s\n' 'expect 60000 Start Windows' 'wait 300' 'type w' 'wait 25000' 'shot w' 'wait 15000' quit > $T/s
one() { h=$1; mkdir -p $T/$h/ndless; cp "$I" $T/$h/ndless/win31.qcow2.tns
sim/run.sh $T/$h $T/s --shots=$T/$h --heap=$h --arg=/documents/ndless/win31.qcow2.tns > $T/$h.log 2>&1
echo "heap $h: $(grep -oE 'free memory: [0-9]+' $T/$h.log)$(grep -oE ' -m [0-9]+ -tb-size [0-9]+' $T/$h.log | head -1) flushed $(grep -oE '[0-9]+ code cache' $T/$h.log | cut -d' ' -f1) | $(grep -iE 'RESULT|enough|too little|FAIL' $T/$h.log | tr '\n' ' ' | cut -c1-140)"; }
export -f one; printf '%s\n' "$@" | xargs -n1 -P4 bash -c 'one $0'
