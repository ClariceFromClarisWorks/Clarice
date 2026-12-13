/* BSD compress decoding, at StuffIt's fixed 14-bit maximum. The caller
 * supplies a bounded stream with a synthetic .Z header. No temporary file. */
#include "codecs.h"
#include <stdint.h>
#include <sys/types.h>
#include "../../vendor/bsd-stuffit/zopen.c"
extern void *cli_alloc(unsigned long);
extern void cli_free(void *);
void *archive_lzw_open(FILE *input) {
    struct s_zstate *zs = cli_alloc(sizeof *zs);
    if (zs) {
        memset(zs, 0, sizeof *zs);
        fp = input;
        state = S_START;
    }
    return zs;
}
int archive_lzw_read(void *decoder, void *bytes, int requested) {
    return zread(decoder, bytes, requested);
}
void archive_lzw_close(void *decoder) {
    cli_free(decoder);
}
