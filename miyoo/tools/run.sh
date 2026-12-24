#!/bin/bash
# run.sh <kind> <data.o2r> <folder> <frames>   Plays without a screen on the PC and stores pictures in <folder>/dump.
# LEVEL=n starts that level from the map, SCRIPT="frame:key:duration,..." presses buttons, EVERY=n stores each n-th picture.
# The game sees two processor cores like on the Miyoo, otherwise a loader that waits for itself stays unnoticed.
# The clock is simulated, so two runs with the same data give the same pictures.
[ $# -ge 4 ] || { sed -n 2,5p "$0"; exit 1; }
W=$(cd "$(dirname "$0")/.." && pwd)/work; O=$(realpath "$2"); mkdir -p "$3/dump"; cd "$3" || exit 1; rm -f dump/*
cp "$W/build-$1/Starship" .; ln -sf "$W/build-$1/starship.o2r" .; ln -sf "$O" sf64.o2r; ln -sf "$W/../../config.yml" .
if [ -n "$LEVEL" ]; then
    export SOFT_LEVEL=$LEVEL SOFT_INVINCIBLE=1; f=300
    while [ $f -lt 1500 ]; do SCRIPT="$SCRIPT,$f:57:6,$((f + 45)):45:6"; f=$((f + 130)); done
    f=2000; while [ $f -lt "$4" ]; do SCRIPT="$SCRIPT,$f:45:4,$((f + 17)):$((30 + f % 3)):12"; f=$((f + 40)); done
fi
TWO=$W/two-cores.so
[ -f "$TWO" ] || { echo 'extern "C" unsigned _ZNSt6thread20hardware_concurrencyEv() { return 2; }' |
    g++ -shared -fPIC -x c++ - -o "$TWO.$$" && mv "$TWO.$$" "$TWO"; } || exit 1
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:verify_asan_link_order=0} SHIP_HOME=$PWD SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
LD_PRELOAD=$TWO SOFT_UNTHROTTLED=1 SOFT_STATS=600 SOFT_MAXFRAMES=$4 SOFT_DUMP=dump:${EVERY:-200} SOFT_SCRIPT="${SCRIPT#,}" \
    timeout -k 2 "${T:-55}" ./Starship > out.log 2> err.log
r=$?
echo "$(basename "$3"): exit code $r, $(ls dump | wc -l) pictures; $(grep -m3 -i 'runtime error\|AddressSan\|Signal' err.log out.log | cut -c1-200)"
exit $r
