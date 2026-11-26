#!/bin/sh
set -eu
: "${TE32K_RESEARCH:?Set TE32K_RESEARCH to the external research directory}"
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker run --rm --pull never --platform linux/amd64 --network none \
 -v "$PWD:/src" -v "$TE32K_RESEARCH:/research" -e BENCH_FOCUS="${BENCH_FOCUS:-OFF}" "$image" sh -ec '
 cmake -S /src/tests/te32k -B /research/build -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake -DTE32K_EXTERNAL=/research -DBENCH_FOCUS=$BENCH_FOCUS
 cmake --build /research/build -j4
 cmake -S /src/src -B /src/work/te32k/core -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake -DCLARICE_TE32K_BENCH=ON -DBENCH_FOCUS=$BENCH_FOCUS
 cmake --build /src/work/te32k/core -j4
 '
