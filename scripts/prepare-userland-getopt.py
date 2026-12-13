#!/usr/bin/env python3
"""Qualified sort/less adapter: a lone dash is stdin, not an option."""

from pathlib import Path
import sys

source = Path(__file__).resolve().parents[1] / "src/vendor/newlib-getopt/getopt.c"
s = source.read_text()
old = "(argv_element[0] == '-') || (only && argv_element[0] == '+')"
assert s.count(old) == 1
Path(sys.argv[1]).write_text(
    s.replace(
        old,
        "(argv_element[0] == '-' && argv_element[1] != '\\0') || (only && argv_element[0] == '+' && argv_element[1] != '\\0')",
    )
)
