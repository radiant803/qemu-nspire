#!/bin/bash
# sweep.sh: the whole UI script at memory sizes around the minimum
cd "$(dirname "$0")/.."
s() { W=build/sweep/$1; mkdir -p $W/ndless $W/shots; cp tests/guest/out/ui.img $W/ndless/ui.img.tns
  sim/run.sh $W tests/scripts/ui.txt --shots=$W/shots --heap=$1 --arg=/documents/ndless/ui.img.tns > $W/log 2>&1
  echo "heap $1: $(grep -E 'RESULT|STOP|fatal' $W/log | sort -u | tr '\n' ' ') $(grep -o -- '-m [0-9]*' $W/log | head -1)"; }
export -f s; printf '%s\n' 9.5 10 10.5 11 11.5 12 13 14 | xargs -n1 -P6 bash -c 's $0'
