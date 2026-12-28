#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
IMAGE=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
mkdir -p "$ROOT/work/logs"
python3 "$ROOT/scripts/build-about.py"
python3 "$ROOT/scripts/release.py" begin
# A full build cannot inherit a caller's partial utility selection.
unset CLARICE_BUILD_COMMANDS
docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" "$IMAGE" sh -ec '
# Compile the shared traversal once per installed name. Constant dispatch
# keeps file recognition out of find and expression parsing out of du.
for name in files touch rmdir mkdir ln readlink hfsattrib inspect find du file misc \
    free lsadb lsdrivers uname gestalt date macerr hfspath stat lsscsi; do
    source=$name
    flags=-ffunction-sections
    case "$name" in
        uname|gestalt)
            source=identify
            flags="-DCLARICE_TOOL=\"$name\""
            ;;
        touch|rmdir|mkdir|ln|readlink|hfsattrib)
            source=files
            flags="-DCLARICE_TOOL=\"$name\""
            ;;
        find|du|file)
            source=inspect
            flags="-DCLARICE_TOOL=\"$name\""
            ;;
    esac
    m68k-apple-macos-gcc -m68000 -Os $flags -fdata-sections -Wall -Wextra -Wno-multichar \
        -Wno-misleading-indentation -c /src/src/commands/$source.c -o /src/work/build/$name-main.o
    extra=""
    if [ "$name" = inspect ]; then
        m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections \
            -I/src/src/vendor/musl-fnmatch -I/src/src/ports/fnmatch-include -c \
            /src/src/ports/fnmatch-byte.c -o /src/work/build/fnmatch-byte.o
    fi
    if [ "$name" = inspect ] || [ "$name" = find ]; then
        extra=/src/work/build/fnmatch-byte.o
    fi
    libgcc=$(m68k-apple-macos-gcc -print-libgcc-file-name)
    m68k-apple-macos-ld -r --gc-sections -u clarice_main /src/work/build/$name-main.o $extra "$libgcc" \
        -o /src/work/build/$name.o
done
m68k-apple-macos-gcc -m68000 -Os -Wall -Wextra -Werror -Wno-multichar -Wno-misleading-indentation -c \
    /src/src/commands/serial.c -o /src/work/build/serial.o
for name in created decimal; do
    m68k-apple-macos-gcc -m68000 -Os -ffreestanding -fno-common -Wall -Wextra -Werror \
        -ffunction-sections -fdata-sections -c /src/src/commands/$name.c -o /src/work/build/$name.o
done
# Retain core.clx for developer probes. The fixed tool dispatch drops unused
# functions at compile time. Keep local calls together to avoid CLX relocations.
for name in core df lsblk mount; do
    tool=""
    if [ "$name" != core ]; then
        tool="-DCLARICE_TOOL=\"$name\""
    fi
    m68k-apple-macos-gcc -m68000 -Os -ffreestanding -fno-common -Wall -Wextra -Werror \
        -Wno-multichar -Wno-misleading-indentation -fdata-sections $tool \
        -c /src/src/commands/core.c -o /src/work/build/$name-main.o
    m68k-apple-macos-ld -r --gc-sections -u clarice_main /src/work/build/$name-main.o \
        /src/work/build/created.o /src/work/build/decimal.o -o /src/work/build/$name.o
done
'
for name in core df lsblk mount; do
    python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/build/$name.o" \
        "$ROOT/work/build/$name.clx" --runtime 1.10
done
python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/build/serial.o" "$ROOT/work/build/serial.clx" --runtime 1.0
for name in files touch rmdir mkdir ln readlink hfsattrib lsadb lsdrivers \
    uname gestalt date macerr hfspath stat lsscsi; do
    python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/build/$name.o" "$ROOT/work/build/$name.clx" --runtime 1.10
done
for name in inspect find du file misc; do
    python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/build/$name.o" "$ROOT/work/build/$name.clx"
