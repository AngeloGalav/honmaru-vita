#!/bin/sh
# Builds build/vita/vita/honmaru.vpk with the console's toolchain (docker/vita.sh). HONMARU=<checkout> builds against that core.
set -eu
cd "$(dirname "$0")/.."
GL=build/deps/vitagl REV=c2b3b8ab9cf7a3b2a12671fffc09dcb7cd68c56c
# Each depth buffer is kept with its picture (STORE_DEPTH_STENCIL): a target is come back to.
# SAFE_DRAW: each attribute is a stream of its own. Without it the models' triangles were drawn out across the screen on a console, as
# kh1-vita had seen with the same library (its docs/VITAGL-MIGRATION.md, 0.0.40 and 0.0.41).
# The programs' own numbers go one after the other in a pool: each at 64 bytes, as Sony's own keeps them whole; a fragment's 8 bytes put the
# next one's matrices between places otherwise.
POOL=source/utils/gxm_utils.c
# Which passes read a target's depth from the memory and write it back is the renderer's to say (Screen::plan): both cost 2 MB for a whole picture.
SCENE=source/gxm.c
FLAGS="NO_DEBUG=1 NO_SPLASHSCREEN=1 STORE_DEPTH_STENCIL=1 SAFE_DRAW=1"
if [ "$(cat $GL/stamp 2>/dev/null || true)" != "$REV $FLAGS pool64 12MB depth1" ]; then
    [ -d $GL/.git ] || git clone -q https://github.com/Rinnegatamante/vitaGL.git $GL
    git -C $GL checkout -q $REV
    git -C $GL checkout -q -- $POOL $SCENE
    sed -i 's/^\tif (unif_idx + size >= UNIFORM_CIRCULAR_POOL_SIZE) {/\tsize = (size + 63) \& ~63u;\n&/' $GL/$POOL
    # Nobody looks whether the chip is done with what is written over there. 2 MB are some eight pictures of a fight, but Tekken Force has up to 3.1 MB in one:
    # white and torn models on the console (docs/HANDOFF.md, 2026-12-30). Room for one being written and two that the chip may still have.
    sed -i 's/^#define UNIFORM_CIRCULAR_POOL_SIZE .*/#define UNIFORM_CIRCULAR_POOL_SIZE (12 * 1024 * 1024)/' $GL/$POOL
    grep -q 'POOL_SIZE (12 \* 1024' $GL/$POOL || { echo "vitaGL's pool is not as expected" >&2; exit 1; }
    grep -q '~63u' $GL/$POOL || { echo "vitaGL's pool is not as expected" >&2; exit 1; }
    sed -i -e 's/^void scene_reset(void) {/unsigned vgl_depth_reads = 1, vgl_depth_keeps = 1;\nstatic void depth_modes(SceGxmDepthStencilSurface *s) {\n\tsceGxmDepthStencilSurfaceSetForceLoadMode(s, vgl_depth_reads ? SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_ENABLED : SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_DISABLED);\n\tsceGxmDepthStencilSurfaceSetForceStoreMode(s, vgl_depth_keeps ? SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED : SCE_GXM_DEPTH_STENCIL_FORCE_STORE_DISABLED);\n\tvglDepthStencilSurfaceSetBackgroundMask(s, GL_TRUE);\n}\n\n&/' \
        -e 's/^\t*int r = sceGxmBeginScene(gxm_context, 0, gxm_render_target,/\t\t\tdepth_modes(\&gxm_depth_stencil_surface);\n&/' \
        -e 's/^\t*int r = sceGxmBeginScene(gxm_context, 0, active_write_fb->target,/\t\t\tdepth_modes(active_write_fb->depthbuffer_ptr);\n&/' $GL/$SCENE
    [ "$(grep -c 'depth_modes(' $GL/$SCENE)" = 3 ] || { echo "vitaGL's scenes are not as expected" >&2; exit 1; }
    docker/vita.sh make -C $GL clean >/dev/null 2>&1 # it does not see that the flags are others
    docker/vita.sh make -C $GL -j"$(nproc)" $FLAGS >build/vitagl.log 2>&1 || { tail -30 build/vitagl.log; exit 1; }
    echo "$REV $FLAGS pool64 12MB depth1" >$GL/stamp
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
