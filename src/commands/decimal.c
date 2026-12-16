/* Exactly ten right-aligned bytes, for a 32-bit HFS fork-length column.
   Write digits directly into their final positions: no temporary string,
   length scan, reverse copy or separate padding copy. No trailing NUL.
   Once the quotient fits a word, stop repeating the high-word division setup. */
void format_decimal_field(char *out, unsigned long value) {
    char *p = out + 10;
#ifdef __m68k__
    unsigned short ten = 10;
#endif
    while (value > 65535UL) {
#ifdef __m68k__
        unsigned long high = value >> 16, low;
        __asm__("divu.w %1,%0" : "+d"(high) : "d"(ten) : "cc");
        low = (high & 0xffff0000UL) | (value & 65535UL);
        __asm__("divu.w %1,%0" : "+d"(low) : "d"(ten) : "cc");
        *--p = '0' + (low >> 16);
        value = ((high & 65535UL) << 16) | (low & 65535UL);
#else
        *--p = '0' + value % 10;
        value /= 10;
#endif
    }
    do {
#ifdef __m68k__
        __asm__("divu.w %1,%0" : "+d"(value) : "d"(ten) : "cc");
        *--p = '0' + (value >> 16);
        value &= 65535UL;
#else
        *--p = '0' + value % 10;
        value /= 10;
#endif
    } while (value);
    while (p > out)
        *--p = ' ';
}
