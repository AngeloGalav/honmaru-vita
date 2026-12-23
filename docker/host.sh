#!/bin/sh
# Runs a command with the PC's tools: the repository at /work, the player's disc read-only at /game.
#   docker/host.sh build/host/honmaru-pack "/game/$(basename "$T4R_DISC")" build/data/tekken4.pak
#   docker/host.sh --folder       keep the tools in build/host-root instead of an image, where Docker's own disk is short of room
# Env: T4R_DISC (the disc's image, default the first in ./game), HONMARU (another checkout of the core, at /honmaru: cmake -DHONMARU=/honmaru)
set -eu
IMAGE=${HOST_IMAGE:-honmaru-vita-host:local}
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(dirname "$HERE"); FOLDER=$ROOT/build/host-root
[ $# -gt 0 ] || { sed -n '2,5p' "$0"; exit 2; }
if [ "$1" = --folder ]; then
    mkdir -p "$FOLDER"
    exec docker run --rm -v "$FOLDER":/r -v "$HERE":/docker:ro ubuntu:24.04 sh -c 'cp -ax /bin /etc /lib* /root /sbin /usr /var /r/ && mkdir -p /r/tmp /r/dev && chmod 1777 /r/tmp &&
        cp /etc/resolv.conf /r/etc/ && cp /docker/host-packages.txt /docker/host-setup.sh /r/tmp/ && mknod -m 666 /r/dev/null c 1 3 && mknod -m 666 /r/dev/urandom c 1 9 &&
        chroot /r sh /tmp/host-setup.sh /tmp/host-packages.txt && touch /r/ready'
fi
DISC=${T4R_DISC:-$(ls "$ROOT"/game/*.iso 2>/dev/null | head -n1)}
CORE=${HONMARU:+-v "$HONMARU":/honmaru:ro}
GAME=""; [ -z "$DISC" ] || GAME=$(cd "$(dirname "$DISC")" && pwd)
if [ -e "$FOLDER/ready" ]; then
    exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$FOLDER/usr":/usr:ro -v "$FOLDER/etc":/etc ${GAME:+-v "$GAME":/game:ro} $CORE -v "$ROOT":/work -w /work ubuntu:24.04 "$@"
fi
docker image inspect "$IMAGE" >/dev/null 2>&1 || docker build -t "$IMAGE" -f "$HERE/host.Dockerfile" "$HERE" >&2
exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp ${GAME:+-v "$GAME":/game:ro} $CORE -v "$ROOT":/work -w /work "$IMAGE" "$@"
