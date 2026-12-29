#!/bin/bash
# settle.sh OUT.png [MAX_S]: wait until the screen has stayed the same for 12 s
cd "$(dirname "$0")/../.."; n=0; p=; end=$((SECONDS+${2:-55}))
while [ $SECONDS -lt $end ] && [ $n -lt 4 ]; do sleep 3; python3 tests/win95/live.py shot "$1"; h=$(md5 -q "$1"); [ "$h" = "$p" ] && n=$((n+1)) || n=0; p=$h; done; echo "steady=$n"
