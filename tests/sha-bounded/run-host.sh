#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p work/sha-bounded
python3 tests/sha-bounded/generate-vectors.py
cc -g -fsanitize=address,undefined -Iwork/sha-bounded tests/sha-bounded/vectors.c -o work/sha-bounded/vectors-host
work/sha-bounded/vectors-host
sh tests/remote-sessions/run-host.sh
