#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
mkdir -p "$root/work/build" "$root/work/formatters"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
cc=m68k-apple-macos-gcc
flags="-std=gnu99 -Isrc/vendor/sbase -Isrc/vendor/openbsd-regex -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections -I/src/src/ports/include -Werror=implicit-function-declaration"
w=work/formatters
m68k-apple-macos-gcc $flags -c src/ports/runtime.c -o "$w/runtime.o"
objects=""
for f in regcomp regexec regerror regfree; do
    $cc $flags -Dlint -D_POSIX2_RE_DUP_MAX=255 "-DDEF_WEAK(x)=" -include src/ports/compat.h -c src/vendor/openbsd-regex/$f.c -o "$w/$f.o"
    objects="$objects $w/$f.o"
done
$cc $flags -include src/ports/compat.h -c src/vendor/sbase/libutil/reallocarray.c -o "$w/reallocarray.o"
$cc $flags -Isrc/ports/terminal -c src/ports/terminal/platform.c -o "$w/env-platform.o"
(cd "$w"; m68k-apple-macos-ar x "$(m68k-apple-macos-gcc -print-file-name=libc.a)" libc_a-strlcpy.o libc_a-stpcpy.o libc_a-strspn.o)
objects="$objects $w/reallocarray.o $w/env-platform.o $w/libc_a-strlcpy.o $w/libc_a-stpcpy.o $w/libc_a-strspn.o"
for cmd in fold expand unexpand nl rev; do
    m68k-apple-macos-gcc $flags -c "src/ports/formatters/$cmd.c" -o "$w/$cmd.o"
    case "$cmd" in *nl) extra="$objects" ;; *) extra="" ;; esac
    m68k-apple-macos-ld -r -d --gc-sections -u clarice_main "$w/$cmd.o" "$w/runtime.o" $extra \
        "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o "$w/$cmd.elf"
done
'
for cmd in fold expand unexpand nl rev; do
    python3 "$root/scripts/pack-command.py" "$root/work/formatters/$cmd.elf" \
        "$root/work/build/$cmd.clx" --runtime 1.10
done
