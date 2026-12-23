#!/bin/sh
# What a frame of a fight costs a Vita's processor, in instructions of its own kind, by function: the ARM build under qemu, counted (not
# timed: no waits for memory). In docker/host.sh; needs build/qemu (tools/arm/qemu.sh, once) and build/card.
#   tools/arm_cost.sh [lines, default 60]       FROM (1100), N (20), ARGS (--meshes): the frames, and play's options
#   KEEP=<folder> leaves the counts there, by address.
set -eu
FROM=${FROM:-1100} N=${N:-20} ARGS=${ARGS:---meshes} P=build/armv/play T=${KEEP:-$(mktemp -d)}
mkdir -p $T
gcc -O2 -shared -fPIC -Ibuild/qemu -Ibuild/qemu/stub tools/arm/count.c -o $T/count.so
cmake -S . -B build/armv -G Ninja -DCMAKE_BUILD_TYPE=Release ${HONMARU:+-DHONMARU=$HONMARU} -DCMAKE_TOOLCHAIN_FILE=/work/docker/arm.toolchain.cmake >$T/log 2>&1 || { cat $T/log; exit 1; }
cmake --build build/armv --target play >$T/log 2>&1 || { tail -30 $T/log; exit 1; }
for f in $FROM $((FROM + N)); do
    build/qemu/qemu-arm -plugin $T/count.so,out=$T/$f $P build/card/honmaru/tekken4.pak --frames $f --pad "${PAD:-230:cross,560:cross,760:start}" --saves $T/s$f $ARGS --quiet >/dev/null 2>$T/err$f &
done
wait
[ -s $T/$((FROM + N)) ] || { tail -5 $T/err*; exit 1; }
python3 -I tools/arm/count.py $P $T/$FROM $T/$((FROM + N)) "$N" "${1:-60}"
