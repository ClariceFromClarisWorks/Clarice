#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
mkdir -p "$root/work/build" "$root/work/bytes"
python3 "$root/scripts/prepare-userland-getopt.py" "$root/work/bytes/getopt.c"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
cc=m68k-apple-macos-gcc
w=work/bytes
flags="-std=gnu99 -m68000 -Os -ffunction-sections -fdata-sections -Isrc/ports/bytes -Isrc/ports/include -Isrc/vendor/newlib-getopt -Isrc/vendor/sbase -Werror=implicit-function-declaration"
$cc $flags -DCLARICE_BYTE_OUTPUT -c src/ports/runtime.c -o "$w/runtime.o"
$cc $flags -Isrc/ports/terminal -c src/ports/terminal/platform.c -o "$w/env.o"
$cc $flags -Isrc/ports/terminal -include src/ports/terminal/ncurses-compat.h -c "$w/getopt.c" -o "$w/getopt.o"
$cc $flags -include src/ports/compat.h -c src/vendor/sbase/libutil/strtonum.c -o "$w/number.o"
for name in vis foldit lib-vis unvis xxd; do
    $cc $flags -Dlint "-DDEF_WEAK(x)=" -include src/ports/compat.h -c "src/ports/bytes/$name.c" -o "$w/$name.o"
done
for cmd in vis unvis xxd; do
    case $cmd in
        vis) extra="$w/env.o $w/getopt.o $w/number.o $w/lib-vis.o $w/foldit.o" ;;
        unvis) extra="" ;;
        xxd) extra="$w/env.o $w/getopt.o" ;;
    esac
    m68k-apple-macos-ld -r -d --gc-sections -u clarice_main "$w/$cmd.o" "$w/runtime.o" $extra \
        "$($cc -print-libgcc-file-name)" -o "$w/$cmd.elf"
done
'
for cmd in vis unvis xxd; do
    python3 "$root/scripts/pack-command.py" "$root/work/bytes/$cmd.elf" \
        "$root/work/build/$cmd.clx" --runtime 1.10
done
