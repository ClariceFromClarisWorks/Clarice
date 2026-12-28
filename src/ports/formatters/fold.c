/* Adapted 2026-12-23 from sbase fold.c, using the last blank to wrap words.
 * sbase c546c3a5724c81cee9a11d816a38ccdf17472129. See ../../vendor/sbase/LICENSE.
 * Byte-preserving CLX adaptation. See THIRD_PARTY.md. */
#include "encoding.h"
#define COMMAND "fold"
#define NUMERIC 'w'
#define TAKES_VALUE "w"
#define HELP "Usage: fold [-bsB] [-w WIDTH] [FILE ...]\nWrap long lines at 80 columns. Tabs stop every eight columns. Backspace moves left and CR returns to column zero.\n" \
"  -w WIDTH\tSet the number of columns.\n  -s\tPrefer a break after a space or tab.\n  -b\tCount bytes, including controls. May split UTF-8.\n" TEXT_MODE "Example: fold -sw 66 notes\n"
#include "filter.h"
static size_t width = 80;
static int split, raw;
static void option(char key, const char *arg) {
    switch (key) {
        case 'b':
            raw = bytes = 1;
            break;
        case 'B':
            bytes = 1;
            break;
        case 's':
            split = 1;
            break;
        case 'w':
            width = number(arg, 1, LONG_MAX);
            break;
        default:
            invalid();
    }
}
static void process(char *s, size_t n, int lf) {
    size_t start = 0, blank = 0, col = 0, i = 0;
    while (i < n) {
        unsigned len = unit(s + i, n - i);
        size_t next = col + 1;
        if (!raw) {
            if (s[i] == '\t')
                next = col + 8 - col % 8;
            if (s[i] == '\b')
                next = col ? col - 1 : 0;
            if (s[i] == '\r')
                next = 0;
        }
        if (next > width && i > start) {
            size_t end = blank > start ? blank : i;
            out(s + start, end - start);
            out("\n", 1);
            start = i = end;
            col = blank = 0;
            continue;
        }
        if (split && (s[i] == ' ' || s[i] == '\t'))
            blank = i + 1;
        i += len;
        col = next;
        port_poll();
    }
    out(s + start, n - start);
}
