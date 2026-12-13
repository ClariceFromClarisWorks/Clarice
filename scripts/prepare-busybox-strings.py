#!/usr/bin/env python3
"""Stage the pinned BusyBox strings applet with narrow Clarice adaptations."""

from pathlib import Path
import hashlib
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
source = root / "work/busybox/busybox-1.37.0/miscutils/strings.c"
work = root / "work/busybox-strings"
original = source.read_bytes()
expected = "71fe1fcdfb19da2d8709fcc704b19a291fb5c92281ae9118273b803eddf87b70"
if hashlib.sha256(original).hexdigest() != expected:
    raise ValueError("BusyBox strings source hash mismatch")

text = original.decode("utf-8")
changes = (
    (
        '#include "libbb.h"',
        "/* Clarice adaptations, 7 December 2026: existing numeric boundary,\n"
        " * unsigned allocation sizing and checked native byte offsets. */\n"
        '#include "libbb.h"\n#include "extra.h"',
    ),
    ("string = xzalloc(n + 1);", "string = xzalloc((size_t)n + 1);"),
    (
        "\t\t\toffset++;",
        "\t\t\tif (c != EOF) {\n"
        "\t\t\t\tif (offset == LONG_MAX)\n"
        "\t\t\t\t\tbb_simple_error_msg_and_die(\n"
        '\t\t\t\t\t\t"input exceeds native offset range");\n'
        "\t\t\t\toffset++;\n"
        "\t\t\t}",
    ),
)
for before, after in changes:
    if text.count(before) != 1:
        raise ValueError("BusyBox strings adaptation anchor changed")
    text = text.replace(before, after)

work.mkdir(parents=True, exist_ok=True)
(work / "strings.c").write_text(text)

# Reuse the qualified sort/less parser adapter; a lone '-' is an operand.
parser = root / "src/vendor/newlib-getopt/getopt.c"
original = parser.read_bytes()
expected = "2399ee8333cde616dae0344ec2cf373bb350a32d0e2b19b3f8045412b97a1a15"
if hashlib.sha256(original).hexdigest() != expected:
    raise ValueError("Newlib getopt source hash mismatch")
subprocess.run(
    [sys.executable, root / "scripts/prepare-userland-getopt.py", work / "getopt.c"], check=True
)
