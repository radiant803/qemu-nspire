#!/bin/bash
cd "$(dirname "$0")" || exit 1
# the SDK's include folder is next to the folder nspire-gcc is really in
G="$(command -v nspire-gcc)" || { echo "nspire-gcc (Ndless SDK) is not on the PATH"; exit 1; }
I="$(python3 -c 'import os,sys; print(os.path.join(os.path.dirname(os.path.dirname(os.path.realpath(sys.argv[1]))), "include"))' "$G")"
clang -idirafter "$I" -O3 -march=native -fwrapv -fno-strict-aliasing -Wall -Wno-unused-function -Wno-parentheses -Wno-dangling-else -Wno-unused-variable -Wno-empty-body -o nsim nsim.c -lz
