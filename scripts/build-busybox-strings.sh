#!/bin/sh
# Build the BusyBox strings command.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
python3 "$root/scripts/prepare-busybox-source.py"
python3 "$root/scripts/prepare-busybox-tools.py"
python3 "$root/scripts/prepare-busybox-strings.py"
mkdir -p "$root/work/busybox-strings/objects"
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
work=work/busybox-strings
upstream=work/busybox/busybox-1.37.0
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter -Werror=implicit-function-declaration -I/src/src/ports/busybox-strings -I/src/src/ports/busybox-tools -I/src/work/busybox-tools -I/src/src/ports/include"
for source in "$work/strings.c" src/ports/busybox-strings/entry.c src/ports/busybox-tools/platform.c \
    "$upstream/libbb/getopt32.c" "$upstream/libbb/llist.c" src/ports/runtime.c; do
    m68k-apple-macos-gcc $flags -c "$source" -o "$work/objects/$(basename "$source" .c).o"
done
m68k-apple-macos-gcc $flags -I/src/src/vendor/newlib-getopt -I/src/src/ports/terminal -include \
    /src/src/ports/terminal/ncurses-compat.h -c "$work/getopt.c" -o "$work/objects/getopt.o"
m68k-apple-macos-gcc $flags -I/src/src/ports/terminal -c src/ports/terminal/platform.c -o \
    "$work/objects/env-platform.o"
m68k-apple-macos-gcc -m68000 -nostdlib -r -Wl,-d,--gc-sections,-u,clarice_main \
    "$work/objects/strings.o" "$work/objects/entry.o" "$work/objects/platform.o" \
    "$work/objects/getopt32.o" "$work/objects/llist.o" "$work/objects/runtime.o" \
    "$work/objects/getopt.o" "$work/objects/env-platform.o" -lgcc -o "$work/linked.o"
'
python3 "$root/scripts/pack-command.py" "$root/work/busybox-strings/linked.o.gdb" \
    "$root/work/busybox-strings/strings.clx" --runtime 1.9
