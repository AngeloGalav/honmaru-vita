#!/bin/sh
# Runs a command with what builds for Windows, and Wine: the repository at /work, the player's disc read-only at /game.
#   docker/windows.sh sh packer/windows/build.sh        build/windows/honmaru-data.exe
# Env: T4R_DISC (the disc's image, default the first in ./game)
set -eu
IMAGE=honmaru-vita-windows:local BASE=tekken4-windows:local
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(dirname "$HERE")
[ $# -gt 0 ] || { sed -n '2,4p' "$0"; exit 2; }
DISC=${T4R_DISC:-$(ls "$ROOT"/game/*.iso 2>/dev/null | head -n1)}
GAME=""; [ -z "$DISC" ] || GAME=$(cd "$(dirname "$DISC")" && pwd)
have() { docker image inspect "$1" >/dev/null 2>&1; }
have $BASE || docker build -t $BASE -f "$ROOT/honmaru/docker/windows.Dockerfile" "$ROOT/honmaru/docker" >&2
have $IMAGE || docker build -t $IMAGE -f "$HERE/windows.Dockerfile" "$HERE" >&2
exec docker run --rm --user "$(id -u):$(id -g)" ${GAME:+-v "$GAME":/game:ro} -v "$ROOT":/work -w /work $IMAGE "$@"
