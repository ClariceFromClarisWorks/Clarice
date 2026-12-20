#!/usr/bin/env python3
"""Adapt the verified BusyBox tree for the hexdump CLX."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
build = root / "work/busybox-hexdump"
build.mkdir(parents=True, exist_ok=True)
up = root / "work/busybox/busybox-1.37.0"
notice = "/* Modified for Clarice, 16 and 20 December 2026. See scripts/prepare-busybox-hexdump.py. */\n"


def upstream_indent(fragment):
    """Match BusyBox tabs in inserted lines. Keep string contents intact."""
    lines = fragment.split("\n")
    for i, line in enumerate(lines):
        spaces = len(line) - len(line.lstrip(" "))
        tabs = spaces // 4
        lines[i] = "\t" * tabs + line[4 * tabs:]
    return "\n".join(lines)


def replace(src, before, after):
    if before not in src:
        raise ValueError(f"Expected BusyBox source fragment missing: {before!r}")
    return src.replace(before, upstream_indent(after))


def cut(src, start, end, replacement=""):
    first = src.index(start)
    last = src.index(end, first + len(start))
    return src[:first] + upstream_indent(replacement) + src[last:]


# Allow only the built-in formats. No user string can reach the format engine.
s = (up / "util-linux/hexdump.c").read_text()
s = cut(s, "static void bb_dump_addfile", "static const char *const add_strings")
s = replace(s, "bcdoxCe:f:n:s:v", "bcdoxCn:s:v")
s = replace(s, "if (!p)", "if (!p || ch == ':')")
s = cut(s, "if (ch == 'e')", "if (ch == 'n')")
s = cut(s, "dumper->dump_length = xatoi_positive", "if (ch == 'v')", """if (*optarg < '0' || *optarg > '9')
                bb_show_usage();
            dumper->dump_length = xatoi_positive(optarg);
        }
        if (ch == 's') {
            if (*optarg < '0' || *optarg > '9')
                bb_show_usage();
            dumper->dump_skip = xstrtoul_range(optarg, 0, 0, 2147483647UL);
        }
        """)
# Formats accumulate. Only the default or a single -C has a fixed row layout.
s = replace(s, "if ((p - hexdump_opts) < 5) {", """if ((p - hexdump_opts) < 5) {
            dumper->row_mode = ROW_GENERIC;""")
s = replace(s, "hd_applet:", """hd_applet:
            dumper->row_mode = dumper->fshead ? ROW_GENERIC : ROW_CANONICAL;""")
s = replace(s, "if (!dumper->fshead) {", """if (!dumper->fshead) {
        dumper->row_mode = ROW_WORDS;""")
(build / "hexdump.c").write_text(notice + s)

# Use unsigned intermediates so advancing over the zero-padding at INT_MAX
# cannot wrap. Actual input offsets remain within the signed native limit.
h = (up / "include/dump.h").read_text()
h = replace(h, "off_t address;", "unsigned long address;")
h = replace(h, "typedef struct dumper_t {", """enum row_mode { ROW_GENERIC, ROW_WORDS, ROW_CANONICAL };
typedef struct dumper_t {
    smallint row_mode;""")
(build / "dump.h").write_text(notice + h)
s = (up / "libbb/dump.c").read_text()
s = replace(s, "isdigit(*", "isdigit((unsigned char)*")
s = replace(s, "isspace(*", "isspace((unsigned char)*")
s = replace(s, "off_t savaddress;", "unsigned long savaddress;")
s = replace(s, "off_t eaddress;", "unsigned long eaddress;")
s = replace(s, "off_t saveaddress;", "unsigned long saveaddress;")
s = replace(s, "char **argv;", """char **argv;
    const char *name;
    int fd, avail;
    unsigned char buf[512], *cursor;""")
s = replace(s, "dumper->pub.dump_length = -1;", "dumper->fd = -1;\n\tdumper->pub.dump_length = -1;")
s = cut(s, "static void do_skip", "static unsigned char *get(", '#include "input.inc"\n\n')
s = cut(s, "n = fread(", "dumper->get__ateof = 1;", """n = input_bytes(dumper, dumper->get__curp + nread, need);
        if (n == 0) {
            """)
# Only identical complete lines fold. A similar partial tail still prints.
s = cut(s, "if (dumper->pub.dump_vflag != ALL", "memset(dumper->get__curp")
s = replace(s, "display(dumper);", "display(dumper);\n\tfinish_input(dumper);")
# Retro68 newlib: avoid %llx, use %x and unsigned (32 bits here).
s = cut(s, "*p1++ = 'l';", "break;", "*p1 = p1[2];\n\t\t\t\t\t")
s = replace(s, "(unsigned long long) dumper->", "(unsigned) dumper->")
# None of the built-ins use signed, float, or 32-bit data conversions.
s = cut(s, "case F_DBL: {", "case F_P:")
s = cut(s, "move_from_unaligned16(value, bp);", "/* case 8:", """value = ((unsigned)bp[0] << 8) | bp[1];
                                break;
                            """)
# Built-in format strings already contain LF and have no escape sequences.
s = replace(s, "strcpy_and_process_escape_sequences(tfu->fmt, tfu->fmt);", "")
s = replace(s, "while ((bp = get(dumper)) != NULL) {", """while ((bp = get(dumper)) != NULL) {
        die_if_ferror(stdout, "stdout");
        if (dumper->pub.row_mode != ROW_GENERIC && !dumper->eaddress && dumper->blocksize == 16) {
            hex_row(bp, dumper->pub.address, dumper->pub.row_mode == ROW_CANONICAL);
            continue;
        }""")
s = replace(s, '#include "input.inc"', '#include "input.inc"\n#include "rows.h"')
(build / "dump.c").write_text(notice + s)
