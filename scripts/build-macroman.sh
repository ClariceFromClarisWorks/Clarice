#!/bin/sh
# Build just the standard MacRoman converter.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$root/work/build/ports"
python3 "$root/scripts/prepare-ports.py"
CLARICE_BUILD_COMMANDS=macroman sh "$root/scripts/build-pipelines.sh"
