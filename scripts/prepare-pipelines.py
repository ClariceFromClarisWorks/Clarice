"""Pristine sbase sources plus Clarice help and cooperative cancellation hooks."""

from pathlib import Path
import json

root = Path(__file__).resolve().parents[1]
out = root / "work/build/pipelines"
out.mkdir(parents=True, exist_ok=True)
help_text = {
    "dd": (
        "dd [if=file] [of=file] [bs=N|ibs=N obs=N] [count=N] [skip=N] [seek=N] [conv=LIST]\n"
        "Copy data forks. Use distinct input and output files. Defaults are stdin and "
        "stdout. Use - for either stream.\n"
        "Warning: of= normally truncates the data fork even with count=0. Use "
        "conv=notrunc to keep the unwritten tail.\n"
        "\nOperands:\n"
        "  bs, ibs, obs\tBlock sizes. Default: 512 bytes. bs overrides ibs/obs.\n"
        "  count=N\tCopy N input blocks. Zero copies none.\n"
        "  skip=N\tSkip N input blocks.\n"
        "  seek=N\tStart N blocks into of=. This can resize the file.\n"
        "  conv=LIST\tCombine conversions with commas.\n"
        "Sizes accept decimal, k (1024), b (512) and x products. Offsets must fit signed "
        "32-bit HFS positions.\n"
        "Conversions: notrunc, sync (pad short blocks), swab (swap pairs), lcase or "
        "ucase (change ASCII case).\n"
        "Read errors stop the copy. The noerror option is unsupported. Errors and "
        "cancellation can leave "
        "partial output. No raw disk devices, resource forks or Finder metadata.\n"
        "Example: dd if=/dev/zero of=/tmp/zeros bs=1024 count=8\n"
        "Record counts go to stderr.\n\nExit status: 0 success, nonzero error, 130 cancelled.\n"
    ),
    "mktemp": (
        "mktemp [-dqt] [-p DIRECTORY] [--] [template]\n"
        "Create a new empty file and print its path. End the template with at least "
        "six Xs. Only the last six are replaced.\n"
        "Use an absolute or relative path as written unless -p or -t applies.\n"
        "With -p, -t or no template, use exported TMPDIR first, then -p DIRECTORY, "
        "then /tmp. The default template is tmp.XXXXXXXXXX.\n"
        "\nOptions:\n"
        "  -d\tCreate a directory.\n"
        "  -q\tSuppress creation errors.\n"
        "  -p DIRECTORY\tPut the template under the chosen directory.\n"
        "  -t\tUse a temporary directory. Omit path separators unless using -p.\n"
        "No name-only -u or Unix ownership/permission protection. Names are "
        "collision-checked and predictable.\n"
        "Example: mktemp /tmp/report.XXXXXX\n"
    ),
    "sleep": (
        "sleep [--] duration ...\n"
        "Sum nonnegative decimal durations. Suffix s, m, h or d selects seconds\n"
        "(default), minutes, hours or days. Use up to nine decimal places.\n"
        "The total rounds up to a 1/60-second tick. Ctrl+C cancels.\n"
        "Example: sleep 1m 2.5s\n"
        "No data input or normal output.\n"
    ),
    "printenv": (
        "printenv [--] [name ...]\n"
        "Print exported environment values, one per line; all NAME=value\n"
        "entries with no operands. Private shell variables are not visible.\n"
        "Missing names produce no output and status 1; output failure is 2.\n"
        "Clarice supplies HOME/PWD defaults; names and values grow with memory.\n"
        "Example: printenv PATH TERM\n"
        "No variable assignment, command execution or NUL-delimited option.\n"
    ),
    "cmp": (
        "cmp [-l|-s] file1 file2\n"
        "Compare data forks byte for byte; - means stdin.\n"
        "Default: report the first difference with byte and line positions.\n"
        "-l reports every differing byte (decimal offset, octal byte values).\n"
        "-s suppresses difference and file-error diagnostics; cannot combine -l.\n"
        "\nExit status: 0 equal, 1 different, 2 error, 130 interrupted.\n"
        "Example: cmp -s original copied\n"
        "No text conversion, resource-fork comparison or GNU skip operands.\n"
    ),
    "cksum": (
        "cksum [file ...]\n"
        "Print the portable POSIX CRC checksum and byte count for each data fork.\n"
        "No operands reads stdin; - reads stdin and labels it <stdin>.\n"
        "Not a cryptographic hash or authenticity check. Resource forks excluded.\n"
        "Example: cksum downloaded.clx\n"
    ),
    "basename": "basename path [suffix]\nPrint the final path component, optionally removing a suffix.\nExample: basename /home/notes.txt .txt\n",
    "dirname": "dirname path\nPrint the parent directory portion.\nExample: dirname /home/notes.txt\n",
    "tee": (
        "tee [-a] [file ...]\n"
        "Copy stdin to stdout and each named file.\n"
        "Warning: each file's data fork is truncated unless you use -a to append.\n"
        "No -i option for Unix signal handling.\n"
        "Example: ls /home | tee -a names\n"
    ),
    "tail": (
        "tail [-f] [-n count|-c count] [file ...]\n"
        "Print the last ten lines by default. The tail must fit in memory.\n"
        "\n"
        "Options:\n"
        "  -n N, -c N\tShow N lines or bytes. +N starts at line or byte N.\n"
        "  -f\tFollow one file until Ctrl+C. Restart after truncation.\n"
        "Example: tail -n 5 notes\n"
    ),
    "sort": (
        "sort [-Cbcdfimnru] [-o FILE] [-t CHAR] [-k KEY] [file ...]\n"
        "Sort text, spilling large inputs to private /tmp files. Default key: the whole "
        "line.\n"
        "\nOptions:\n"
        "  -n, -r, -u\tNumeric, reverse or unique output.\n"
        "  -c, -C\tCheck order; -C suppresses diagnostics.\n"
        "  -k KEY\tSelect a field range, start[,end].\n"
        "  -t CHAR\tSet one field separator.\n"
        "  -o FILE\tWrite to a file, which may also be an input.\n"
        "  -b, -d, -f, -i\tIgnore blanks, use dictionary order, ignore case or use printable"
        " characters only.\n"
        "  -m\tUse the general merge-sort path.\n"
        "Uses 16 KiB/128-line batches and 16 merge levels. Long records use singleton runs;"
        " maximum record size depends on memory.\n"
    ),
    "wc": "wc [-l] [-w] [-c|-m] [file ...]\nCount lines, words, bytes (-c) or UTF-8 characters (-m). Default: lines words bytes.\n",
    "head": (
        "head [-qv] [-count|-n count|-c bytes] [file ...]\n"
        "Print the first ten lines by default.\n"
        "\n"
        "Options:\n"
        "  -n N\tPrint N lines.\n"
        "  -c N\tPrint N bytes.\n"
        "  -q, -v\tNever or always show file headings.\n"
        "\n"
        "Example: head -n 5 notes\n"
    ),
    "cut": (
        "cut -b list [-n] [file ...]\n"
        "cut -c list [file ...]\n"
        "cut -f list [-d delimiter] [-s] [file ...]\n"
        "Select ranges such as 1,3-5,8-.\n"
        "\n"
        "Options:\n"
        "  -b, -c, -f\tSelect bytes, UTF-8 characters or fields.\n"
        "  -n\tAvoid splitting a UTF-8 character in byte mode.\n"
        "  -d CHAR\tSet the field separator (default tab).\n"
        "  -s\tSkip lines without a field separator.\n"
        "\n"
        "Example: cut -d : -f 1 names\n"
    ),
    "tr": (
        "tr [-cCds] set1 [set2]\n"
        "Translate UTF-8 characters, -d delete, -s squeeze repeats, -c/-C complement.\n"
        "Sets accept ranges, escapes and character classes such as [:upper:].\n"
    ),
    "uniq": (
        "uniq [-ci] [-w BYTES] [-d|-u] [-f FIELDS] [-s BYTES] [input [output]]\n"
        "Filter adjacent equal lines. Sort first to group all duplicates.\n"
        "Use - or omit a file for stdin or stdout. Keep output separate from input. "
        "An existing output file loses its data fork contents.\n"
        "\n"
        "Options:\n"
        "  -c\tShow counts.\n"
        "  -d, -u\tShow repeated or unique lines. Both select nothing.\n"
        "  -i\tIgnore ASCII case.\n"
        "  -f FIELDS\tSkip this many fields.\n"
        "  -s BYTES\tSkip bytes after any skipped fields.\n"
        "  -w N\tCompare at most N bytes after skipping.\n"
        "Example: sort names | uniq -c\n"
    ),
}
for name, help in help_text.items():
    s = (root / f"src/vendor/sbase/{name}.c").read_text()
    marker = "main(int argc, char *argv[])\n{"
    assert marker in s
    if name == "sleep":
        s = s.replace("usage: %s num", "usage: %s [--] duration[s|m|h|d] ...")
        s = s.replace("int\n" + marker, '#include "sleep-duration.inc"\n\nint\n' + marker)
        s = s.replace("unsigned seconds;", "unsigned seconds = 0;\n    unsigned long nanos = 0;")
        start = s.index("if (argc != 1)")
        end = s.index("while ((seconds", start)
        s = s[:start] + r"""if (!argc)
        usage();
    for (int i = 0; i < argc; i++)
        if (!add_duration(argv[i], &seconds, &nanos))
            eprintf("invalid duration or total out of range: %s\n", argv[i]);
    """ + s[end:]
        s = s.replace("return 0;", """/* 60 / 1e9 = 3 / 50e6, so the product fits in 32 bits. */
    if (nanos && cli_pause_ticks((3 * nanos + 49999999UL) / 50000000UL))
        return 130;
    return 0;""")
    if name == "uniq":
        start = s.index("static size_t\nuniqskip(")
        s = s[:start] + (root / "src/ports/uniq-match.inc").read_text() + "\n" + s[start:]
        s = s.replace("case 'c':", """case 'i':
        ignore_case = 1;
        break;
    case 'w':
        width = estrtonum(EARGF(usage()), 0, INT_MAX);
        break;
    case 'c':""")
        s = s.replace("[-c]", "[-ci] [-w bytes]")
        start = s.index("if (prevoff >= 0 &&")
        end = s.index("++prevlinecount;", start)
        s = s[:start] + "if (prevoff >= 0 && same_line(l, loff)) {\n            " + s[end:]
        # Sorted files commonly alternate equal-length records. Reuse capacity.
        s = s.replace("if (!prevl.data || l->len >= prevl.len) {", """if (l->len > prev_capacity) {
            prev_capacity = l->len;""")
        s = s.replace("while (isblank(l->data[i]))", "while (i < l->len && isblank((unsigned char)l->data[i]))")
        s = s.replace("!isblank(l->data[i])", "!isblank((unsigned char)l->data[i])")
    if name == "head":
        start = s.index("static void\nhead(")
        end = s.index("static void\nusage(", start)
        s = s[:start] + (root / "src/ports/head-span.inc").read_text() + s[end:]
        s = s.replace("[-num | -n num]", "[-qv] [-num | -n num | -c bytes]")
        s = s.replace(
            "case 'n':",
            """case 'v':
        case 'q':
            headers = ARGC() == 'v' ? 1 : -1;
            break;
        case 'c':
        case 'n':
            count_bytes = ARGC() == 'c';""",
        )
        s = s.replace("n = ARGNUMF();", "count_bytes = 0;\n        n = ARGNUMF();")
        s = s.replace("many = argc > 1;", "many = headers ? headers > 0 : argc > 1;")
        s = s.replace('head(stdin,', 'if (headers > 0)\n            puts("==> <stdin> <==");\n        head(stdin,')
    if name in ("wc", "sort"):
        help += (
            "Input defaults to stdin (or use -); output defaults to stdout.\n"
            "Data forks only; resource forks and Finder metadata are not stream data.\n"
        )
    if name in ("cut", "head", "tail"):
        help = help.replace("Example: ", "Read a data fork or stdin (-).\nExample: ")
    if name == "tr":
        help += "Reads stdin and writes stdout; no file operands.\n"
    if name not in ("cmp", "dd", "printenv"):
        help += "\nExit status: 0 success, nonzero error, 130 interrupted.\n"
    if name in ("wc", "tr", "sort"):
        help += "UTF-8 processing does not convert the terminal font from MacRoman.\n"
    if name in ("wc", "tr", "sort"):
        help = help.replace(name + " ", name + "-sbase ", 1)
        help += "sbase implementation. The default " + name + " command uses BusyBox.\n"
    usage, body = help.split("\n", 1)
    if name == "cut":
        other, third, body = body.split("\n", 2)
        usage += "\n       " + other + "\n       " + third
    help = "Usage: " + usage + "\n\n" + body.replace("Example: ", "\nExample:\n  ").replace("\n\n\n", "\n\n")
    s = s.replace(
        marker,
        marker
        + '\n\tif (argc == 2 && !strcmp(argv[1], "--help")) return help_output(1, '
        + json.dumps(help)
        + ");",
    )
    if name in ("printenv", "mktemp"):
        s = (
            "extern char **port_environ; extern char *port_getenv(const char*); extern void "
            "port_awk_init(void);\n"
            "#define environ port_environ\n"
            "#define getenv port_getenv\n"
        ) + s
        at = s.index("\n\tchar *var;" if name == "printenv" else "\n\tint dflag", s.index(marker))
        s = s[:at] + "\n port_awk_init();" + s[at:]
    if name == "mktemp":
        s = (
            "extern void port_mktemp_track(const char*),port_mktemp_commit(void); extern int "
            "port_mkstemp(char*); extern char *port_mkdtemp(char*); extern char "
            "*port_path_dirname(char*); extern int cli_remove(const char*);\n"
            "#define mkstemp port_mkstemp\n"
            "#define mkdtemp port_mkdtemp\n"
            "#define dirname port_path_dirname\n"
        ) + s
        s = s.replace("uflag = 1;", 'eprintf("mktemp: unsafe -u is not supported\\n");')
        s = s.replace("path[PATH_MAX], tmp[PATH_MAX]", "path[512], tmp[512]")
        s = s.replace("\tif (dflag) {", "\tport_mktemp_track(path);\n\tif (dflag) {")
        s = s.replace(
            'efshut(stdout, "<stdout>");',
            'if (fshut(stdout, "<stdout>")) return 2; port_mktemp_commit();',
        )
    if name == "dd":
        # Native off_t is signed 32-bit; avoid unsupported intmax printf ABI.
        s = s.replace('"%"PRIdMAX"+%"PRIdMAX" records', '"%ld+%ld records')
        for counter in ("ifull", "ipart", "ofull", "opart"):
            s = s.replace("(intmax_t)" + counter, "(long)" + counter)
        start = s.index("static size_t\nparsesize(")
        end = s.index("\nstatic void\nbswap(", start)
        s = s[:start] + (root / "src/ports/dd-size.inc").read_text() + s[end:]
        s = s.replace("estrtonum(val, 0, LLONG_MAX)", "estrtonum(val, 0, 2147483647L)")
        s = s.replace("conv |= NOERROR;", 'eprintf("dd: conv=noerror is not supported\\n");')
        s = s.replace("seek * ibs", "seek * obs")
        # HFS must not expose an uninitialised gap for notrunc seeks beyond EOF.
        s = s.replace(
            "if (!(conv & NOTRUNC) && ftruncate(ofd, seek * obs) != 0)",
            "if ((!(conv & NOTRUNC) || lseek(ofd,0,SEEK_END) < seek * obs) && ftruncate(ofd, seek * obs) != 0)",
        )

        old = "\tlen = MAX(ibs, obs) + ibs;\n\tbuf = emalloc(len);"
        assert old in s
        s = s.replace(old, "")
        marker = '\tif (strcmp(iname, "-") != 0) {'
        setup = (
            "\tif (MAX(ibs,obs)>2147483647UL-ibs || (skip && (unsigned "
            "long)skip>2147483647UL/ibs) || (seek && (unsigned long)seek>2147483647UL/obs)) "
            'eprintf("dd: size/offset exceeds HFS range\\n");\n'
            "\tlen = MAX(ibs,obs)+ibs; buf=emalloc(len);\n"
        )
        s = s.replace(marker, setup + marker, 1)
        s = s.replace("while (!eof) {", "while (!eof) {\n port_poll();").replace(
            "while (skip--) {", "while (skip--) {\n port_poll();"
        )
    if name == "cmp":
        s = s.replace("for (n = 1; ; n++) {", "for (n = 1; ; n++) {\n if (!(n & 255)) port_poll();")
    if name == "cksum":
        # Keep the CRC table address in a register on 68000; retain -Os for the rest of the port.
        signature = "static void\ncksum(int"
        assert s.count(signature) == 1
        s = s.replace(signature, 'static __attribute__((optimize("O2"))) void\ncksum(int')
        s = s.replace(
            "while ((n = read(fd, buf, sizeof(buf))) > 0) {",
            "while ((n = read(fd, buf, sizeof(buf))) > 0) {\n port_poll();",
        )
    if name == "tr":
        s = s.replace("read:\n", "read:\n\tport_poll();\n")
    if name == "tee":
        old = 'if (iflag && signal(SIGINT, SIG_IGN) == SIG_ERR)\n\t\teprintf("signal:");'
        assert old in s
        s = s.replace(old, 'if (iflag) enprintf(2, "tee: -i signal masking is not supported\\n");')
    if name == "tail":
        s = s.replace(
            "case 'm':\n\tcase 'n':",
            "case 'm': if (ARGC() == 'm') enprintf(2, \"tail: -m is not implemented on Clarice\\n\");\n\tcase 'n':",
        )
        start = s.index("for (p = buf + len - 2, left = count;")
        end = s.index("\n\t\t\tbreak;", start)
        s = (
            s[:start]
            + (
                "p = buf; left = count;\n"
                "            for (size_t at = len > 1 ? len - 1 : 0; at > 0;) {\n"
                "                if (buf[--at] == '\\n' && !--left) {p = buf + at + 1; break;}\n"
                "            }"
            )
            + s[end:]
        )
        s = s.replace("lseek(fd, SEEK_SET, 0)", "lseek(fd, 0, SEEK_SET)")
    if name == "sort":
        s = s.replace(
            "slinecmp(struct line *a, struct line *b)\n{",
            "slinecmp(struct line *a, struct line *b)\n{\n port_poll();",
        )
        s = s.replace(
            "static int\ncheck(FILE *fp", '#include "sort-spill.inc"\n\nstatic int\ncheck(FILE *fp'
        )
        s = s.replace("getlines(stdin, &linebuf);", "spill_add(stdin);").replace(
            "getlines(fp, &linebuf);", "spill_add(fp);"
        )
        start = s.index("\t\tqsort(linebuf.lines,")
        end = s.index("\n\t}\n\n\tif (fshut", start)
        s = (
            s[:start]
            + "\t\tspill_finish(ofp);\n\t\tif (ofp != stdout && fclose(ofp)) ret = 2;"
            + s[end:]
        )
        s = s.replace(
            'if ((len = getline(&prev.data, &prevsize, fp)) < 0)\n\t\t\teprintf("getline:");',
            (
                "if ((len = getline(&prev.data, &prevsize, fp)) < 0) { if (ferror(fp)) "
                'enprintf(2,"getline:"); free(prev.data); prev.data=NULL; prevsize=0; return 0; }'
            ),
        )
        s = s.replace(
            "\n\treturn 0;\n}\n\nstatic int\nparse_flags",
            '\n\tif (ferror(fp)) enprintf(2,"getline:");\n\treturn 0;\n}\n\nstatic int\nparse_flags',
        )
    if name in ("basename", "dirname"):
        s = "char *port_path_basename(char *); char *port_path_dirname(char *);\n" + s
        s = s.replace("p = basename(argv[0]);", "p = port_path_basename(argv[0]);").replace(
            "puts(dirname(argv[0]));", "puts(port_path_dirname(argv[0]));"
        )
    (out / f"{name}.c").write_text('#include "../../../src/help-output.h"\n' + s)
