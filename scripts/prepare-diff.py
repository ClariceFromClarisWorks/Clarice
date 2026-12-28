"""Adapt pinned BusyBox diff's file boundary for Clarice, retaining its comparison engine."""

from pathlib import Path

work = Path(__file__).resolve().parents[1] / "work"
source = (work / "busybox/busybox-1.37.0/editors/diff.c").read_text()


def replace(old, new):
    global source
    if source.count(old) != 1:
        raise ValueError(f"BusyBox diff source changed at {old!r}")
    source = source.replace(old, new)


def section(start, end, new):
    begin = source.index(start)
    replace(source[begin:source.index(end, begin)], new)


# Consume plain bytes already in newlib's read buffer. Leave refills, EOF
# and option-dependent comparisons to the original token reader.
replace("\t\t\ttok = read_token(&ft[i], tok);", r"""            FILE *input = ft[i].ft_fp;
            if (!(option_mask32 & (FLAG(b) | FLAG(w) | FLAG(i))) &&
                !(tok & TOK_EOL) && input->_r > 0) {
                unsigned char *start_byte = input->_p;
                unsigned char *cursor = start_byte;
                unsigned char *end = cursor + input->_r;
                do {
                    unsigned char byte = *cursor++;
                    hash = (hash << 7) - hash + byte;
                    if (byte == '\n') {
                        tok = TOK_EOL;
                        break;
                    }
                } while (cursor < end);
                int consumed = cursor - start_byte;
                input->_r -= consumed;
                input->_p = cursor;
                ft[i].ft_pos += consumed;
                continue;
            }
            tok = read_token(&ft[i], tok);""")
# Verify complete matching lines byte-for-byte, even if their hashes matched.
replace("\t\t\ttoken_t tok0 = 0, tok1 = 0;", r"""            token_t tok0 = 0, tok1 = 0;
            if (!(option_mask32 & (FLAG(b) | FLAG(w) | FLAG(i)))) {
                FILE *left = ft[0].ft_fp;
                FILE *right = ft[1].ft_fp;
                off_t length = ix[0][i] - ix[0][i - 1];
                if (length > 0 && length == ix[1][j] - ix[1][j - 1] &&
                    length <= left->_r && length <= right->_r &&
                    left->_p[length - 1] == '\n' && right->_p[length - 1] == '\n') {
                    if (memcmp(left->_p, right->_p, length))
                        J[i] = 0;
                    left->_p += length;
                    right->_p += length;
                    left->_r -= length;
                    right->_r -= length;
                    ft[0].ft_pos += length;
                    ft[1].ft_pos += length;
                    continue;
                }
            }""")
replace('#include "common_bufsiz.h"', '#include "common_bufsiz.h"\n#include "diff-input.inc"')
replace("\tstruct stat stb[2];\n", "")
replace("#define stb                (G.stb               )\n", "")
replace("\t\tint j, k;\n\t\ti = fread", "\t\tint j, k;\n\t\tport_poll();\n\t\ti = fread")
section("\t\tint fd = STDIN_FILENO;", "\n\t}\n\n\tsetup_common_bufsiz",
        "\t\tfp[i] = diff_input(file[i]);")
replace("\t\tif (i != j) {", """\t\tdie_if_ferror(fp[0], file[0]);
\t\tdie_if_ferror(fp[1], file[1]);
\t\tif (i != j) {""")
replace("out:\n\tfclose_if_not_stdin(fp[0]);", """\tdie_if_ferror(fp[0], file[0]);
\tdie_if_ferror(fp[1], file[1]);
\tfclose_if_not_stdin(fp[0]);""")
for stream, offset in [("ft->ft_fp", "pos"), ("ft[i].ft_fp", "0")]:
    replace(f"fseeko({stream}, {offset}, SEEK_SET);",
            f'if (ferror({stream}) || fseek({stream}, {offset}, SEEK_SET))\n'
            '\t\t\tbb_simple_error_msg_and_die("cannot read or seek input");')
replace("int j = a[cand.x], oldl = 0;",
        "if (!(cand.x & 31)) port_poll();\n\t\tint j = a[cand.x], oldl = 0;")
# Neither directory recursion nor inode equality makes sense for this file-only port.
# BusyBox accepts -p and -E but does not implement them. Reject both explicitly.
section("\t/* Compat: ", "\treturn exit_status;", """\tif (option_mask32 & (FLAG(N) | FLAG(r) | FLAG(S) | FLAG(p) | FLAG(E)))
\t\tbb_simple_error_msg_and_die("unsupported option (see --help)");
\t/* Clamp to a range that cannot overflow a context span on 68000. */
\tif (opt_U_context > INT_MAX / 2)
\t\topt_U_context = INT_MAX / 2;
\tfor (i = 0; i < 2; i++) {
\t\tfile[i] = argv[i];
\t\tif (LONE_DASH(file[i]))
\t\t\tgotstdin++;
\t}
\tprint_status(gotstdin == 2 ? STATUS_SAME : diffreg(file), file);
\tif (fflush(stdout) || ferror(stdout))
\t\treturn 2;
""")
(work / "busybox-tools/diff.c").write_text(
    "/* Modified by Clarice, 2026-12-23: HFS input, errors and cooperative polling. */\n"
    + source
)
