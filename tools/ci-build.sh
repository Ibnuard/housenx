#!/usr/bin/env bash
set -euo pipefail
version="${1:?provide a release version}"
image=devkitpro/devkita64@sha256:1fc388c3a0d34bd2045a6dadcb1020e069d5f876a187fd705de14b4440c00282
runner=(docker run --rm --network none --user "$(id -u):$(id -g)" --workdir /src)
case "${2:-build}" in
    build)
        "${runner[@]}" --volume "$PWD:/src" "$image" \
            bash -ec 'python3 tools/build.py nx --public --version "$1"
                      python3 tools/forwarder.py stage "$1"' _ "$version"
        python3 tools/verify_release.py "$version"
        ;;
    package)
        # Keep keys out of container configuration, arguments, logs and the workspace.
        set +x
        : "${HACBREW_HEADER_KEY:?missing forwarder secret}"
        : "${HACBREW_KEY_AREA_APPLICATION_00:?missing forwarder secret}"
        header=$HACBREW_HEADER_KEY
        area=$HACBREW_KEY_AREA_APPLICATION_00
        unset HACBREW_HEADER_KEY HACBREW_KEY_AREA_APPLICATION_00
        mkdir -p build/nsp
        printf '%s\n%s\n' "$header" "$area" | \
            "${runner[@]}" -i --read-only --cap-drop ALL --security-opt no-new-privileges \
            --tmpfs /tmp:rw,noexec,nosuid,size=32m,mode=1777 \
            --volume "$PWD:/src:ro" --volume "$PWD/build/nsp:/out" "$image" \
            python3 -B tools/forwarder.py package "$version" --out /out
        unset header area
        cp build/nsp/HouseNX-Forwarder.nsp dist/public/
        (cd dist/public && sha256sum HouseNX.nro HouseNX-Launcher.zip HouseNX-Forwarder.nsp > SHA256SUMS)
        python3 tools/verify_release.py "$version" --with-forwarder
        ;;
    *) echo "Unknown CI stage" >&2; exit 2 ;;
esac
(cd dist/public && sha256sum -c SHA256SUMS)
