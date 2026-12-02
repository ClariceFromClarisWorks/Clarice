#ifndef CLARICE_NAME_COLUMNS_H
#define CLARICE_NAME_COLUMNS_H
/* One row-major grid for a listing, including directory suffixes. */
static int name_columns(int longest, int width) {
    if (width < 1 || longest >= width)
        return 1;
    unsigned n = ((unsigned)width + 2) / ((unsigned)longest + 2);
    return n > 0 ? n : 1;
}
#endif
