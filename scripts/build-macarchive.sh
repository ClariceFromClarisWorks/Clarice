#!/bin/sh
# Build the native archive command and collect its redistribution notices.
set -eu
case "${1-}" in
    ""|--with-worker) ;;
    *) echo "Usage: $0 [--with-worker]" >&2; exit 2 ;;
esac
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
    work/macarchive/lzw.o work/macarchive/hqx.o work/macarchive/crc.o -L/Retro68-build/toolchain/m68k-apple-macos/lib -lInterface \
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

# The complete installer builds both applications. Command-only tests can skip them.
[ "${1-}" = --with-worker ] || exit 0
mkdir -p "$root/work/archive-worker"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cmake -S /src/src/ports/macarchive/worker -B /src/work/archive-worker -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
cmake --build /src/work/archive-worker --parallel 4
'

package="$root/work/archive-worker/package"
vendor="$root/src/vendor/macextract"
mkdir -p "$package"
cp "$root/work/archive-worker/ArchiveWorker.bin" "$root/work/archive-worker/ArchiveWorker1M.bin" "$package/"
cp "$root/LICENSE" "$package/COPYING"
cp "$vendor/LICENSE" "$package/MacExtract-LICENSE.txt"
cp "$vendor/NOTICE" "$package/MacExtract-NOTICE.txt"
cp "$vendor/third_party/zlib/LICENSE" "$package/zlib-LICENSE.txt"
cp "$root/src/ports/macarchive/UPSTREAM.md" "$package/Archive-Sources.txt"
