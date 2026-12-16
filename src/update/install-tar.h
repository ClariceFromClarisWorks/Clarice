/* Restricted USTAR reader for the installer data fork. No links, extensions,
 * absolute paths or implicit directories: the producer emits regular files and
 * explicit parent directories only. Names are literal HFS components. */
#ifndef CLARICE_INSTALL_TAR_H
#define CLARICE_INSTALL_TAR_H
#include <stdint.h>
#include <string.h>

static int install_tar_octal(const unsigned char *p, unsigned n, uint32_t *out) {
    uint32_t value = 0;
    int digits = 0, ended = 0;
    for (unsigned i = 0; i < n; i++) {
        if (p[i] == 0 || p[i] == ' ') {
            if (digits)
                ended = 1;
        } else {
            if (ended || p[i] < '0' || p[i] > '7' || value > 0x0fffffffUL)
                return -50;
            value = value * 8 + p[i] - '0';
            digits = 1;
        }
    }
    *out = value;
    return digits ? 0 : -50;
}

/* Return 1 for an end block, 0 for a member, or a native error. */
static int install_tar_header(const unsigned char h[512], char name[101], uint32_t *size,
                              int *directory) {
    unsigned sum = 0, nonzero = 0;
    for (unsigned i = 0; i < 512; i++) {
        sum += i >= 148 && i < 156 ? ' ' : h[i];
        nonzero |= h[i];
    }
    if (!nonzero)
        return 1;
    uint32_t checksum;
    if (install_tar_octal(h + 148, 8, &checksum) || checksum != sum ||
        memcmp(h + 257,
               "ustar\0"
               "00",
               8) ||
        h[345] || h[157] || (h[156] != '0' && h[156] != '5') ||
        install_tar_octal(h + 124, 12, size) || *size > 16777216UL)
        return -50;
    *directory = h[156] == '5';
    unsigned n = 0, component = 0;
    while (n < 100 && h[n]) {
        unsigned char c = h[n];
        if (c == '/') {
            if (!component || component > 31 || (component == 1 && h[n - 1] == '.') ||
                (component == 2 && h[n - 1] == '.' && h[n - 2] == '.'))
                return -50;
            component = 0;
            name[n++] = ':';
        } else {
            if (c < 32 || c == ':' || c == 127)
                return -50;
            name[n++] = c;
            component++;
        }
    }
    if (!n || n == 100 || component > 31 || (component == 1 && name[n - 1] == '.') ||
        (component == 2 && name[n - 1] == '.' && name[n - 2] == '.'))
        return -50;
    if (*directory) {
        if (component || *size)
            return -50;
        n--;
    } else if (!component)
        return -50;
    name[n] = 0;
    return 0;
}
#endif
