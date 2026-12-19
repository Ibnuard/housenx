#!/usr/bin/env bash
set -euo pipefail
version="${1:?provide a release version}"
image=devkitpro/devkita64@sha256:1fc388c3a0d34bd2045a6dadcb1020e069d5f876a187fd705de14b4440c00282
docker run --rm --network none --user "$(id -u):$(id -g)" \
    --volume "$PWD:/src" --workdir /src "$image" \
    python3 tools/build.py nx --public --version "$version"
python3 tools/verify_release.py "$version"
(cd dist/public && sha256sum -c SHA256SUMS)
