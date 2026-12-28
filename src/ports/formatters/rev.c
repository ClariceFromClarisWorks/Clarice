/* Adapted 2026-12-23 from Toybox rev.c at 6a0c0ef5eeb2c43e4feef9781398c1718b8bddcb.
 * Copyright 2012 Elie De Brauwer <eliedebrauwer@gmail.com>
 * See licenses/toybox-rev.txt.
 * Byte-preserving CLX adaptation. See THIRD_PARTY.md. */
#include "encoding.h"
#define COMMAND "rev"
#define TAKES_VALUE ""
#define HELP "Usage: rev [-B] [FILE ...]\nReverse each line, keeping its original newline.\n" TEXT_MODE "Example: echo abc | rev\n"
#include "filter.h"
static void option(char key, const char *arg) {
    if (key != 'B')
        invalid();
    bytes = 1;
}
static void process(char *s, size_t n, int lf) {
    /* Reverse each encoded unit before reversing the full line. */
    for (size_t i = 0; i < n;) {
        unsigned k = unit(s + i, n - i);
        for (unsigned j = 0; j < k / 2; j++) {
            char t = s[i + j];
            s[i + j] = s[i + k - 1 - j];
            s[i + k - 1 - j] = t;
        }
        i += k;
        port_poll();
    }
    for (size_t i = 0; i < n / 2; i++) {
        char t = s[i];
        s[i] = s[n - 1 - i];
        s[n - 1 - i] = t;
        port_poll();
    }
    out(s, n);
}
