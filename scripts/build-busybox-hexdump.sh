#!/bin/sh
# Build the optional hexdump CLX without changing the managed command set.
set -eu
cd "$(dirname "$0")/.."
python3 scripts/prepare-busybox-source.py
python3 scripts/prepare-busybox-hexdump.py
python3 scripts/prepare-userland-getopt.py work/busybox-hexdump/getopt.c
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker run --rm --pull never --platform linux/amd64 --network none \
    -v "$PWD:/src" -w /src/work/busybox-hexdump "$image" sh -ec '
cc=m68k-apple-macos-gcc
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections
    -Wall -Wextra -Wno-unused-parameter -Werror=implicit-function-declaration
    -DCLARICE_NO_TEMP_FILES -I/src/src/ports/busybox-hexdump
    -I/src/src/ports/busybox-tools -I/src/src/ports/include -I/src/src"
for source in hexdump.c dump.c /src/work/busybox/busybox-1.37.0/libbb/skip_whitespace.c \
    /src/src/ports/busybox-hexdump/entry.c /src/src/ports/busybox-tools/platform.c \
    /src/src/ports/runtime.c; do
    $cc $flags -c "$source" -o "$(basename "$source" .c).o"
done
$cc $flags -I/src/src/vendor/newlib-getopt -I/src/src/ports/terminal \
    -include /src/src/ports/terminal/ncurses-compat.h -c getopt.c -o getopt.o
$cc $flags -I/src/src/ports/terminal -c /src/src/ports/terminal/platform.c -o env-platform.o
$cc -m68000 -nostdlib -r -Wl,-d,--gc-sections,-u,clarice_main \
    hexdump.o dump.o skip_whitespace.o entry.o platform.o runtime.o \
    getopt.o env-platform.o -lgcc -o linked.o
'
python3 scripts/pack-command.py work/busybox-hexdump/linked.o.gdb \
    work/busybox-hexdump/hexdump.clx --runtime 1.9
