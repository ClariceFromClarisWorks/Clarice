#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
IMAGE=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
mkdir -p "$ROOT/work/install-ux"
python3 "$ROOT/scripts/release.py" installer-stamp
python3 "$ROOT/scripts/build-about.py"
docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" "$IMAGE" sh -ec '
cmake -S /src/src -B /src/work/install-ux/build \
    -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake \
    -DCLARICE_OFFLINE_INSTALLER=ON
cmake --build /src/work/install-ux/build -j2
'
python3 "$ROOT/scripts/finish-application.py" --installer
python3 "$ROOT/scripts/package-installer.py"
