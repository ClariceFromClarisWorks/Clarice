#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
image=$(sed -n 's/^IMAGE=//p' "$root/scripts/build.sh")
mkdir -p "$root/work/tar" "$root/work/build"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src/work/tar
cc=m68k-apple-macos-gcc
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections
    -I/src/src/ports/include -I/src/src/ports -Werror=implicit-function-declaration"
$cc $flags -DPORT_BEFORE_CLEANUP=tree_cleanup -c /src/src/ports/runtime.c -o runtime.o
$cc $flags -c /src/src/ports/tar/tar.c -o tar.o
m68k-apple-macos-ld -r -d --gc-sections -u clarice_main tar.o runtime.o \
    "$($cc -print-libgcc-file-name)" -o tar.elf
'
python3 "$root/scripts/pack-command.py" "$root/work/tar/tar.elf" \
    "$root/work/build/tar.clx" --runtime 1.10
