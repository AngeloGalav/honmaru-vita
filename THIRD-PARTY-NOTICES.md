# Third-party notices

What the build uses and does not keep in this repository: [VitaSDK](https://vitasdk.org) and its packages (newlib, zstd, Opus),
[vitaGL](https://github.com/Rinnegatamante/vitaGL) (LGPL-3.0), [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) (LGPL-3.0),
FFmpeg (the packer on Linux, run as a program). honmaru's own notices are in `honmaru/THIRD-PARTY-NOTICES.md`.

The ways of Angelo Galavotti's own Vita ports, sh2-vita and Jet2, were a reference; no code of others was copied from them.

**In `honmaru-data.exe`**, the packer for Windows, these are linked in, unchanged. Their sources are at the versions named in
`docker/windows.Dockerfile` (and in honmaru's for the compiler), which also builds them:

| What | Licence | Where |
| --- | --- | --- |
| FFmpeg n7.1 (libavformat, libavcodec, libavutil), built with `--enable-gpl` | GPL-2.0-or-later | <https://git.ffmpeg.org/ffmpeg> |
| x264, commit 31e19f92 | GPL-2.0-or-later | <https://code.videolan.org/videolan/x264> |
| Zstandard 1.5.5, (c) Meta Platforms, Inc. and affiliates | BSD-3-Clause | <https://github.com/facebook/zstd> |
| zlib, (c) Jean-loup Gailly and Mark Adler | zlib | <https://zlib.net> |
| GCC's runtime libraries | GPL-3.0 with the runtime exception | <https://gcc.gnu.org> |
| MinGW-w64's runtime and winpthreads | ZPL-2.1, MIT and BSD | <https://www.mingw-w64.org> |
