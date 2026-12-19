#!/usr/bin/env bash
# Build the host packer before entering the step that can access packaging keys.
set -euo pipefail
revision=745b16ecfc9ce055743067d200572204cb2aac6c
expected=73e1d7473ec7a744f2b39425392bad6de64d725f8bbbe6671f7c5ed2d1eb6817
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir -p build/forwarder-tools
curl --fail --silent --show-error --retry 3 --proto '=https' \
    "https://codeload.github.com/rlaphoenix/hacBrewPack/tar.gz/$revision" \
    -o "$scratch/source.tar.gz"
echo "$expected  $scratch/source.tar.gz" | sha256sum --check
tar -xzf "$scratch/source.tar.gz" --no-same-owner -C "$scratch" --strip-components=1
cp "$scratch/config.mk.template" "$scratch/config.mk"
if ! make -C "$scratch" -j2 CC=gcc LDFLAGS='-static -lmbedtls -lmbedx509 -lmbedcrypto' >"$scratch/make.log" 2>&1; then
    tail -n 50 "$scratch/make.log"
    exit 1
fi
install -m 755 "$scratch/hacbrewpack" build/forwarder-tools/hacbrewpack
echo 'Built the pinned hacBrewPack for the isolated forwarder step.'
