#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p work/sha-bounded
python3 tests/sha-bounded/generate-vectors.py
docker run --rm --pull never --platform linux/amd64 --network none -v "$PWD:/src" ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c sh -ec '
m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections -I/src/work/sha-bounded -c /src/tests/sha-bounded/vectors.c -o /src/work/sha-bounded/vectors.o
m68k-apple-macos-ld -r --gc-sections -u clarice_main /src/work/sha-bounded/vectors.o $(m68k-apple-macos-gcc -print-libgcc-file-name) -o /src/work/sha-bounded/vectors-linked.o
'
python3 scripts/pack-command.py work/sha-bounded/vectors-linked.o work/sha-bounded/vectors --runtime 1.9
