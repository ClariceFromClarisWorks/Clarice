#ifndef CLARICE_ARCHIVE_CODECS_H
#define CLARICE_ARCHIVE_CODECS_H
#include <stdio.h>
/* The caller owns the input stream. */
void *archive_lzw_open(FILE *);
int archive_lzw_read(void *, void *, int);
void archive_lzw_close(void *);
int archive_hqx_open(FILE *);
int archive_hqx_read(void *, int);
int archive_hqx_crc(void);
int archive_hqx_end(void);
#endif
