#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
if [ "${1:-}" != --inside ]; then
    python3 scripts/prepare-busybox-source.py
    python3 scripts/prepare-busybox-tools.py
    docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" \
        ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c \
        sh /src/scripts/build-less.sh --inside
    mkdir -p work/build
    python3 scripts/pack-command.py work/less/less.o.gdb work/build/less.clx --runtime 1.12
    exit
fi
w=work/less
cc=m68k-apple-macos-gcc
flags='-m68000 -Os'

mkdir -p "$w"
u=work/busybox/busybox-1.37.0
flags="$flags -std=gnu99 -funsigned-char -ffunction-sections -fdata-sections -Isrc/ports/busybox-less -Isrc/ports/busybox-tools -Iwork/busybox-tools -Isrc/ports/include -Isrc/ports/terminal"
regexflags=''
if [ "$1" = --inside ]; then
    regexflags='-Isrc/vendor/openbsd-regex -Dregcomp=study_regcomp -Dregexec=study_regexec -Dregerror=study_regerror -Dregfree=study_regfree'
    flags="$regexflags $flags"
fi
objects=''
for f in src/vendor/busybox-less/less.c src/vendor/busybox-less/read_key.c \
    src/ports/busybox-less/native.c "$u/libbb/bb_strtonum.c" "$u/libbb/bb_cat.c" "$u/libbb/copyfd.c"; do
    o="$w/$(basename "$f" .c)-source.o"
    $cc $flags -include src/ports/busybox-less/extra.h -c "$f" -o "$o"
    objects="$objects $o"
done
for f in src/ports/busybox-tools/platform.c "$u/libbb/getopt32.c" "$u/libbb/llist.c" \
    "$u/libbb/skip_whitespace.c" "$u/libbb/compare_string_array.c" \
    "$u/libbb/process_escape_sequence.c" work/busybox-tools/full_read.c "$u/libbb/full_write.c" \
    "$u/libbb/get_line_from_file.c" "$u/libbb/xrealloc_vector.c"; do
    o="$w/$(basename "$f" .c).o"
    $cc $flags -c "$f" -o "$o"
    objects="$objects $o"
done
# Match the qualified pager's OpenBSD regular-expression engine on 68000.
if [ "$1" = --inside ]; then
    for f in regcomp regexec regerror regfree; do
        $cc $flags $regexflags -Dlint -D_POSIX2_RE_DUP_MAX=255 '-DDEF_WEAK(x)=' -include src/ports/compat.h -c src/vendor/openbsd-regex/$f.c -o "$w/$f.o"
        objects="$objects $w/$f.o"
    done
    $cc $flags -include src/ports/compat.h -c src/vendor/sbase/libutil/reallocarray.c -o "$w/reallocarray.o"
    $cc $flags -Isrc/ports/terminal -c src/ports/terminal/platform.c -o "$w/env-platform.o"
    (
        cd "$w"
        m68k-apple-macos-ar x "$(m68k-apple-macos-gcc -print-file-name=libc.a)" libc_a-strlcpy.o \
            libc_a-stpcpy.o libc_a-strspn.o
    )
    objects="$objects $w/reallocarray.o $w/env-platform.o $w/libc_a-strlcpy.o $w/libc_a-stpcpy.o $w/libc_a-strspn.o"
fi
$cc $flags $regexflags -c "$u/libbb/xregcomp.c" -o "$w/xregcomp.o"
python3 scripts/prepare-userland-getopt.py "$w/getopt.c"
getopt_compat=src/ports/compat.h
if [ "$1" = --inside ]; then getopt_compat=src/ports/terminal/ncurses-compat.h; fi
$cc $flags -Isrc/vendor/newlib-getopt -include "$getopt_compat" -c "$w/getopt.c" -o "$w/getopt.o"
$cc $flags -DCLARICE_NO_TEMP_FILES -Dclarice_main=less_runtime_main -c src/ports/runtime.c -o "$w/runtime.o"
objects="$objects $w/xregcomp.o $w/getopt.o $w/runtime.o"
$cc -m68000 -nostdlib -r -Wl,-d,--gc-sections,-u,clarice_main $objects -lgcc -o "$w/less.o"
