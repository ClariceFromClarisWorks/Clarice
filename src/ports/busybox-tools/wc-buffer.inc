/* Adapted from BusyBox wc.c, Copyright (C) 2003 Manuel Novoa III.
 * GPL-2.0-or-later. Modified for Clarice on 2026-12-21. */
/* Clarice's byte-oriented BusyBox port. Consume each existing stdio span
 * once. getc still owns refills, EOF, cancellation and error reporting.
 * Keep the applet's printable ASCII, tab and vertical-tab width rules. */
for (;;) {
    int c = getc(fp);
    /* Like the upstream loop, finish the last word and line even if
     * the stream ended without a newline or with an input error. */
    if (c == EOF)
        goto finish_line;
    const unsigned char *p = fp->_p;
    int left = fp->_r;
    counts[WC_BYTES] += left + 1;
    fp->_p += left;
    fp->_r = 0;
    if (!(print_type & ((1 << WC_LINES) | (1 << WC_WORDS) | (1 << WC_LENGTH))))
        continue;

    for (;;) {
        /* Whitespace ends a word. Ignore other nonprinting bytes. */
        if ((unsigned char)(c - '!') <= '~' - '!') {
            /* Consume each printable byte once. The first nonprinting
               byte still belongs to this span and may finish the word. */
            in_word = 1;
            do {
                ++linepos;
                if (p == fp->_p)
                    goto span_done;
                c = *p++;
            } while ((unsigned char)(c - '!') <= '~' - '!');
        }
        if (c == ' ' || (unsigned char)(c - '\t') <= '\r' - '\t') {
            counts[WC_WORDS] += in_word;
            in_word = 0;
            if (c == ' ') {
                ++linepos;
            } else if (c == '\t') {
                linepos = (linepos | 7) + 1;
            } else {
            finish_line:
                if (linepos > counts[WC_LENGTH])
                    counts[WC_LENGTH] = linepos;
                if (c == EOF)
                    goto finish_file;
                if (c == '\n')
                    ++counts[WC_LINES];
                if (c != '\v')
                    linepos = 0;
            }
        }
        if (p == fp->_p)
            break;
        c = *p++;
    }
span_done:
    continue;
}
finish_file:
counts[WC_UNICHARS] = counts[WC_BYTES];
counts[WC_WORDS] += in_word;
if (ferror(fp)) {
    bb_simple_perror_msg(arg);
    status = EXIT_FAILURE;
}
