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
old = "if (regexec(&pnode->preg, buf, 0, NULL, 0) == 0) {"
new = (
    "int rc = regexec(&pnode->preg, buf, 0, NULL, 0);\n"
    "                if (rc != 0 && rc != REG_NOMATCH) {\n"
    '                    weprintf("regex execution failed (code %d)\\n", rc);\n'
    "                    return Error;\n"
    "                }\n"
    "                if (rc == 0) {"
)
assert old in text
text = text.replace(old, new)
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
        "grep [-EFHchilnqsvwx] [-e PATTERN] [-f FILE] [pattern] [file ...]\n"
        "Search data-fork text. With no files, or with -, read stdin.\n"
        "Options:\n"
        "  -E, -F\tExtended regular expressions or fixed text. Default: basic regular "
        "expressions.\n"
        "  -i, -v\tIgnore case or invert the match.\n"
        "  -n, -c, -l, -q\tShow line numbers, count matches, list filenames or suppress "
        "output. Last mode wins.\n"
        "  -w, -x\tMatch whole words or whole lines.\n"
        "  -H, -h\tAlways or never show filename prefixes. Last wins.\n"
        "  -s\tSuppress file errors.\n"
        "  -e PATTERN, -f FILE\tAdd patterns; repeat as needed.\n"
        "Use -- to end options. Recursive -r and GNU-only options are unsupported.\n"
        "Example: grep -n -e error -e warning logfile\n"
        "Status: 0 match, 1 no match, 2 error, 130 interrupted.\n"
    ),
    "sed": (
        "sed [-nE] [-e SCRIPT] [-f FILE] [script] [file ...]\n"
        "Edit text from data forks or stdin. Without -e/-f, the first operand is the "
        "script.\n"
        "Options:\n"
        "  -n\tSuppress automatic output.\n"
        "  -E, -r\tUse extended regular expressions.\n"
        "  -e SCRIPT, -f FILE\tAdd a script or script file. Repeat to combine scripts.\n"
        "Commands: a b c d D g G h H i l n N p P q r s t w x y = : { }.\n"
        "Addresses: line numbers, $, /BRE/ and ranges. Use ! to negate.\n"
        "Substitution flags: g, p, w file and occurrence counts. Quote scripts.\n"
        "Use -- to end options. No GNU -i; see the sed manual for grammar.\n"
        "Example: sed -n 1,10p file\n"
        "Status: 0 success, nonzero error, 130 interrupted.\n"
    ),
}
for name, help in helps.items():
    p = root / "work/build/ports" / f"{name}.c"
    s = p.read_text()
    marker = "main(int argc, char *argv[])\n{"
    assert marker in s
    usage, body = help.split("\n", 1)
    help = "Usage:\n  " + usage + "\n" + body.replace("Example: ", "Example:\n  ")
    s = s.replace(
        marker,
        marker
        + '\n if(argc==2&&!strcmp(argv[1],"--help"))return help_output(1, '
        + json.dumps(help)
        + ");",
    )
    p.write_text('#include "../../../src/help-output.h"\n' + s)
