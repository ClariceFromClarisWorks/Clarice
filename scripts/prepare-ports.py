"""Keep upstream source pristine; stage the documented cooperative poll hooks."""

from pathlib import Path

root = Path(__file__).resolve().parents[1]
for name in ("regcomp.c", "regexec.c"):
    text = (root / "src/vendor/musl-regex" / name).read_text()
    # The central parser/executor loops poll even without stream I/O.
    text = text.replace("for (;;) {", "for (;;) { port_poll();")
    text = text.replace("while (1)\n", "while (1)\n")
    import re

    text = re.sub(r"(while \(1\)\s*\{)", r"\1 port_poll();", text)
    text = re.sub(
        r"(while \(status == REG_OK && tre_stack_num_objects\(stack\) > bottom\)\s*\{)",
        r"\1 port_poll();",
        text,
    )
    (root / "work/build/ports" / name).write_text(text)

text = (root / "src/vendor/sbase/grep.c").read_text()
# Keep sbase option and pattern ownership. Add context and match range
# handling in the adapted file loop rather than editing the upstream file.
start = text.index("static int\ngrep(FILE *fp, const char *str)")
end = text.index("static void\nusage(void)", start)
text = text[:start] + text[end:]
text = text.replace(
    "static void\nusage(void)",
    '#include "../../../src/ports/grep-walk.inc"\n'
    '#include "../../../src/ports/grep-lines.inc"\n\nstatic void\nusage(void)',
)
text = text.replace(
    "case 'E':",
    """
    case 'A':
        after_count = grep_count(EARGF(usage()));
        break;
    case 'B':
        before_count = grep_count(EARGF(usage()));
        break;
    case 'C':
        before_count = after_count = grep_count(EARGF(usage()));
        break;
    case 'm':
        match_limit = grep_count(EARGF(usage()));
        break;
    case 'o':
        only_matches = 1;
        break;
    case 'r':
        recursive = 1;
        break;
    case 'E':""",
)
text = text.replace(
    "if (!Fflag)\n\t\t/* Compile",
    "check_literal();\n    if (only_matches) flags &= ~REG_NOSUB;\n    if (!Fflag)\n\t\t/* Compile",
)
text = text.replace("int m, flags", "int flags")
text = text.replace("[-EFHchilnqsvwx]", "[-EFHchilnoqrsvwx] [-A N] [-B N] [-C N] [-m N]")
# Simple command-line patterns do not need a FILE or a getline buffer.
for arg in ("arg", "argv[0]"):
    start = text.index(f"if (!(fp = fmemopen({arg},")
    end = text.index(f"efshut(fp, {arg});", start) + len(f"efshut(fp, {arg});")
    text = text[:start] + f"add_argument({arg});" + text[end:]
start = text.index("if (argc == 0) {", text.index("many = (argc > 1);"))
end = text.index("if (fshut(stdin", start)
text = text[:start] + """
    if (!argc && recursive)
        search_tree(".", &match);
    else if (!argc)
        match = grep(stdin, "<stdin>");
    for (; *argv; argv++) {
        if (!strcmp(*argv, "-"))
            search_input(stdin, "<stdin>", &match);
        else if (recursive)
            search_tree(*argv, &match);
        else
            search_file(*argv, &match);
    }
    """ + text[end:]
(root / "work/build/ports/grep.c").write_text(text)

