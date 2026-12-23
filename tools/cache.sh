#!/bin/sh
# Where a fight's frames wait for the memory: reads and writes that miss the second level, by function and by line, with caches about a
# Cortex-A9's (a share of 1 MB of the Vita's 2). In docker/host.sh; needs build/prof/play and build/data/tekken4.pak. Some 40 seconds.
#   docker/host.sh sh tools/cache.sh      writes build/cache_fn.txt and build/cache_lines.txt
set -eu
cd build
valgrind --tool=callgrind --cache-sim=yes --I1=32768,4,32 --D1=32768,4,32 --LL=1048576,16,32 --instr-atstart=no --collect-atstart=no --toggle-collect='measured_frame*' \
  --callgrind-out-file=cache.out prof/play data/tekken4.pak --frames 1106 --measure 1100 --pad 230:cross,560:cross,760:start --saves /tmp/cache --meshes --quiet >/dev/null 2>cache.err || { tail -5 cache.err; exit 1; }
callgrind_annotate --inclusive=no --show=Ir,DLmr,DLmw,D1mr --sort=DLmr --threshold=95 --auto=no cache.out >cache_fn.txt
callgrind_annotate --inclusive=no --show=DLmr,D1mr,Ir --sort=DLmr --threshold=95 --auto=yes cache.out >cache_lines.txt
