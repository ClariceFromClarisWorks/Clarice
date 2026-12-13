#!/bin/sh
# Optional read-only resource inspector; not part of the standard inventory.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$root/work/rsrc"
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
flags="-m68000 -Os -ffunction-sections -fdata-sections -Wall -Wextra -Wno-multichar -Wno-unused-function -Werror=implicit-function-declaration"
m68k-apple-macos-gcc $flags -c src/commands/rsrc.c -o work/rsrc/rsrc.o
m68k-apple-macos-ld -r --gc-sections -u clarice_main work/rsrc/rsrc.o \
    "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o work/rsrc/linked.o
'
python3 "$root/scripts/pack-command.py" "$root/work/rsrc/linked.o" "$root/work/rsrc/rsrc.clx" --runtime 1.2
mkdir -p "$root/work/rsrc/package"
cp "$root/work/rsrc/rsrc.clx" "$root/work/rsrc/package/"
cp "$root/LICENSE" "$root/work/rsrc/package/COPYING"
