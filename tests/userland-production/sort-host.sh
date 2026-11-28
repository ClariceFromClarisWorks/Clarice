#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
sh scripts/build-netbsd-sort.sh --host
mkdir -p work/userland-acceptance/evidence
for suite in host-sort sort-extended options check-records; do python3 tests/userland-production/$suite.py; done
