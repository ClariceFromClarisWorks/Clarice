#!/bin/sh
# Build the native FTP client or the managed server.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
case "$#:${1-}" in
    0:)
        command=ftp
        runtime=1.16
        ;;
    1:--server)
        command=ftpd
        runtime=1.15
        ;;
    *)
        printf '%s\n' 'usage: build-ftp.sh [--server]' >&2
        exit 2
        ;;
esac
mkdir -p "$ROOT/work/ftp"
rm -f "$ROOT/work/ftp/$command.clx"
docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" \
    ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c sh -ec '
command=$1
compile() {
    source=$1
    shift
    m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections \
        -Wall -Wextra -Werror=implicit-function-declaration -Wno-multichar \
        -Wno-misleading-indentation "$@" -c "/src/src/commands/$source.c" \
        -o "/src/work/ftp/$(basename "$source").o"
}
compile network/native
if [ "$command" = ftpd ]; then
    compile "$command"
    compile vendor/mactcp/nettcp -DCLARICE_NETTCP_PASSIVE
else
    # Keep client-local calls relative within the same code section.
    compile "$command" -fno-function-sections
    compile vendor/mactcp/nettcp -DCLARICE_NETTCP_FINISH_SEND
fi
set -- "/src/work/ftp/$command.o" /src/work/ftp/native.o /src/work/ftp/nettcp.o
if [ "$command" = ftpd ]; then
    compile network/telnet-engine
    m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections \
        -c /src/src/update/vendor/libutil/sha256.c -o /src/work/ftp/sha256.o
    set -- "$@" /src/work/ftp/telnet-engine.o /src/work/ftp/sha256.o
fi
m68k-apple-macos-ld -r --gc-sections -u clarice_main "$@" \
    "$(m68k-apple-macos-gcc -print-libgcc-file-name)" \
    -o "/src/work/ftp/$command-linked.o"
' sh "$command"
python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/ftp/$command-linked.o" \
    "$ROOT/work/ftp/$command.clx" --runtime "$runtime"
