#!/bin/sh
# Builds build/vita/vita/honmaru.vpk with the console's toolchain (docker/vita.sh). HONMARU=<checkout> builds against that core.
set -eu
cd "$(dirname "$0")/.."
GL=build/deps/vitagl REV=c2b3b8ab9cf7a3b2a12671fffc09dcb7cd68c56c
# Each depth buffer is kept with its picture (STORE_DEPTH_STENCIL): a target is come back to.
# SAFE_DRAW: each attribute is a stream of its own. Without it the models' triangles were drawn out across the screen on a console, as
# kh1-vita had seen with the same library (its docs/VITAGL-MIGRATION.md, 0.0.40 and 0.0.41).
FLAGS="NO_DEBUG=1 NO_SPLASHSCREEN=1 STORE_DEPTH_STENCIL=1 SAFE_DRAW=1"
if [ "$(cat $GL/stamp 2>/dev/null || true)" != "$REV $FLAGS" ]; then
    [ -d $GL/.git ] || git clone -q https://github.com/Rinnegatamante/vitaGL.git $GL
    git -C $GL checkout -q $REV
    docker/vita.sh make -C $GL clean >/dev/null 2>&1 # it does not see that the flags are others
    docker/vita.sh make -C $GL -j"$(nproc)" $FLAGS >build/vitagl.log 2>&1 || { tail -30 build/vitagl.log; exit 1; }
    echo "$REV $FLAGS" >$GL/stamp
fi
build() {
    docker/vita.sh sh -c "cmake -S . -B build/vita -DCMAKE_TOOLCHAIN_FILE=\$VITASDK/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release -DHONMARU_PAD=$1 -DHONMARU=$([ -n "${HONMARU:-}" ] && echo /honmaru || echo /work/honmaru) >build/vita-cmake.log || { cat build/vita-cmake.log; exit 1; }
    cmake --build build/vita -j$(nproc)" 2>&1
}
if ! build OFF >build/vita.log; then
    grep -q "Cannot allocate .* for SCE data" build/vita.log || { cat build/vita.log; exit 1; }
    build ON >build/vita.log || { cat build/vita.log; exit 1; }
fi
tail -1 build/vita.log
