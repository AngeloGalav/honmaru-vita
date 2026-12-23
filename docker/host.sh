#!/bin/sh
# Runs a command with the PC's tools: the repository at /work, the player's disc read-only at /game.
#   docker/host.sh build/host/honmaru-pack "/game/$(basename "$T4R_DISC")" build/data
# Env: T4R_DISC (the disc's image, default the first in ./game)
set -eu
IMAGE=${HOST_IMAGE:-honmaru-vita-host:local}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ $# -gt 0 ] || { sed -n '2,4p' "$0"; exit 2; }
docker image inspect "$IMAGE" >/dev/null 2>&1 || docker build -t "$IMAGE" -f "$ROOT/docker/host.Dockerfile" "$ROOT/docker" >&2
DISC=${T4R_DISC:-$(ls "$ROOT"/game/*.iso 2>/dev/null | head -n1)}
GAME=""; [ -z "$DISC" ] || GAME=$(cd "$(dirname "$DISC")" && pwd)
exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp ${GAME:+-v "$GAME":/game:ro} -v "$ROOT":/work -w /work "$IMAGE" "$@"
