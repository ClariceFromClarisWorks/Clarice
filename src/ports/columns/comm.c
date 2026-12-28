/* Adapted 2026-12-23 from sbase comm.c at c546c3a5724c81cee9a11d816a38ccdf17472129.
 * Copyright the sbase contributors. See ../../vendor/sbase/LICENSE.
 * Clarice uses byte-preserving CLX streams and checks read and write errors. */
#define COMMAND "comm"
#define HELP "Usage: comm [-123] FILE1 FILE2\n" \
"Compare two files ordered by sort. Only one may be stdin. Output has three tab-separated columns for lines only in FILE1, only in FILE2 and in both.\n" \
"  -1\tHide lines only in FILE1.\n  -2\tHide lines only in FILE2.\n  -3\tHide lines common to both.\n" \
"Example: comm -12 old new  (show shared lines)\n"
#include "common.h"
typedef struct {
    char *data;
    size_t capacity, length;
} Line;
static int read_line(FILE *fp, Line *line) {
    ssize_t n = getline(&line->data, &line->capacity, fp);
    if (ferror(fp))
        problem("read failed");
    if (n < 0)
        return 0;
    line->length = n - (n && line->data[n - 1] == '\n');
    return 1;
}
static int compare(const Line *a, const Line *b) {
    size_t n = a->length < b->length ? a->length : b->length;
    int order = memcmp(a->data, b->data, n);
    return order ? order : (a->length > b->length) - (a->length < b->length);
}
static void emit(int column, Line *line, int show) {
    if (!(show & (1 << column)))
        return;
    for (int i = 0; i < column; ++i)
        if (show & (1 << i))
            output("\t", 1);
    output(line->data, line->length);
    output("\n", 1);
}
static void merge(FILE **fp, int show) {
    Line line[2] = {{0}};
    /* Advance both inputs after a match, otherwise just the smaller one. */
    int diff = 0, have[2] = {0};
    for (;;) {
        for (int i = 0; i < 2; ++i) {
            if (diff && i == (diff < 0))
                continue;
            have[i] = read_line(fp[i], &line[i]);
        }
        if (!have[0] || !have[1])
            break;
        diff = compare(&line[0], &line[1]);
        emit(!diff ? 2 : diff > 0, &line[diff > 0], show);
    }
    for (int i = 0; i < 2; i++)
        while (have[i]) {
            emit(i, &line[i], show);
            have[i] = read_line(fp[i], &line[i]);
        }
    for (int i = 0; i < 2; i++)
        free(line[i].data);
}
int upstream_main(int argc, char **argv) {
    int show = 7;
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, help);
    if (argc == 2 && !strcmp(argv[1], "--version"))
        return help_output(1, COMMAND " (Clarice)\n");
    ++argv;
    --argc;
    while (argc && argv[0][0] == '-' && argv[0][1]) {
        const char *arg = *argv++;
        --argc;
        if (!strcmp(arg, "--"))
            break;
        for (const char *p = arg + 1; *p; ++p) {
            if (*p < '1' || *p > '3')
                return invalid();
            show &= ~(1 << (*p - '1'));
        }
    }
    if (argc != 2 || (!strcmp(argv[0], "-") && !strcmp(argv[1], "-")))
        return invalid();
    FILE *fp[2];
    for (int i = 0; i < 2; i++)
        fp[i] = open_input(argv[i]);
    merge(fp, show);
    for (int i = 0; i < 2; i++)
        close_input(fp[i]);
    if (ferror(stdout) || fflush(stdout))
        problem("write failed");
    return 0;
}
