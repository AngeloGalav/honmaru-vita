#!/bin/sh
# Installs the PC's tools in the Ubuntu 24.04 it runs in: the image's (host.Dockerfile) or a folder's (host.sh --folder).
set -eu
export DEBIAN_FRONTEND=noninteractive
apt-get update
# shellcheck disable=SC2046
apt-get install -y --no-install-recommends $(cat "$1")
dpkg --add-architecture armhf
sed -i 's/^Types: deb$/Types: deb\nArchitectures: amd64/' /etc/apt/sources.list.d/ubuntu.sources
printf 'Types: deb\nArchitectures: armhf\nURIs: http://ports.ubuntu.com/ubuntu-ports/\nSuites: noble noble-updates\nComponents: main universe\nSigned-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg\n' > /etc/apt/sources.list.d/armhf.sources
apt-get update
apt-get install -y --no-install-recommends libzstd-dev:armhf libopus-dev:armhf zlib1g-dev:armhf
apt-get clean
rm -rf /var/lib/apt/lists/*
