#!/bin/sh
# Everything the Vita needs of your disc, in one folder:
#   ./pack.sh "/path/to/Tekken 4 (SLUS-20328).iso"
# Then copy the folder build/card/honmaru to ux0:data/ on the console. It can be run again: what is there already is kept.
set -eu
cd "$(dirname "$0")"
[ -f "${1:-}" ] || { sed -n '2,4p' "$0"; exit 2; }
export T4R_DISC=$(realpath "$1")
DISC="/game/$(basename "$T4R_DISC")" OUT=build/card/honmaru WORK=build/films
mkdir -p $OUT/films
docker/host.sh sh -c "cmake -S . -B build/pack -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null && cmake --build build/pack --target honmaru-pack honmaru-films honmaru-waves honmaru-backdrop" >build/pack.log 2>&1 || { tail -20 build/pack.log; exit 1; }
if [ ! -s $OUT/tekken4.pak ]; then
    echo "the game's data..."
    docker/host.sh build/pack/honmaru-pack "$DISC" $OUT/tekken4.part
    docker/host.sh build/pack/honmaru-pack --check "$DISC" $OUT/tekken4.part
    mv $OUT/tekken4.part $OUT/tekken4.pak
fi
[ -s $OUT/waves.bin ] || docker/host.sh build/pack/honmaru-waves "$DISC" $OUT/waves.bin
[ -s $OUT/backdrop.bin ] && [ -s $OUT/title.bin ] && [ -s $OUT/title2.bin ] || docker/host.sh build/pack/honmaru-backdrop "$DISC" $OUT
echo "the films..."
[ -s $WORK/films.txt ] || docker/host.sh build/pack/honmaru-films "$DISC" $WORK
docker/host.sh env JOBS=$(($(nproc) / 4 + 1)) sh packer/films.sh $WORK $OUT/films
[ "$(ls $OUT/films/*.mp4 | wc -l)" = "$(wc -l <$WORK/films.txt)" ] || { echo "some films are missing" >&2; exit 1; }
rm -f $WORK/*.m2v $WORK/*.wav $WORK/films.txt
du -sh $OUT
echo "Copy $PWD/$OUT to ux0:data/ on the console (it becomes ux0:data/honmaru)."
