/* Adapted 2026-12-23 from sbase expand.c and unexpand.c. The expand span path follows BusyBox 1.37.0.
 * sbase c546c3a5724c81cee9a11d816a38ccdf17472129. See ../../vendor/sbase/LICENSE.
 * BusyBox coreutils/expand.c, David MacKenzie.
 * Copyright (C) 89, 91, 1995-2006 Free Software Foundation, Inc.
 * Licensed under GPLv2 or later. See licenses/busybox/LICENSE.
 * Byte-preserving CLX adaptation. See THIRD_PARTY.md. */
#include "encoding.h"
#define NUMERIC 't'
#define TAKES_VALUE "t"
#if EXPAND
#define COMMAND "expand"
#define HELP "Usage: expand [-iB] [-t STOPS] [FILE ...]\nReplace tabs with spaces. Backspace moves left one column.\n  -i\tOnly expand initial spaces and tabs.\n" STOPS TEXT_MODE "Example: expand -t 4 source\n"
#else
#define COMMAND "unexpand"
#define HELP "Usage: unexpand [-aB] [-t STOPS] [FILE ...]\nCompress leading blanks into tabs. Backspace moves left one column.\n  -a\tAlso compress blanks between words. Implied by -t.\n" STOPS TEXT_MODE "Example: unexpand -a notes\n"
#endif
#define STOPS "  -t STOPS\tUse a repeating width (default 8) or an increasing list like 4,8,16. Later tabs advance one space.\n"
#include "filter.h"
static unsigned long standard = 8, *stops = &standard;
static size_t count = 1;
static int initial = !EXPAND;
static void option(char key, const char *arg) {
    if (key == 'B') {
        bytes = 1;
        return;
    }
    if (EXPAND && key == 'i') {
        initial = 1;
        return;
    }
    if (!EXPAND && key == 'a') {
        initial = 0;
        return;
    }
    if (key != 't' || !*arg)
        invalid();
    if (!EXPAND)
        initial = 0;
    if (stops != &standard)
        free(stops);
    count = 0;
    stops = calloc(strlen(arg) + 1, sizeof(*stops));
    if (!stops)
        fail("out of memory");
    while (*arg) {
        char *end;
        if (*arg < '0' || *arg > '9')
            invalid();
        errno = 0;
        long n = strtol(arg, &end, 10);
        if (errno || n < 1 || (count && n <= stops[count - 1]))
            invalid();
        stops[count++] = n;
        if (!*end)
            break;
        if (*end != ',' && *end != ' ' && *end != '\t')
            invalid();
        arg = end + 1;
        while (*arg == ' ' || *arg == '\t')
            ++arg;
        if (!*arg)
            invalid();
    }
}
static size_t next_stop(size_t col) {
    if (count == 1)
        return col + (stops[0] - col % stops[0]);
    for (size_t i = 0; i < count; i++)
        if (col < stops[i])
            return stops[i];
    return col + 1;
}
static void process(char *s, size_t n, int lf) {
    size_t col = 0, start = 0;
    for (size_t i = 0; i < n;) {
        char ch = s[i];
        port_poll();
        if (initial && ch != ' ' && ch != '\t')
            break;
#if EXPAND
        if (ch == '\t') {
            size_t next = next_stop(col);
            out(s + start, i - start);
            start = i + 1;
            repeat(' ', next - col);
            col = next;
            ++i;
            continue;
        }
#else
        if (ch == ' ' || ch == '\t') {
            out(s + start, i - start);
            size_t from = col;
            while (i < n && (s[i] == ' ' || s[i] == '\t')) {
                if (s[i] == '\t')
                    col = next_stop(col);
                else
                    ++col;
                ++i;
                port_poll();
            }
            while (from < col) {
                size_t stop = next_stop(from);
                if (stop > col)
                    break;
                if (stop - from == 1 && from + 1 == col && s[i - 1] == ' ')
                    break;
                /* After the last explicit stop a tab would only replace one space. */
                if (count > 1 && from >= stops[count - 1])
                    break;
                if (count == 1 && stops[0] == 1)
                    break;
                out("\t", 1);
                from = stop;
                port_poll();
            }
            repeat(' ', col - from);
            start = i;
            continue;
        }
#endif
        unsigned len = unit(s + i, n - i);
        col = ch == '\b' ? (col ? col - 1 : 0) : col + 1;
        i += len;
    }
    out(s + start, n - start);
}
