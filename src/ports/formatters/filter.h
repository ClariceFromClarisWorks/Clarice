#ifndef CLARICE_FILTER_H
#define CLARICE_FILTER_H
#include "../compat.h"
#include "../../help-output.h"
#include <limits.h>

static const char help[] =
    HELP "Omit FILE or use - for stdin. Use -- before a file starting with -.\n"
         "Exit 0 on success, 1 on data or file errors, 2 on usage, 130 on cancellation.\n";
static void fail(const char *msg) {
    fprintf(stderr, COMMAND ": %s\n", msg);
    exit(1);
}
static void invalid(void) {
    fprintf(stderr, COMMAND ": invalid arguments (see --help)\n");
    exit(2);
}
static void out(const char *s, size_t n) {
    if (n && fwrite(s, 1, n, stdout) != n)
        fail("write failed");
}
static void repeat(char byte, size_t n) {
    char block[128];
    memset(block, byte, sizeof block);
    while (n) {
        size_t take = n < sizeof block ? n : sizeof block;
        out(block, take);
        n -= take;
        port_poll();
    }
}
static long number(const char *s, long minimum, long maximum) {
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno || s == end || *end || v < minimum || v > maximum)
        invalid();
    return v;
}
static int bytes;
/* Do not coalesce malformed, overlong or incomplete sequences. */
static unsigned unit(const char *s, size_t n) {
    const unsigned char *p = (const unsigned char *)s;
    if (bytes || *p < 0xc2 || *p > 0xf4)
        return 1;
    unsigned k = *p < 0xe0 ? 2 : *p < 0xf0 ? 3 : 4;
    if (k > n || (*p == 0xe0 && p[1] < 0xa0) || (*p == 0xed && p[1] >= 0xa0) ||
        (*p == 0xf0 && p[1] < 0x90) || (*p == 0xf4 && p[1] >= 0x90))
        return 1;
    for (unsigned i = 1; i < k; i++)
        if ((p[i] & 0xc0) != 0x80)
            return 1;
    return k;
}
static void option(char key, const char *arg);
static void process(char *line, size_t length, int newline);
static void filter(FILE *fp) {
    char *line = NULL;
    size_t capacity = 0;
    ssize_t n;
    while ((n = getline(&line, &capacity, fp)) >= 0) {
        if (ferror(fp))
            fail("read failed");
        int lf = n > 0 && line[n - 1] == '\n';
        if (lf)
            line[--n] = 0;
        process(line, n, lf);
        if (lf)
            out("\n", 1);
    }
    free(line);
    if (ferror(fp))
        fail("read failed");
}
int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, help);
    if (argc == 2 && !strcmp(argv[1], "--version"))
        return help_output(1, COMMAND " (Clarice)\n");
    ++argv;
    --argc;
    while (argc && **argv == '-' && (*argv)[1]) {
        const char *p = argv[0] + 1;
        ++argv;
        --argc;
        if (!strcmp(p, "-"))
            break;
#ifdef NUMERIC
        if (*p >= '0' && *p <= '9') {
            option(NUMERIC, p);
            continue;
        }
#endif
        while (*p) {
            char key = *p++;
            const char *arg = NULL;
            if (strchr(TAKES_VALUE, key)) {
                if (*p) {
                    arg = p;
                    p += strlen(p);
                } else if (argc) {
                    arg = *argv++;
                    --argc;
                } else
                    invalid();
            }
            option(key, arg);
        }
    }
    if (!argc)
        filter(stdin);
    int status = 0;
    for (int i = 0; i < argc; i++) {
        FILE *fp = !strcmp(argv[i], "-") ? stdin : fopen(argv[i], "r");
        if (!fp) {
            fprintf(stderr, COMMAND ": cannot open %s\n", argv[i]);
            status = 1;
            continue;
        }
        filter(fp);
        if (fp != stdin && fclose(fp))
            fail("cannot close file");
    }
    if (ferror(stdout) || fflush(stdout))
        fail("write failed");
    return status;
}
#endif
