/* IEEE CRC-32 for accidental corruption detection, not authentication.
 * Table belongs to the foreground operation, never the idle shell. */
#ifndef CLARICE_UPDATE_CRC32_H
#define CLARICE_UPDATE_CRC32_H
#include <stdint.h>
typedef struct {
    uint32_t value, table[256];
} UpdateCRC32;
static void update_crc32_init(UpdateCRC32 *c) {
    /* The CRC is linear in the input byte. Add one basis bit at a time. */
    uint32_t bit_crc = 0xedb88320UL;
    c->value = 0xffffffffUL;
    c->table[0] = 0;
    for (unsigned bit = 128; bit; bit >>= 1) {
        for (unsigned i = 0; i < 256; i += bit * 2)
            c->table[i + bit] = c->table[i] ^ bit_crc;
        bit_crc = (bit_crc >> 1) ^ ((bit_crc & 1) ? 0xedb88320UL : 0);
    }
}
static void update_crc32_bytes(UpdateCRC32 *c, const void *data, unsigned long n) {
    const unsigned char *p = data;
    uint32_t v = c->value;
#ifdef __m68k__
    /* The 68000 has a word-indexed addressing mode but no scaled index.
    Keep the high index bits clear and scale only its low word. */
    if (n) {
        unsigned long index, entry;
        __asm__ volatile("moveq #0,%3\n"
                         "1: move.b (%1)+,%3\n"
                         "eor.b %0,%3\n"
                         "add.w %3,%3\n"
                         "add.w %3,%3\n"
                         "move.l (%5,%3.w),%4\n"
                         "lsr.l #8,%0\n"
                         "eor.l %4,%0\n"
                         "clr.w %3\n"
                         "subq.l #1,%2\n"
                         "bne.s 1b"
                         : "+&d"(v), "+&a"(p), "+&d"(n), "=&d"(index), "=&d"(entry)
                         : "a"(c->table)
                         : "cc", "memory");
    }
#else
    while (n--)
        v = c->table[(v ^ *p++) & 255] ^ (v >> 8);
#endif
    c->value = v;
}
static uint32_t update_crc32_sum(const UpdateCRC32 *c) {
    return c->value ^ 0xffffffffUL;
}
#endif