text = (root / "src/vendor/sbase/sed.c").read_text()
old = "for (pc = prog; !gflags.halt; pc++)\n\t\tpc->fninfo->fn(pc);"
assert old in text
text = text.replace(old, "for (pc = prog; !gflags.halt; pc++) { port_poll(); pc->fninfo->fn(pc); }")
# Store the fast-path length in the existing substitution flags. Keep an
# ordinary compiled regex for addresses, // reuse, and all fallback inputs.
flags = "unsigned int  p:1;"
assert text.count(flags) == 1
text = text.replace(flags, "unsigned int  p:1, literal_length:4;")
start = text.index("static char *\nget_s_arg(")
text = text[:start] + (root / "src/ports/sed-literal.inc").read_text() + "\n" + text[start:]
start = text.index("c->u.s.re = emalloc(")
end = text.index(";", text.index("eregcomp(c->u.s.re", start)) + 1
text = (
    text[:start]
    + "c->u.s.re = compile_substitution_regex(&c->u.s, s, gflags.E ? REG_EXTENDED : 0);"
    + text[end:]
)
# Keep upstream pristine. Substitution has one append-only output buffer.
start = text.index("static void\ncmd_s(Cmd *c)")
end = text.index("\nstatic void", start + 1)
body = text[start:end]
body = body.replace("*genbuf.str = '\\0';", "*genbuf.str = '\\0';\n\tsize_t generated = 0;")
body = body.replace(
    "while (!qflag && !regexec(re, s, plen, pmatch, cflags)) {",
    "while (!qflag && !regexec(re, s, plen, pmatch, cflags)) { port_poll();",
)
body = body.replace("strnacat(&genbuf, ", "substitution_append(&genbuf, &generated, ")
body = body.replace(
    "stracat(&genbuf, s);", "substitution_append(&genbuf, &generated, s, strlen(s));"
)
body = body.replace(
    "s += pmatch[0].rm_eo;\n\t}",
    "s += pmatch[0].rm_eo;\n\t\tif (c->u.s.occurrence && matches >= c->u.s.occurrence) break;\n\t}",
)
body = body.replace(
    "s = patt.str;", "s = patt.str;\n\tconst char *literal = substitution_literal(&c->u.s, s);"
)
body = body.replace(
    "!regexec(re, s, plen, pmatch, cflags)",
    "(literal ? literal_match(s, literal, c->u.s.literal_length, pmatch) : !regexec(re, s, plen, pmatch, cflags))",
)
assert "substitution_literal(&c->u.s, s)" in body and "literal_match(s, literal," in body
assert "size_t generated = 0" in body and "substitution_append" in body
text = text[:start] + (root / "src/ports/sed-append.inc").read_text() + "\n" + body + text[end:]
# Limit the new write path to a named text input. Preserve the ordinary
# stream path and direct all output commands (including = and l) together.
i = text.index("static int      ret;")
i = text.index("\n", i)
text = text[:i] + '\n#include "../../../src/ports/sed-edit.inc"\n' + text[i:]
text = text.replace("case 'n':\n\t\tgflags.n", """case 'i':
        if (argv[0][1])
            eprintf("-i requires a separate argument, no suffix\\n");
        editing = 1;
        break;
    case 'n':
        gflags.n""")
text = text.replace("compile(arg,", "options_left = argv + 1;\n        compile(arg,")
text = text.replace('if (!(w->file =', 'if (edit_pending())\n        leprintf("-i does not support w");\n    if (!(w->file =')
text = text.replace("fshut(file, \"<file>\");", 'ret |= fshut(file, "<file>");')
text = text.replace("if (s->str[--len]", r"""if (editing && f == file && (s->str[len-1] != '\n' || memchr(s->str, 0, len)))
        eprintf("-i requires newline-terminated text without NUL bytes\n");
    if (s->str[--len]""")
# Refuse to build if an upstream change skipped a safety hook.
assert text.count("options_left = argv + 1;") == 2
for marker in ("if (edit_pending())", "editing && f == file", "ret |= fshut(file,", "editing = 1;"):
    assert marker in text
text = text.replace("stdout", "sed_output")
text = re.sub(r'\bprintf\(', 'fprintf(sed_output, ', text)
i = text.index("files = argv;")
j = text.index("return ret;", i)
text = text[:i] + """files = argv;
    if (editing) {
        edit_document(argv);
    } else {
        sed_output = stdout;
        run();
        ret |= fshut(stdin, "<stdin>") | fshut(stdout, "<stdout>");
    }
    """ + text[j:]
text = "#include <stdint.h>\n" + text
(root / "work/build/ports/sed.c").write_text(text)

