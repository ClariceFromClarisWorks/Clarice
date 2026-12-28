#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
image=$(sed -n 's/^IMAGE=//p' "$root/scripts/build.sh")
mkdir -p "$root/work/editor"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src/work/editor
cc=m68k-apple-macos-gcc
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections
    -I/src/src/vendor/openbsd-regex -I/src/src/ports/include -I/src/src/ports
    -I/src/src/vendor/sbase -Werror=implicit-function-declaration"
$cc $flags -c /src/src/ports/runtime.c -o runtime.o
$cc $flags -c /src/src/ports/editor/guard.c -o guard.o
for f in regcomp regexec regerror regfree; do
    $cc $flags -Dlint -D_POSIX2_RE_DUP_MAX=255 "-DDEF_WEAK(x)=" \
        -include /src/src/ports/compat.h -c /src/src/vendor/openbsd-regex/$f.c -o "$f.o"
done
m68k-apple-macos-ar x "$($cc -print-file-name=libc.a)" libc_a-strlcpy.o
$cc $flags -include /src/src/ports/compat.h -c /src/src/vendor/sbase/libutil/reallocarray.c -o alloc.o
for cmd in ed sponge; do
    $cc $flags -c "/src/src/ports/editor/$cmd.c" -o "$cmd.o"
    m68k-apple-macos-ld -r -d --gc-sections -u clarice_main "$cmd.o" guard.o runtime.o \
        alloc.o libc_a-strlcpy.o reg*.o "$($cc -print-libgcc-file-name)" -o "$cmd.elf"
done
'
for cmd in ed sponge; do
    python3 "$root/scripts/pack-command.py" "$root/work/editor/$cmd.elf" \
        "$root/work/build/$cmd.clx" --runtime 1.10
done
