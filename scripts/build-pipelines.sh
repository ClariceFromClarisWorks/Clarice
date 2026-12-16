#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
COMMANDS=${CLARICE_BUILD_COMMANDS:-"wc head cut tr uniq tee tail sort basename dirname cmp cksum sleep printenv mktemp dd macroman split"}
export COMMANDS
IMAGE=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
python3 "$ROOT/scripts/prepare-pipelines.py"
python3 "$ROOT/scripts/prepare-utf.py"
docker run --rm -e COMMANDS --pull never --platform linux/amd64 --network none -v "$ROOT:/src" "$IMAGE" sh -ec '
cd /src
flags="-m68000 -Os -fno-common -ffunction-sections -fdata-sections -Isrc/ports/include -Isrc/vendor/sbase -Isrc/ports -include src/ports/compat.h"
objects=""
m68k-apple-macos-gcc -m68000 -Os -fno-common -ffunction-sections -fdata-sections -DCLARICE_DD_RUNTIME \
    -c src/ports/runtime.c -o work/build/pipelines/runtime.o
libgcc=$(m68k-apple-macos-gcc -print-libgcc-file-name)
for file in src/vendor/sbase/libutf/*.c src/vendor/sbase/libutil/ealloc.c work/build/ports/eprintf.c \
    src/vendor/sbase/libutil/fshut.c src/vendor/sbase/libutil/reallocarray.c \
    src/vendor/sbase/libutil/strtonum.c src/vendor/sbase/libutil/unescape.c \
    src/vendor/sbase/libutil/memmem.c src/vendor/sbase/libutil/linecmp.c \
    src/vendor/sbase/libutil/getlines.c src/vendor/sbase/libutil/concat.c \
    src/vendor/sbase/libutil/writeall.c src/ports/path-names.c src/ports/awk-runtime.c \
    src/ports/temp-name.c src/vendor/sbase/libutil/strlcpy.c src/vendor/sbase/libutil/strlcat.c; do
    name=$(basename "$file" .c)
    case "$name" in fgetrune | fputrune | isspacerune) file="work/build/utf/$name.c" ;; esac
    m68k-apple-macos-gcc $flags -c "$file" -o work/build/pipelines/$name.o
    objects="$objects work/build/pipelines/$name.o"
done
for name in $COMMANDS; do
    runtime=work/build/pipelines/runtime.o
    if [ "$name" = mktemp ]; then
        m68k-apple-macos-gcc -m68000 -Os -fno-common -ffunction-sections -fdata-sections \
            -DCLARICE_DD_RUNTIME -DCLARICE_MKTEMP_RUNTIME -c src/ports/runtime.c -o \
            work/build/pipelines/mktemp-runtime.o
        runtime=work/build/pipelines/mktemp-runtime.o
    fi
    if [ "$name" = uniq ] || [ "$name" = sleep ]; then
        runtime=work/build/pipelines/$name-runtime.o
        m68k-apple-macos-gcc -m68000 -Os -fno-common -ffunction-sections -fdata-sections \
            -DCLARICE_NO_TEMP_FILES -c src/ports/runtime.c -o "$runtime"
    fi
    source=work/build/pipelines/$name.c
    case "$name" in split | macroman) source=src/ports/$name.c ;; esac
    m68k-apple-macos-gcc $flags -Dmain=upstream_main -c "$source" -o \
        work/build/pipelines/$name.o
    m68k-apple-macos-ld -r --gc-sections -u clarice_main work/build/pipelines/$name.o $objects \
        "$runtime" "$libgcc" -o work/build/$name.o
done
'
for name in $COMMANDS; do
    runtime=1.0
    case "$name" in split | macroman) runtime=1.9 ;; esac
    if [ "$name" = dd ]; then runtime=1.5; fi
    python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/build/$name.o" "$ROOT/work/build/$name.clx" \
        --runtime "$runtime"
done
