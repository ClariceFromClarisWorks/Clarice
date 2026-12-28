"""Preserve upstream awk; stage explicit System 6 adaptations separately."""

from pathlib import Path


def replace_expected(text, old, new, count=1):
    if text.count(old) != count:
        raise ValueError(f"upstream awk field handling changed near {old!r}")
    return text.replace(old, new)


root = Path(__file__).resolve().parents[1]
out = root / "work/build/awk"
out.mkdir(parents=True, exist_ok=True)
for p in (root / "src/vendor/awk").iterdir():
    if p.suffix not in (".c", ".h"):
        continue
    s = p.read_text()
    if p.name == "awk.h":
        s = s.replace("#define\tRECSIZE\t(8 * 1024)", "#define\tRECSIZE\t1024")
        s = replace_expected(
            s,
            "#define isnum(n)\t((n)->tval & NUM)",
            """/* Only fields produced by splitting input can carry this flag. */
#define FIELD_UNTYPED 02000
extern int port_awk_classify_field(Cell *field);
static inline int port_awk_types(Cell *cell)
{
    return (cell->tval & FIELD_UNTYPED) ? port_awk_classify_field(cell) : cell->tval;
}
#define isnum(n) (port_awk_types(n) & NUM)""",
        )
    if p.name == "b.c":
        s = (
            s.replace("state + 10;", "state + 3;")
            .replace("calloc(NCHARS, sizeof(gtte))", "calloc(8, sizeof(gtte))")
            .replace("allocated = NCHARS;", "allocated = 8;")
        )
    if p.name == "main.c":
        help = (
            "awk [--worker] [-F SEP] [-v NAME=VALUE] [-f FILE] [program] [file ...]\n"
            "Process records with One True Awk. Without -f, the first operand is the program. "
            "Input defaults to stdin; - also means stdin.\n"
            "\nOptions:\n"
            "  --worker\tFirst option only. Use 1536 KiB under local MultiFinder.\n"
            "  -F SEP\tSet the field separator FS.\n"
            "  -v NAME=VALUE\tAssign before BEGIN.\n"
            "  -f FILE\tRead a program file. Repeat to combine files.\n"
            "  --csv\tRead CSV records; do not set FS.\n"
            "  -safe\tDisable file output and unsafe features.\n"
            "  -d[N]\tEnable debugging.\n"
            "  -version, --version\tPrint the upstream version.\n"
            "Use -- to end options. NAME=VALUE file operands assign at that input position. "
            "ENVIRON contains exported variables.\n"
            "Records, fields and arrays grow with memory. Call depth is 64. File I/O uses data "
            "forks.\n"
            "No system(), command pipelines, child processes or GNU option parity.\n"
            "Example: awk -F: '{print $1}' file\n"
            "\nExit status: exit expression (default 0), nonzero error, 130 interrupted.\n"
        )
        import json

        s = s.replace(
            'WARNING("unknown option %s ignored", argv[1]);',
            'FATAL("unknown option %s; use --help", argv[1]);',
        )
        s = s.replace(
            'if (strcmp(argv[1], "-safe") == 0)\n\t\t\t\tsafe = true;',
            'if (strcmp(argv[1], "-safe") == 0)\n\t\t\t\tsafe = true;\n\t\t\telse FATAL("unknown option %s; use --help", argv[1]);',
        )
        usage, body = help.split("\n", 1)
        help = "Usage: " + usage + "\n\n" + body.replace("Example: ", "\nExample:\n  ")
        s = '#include "../../../src/help-output.h"\n' + s
        s = s.replace(
            "int main(int argc, char *argv[])\n{",
            'int main(int argc, char *argv[])\n{\n if(argc==2&&!strcmp(argv[1],"--help"))return help_output(1, '
            + json.dumps(help)
            + ");",
        )
        s = (
            s.replace('setlocale(LC_CTYPE, "");', "/* The port uses the C locale. */")
            .replace('setlocale(LC_NUMERIC, "C");', "")
            .replace("awk_mb_cur_max = MB_CUR_MAX;", "awk_mb_cur_max = 1;")
        )
        s = s.replace(
            "(void)signal(SIGFPE, fpecatch);",
            "/* Software floating point: math errors use errno. */",
        )
    if p.name == "run.c":
        s = s.replace(
            "snprintf(p, BUFSZ(p), fmt, (intmax_t) getfval(x))",
            "port_awk_integer(p, BUFSZ(p), fmt, (uintmax_t)(intmax_t)getfval(x))",
        ).replace(
            "snprintf(p, BUFSZ(p), fmt, (uintmax_t) getfval(x))",
            "port_awk_integer(p, BUFSZ(p), fmt, (uintmax_t)getfval(x))",
        )
        s = s.replace(
            "if (minlen > *psiz) {",
            (
                "if (minlen < 0 || quantum < 0 || (quantum && minlen > INT_MAX - quantum)) "
                'FATAL("Clarice: text buffer size overflow");\n'
                "\tif (minlen > *psiz) {"
            ),
        )
        s = s.replace(
            "Cell *execute(Node *u)\t/* execute a node of the parse tree */",
            (
                "static Cell *execute_impl(Node *u);\n"
                "Cell *execute(Node *u) {\n"
                " static unsigned depth;\n"
                " port_poll();\n"
                ' if (++depth > 64) FATAL("Clarice: expression/call depth exceeds 64");\n'
                " Cell *result=execute_impl(u); --depth; return result;\n"
                "}\n"
                "static Cell *execute_impl(Node *u)"
            ),
        )
        s = s.replace(
            "(void) fcntl(fileno(fp), F_SETFD, FD_CLOEXEC);",
            "(void) 0; /* No child process inherits file descriptors. */",
        )
        s = s.replace("for (a = u; ; a = a->nnext) {", "for (a = u; ; a = a->nnext) { port_poll();")
        # Resolve numeric attributes at consumption, after evaluating operands.
        # Either operand can run user code which splits a replacement record.
        s = replace_expected(
            s, "bool x_is_nan, y_is_nan;", "bool x_is_nan = false, y_is_nan = false;"
        )
        s = replace_expected(
            s,
            "x_is_nan = isnan(x->fval);\n\ty_is_nan = isnan(y->fval);\n\tif (x->tval&NUM && y->tval&NUM) {",
            "if (isnum(x) && isnum(y)) {\n\t\tx_is_nan = isnan(x->fval);\n\t\ty_is_nan = isnan(y->fval);",
        )
        s = replace_expected(
            s, "y->tval = x->tval & ~(CON|FLD|REC)", "y->tval = port_awk_types(x) & ~(CON|FLD|REC)"
        )
        s = replace_expected(
            s,
            "(y->tval & (STR|NUM)) == (STR|NUM)",
            "(port_awk_types(y) & (STR|NUM)) == (STR|NUM)",
            2,
        )
        s = replace_expected(s, "~(STR|NUM|DONTFREE)", "~(STR|NUM|DONTFREE|FIELD_UNTYPED)", 3)
    if p.name == "tran.c":
        # A write establishes its own type even if the input field was never read.
        s = replace_expected(s, "~(STR|CONVC|CONVO)", "~(STR|CONVC|CONVO|FIELD_UNTYPED)")
        s = replace_expected(
            s, "~(NUM|DONTFREE|CONVC|CONVO)", "~(NUM|DONTFREE|CONVC|CONVO|FIELD_UNTYPED)"
        )
    if p.name == "lib.c":
        field_builder = "void fldbld(void)"
        assert s.count(field_builder) == 1
        field_classifier = r"""/* Called only for complete, NUL-terminated fields. The upstream classifier
 * handles signed numbers, fractions, exponents and longer integers. */
static bool port_awk_field_number(const char *field, double *number)
{
    unsigned char first = (unsigned char)field[0];
    if (first > '9' && first <= 0x7f)
        return false;  /* Includes letters. Bare nan and inf are strings in awk. */

    if (first >= '0' && first <= '9') {
        unsigned value = first - '0';
        unsigned char next = (unsigned char)field[1];
        if (next != '\0') {
            if (next < '0' || next > '9' || field[2] != '\0')
                return is_number(field, number);
            value = value * 10 + (next - '0');
        }
        errno = 0;
        *number = (int)value;
        return true;
    }
    return is_number(field, number);
}

int port_awk_classify_field(Cell *field)
{
    double value;
    field->tval &= ~FIELD_UNTYPED;
    if (port_awk_field_number(field->sval, &value)) {
        field->fval = value;
        field->tval |= NUM;
    }
    return field->tval;
}

"""
        s = s.replace(field_builder, field_classifier + field_builder)
        # Mark only freshly split fields. Empty slots created by extending NF
        # and the separate $0 cell keep the type assigned by upstream.
        s = replace_expected(
            s, "fldtab[i]->tval = FLD | STR", "fldtab[i]->tval = FIELD_UNTYPED | FLD | STR", 5
        )
        eager_loop = """	for (j = 1; j <= lastfld; j++) {
		double result;

		p = fldtab[j];
		if(is_number(p->sval, & result)) {
			p->fval = result;
			p->tval |= NUM;
		}
	}
"""
        s = replace_expected(s, eager_loop, "")
        branch = "} else if (*rs && rs[1]) {"
        assert s.count(branch) == 1
        s = s.replace(
            branch,
            """} else if (rs[0] == '\\n' && !rs[1] && port_awk_buffered_line(inf, buf, bufsize)) {
\t\tisrec = true;
\t"""
            + branch,
        )
    if p.name == "math.c":
        s = (
            s.replace("feclearexcept(FE_ALL_EXCEPT);", "(void)0;")
            .replace("fetestexcept(FE_INVALID)", "0")
            .replace("fetestexcept(FE_DIVBYZERO | FE_OVERFLOW |\n\t    FE_UNDERFLOW)", "0")
        )
    if p.name in ("lex.c", "b.c", "lib.c"):
        # Poll loop-heavy parsing/matching as well as execution and stream refills.
        s = s.replace("for (;;) {", "for (;;) { port_poll();").replace(
            "while (1) {", "while (1) { port_poll();"
        )
    if p.name == "lex.c":
        s = s.replace(
            "int input(void)\t/* get next lexical input character */\n{",
            "int input(void)\t/* get next lexical input character */\n{\n port_poll();",
        )
    (out / p.name).write_text(s)
