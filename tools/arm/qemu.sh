#!/bin/sh
# Builds the qemu that tools/arm_cost.sh counts with, into build/qemu (some minutes, once): the distribution's has no plugins. In a container
# of its own, as it installs what it needs there:
#   docker run --rm -v "$PWD/build/qemu":/q -v "$PWD/tools/arm":/arm:ro ubuntu:24.04 sh /arm/qemu.sh
set -e
apt-get update -qq >/dev/null; DEBIAN_FRONTEND=noninteractive apt-get install -y -qq build-essential ninja-build python3 python3-venv pkg-config libglib2.0-dev flex bison curl xz-utils >/dev/null
cd /q
[ -f q.tar.xz ] || curl -sSfL https://download.qemu.org/qemu-8.2.10.tar.xz -o q.tar.xz
[ -d qemu-8.2.10 ] || tar xf q.tar.xz
cd qemu-8.2.10 && mkdir -p b && cd b
../configure --target-list=arm-linux-user --enable-plugins --disable-docs --disable-tools --disable-system --disable-werror >conf.log 2>&1 || { tail -20 conf.log; exit 1; }
ninja -j 24 qemu-arm >make.log 2>&1 || { tail -20 make.log; exit 1; }
cp qemu-arm /q/; cp ../include/qemu/qemu-plugin.h /q/
# The plugin's header asks for glib's, and uses nothing of it that matters here.
mkdir -p /q/stub
cat >/q/stub/glib.h <<'EOF'
#include <stddef.h>
typedef struct GArray GArray; typedef struct GByteArray GByteArray;
EOF
