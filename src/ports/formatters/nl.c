/* Adapted 2026-12-23 from sbase nl.c, using the pager's OpenBSD regular expressions.
 * sbase c546c3a5724c81cee9a11d816a38ccdf17472129. See ../../vendor/sbase/LICENSE.
 * Byte-preserving CLX adaptation. See THIRD_PARTY.md. */
#define COMMAND "nl"
#define TAKES_VALUE "bhfdilsvnw"
#define HELP "Usage: nl [OPTIONS] [FILE ...]\nNumber nonempty lines starting at 1. LF separates lines.\n" \
"  -b STYLE\tBody style. Use a for all lines, t for nonempty lines, n for none or pPATTERN for a basic regular expression.\n" \
"  -h STYLE, -f STYLE\tHeader and footer styles (default n).\n" \
"  -d PAIR\tPage marker (default \\:). Repeat three times for a header, twice for a body or once for a footer.\n" \
"  -p\tKeep counting across pages.\n  -l N\tIn style a, number every Nth consecutive empty line.\n" \
"  -v N, -i N\tFirst number and increment (both default 1).\n  -w N\tMinimum field width (default 6).\n" \
"  -n FORMAT\tUse ln for left, rn for right or rz for zero padding.\n  -s TEXT\tSeparator after number (default tab).\nExample: nl -ba -w3 notes\n"
#include "filter.h"
#include <regex.h>
static char page[2] = {'\\', ':'};
static char style[3] = {'n', 't', 'n'};
static regex_t match[3];
static const char *sep = "\t", *format = "%*ld";
static int section = 1, width = 6, keep;
static long first = 1, value = 1, step = 1, group = 1, blanks;
static int overflow;
static void option(char key, const char *arg) {
    switch (key) {
        case 'p':
            keep = 1;
            break;
        case 'b':
        case 'h':
        case 'f': {
            int k = key == 'b' ? 1 : key == 'h' ? 2 : 0;
            if (style[k] == 'p')
                regfree(match + k);
            if (*arg == 'p') {
                if (regcomp(match + k, arg + 1, REG_NOSUB))
                    invalid();
            } else if (!*arg || arg[1] || !strchr("atn", *arg))
                invalid();
            style[k] = *arg;
            break;
        }
        case 'd':
            if (!arg[0] || strlen(arg) > 2)
                invalid();
            page[0] = arg[0];
            page[1] = arg[1] ? arg[1] : ':';
            break;
        case 's':
            sep = arg;
            break;
        case 'v':
            first = value = number(arg, LONG_MIN, LONG_MAX);
            break;
        case 'i':
            step = number(arg, LONG_MIN, LONG_MAX);
            break;
        case 'l':
            group = number(arg, 1, LONG_MAX);
            break;
        case 'w':
            width = number(arg, 1, INT_MAX);
            break;
        case 'n':
            if (!strcmp(arg, "rn"))
                format = "%*ld";
            else if (!strcmp(arg, "ln"))
                format = "%-*ld";
            else if (!strcmp(arg, "rz"))
                format = "%0*ld";
            else
                invalid();
            break;
        default:
            invalid();
    }
}
static int marker(const char *s, size_t n) {
    if (n < 2 || n > 6 || (n % 2))
        return 0;
    for (size_t i = 0; i < n; i += 2)
        if (memcmp(s + i, page, 2))
            return 0;
    int next = n / 2 - 1;
    if (!keep && next >= section) {
        value = first;
        overflow = 0;
    }
    section = next;
    blanks = 0;
    return 1;
}
static void process(char *s, size_t n, int lf) {
    if (marker(s, n))
        return;
    int print = 0;
    char rule = style[section];
    if (n)
        blanks = 0;
    switch (rule) {
        case 't':
            print = n != 0;
            break;
        case 'a':
            if (n || ++blanks == group) {
                print = 1;
                blanks = 0;
            }
            break;
    }
    if (rule == 'p') {
        if (memchr(s, 0, n))
            fail("NUL in pattern input");
        int rc = regexec(match + section, s, 0, NULL, 0);
        if (rc && rc != REG_NOMATCH)
            fail("pattern match failed");
        print = !rc;
    }
    if (print) {
        if (overflow)
            fail("line number overflow");
        if (fprintf(stdout, format, width, value) < 0)
            fail("write failed");
        out(sep, strlen(sep));
        overflow = (step > 0 && value > LONG_MAX - step) || (step < 0 && value < LONG_MIN - step);
        if (!overflow)
            value += step;
    } else
        repeat(' ', width + strlen(sep));
    out(s, n);
}
