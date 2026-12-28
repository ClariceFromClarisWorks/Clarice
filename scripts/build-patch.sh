#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
mkdir -p "$root/work/build" "$root/work/patch"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections -I/src/src/ports/include -Werror=implicit-function-declaration"
m68k-apple-macos-gcc $flags -c src/ports/runtime.c -o work/patch/runtime.o
m68k-apple-macos-gcc $flags -c src/ports/netbsd-patch/patch.c -o work/patch/patch.o
m68k-apple-macos-ld -r -d --gc-sections -u clarice_main work/patch/patch.o work/patch/runtime.o \
    "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o work/patch/patch.elf
'
python3 "$root/scripts/pack-command.py" "$root/work/patch/patch.elf" "$root/work/build/patch.clx" --runtime 1.10
