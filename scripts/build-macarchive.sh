#!/bin/sh
# Build the native archive command and collect its redistribution notices.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$root/work/macarchive"
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
flags="-m68000 -Os -ffunction-sections -fdata-sections -Wall -Wextra -Wno-multichar -Wno-unused-function -Werror=implicit-function-declaration"
for f in src/ports/macarchive/macarchive.c src/ports/macarchive/lzw.c src/ports/macarchive/hqx.c \
    src/vendor/hfsutils-binhex/crc.c; do
    m68k-apple-macos-gcc $flags -c "$f" -o "work/macarchive/$(basename "$f" .c).o"
done
m68k-apple-macos-ld -r --gc-sections -u clarice_main work/macarchive/macarchive.o \
    work/macarchive/lzw.o work/macarchive/hqx.o work/macarchive/crc.o \
    "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o work/macarchive/linked.o
'
python3 "$root/scripts/pack-command.py" "$root/work/macarchive/linked.o" \
    "$root/work/macarchive/macarchive.clx" --runtime 1.11

package="$root/work/macarchive/package"
mkdir -p "$package"
cp "$root/work/macarchive/macarchive.clx" "$package/"
cp "$root/LICENSE" "$package/COPYING"
{
    cat "$root/src/ports/macarchive/UPSTREAM.md" "$root/src/vendor/bsd-stuffit/LICENSE"
    cat "$root/src/ports/macarchive/peeler.LICENSE"
    for name in zopen.c zopen.h; do
        sed -n '1,/^ \*\//p' "$root/src/vendor/bsd-stuffit/$name"
    done
} >"$package/NOTICES.txt"
