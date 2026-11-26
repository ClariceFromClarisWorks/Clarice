#!/bin/sh
set -eu
build=$1
shift
docker run --rm --pull never --platform linux/amd64 --network none -v "$PWD:/src" ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c sh -ec '
 dest=/src/work/$1
 shift
 cmake -S /src/src -B "$dest" -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake "$@"
 cmake --build "$dest" -j4
 m68k-apple-macos-size "$dest/Clarice.code.bin.gdb"
' sh "$build" "$@"
