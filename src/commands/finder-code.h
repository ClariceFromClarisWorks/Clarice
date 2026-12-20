#ifndef CLARICE_FINDER_CODE_H
#define CLARICE_FINDER_CODE_H
#include <string.h>

/* Signatures are four case-sensitive bytes, including spaces. */
static inline int parse_finder_code(const char *s, unsigned long *n) {
    if (strlen(s) != 4)
        return 0;
    *n = 0;
    for (int i = 0; i < 4; i++)
        *n = (*n << 8) | (unsigned char)s[i];
    return 1;
}

/* Preserve every byte of a Finder signature in printable output. */
static inline void code4(unsigned long value, char text[17]) {
    static const char hex[] = "0123456789ABCDEF";
    unsigned used = 0;
    for (unsigned i = 0; i < 4; i++) {
        unsigned char c = value >> (24 - 8 * i);
        if (c >= 32 && c < 127 && c != '\'' && c != '\\')
            text[used++] = c;
        else {
            text[used++] = '\\';
            text[used++] = 'x';
            text[used++] = hex[c >> 4];
            text[used++] = hex[c & 15];
        }
    }
    text[used] = 0;
}

#endif
