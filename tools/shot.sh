#!/bin/sh
# tools/shot.sh NAME : installs the current build in both emulators (in parallel) and saves screenshots/<platform>_NAME.png
cd "$(dirname "$0")/.."
one() { ../../tools/pebble-local install --emulator $1 >/dev/null 2>&1 || ../../tools/pebble-local install --emulator $1 2>&1 | tail -3
  sleep 3; ../../tools/pebble-local screenshot --no-open --emulator $1 screenshots/$1_$2.png 2>&1 | grep -i "error\|fail"; }
one emery "$1" & one gabbro "$1" & wait
