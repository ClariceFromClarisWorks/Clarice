#include "compat.h"
#include "../../help-output.h"
#include "err.h"
#include <getopt.h>
#include "../../commands/mac-files.h"
#include "../safe-save.h"
#undef fopen
#define fopen port_fopen
#undef fclose
#define fclose port_fclose
/* HFS cannot unlink an open fork. Runtime retains every named spool on
 * cancellation; normal close removes it promptly so slots can be reused. */
struct spool {
    FILE *stream;
    const char *name;
    struct spool *next;
};
static struct spool *spools;
FILE *study_sort_open(const char *p, const char *m) {
    if (!strcmp(p, "/dev/stdin"))
        return stdin;
    return fopen(p, m);
}
int study_sort_close(FILE *f) {
    if (ferror(f))
        err(2, "stream error");
    if (f == stdin)
        return 0;
    struct spool **link = &spools;
    while (*link && (*link)->stream != f)
        link = &(*link)->next;
    int rc = fclose(f);
    if (!rc && *link) {
        struct spool *s = *link;
        *link = s->next;
        port_temp_remove(s->name);
        free(s);
    }
    return rc;
}
/* Never truncate an input, even if a different spelling names the same HFS
 * file. On error/interrupt the host closes streams and aborts the token. */
static void save_error(const char *path) {
    if (errno == EINTR)
        exit(130);
    err(2, "cannot replace %s", path);
}
FILE *sort_stage(const char *path, void **save) {
    CInfoPBRec pb;
    char native[PATH_CAP], stage[264];
    if (resolve_ex(path, native, NULL, 0))
        errx(2, "invalid output path: %s", path);
    int rc = info(native, &pb);
    if (rc ? rc != fnfErr : isdir(&pb) || is_link(&pb))
        errx(2, "expected a regular output file: %s", path);
    *save = cli_replace_begin(path, stage, sizeof stage);
    if (!*save)
        save_error(path);
    FILE *f = fopen(stage, "w");
    if (!f)
        save_error(path);
    return f;
}
void sort_finish(FILE *f, void *save, const char *path) {
    if (fflush(f) || study_sort_close(f) || cli_replace_commit(save))
        save_error(path);
}

FILE *ftmp(void) {
    const char *name = port_temp_new();
    if (!name)
        err(2, "temporary file");
    struct spool *s = malloc(sizeof *s);
    if (!s)
        err(2, "temporary owner");
    FILE *f = fopen(name, "w+");
    if (!f)
        err(2, "temporary stream");
    s->name = name;
    s->stream = f;
    s->next = spools;
    spools = s;
    return f;
}
void study_sort_rewind(FILE *f) {
    if (fseek(f, 0, SEEK_SET))
        err(2, "spool rewind");
}

static void report(int syserr, const char *f, va_list a) {
    int saved = errno;
    if (f)
        vfprintf(stderr, f, a);
    if (syserr)
        fprintf(stderr, ": %s", strerror(saved));
    fputc('\n', stderr);
    errno = saved;
}
void err(int n, const char *f, ...) {
    va_list a;
    va_start(a, f);
    report(1, f, a);
    va_end(a);
    exit(n);
}
void errx(int n, const char *f, ...) {
    va_list a;
    va_start(a, f);
    report(0, f, a);
    va_end(a);
    exit(n);
}
void warn(const char *f, ...) {
    va_list a;
    va_start(a, f);
    report(1, f, a);
    va_end(a);
}
void warnx(const char *f, ...) {
    va_list a;
    va_start(a, f);
    report(0, f, a);
    va_end(a);
}
const char *getprogname(void) {
    return "sort";
}
void setprogname(const char *p) {
    (void)p;
}
extern int netbsd_sort_main(int, char **);
int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        puts("NetBSD sort / Clarice (upstream 2d14a5ac)");
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1,
            "Usage: sort [-c | -C | -m] [-nghuszbrdfi] [-o OUT] [-k START[,END]] [-t CHAR] "
            "[FILE ...]\n"
            "\n"
            "Sort data-fork records in C/byte order; stdin is used with no FILE or -.\n"
            "\n"
            "Options:\n"
            "  -n, -g, -h\tNumeric, general numeric or human suffix order.\n"
            "  -r, -s, -u\tReverse, stable equal-key order, unique keys.\n"
            "  -c, -C\tCheck order; -C suppresses disorder diagnostics.\n"
            "  -b, -f, -i\tIgnore leading blanks, case or nonprinting bytes.\n"
            "  -d\tCompare letters, digits and blanks only.\n"
            "  -k START[,END]\tUse fields numbered from 1. Omit END to use the rest of the line.\n"
            "  -t CHAR\tSet the field separator.\n"
            "  -z\tUse NUL record terminators.\n"
            "  -m\tMerge already-sorted input files.\n"
            "  -o OUT\tStage and replace a regular file. OUT may also be an input. "
            "Unavailable with -c or -C.\n"
            "\n"
            "Never use > on an input file. The shell truncates it before sort runs.\n"
            "Records grow with available memory; larger inputs spill to owned /tmp files.\n"
            "Equal-key -u representatives may differ across spill runs.\n"
            "-M, -V and alternate temporary directories are unsupported.\n"
            "\n"
            "Example:\n"
            "  sort -t : -k 2,2 names\n"
            "\n"
            "Exit status: 0 success/ordered, 1 disorder, nonzero error, 130 cancellation.\n");
    /* NetBSD fixit/getopt may rewrite argv: never lend shell-owned storage. */
    char **v = malloc((argc + 1) * sizeof *v);
    if (!v)
        err(2, "arguments");
    for (int i = 0; i < argc; i++) {
        v[i] = strdup(argv[i]);
        if (!v[i])
            err(2, "arguments");
    }
    v[argc] = 0;
    optind = 0;
    return netbsd_sort_main(argc, v);
}

int sort_asprintf(char **out, const char *fmt, ...) {
    va_list a, b;
    va_start(a, fmt);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, fmt, a);
    va_end(a);
    if (n < 0) {
        va_end(b);
        errx(2, "invalid argument format");
    }
    *out = malloc((size_t)n + 1);
    if (!*out) {
        va_end(b);
        err(2, "arguments");
    }
    int z = vsnprintf(*out, (size_t)n + 1, fmt, b);
    va_end(b);
    return z;
}
