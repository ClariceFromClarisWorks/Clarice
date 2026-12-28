#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
python3 "$ROOT/scripts/prepare-busybox-source.py"
python3 "$ROOT/scripts/prepare-busybox-tools.py"
python3 "$ROOT/scripts/prepare-diff.py"
mkdir -p "$ROOT/work/busybox-tools/objects"
docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" \
    ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c sh -ec '
cd /src
w=work/busybox-tools
u=work/busybox/busybox-1.37.0
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections -I/src/src/ports/busybox-tools -I/src/work/busybox-tools -I/src/src/ports/include"
# The container pins the compiler and its system headers. Ask GCC for the
# actual include graph under the flags for each object, including forced includes.
toolchain=$(m68k-apple-macos-gcc --version)
compile() {
    srcfile="$1"
    objfile="$2"; shift 2
    dependencies=$(m68k-apple-macos-gcc $flags "$@" -MM -MT object "$srcfile")
    dependencies=$(printf "%s\n" "$dependencies" | sed -e "s/^object: //" -e "s/\\\\$//")
    # Inputs have whitespace-free paths inside /src. Hash each file separately
    # so missing files fail the build and dependency boundaries remain visible.
    hashes=$(sha256sum $dependencies ${entry_header:+"$entry_header"})
    key=$(printf "%s\n" "$toolchain" "$flags" "$@" "$hashes" | sha256sum | cut -d" " -f1)
    if [ -f "$objfile" ] && [ -f "$objfile.key" ] && [ "$(cat "$objfile.key")" = "$key" ]; then return; fi
    # Invalidate the old stamp before replacing the object.
    rm -f "$objfile.key"
    m68k-apple-macos-gcc $flags "$@" -c "$srcfile" -o "$objfile"
    echo "$key" >"$objfile.key"
}
for f in src/ports/busybox-tools/platform.c $u/libbb/getopt32.c $u/libbb/llist.c \
    $u/libbb/skip_whitespace.c $u/libbb/compare_string_array.c $u/libbb/process_escape_sequence.c \
    $w/full_read.c $u/libbb/full_write.c $u/libbb/get_line_from_file.c $u/libbb/xregcomp.c \
    $u/libbb/xrealloc_vector.c $u/libbb/bb_cat.c $u/libbb/copyfd.c $u/libbb/crc32.c \
    $u/libbb/single_argv.c $u/libbb/last_char_is.c $u/libbb/get_last_path_component.c \
    src/ports/path-names.c; do
    compile $f $w/objects/$(basename $f .c).o
done
mkdir -p work/build/ports
python3 scripts/prepare-ports.py
for f in work/build/ports/regcomp.c work/build/ports/regexec.c src/vendor/musl-regex/tre-mem.c \
    src/vendor/musl-regex/regerror.c src/ports/regex-wrapper.c src/vendor/sbase/libutil/strcasestr.c; do
    compile $f $w/objects/$(basename $f .c).o -Dhidden= -DCHARCLASS_NAME_MAX=14 -DRE_DUP_MAX=255 -I/src/src/vendor/musl-regex -include /src/src/ports/compat.h
done
compile src/ports/runtime.c $w/runtime.o
compile src/ports/runtime.c $w/diff-runtime.o -DCLARICE_DIFF
compile $u/libbb/isqrt.c $w/isqrt.o
rm -f $w/objects/libc_a-getopt.o $w/objects/runtime.o
# Use the same qualified lone-dash operand handling as sort and less.
python3 scripts/prepare-userland-getopt.py "$w/getopt.c"
compile "$w/getopt.c" "$w/objects/getopt.o" -I/src/src/vendor/newlib-getopt \
    -I/src/src/ports/terminal -include /src/src/ports/terminal/ncurses-compat.h
compile src/ports/terminal/platform.c $w/objects/env-platform.o -I/src/src/ports/terminal
(
    cd $w/objects
    m68k-apple-macos-ar x $(m68k-apple-macos-gcc -print-file-name=libc.a) libc_a-strspn.o \
        libc_a-strsep.o libc_a-strtok_r.o
)
for name in wc tr diff; do
    extra=""
    case "$name" in sed | grep) extra="-Dregexec=port_regexec" ;; esac
    compile $w/$name.c $w/$name.o $extra
    entry_header=src/help-output.h compile src/ports/busybox-tools/entry.c $w/entry-$name.o -DAPPLET=$name
    if [ "$name" = diff ]; then
        m68k-apple-macos-ld -r -d --gc-sections -u clarice_main "$w/diff.o" "$w/entry-diff.o" \
            "$w/diff-runtime.o" "$w/isqrt.o" $w/objects/*.o \
            "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o "$w/bbdiff.o.gdb"
        continue
    fi
    # The wc CLX loader needs a relocatable ELF, with no Macintosh
    # application startup or segment tables. Keep the same C objects.
    if [ "$name" = wc ]; then
        m68k-apple-macos-ld -r -d --gc-sections -u clarice_main "$w/wc.o" "$w/entry-wc.o" \
            $w/objects/*.o "$w/runtime.o" "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o "$w/bbwc.o.gdb"
    else
        m68k-apple-macos-gcc -m68000 -nostdlib -r -Wl,-d,--gc-sections,-u,clarice_main $w/$name.o \
            $w/entry-$name.o $w/objects/*.o "$w/runtime.o" -lgcc -o $w/bb$name.o
    fi
done
'
for name in wc tr diff; do
    python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/busybox-tools/bb$name.o.gdb" \
        "$ROOT/work/busybox-tools/bb$name.clx" --runtime 1.9
done