done
python3 "$ROOT/scripts/pack-command.py" "$ROOT/work/build/free.o" "$ROOT/work/build/free.clx" --runtime 1.4
"$ROOT/scripts/build-ports.sh"
"$ROOT/scripts/build-awk.sh"
"$ROOT/scripts/build-pipelines.sh"
"$ROOT/scripts/build-busybox-tools.sh"
for name in wc tr diff; do cp "$ROOT/work/busybox-tools/bb$name.clx" "$ROOT/work/build/bb$name.clx"; done
"$ROOT/scripts/build-netbsd-sort.sh"
"$ROOT/scripts/build-less.sh"
"$ROOT/scripts/build-busybox-vi.sh"
cp "$ROOT/work/busybox/vi.clx" "$ROOT/work/build/vi.clx"
"$ROOT/scripts/build-kermit.sh"
sh "$ROOT/scripts/build-network.sh"
sh "$ROOT/scripts/build-ftp.sh"
sh "$ROOT/scripts/build-ftp.sh" --server
sh "$ROOT/scripts/build-telnet.sh"
sh "$ROOT/scripts/build-telnetd.sh"
sh "$ROOT/scripts/build-macarchive.sh" --with-worker
sh "$ROOT/scripts/build-rsrc.sh"
sh "$ROOT/scripts/build-busybox-strings.sh"
sh "$ROOT/scripts/build-busybox-hexdump.sh"
sh "$ROOT/scripts/build-patch.sh"
sh "$ROOT/scripts/build-encoding.sh"
sh "$ROOT/scripts/build-columns.sh"
sh "$ROOT/scripts/build-formatters.sh"
sh "$ROOT/scripts/build-numbers.sh"
sh "$ROOT/scripts/build-bytes.sh"
sh "$ROOT/scripts/build-editor.sh"
sh "$ROOT/scripts/build-tar.sh"
sh "$ROOT/scripts/build-gzip.sh"
cp "$ROOT/work/busybox-hexdump/hexdump.clx" "$ROOT/work/gzip/gzip.clx" \
    "$ROOT/work/gzip/gunzip.clx" "$ROOT/work/build/"
cp "$ROOT/work/rsrc/rsrc.clx" "$ROOT/work/busybox-strings/strings.clx" "$ROOT/work/build/"
for name in ipconfig ping wget; do cp "$ROOT/work/network/$name.clx" "$ROOT/work/build/$name.clx"; done
cp "$ROOT/work/ftp/ftp.clx" "$ROOT/work/ftp/ftpd.clx" "$ROOT/work/telnet/telnet.clx" \
    "$ROOT/work/remote-sessions/telnetd.clx" "$ROOT/work/remote-sessions/seriald.clx" \
    "$ROOT/work/macarchive/macarchive.clx" "$ROOT/work/build/"
sh "$ROOT/scripts/build-update.sh"

# Build the worker first so the parent can check its exact resource fork.
docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" "$IMAGE" sh -ec '
cmake -S /src/src -B /src/work/awk-helper -DCLARICE_AWK_WORKER=ON \
    -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
cmake --build /src/work/awk-helper -j2
'
python3 "$ROOT/scripts/stamp-awk-worker.py"
cp "$ROOT/work/awk-helper/AwkWorker.bin" "$ROOT/work/archive-worker/"

docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" "$IMAGE" sh -ec '
cmake -S /src/src -B /src/work/build -DCLARICE_AWK_STAMP=/src/work/awk-helper/stamp.h \
    -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
cmake --build /src/work/build -j2
' >"$ROOT/work/logs/build.log" 2>&1 || {
    cat "$ROOT/work/logs/build.log"; exit 1
}
python3 "$ROOT/scripts/finish-application.py"
docker run --rm --pull never --platform linux/amd64 --network none -v "$ROOT:/src" "$IMAGE" sh -ec '
hmount /src/work/build/Clarice.dsk
hcopy -m /src/work/build/Clarice.bin :Clarice
humount
' >>"$ROOT/work/logs/build.log" 2>&1
cat "$ROOT/work/logs/build.log"

python3 "$ROOT/scripts/release.py" seal
python3 "$ROOT/scripts/package-utilities.py"
