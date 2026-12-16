#ifndef CLARICE_PEER_RULE_H
#define CLARICE_PEER_RULE_H

#include <stdint.h>
#include <string.h>

/* Prefix zero is never an implicit wildcard. Match the network only for a
   new control connection. FTP data connections use the exact control peer. */
static inline int peer_matches(unsigned long base, unsigned short prefix, unsigned long other) {
    if (!prefix || prefix > 32 || !base || !other || other >= 0xe0000000UL)
        return 0;
    uint32_t mask = UINT32_MAX << (32 - prefix);
    return (other & mask) == base;
}

/* A full CIDR string can exceed the old 16-byte dialog field. Keep address
   and prefix separate. Reject a host with a shorter prefix rather than
   silently admitting other addresses by rounding it down. */
static inline int peer_parse(const char *input, char address[16], unsigned short *prefix) {
    const char *p = input;
    uint32_t base = 0;
    for (int i = 0; i < 4; ++i) {
        if (i && *p++ != '.')
            return 0;
        unsigned value = 0, digits = 0;
        while (*p >= '0' && *p <= '9') {
            value = value * 10 + *p++ - '0';
            if (++digits > 3 || value > 255)
                return 0;
        }
        if (!digits)
            return 0;
        base = (base << 8) | value;
    }
    size_t n = p - input;
    unsigned bits = 32;
    if (*p == '/') {
        ++p;
        if (*p < '1' || *p > '9')
            return 0;
        bits = 0;
        while (*p >= '0' && *p <= '9') {
            bits = bits * 10 + *p++ - '0';
            if (bits > 32)
                return 0;
        }
    }
    if (*p || !peer_matches(base, bits, base))
        return 0;
    memcpy(address, input, n);
    address[n] = 0;
    *prefix = bits;
    return 1;
}

#endif
