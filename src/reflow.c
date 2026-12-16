#include "reflow.h"
#include <string.h>
static void advance(TerminalReflow *out, int soft) {
    out->wraps[out->end & out->mask] = (unsigned char)soft;
    out->end++;
    out->column = 0;
    memset(out->lines[out->end & out->mask], 0, TERM_COLS);
    out->wraps[out->end & out->mask] = 0;
}
void terminal_reflow(TerminalReflow *out, const char lines[TERM_ROWS][TERM_COLS],
                     const unsigned char *wraps, long first, long last, long anchor, int width,
                     int retained) {
    out->end = out->anchor = 0;
    out->column = 0;
    memset(out->lines[0], 0, TERM_COLS);
    out->wraps[0] = 0;
    for (long row = first; row <= last; row++) {
        const char *s = lines[row & out->mask];
        int n = 0;
        while (n < TERM_COLS && s[n])
            n++;
        if (row == anchor)
            out->anchor = out->end + (out->column == width && n > 0);
        /* A source row contains no hard breaks. Copy through the next wrap in
     one span, preserving the original deferred wrap at exact-width endings. */
        for (int i = 0; i < n;) {
            if (out->column == width)
                advance(out, 1);
            int span = width - out->column;
            if (span > n - i)
                span = n - i;
            memcpy(out->lines[out->end & out->mask] + out->column, s + i, span);
            out->column += span;
            i += span;
        }
        if (row < last && !wraps[row & out->mask])
            advance(out, 0);
    }
    out->oldest = out->end - retained + 1;
    if (out->oldest < 0)
        out->oldest = 0;
    if (out->anchor < out->oldest)
        out->anchor = out->oldest;
}
