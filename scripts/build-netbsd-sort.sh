#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
if [ "${1:-}" != --inside ] && [ "${1:-}" != --host ]; then
 docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c sh /src/scripts/build-netbsd-sort.sh --inside
 mkdir -p work/build
 python3 scripts/pack-command.py work/netbsd-sort/sort-link.o.gdb work/build/sort-netbsd.clx --runtime 1.9
 exit
fi
w=work/netbsd-sort
cc=m68k-apple-macos-gcc
flags='-m68000 -Os'
if [ "$1" = --host ]; then w=work/netbsd-sort-host; cc=cc; flags='-g -O1 -fsanitize=address,undefined'; fi
mkdir -p "$w" work/build/ports
python3 scripts/prepare-ports.py
flags="$flags -DDEFBUFSIZE=16384 -DMAXBUFSIZE=32768 -DDEFLLEN=1024 -DMAXNUM=2048 -std=gnu99 -ffunction-sections -fdata-sections -Isrc/ports/include"
objects=''
for f in src/vendor/netbsd-sort/*.c src/ports/netbsd-sort/native.c; do
 o="$w/$(basename "$f" .c).o"
 $cc $flags -Isrc/ports/netbsd-sort -Isrc/vendor/netbsd-sort -include src/ports/netbsd-sort/compat.h -c "$f" -o "$o"
 objects="$objects $o"
done
for f in src/vendor/sbase/libutil/ealloc.c src/vendor/sbase/libutil/reallocarray.c work/build/ports/eprintf.c; do
 o="$w/$(basename "$f" .c).o"
 $cc $flags -Isrc/vendor/sbase -include src/ports/compat.h -c "$f" -o "$o"
 objects="$objects $o"
done
$cc $flags -c src/ports/runtime.c -o "$w/runtime.o"
# Preserve the qualified adapter's lone '-' operand correction locally.
python3 scripts/prepare-userland-getopt.py "$w/getopt.c"
getopt_compat=src/ports/compat.h
if [ "$1" = --inside ]; then
 getopt_compat=src/ports/terminal/ncurses-compat.h
 $cc $flags -Isrc/ports/terminal -c src/ports/terminal/platform.c -o "$w/env-platform.o"
 objects="$objects $w/env-platform.o"
fi
$cc $flags -Isrc/vendor/newlib-getopt -Isrc/ports/terminal -include "$getopt_compat" -c "$w/getopt.c" -o "$w/getopt.o"
if [ "$1" = --host ]; then
 $cc $flags tests/ports/host.c $objects "$w/runtime.o" "$w/getopt.o" -o "$w/sort"
else
 $cc -m68000 -nostdlib -r -Wl,-d,--gc-sections,-u,clarice_main $objects "$w/runtime.o" "$w/getopt.o" -lgcc -o "$w/sort-link.o"
fi
