#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
mkdir -p "$root/work/build" "$root/work/encoding"
docker run --rm --pull never --platform linux/amd64 --network none -v "$root:/src" "$image" sh -ec '
cd /src
flags="-std=gnu99 -m68000 -Os -funsigned-char -ffunction-sections -fdata-sections -I/src/src/ports/include -Werror=implicit-function-declaration"
w=work/encoding
m68k-apple-macos-gcc $flags -c src/ports/runtime.c -o "$w/runtime.o"
for cmd in base64 uuencode uudecode; do
    case $cmd in
        base64) mode=RAW ;;
        uuencode) mode=ENCODE ;;
        uudecode) mode=DECODE ;;
    esac
    m68k-apple-macos-gcc $flags -DTOOL="$mode" -c src/ports/encoding/encoding.c -o "$w/$cmd.o"
    m68k-apple-macos-ld -r -d --gc-sections -u clarice_main "$w/$cmd.o" "$w/runtime.o" \
        "$(m68k-apple-macos-gcc -print-libgcc-file-name)" -o "$w/$cmd.elf"
done
'
for cmd in base64 uuencode uudecode; do
    python3 "$root/scripts/pack-command.py" "$root/work/encoding/$cmd.elf" \
        "$root/work/build/$cmd.clx" --runtime 1.10
done
