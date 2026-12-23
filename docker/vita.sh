#!/bin/sh
# Runs a command with the Vita's toolchain (VitaSDK, a fixed version): the repository is at /work, the host's user owns what it writes.
#   docker/vita.sh cmake --build build/vita
set -eu
IMAGE=${VITA_IMAGE:-vitasdk/vitasdk@sha256:acd15285e1ae473e925c6f83fa41e2de45eb8b9e8ba89be7df03e194c35c11d3}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ $# -gt 0 ] || { sed -n '2,3p' "$0"; exit 2; }
exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp ${HONMARU:+-v "$HONMARU":/honmaru:ro} -v "$ROOT":/work -w /work "$IMAGE" "$@"
