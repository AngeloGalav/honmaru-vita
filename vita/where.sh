#!/bin/sh
# Names the addresses a log's last words give:  vita/where.sh honmaru.log   (the program must be the build that wrote it)
set -eu
cd "$(dirname "$0")/.."
sed -n 's/^ *[0-9.]*   \([0-9A-F]\{8\}\)$/\1/p' "$1" | docker run --rm -i -v "$PWD":/work -w /work vitasdk/vitasdk@sha256:acd15285e1ae473e925c6f83fa41e2de45eb8b9e8ba89be7df03e194c35c11d3 sh -c '
    while read -r a; do arm-vita-eabi-addr2line -Cfpe build/vita/vita/honmaru $(printf "0x%X" $((0x81000000 + 0x$a))); done'
