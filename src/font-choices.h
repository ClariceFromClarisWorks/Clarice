/* Inside Macintosh: Text, Font Manager, FamRec and FontAssoc tables.
   FOND positive sizes identify bitmap strikes; RealFont can also report outline
   sizes on later systems. Parse only the documented bounded association table. */
#ifndef CLARICE_FONT_CHOICES_H
#define CLARICE_FONT_CHOICES_H
static unsigned font_word(const unsigned char *p) {
    return ((unsigned)p[0] << 8) | p[1];
}
static int font_fond_choices(const unsigned char *p, unsigned long len, unsigned long *sizes,
                             int *fixed) {
    *sizes = 0;
    if (len < 54)
        return 0;
    unsigned long count = (unsigned long)font_word(p + 52) + 1;
    if (count > (len - 54) / 6)
        return 0;
    *fixed = (font_word(p) & 0x8000) != 0;
    for (unsigned long i = 0; i < count; i++) {
        const unsigned char *entry = p + 54 + i * 6;
        unsigned size = font_word(entry);
        if (size >= 6 && size <= 24 && !font_word(entry + 2))
            *sizes |= 1UL << (size - 6);
    }
    return 1;
}
static int font_nearest_size(unsigned long sizes, int old) {
    int best = old, distance = 25;
    for (int size = 6; size <= 24; size++)
        if (sizes & (1UL << (size - 6))) {
            int d = size > old ? size - old : old - size;
            if (d < distance) {
                best = size;
                distance = d;
            }
        }
    return best;
}
#endif
