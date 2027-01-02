#!/bin/sh
# Builds build/windows/honmaru-data.exe; run it in the image:  docker/windows.sh sh packer/windows/build.sh
set -eu
mkdir -p build/windows
python3 -I packer/windows/icon.py vita/sce_sys/icon0.png build/windows/icon.ico
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=/opt/windows.cmake >/dev/null
cmake --build build/windows --target honmaru-data
x86_64-w64-mingw32-strip build/windows/honmaru-data.exe
x86_64-w64-mingw32-objdump -p build/windows/honmaru-data.exe | grep "DLL Name"
