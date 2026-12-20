#ifndef CLARICE_REFLOW_H
#define CLARICE_REFLOW_H
#define TERM_ROWS 128
#define TERM_COLS 132
/* History uses at most 130 cells plus a NUL. Remember which rows may
   break at spaces when resized, leaving cursor-addressed text alone. */
#define TERM_LAYOUT (TERM_COLS - 1)
enum { TERM_FIXED, TERM_PROSE, TERM_POSITIONED };
int terminal_carry(char *previous, char *next, int width, char incoming);
typedef struct {
    char (*lines)[TERM_COLS];
    unsigned char *wraps;
    unsigned mask;
    long end, oldest, anchor;
    int column;
} TerminalReflow;
void terminal_reflow(TerminalReflow *, const char[TERM_ROWS][TERM_COLS], const unsigned char *,
                     long, long, long, int, int);
#endif
