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
/* A family flag alone would reject Monaco. For plain integer-width bitmaps,
   differing advances prove that the strike cannot be a terminal font. Leave
   unusual layouts, missing glyphs and equal widths to QuickDraw. */
static int bitmap_is_proportional(const unsigned char *p, unsigned long len) {
    if (len < 26 || (font_word(p) & 0xfffc) != 0x9000)
        return 0;
    unsigned first = font_word(p + 2), last = font_word(p + 4);
    if (first > ' ' || last < 'M' || last > 255 || (short)font_word(p + 10) > 0)
        return 0;

    /* owTLoc counts words from its own field. Check the bitmap and location
       table lengths before using it to index the offset/width pairs. */
    unsigned long table = 16 + 2UL * font_word(p + 16);
    /* The location table has an end offset after the missing glyph.
       The width table can end with the missing glyph itself. */
    unsigned long pairs = last - first + 2;
    unsigned long rows = font_word(p + 14), row_words = font_word(p + 24);
    if (!rows || !row_words || rows > 32767 || row_words > 32767 || table + 2 * pairs > len ||
        table != 26 + 2 * (rows * row_words + pairs + 1))
        return 0;
    const unsigned char *widths = p + table;
    unsigned space = font_word(widths + 2 * (' ' - first));
    unsigned capital_m = font_word(widths + 2 * ('M' - first));
    return space != 0xffff && capital_m != 0xffff && (space & 255) != (capital_m & 255);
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
