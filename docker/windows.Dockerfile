# What makes the Windows program that packs the disc (packer/windows): honmaru's own image for Windows, which has MinGW-w64 and Wine,
# and zstd (the version of host.Dockerfile, so that the data is the same to the byte), x264 and FFmpeg to be linked in, so that the player has one file to run. Built and run by docker/windows.sh.
FROM tekken4-windows:local

ARG ZSTD_VERSION=v1.5.5 X264_COMMIT=31e19f92f00c7003fa115047ce50978bc98c3a0d FFMPEG_VERSION=n7.1
RUN git clone -q --depth 1 --branch ${ZSTD_VERSION} https://github.com/facebook/zstd /tmp/zstd \
 && cmake -S /tmp/zstd/build/cmake -B /tmp/zstd/b -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=/opt/windows.cmake \
      -DCMAKE_INSTALL_PREFIX=/opt/packer -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_SHARED=OFF \
 && cmake --build /tmp/zstd/b && cmake --install /tmp/zstd/b && rm -rf /tmp/zstd
RUN git clone -q https://code.videolan.org/videolan/x264.git /tmp/x264 && cd /tmp/x264 && git checkout -q ${X264_COMMIT} \
 && CC=x86_64-w64-mingw32-gcc-posix ./configure --host=x86_64-w64-mingw32 --cross-prefix=x86_64-w64-mingw32- --prefix=/opt/packer --enable-static --disable-cli --disable-opencl --bit-depth=8 \
 && make -j"$(nproc)" && make install && rm -rf /tmp/x264
RUN git clone -q --depth 1 --branch ${FFMPEG_VERSION} https://git.ffmpeg.org/ffmpeg /tmp/ffmpeg && cd /tmp/ffmpeg \
 && PKG_CONFIG_LIBDIR=/opt/packer/lib/pkgconfig ./configure --prefix=/opt/packer --enable-cross-compile --cross-prefix=x86_64-w64-mingw32- --cc=x86_64-w64-mingw32-gcc-posix \
      --arch=x86_64 --target-os=mingw32 --pkg-config=pkg-config --pkg-config-flags=--static --enable-static --disable-shared \
      --disable-pthreads --enable-w32threads --enable-gpl --enable-libx264 --disable-doc --disable-programs --disable-autodetect --disable-network \
      --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --disable-everything \
      --enable-parser=mpegvideo --enable-decoder=mpeg2video --enable-encoder=libx264,aac --enable-muxer=mp4 --enable-protocol=file \
 && make -j"$(nproc)" && make install && rm -rf /tmp/ffmpeg
