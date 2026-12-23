#!/bin/sh
# What a frame of a fight costs, in instructions (x86's, without vector units wider than the Vita's), by function with all it calls.
#   tools/cost.sh [frames, default 20] [lines, default 70]      in docker/host.sh; needs build/prof and build/data/tekken4.pak
# A Vita's core does some 400 million a second at best.
set -eu
N=${1:-20}; FROM=${FROM:-1500}
cd build && valgrind --tool=callgrind --instr-atstart=no --collect-atstart=no --toggle-collect='measured_frame*' --callgrind-out-file=cost.out \
  prof/play data/tekken4.pak --frames $((FROM + N)) --measure "$FROM" --pad "${PAD:-230:cross,560:cross,760:start}" --saves /tmp/cost ${PAINT:---no-paint} --quiet >/dev/null 2>cost.err || { tail cost.err; exit 1; }
callgrind_annotate --inclusive=yes --threshold=99.9 cost.out | sed 's/std::span<unsigned char, 18446744073709551615ul>/ram/g; s/unsigned int/u32/g; s/unsigned long/u64/g; s/t4r:://g; s/\[.*play\]//; s/???://' | awk -v n="$N" '/^ *[0-9,]+ \(/ { v = $1; gsub(",", "", v); $1 = ""; printf "%8.2f M %s\n", v / n / 1e6, substr($0, 1, 150) }' | head -n "${2:-70}"
