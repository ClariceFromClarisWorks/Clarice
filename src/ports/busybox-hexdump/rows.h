/* SPDX-License-Identifier: GPL-2.0-only
 * Format a complete 16-byte row in one pass. On a 68000 the general
 * formatter costs more than reading the data, especially with -C.
 * BusyBox retains input, duplicate folding, tails and the final offset. */
static void hex_row(const unsigned char *data, unsigned long offset, int canonical) {
    static const char digits[] = "0123456789abcdef";
    char row[80]; /* -C has 78 visible characters, a newline and a terminator. */
    char *p = row + (canonical || offset >= 0x10000000UL ? 8 : 7);
    for (char *q = p; q != row; offset >>= 4)
        *--q = digits[offset & 15];
    for (int i = 0; i < 16; i++) {
        if (canonical && (i == 0 || i == 8))
            *p++ = ' ';
        if (canonical || !(i & 1))
            *p++ = ' ';
        *p++ = digits[data[i] >> 4];
        *p++ = digits[data[i] & 15];
    }
    if (canonical) {
        *p++ = ' ';
        *p++ = ' ';
        *p++ = '|';
        for (int i = 0; i < 16; i++)
            *p++ = isprint_asciionly(data[i]) ? data[i] : '.';
        *p++ = '|';
    }
    *p++ = '\n';
    *p = 0;
    fputs_stdout(row);
}
