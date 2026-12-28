#ifndef CLARICE_NUMERIC_H
#define CLARICE_NUMERIC_H
#include "../compat.h"
#include "../../help-output.h"
#include <stdint.h>
#include <limits.h>
#include <ctype.h>
static void fatal(int code, const char *fmt, ...) __attribute__((noreturn));
static void fatal(int code, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    fprintf(stderr, COMMAND ": ");
    if (fmt)
        vfprintf(stderr, fmt, args);
    else
        fprintf(stderr, "insufficient memory");
    fprintf(stderr, "\n");
    va_end(args);
    exit(code);
}
static void usage(void) {
    fatal(2, "invalid arguments (see --help)");
}
static void emit(const char *p, size_t n) {
    if (n && fwrite(p, 1, n, stdout) != n)
        fatal(1, "write failed");
}
static int run(int argc, char **argv);
int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, HELP);
    if (argc == 2 && !strcmp(argv[1], "--version"))
        return help_output(1, COMMAND " (Clarice)\n");
    int status = run(argc, argv);
    if (ferror(stdout) || fflush(stdout))
        fatal(1, "write failed");
    return status;
}
#endif
