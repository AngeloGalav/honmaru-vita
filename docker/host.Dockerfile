# The PC's side: the packer, the tests, and a 32-bit ARM Linux to run the game's code on the Vita's kind of processor.
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
      g++ cmake ninja-build make git ca-certificates python3 pkg-config \
      libzstd-dev libopus-dev zlib1g-dev ffmpeg \
      g++-arm-linux-gnueabihf qemu-user libglib2.0-dev \
 && dpkg --add-architecture armhf \
 && sed -i 's/^Types: deb$/Types: deb\nArchitectures: amd64/' /etc/apt/sources.list.d/ubuntu.sources \
 && printf 'Types: deb\nArchitectures: armhf\nURIs: http://ports.ubuntu.com/ubuntu-ports/\nSuites: noble noble-updates\nComponents: main universe\nSigned-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg\n' > /etc/apt/sources.list.d/armhf.sources \
 && apt-get update && apt-get install -y --no-install-recommends libzstd-dev:armhf libopus-dev:armhf zlib1g-dev:armhf \
 && rm -rf /var/lib/apt/lists/*
