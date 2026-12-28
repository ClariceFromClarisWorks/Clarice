#ifndef CLARICE_COLUMNS_H
#define CLARICE_COLUMNS_H
#include "../compat.h"
#include "../../help-output.h"
static const char help[] =
    HELP "Inputs use LF lines. A final incomplete line gets a newline.\n"
         "Use - for stdin and -- before file names starting with -.\n"
         "Exit 0 on success, 1 on file errors, 2 on usage, 130 if cancelled.\n";

static void problem(const char *name) {
    fprintf(stderr, COMMAND ": %s\n", name);
    exit(1);
}
static FILE *open_input(const char *name) {
    FILE *fp = !strcmp(name, "-") ? stdin : fopen(name, "r");
    if (!fp)
        problem(name);
    return fp;
}
static void close_input(FILE *fp) {
    if (fp != stdin && fclose(fp))
        problem("cannot close input");
}
static void output(const char *bytes, size_t count) {
    if (count && fwrite(bytes, 1, count, stdout) != count)
        problem("write failed");
}
static int invalid(void) {
    fprintf(stderr, COMMAND ": invalid arguments (see --help)\n");
    return 2;
}
#endif
