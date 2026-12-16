#pragma once
#include "../compat.h"
#ifndef __dead
#define __dead __attribute__((noreturn))
#endif
#define main netbsd_sort_main
const char *getprogname(void);
void setprogname(const char *);
#define __arraycount(a) (sizeof(a)/sizeof(*(a)))
#ifndef __UNCONST
#define __UNCONST(a) ((void *)(const void *)(a))
#endif
void *erealloc(void *, size_t);
FILE *study_sort_open(const char *, const char *);
FILE *sort_stage(const char *, void **);
void sort_finish(FILE *, void *, const char *);
int study_sort_close(FILE *);
#undef fopen
#define fopen study_sort_open
#undef fclose
#define fclose study_sort_close
#ifndef _PATH_TMP
#define _PATH_TMP "/tmp"
#endif

void study_sort_rewind(FILE *);
#define rewind study_sort_rewind

int sort_asprintf(char **, const char *, ...);
#define asprintf sort_asprintf
