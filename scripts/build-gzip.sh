#!/bin/sh
# Standard gzip and gunzip CLX images, built from the same source.
set -eu
cd "$(dirname "$0")/.."
python3 - <<'PY'
from pathlib import Path
import hashlib, tarfile, urllib.request

directory = Path("work/gzip")
directory.mkdir(parents=True, exist_ok=True)
archive = directory / "zlib-1.4.tar.gz"
expected = "02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584"
if not archive.exists():
    with urllib.request.urlopen("https://www.zlib.net/fossils/" + archive.name) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError("Unexpected zlib download")
    archive.write_bytes(data)
if hashlib.sha256(archive.read_bytes()).hexdigest() != expected:
    raise ValueError("Unexpected zlib archive")
with tarfile.open(archive) as package:
    for member in package:
        path = Path(member.name)
        if member.isfile() and path.parent == Path("zlib-1.4") and path.suffix in (".c", ".h"):
            (directory / path.name).write_bytes(package.extractfile(member).read())
PY
image=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker run --rm --pull never --platform linux/amd64 --network none \
    -v "$PWD:/src" -w /src/work/gzip "$image" sh -ec '
    cc=m68k-apple-macos-gcc
    flags="-std=gnu99 -m68000 -Os -ffunction-sections -fdata-sections
        -DZ_SOLO -DHAVE_MEMCPY -include string.h -I."
    objects=""
    for unit in adler32 crc32 deflate trees inflate inffast inftrees zutil; do
        $cc $flags -c "$unit.c" -o "$unit.o"
        objects="$objects $unit.o"
    done
    $cc $flags -Wall -Wextra -Wno-unused-function -Wno-multichar \
        -c /src/src/ports/gzip.c -o entry.o
    $cc -m68000 -nostdlib -r -Wl,-d,--gc-sections,-u,clarice_main \
        entry.o $objects -lgcc -o linked.o
'
python3 scripts/pack-command.py work/gzip/linked.o.gdb work/gzip/gzip.clx --runtime 1.10
cp work/gzip/gzip.clx work/gzip/gunzip.clx