# Diagnostic output itself may alter errno in pinned newlib. Preserve the cause.
text = (root / "src/vendor/sbase/libutil/eprintf.c").read_text()
text = text.replace('#include "../util.h"', '#include "util.h"')
text = "#include <errno.h>\n" + text
text = text.replace(
    "xvprintf(const char *fmt, va_list ap)\n{",
    "xvprintf(const char *fmt, va_list ap)\n{\n\tint saved_errno = errno;",
)
text = text.replace("\t\tperror(NULL);", "\t\terrno = saved_errno;\n\t\tperror(NULL);")
(root / "work/build/ports/eprintf.c").write_text(text)

# Explicit long help without changing the preserved upstream source files.
import json

helps = {
    "grep": (
        "grep [-EFHchilnoqrsvwx] [-m N] [-A N] [-B N] [-C N] [-e PATTERN] [-f FILE] [pattern] [file ...]\n"
        "Search data-fork text. Supply a pattern unless using -e or -f. "
        "Read stdin with - or without files (except -r).\n"
        "\nOptions:\n"
        "  -E, -F\tExtended regular expressions or fixed text. Default: basic regular "
        "expressions.\n"
        "  -i, -v\tIgnore case or invert the match.\n"
        "  -n, -c, -l, -q\tNumber lines, count selected lines per input, list filenames "
        "or suppress output. Last mode wins.\n"
        "  -w, -x\tMatch whole words or whole lines.\n"
        "  -H, -h\tAlways or never show filename prefixes. Last wins.\n"
        "  -s\tSuppress file errors.\n"
        "  -e PATTERN, -f FILE\tAdd patterns; repeat as needed.\n"
        "  -o\tPrint each nonempty match. Ignore context.\n"
        "  -m N\tSelect at most N lines per input file.\n"
        "  -A N, -B N, -C N\tShow N lines after, before or on both sides.\n"
        "  -r\tSearch directories (default .). Skip links found inside them.\n"
        "Use -- to end options. Explicit file and directory arguments follow links.\n"
        "Example: grep -n -e error -e warning logfile\n"
        "\nExit status: 0 match, 1 no match, 2 error, 130 interrupted.\n"
    ),
    "sed": (
        "sed [-nE] [-e SCRIPT] [-f FILE] [script] [file ...]\n"
        "       sed -i [-nE] [-e SCRIPT] [-f FILE] [script] file\n"
        "\n"
        "Edit text from data forks or stdin. Without -e or -f, supply a script first. "
        "Preview on stdout before replacing a file.\n"
        "  sed 's/old/new/g' notes\n"
        "\nOptions:\n"
        "  -i\tReplace one existing regular file. Each line must end in LF. "
        "No NUL bytes, links, w commands or backup suffixes.\n"
        "  -n\tSuppress automatic output.\n"
        "  -E, -r\tUse extended regular expressions.\n"
        "  -e SCRIPT, -f FILE\tAdd a script or script file. Repeat to combine scripts.\n"
        "Commands: a b c d D g G h H i l n N p P q r s t w x y = : { }.\n"
        "Addresses: line numbers, $, /BRE/ and ranges. Use ! to negate.\n"
        "Substitution flags: g, p, w file and occurrence counts. Quote scripts.\n"
        "Use -- to end options. Keep -i separate.\n"
        "Example: sed -i 's/old/new/g' notes\n"
        "\nExit status: 0 success, nonzero error, 130 interrupted.\n"
    ),
}
for name, help in helps.items():
    p = root / "work/build/ports" / f"{name}.c"
    s = p.read_text()
    marker = "main(int argc, char *argv[])\n{"
    assert marker in s
    usage, body = help.split("\n", 1)
    help = "Usage: " + usage + "\n\n" + body.replace("Example: ", "\nExample:\n  ")
    s = s.replace(
        marker,
        marker
        + '\n if(argc==2&&!strcmp(argv[1],"--help"))return help_output(1, '
        + json.dumps(help)
        + ");",
    )
    p.write_text('#include "../../../src/help-output.h"\n' + s)
