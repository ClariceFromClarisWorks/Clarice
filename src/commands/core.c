/* Shared command source. External builds choose a utility with CLARICE_TOOL.
 * shell.c also includes this file for resident cat and, via listing.inc, ls.
 * Keep explicit /bin replacements ahead of the resident fallback. */
#include "../sys6.h"
#include "../help-output.h"
#include <Files.h>
#include <Errors.h>
#include <OSUtils.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <strings.h>
extern void *cli_alloc(unsigned long);
extern void cli_free(void *);
extern short output_ref, input_ref;
extern int output_error, script_depth;
extern int cli_isatty(int);
extern void emit(const char *, long), say(const char *), errsay(const char *),
    error(const char *, int);
extern int resolve_ex(const char *, char *, char *, int), resolve(const char *, char *);
extern int cli_resolve_info(const char *, char *, char *, CInfoPBRec *);
extern int info(const char *, CInfoPBRec *), is_link(const CInfoPBRec *);
extern void parent_path(char *);
extern int volume_name(int, char *), encode_name(const char *, char *, size_t),
    same_name(const char *, const char *);
extern int open_path(const char *, short, short *);
extern long cli_read(int, void *, unsigned long);
void format_created(char[17], unsigned long);
void format_decimal_field(char *, unsigned long);
#include "../listing.inc"
extern int cli_file_open(const char *, const char *), cli_file_close(int);
extern long cli_file_read(int, void *, unsigned long);
static int cat_error(const char *operation) {
    const char *message = strerror(errno);
    errsay(operation);
    errsay(message ? message : "I/O error");
    errsay("\n");
    return 1;
}

/* Numbering and blank runs span input files. Keep the ordinary binary
   path block-based, without a formatting buffer or per-byte dispatch. */
enum { NUMBER = 1, NONBLANK = 2, SQUEEZE = 4, ENDS = 8, TABS = 16, VISIBLE = 32 };
typedef struct {
    char number[18];
    int flags, start, blank;
} Cat;

static int cat_options(const char *p) {
    int flags = 0;
    for (; *p; p++) {
        switch (*p) {
            case 'u':
                break;
            case 'b':
                flags |= NONBLANK;
                break;
            case 'n':
                flags |= NUMBER;
                break;
            case 's':
                flags |= SQUEEZE;
                break;
            case 'E':
                flags |= ENDS;
                break;
            case 'T':
                flags |= TABS;
                break;
            case 'v':
                flags |= VISIBLE;
                break;
            case 'e':
                flags |= VISIBLE | ENDS;
                break;
            case 't':
                flags |= VISIBLE | TABS;
                break;
            case 'A':
                flags |= VISIBLE | ENDS | TABS;
                break;
            default:
                return -1;
        }
    }
    return flags;
}

static int cat_display(Cat *state, const unsigned char *bytes, long n) {
    char out[512], *p = out;
    int flags = state->flags;
    for (; n; n--) {
        /* Decimal field, tab, and at most four bytes of visible text. */
        if (p > out + sizeof out - sizeof state->number - 4) {
            if (cli_write(1, out, p - out) != p - out)
                return 1;
            if (app_yield())
                return 130;
            p = out;
        }
        unsigned char c = *bytes++;
        if (state->start) {
            if ((flags & SQUEEZE) && state->blank && c == '\n')
                continue;
            state->blank = c == '\n';
            if ((flags & NONBLANK) ? !state->blank : (flags & NUMBER)) {
                /* Like coreutils cat, increment the decimal field in place.
                   Keep at least six columns, growing only on carry. */
                char *digit = state->number + 15;
                while (digit > state->number && *digit == '9') {
                    *digit-- = '0';
                }
                *digit = *digit == ' ' ? '1' : *digit + 1;
                char *first = state->number;
                while (first < state->number + 10 && *first == ' ')
                    first++;
                do {
                    *p++ = *first++;
                } while (first < state->number + 17);
            }
        }
        state->start = c == '\n';
        if (c == '\n') {
            if (flags & ENDS)
                *p++ = '$';
        } else if (c == '\t') {
            if (flags & TABS) {
                *p++ = '^';
                c = 'I';
            }
        } else if (flags & VISIBLE) {
            if (c & 128) {
                *p++ = 'M';
                *p++ = '-';
                c &= 127;
            }
            if (c < 32 || c == 127) {
                *p++ = '^';
                c ^= 64;
            }
        }
        *p++ = c;
    }
    return p != out && cli_write(1, out, p - out) != p - out;
}

/* Use the same stream adapter for HFS files and virtual devices. In
   particular, closing /dev/stdin must not close the caller's input. */
static int cat_file(const char *s, Cat *state) {
    char b[4096];
    int standard = s[0] == '-' && !s[1];
    int stream = standard ? 0 : cli_file_open(s, "r");
    if (stream < 0)
        return cat_error("cat: ");
    int status = 0;
    for (;;) {
        long n = standard ? cli_read(0, b, sizeof b) : cli_file_read(stream, b, sizeof b);
        int read_error = n < 0 ? (standard ? EIO : errno) : 0;
        if (n > 0)
            status =
                state->flags ? cat_display(state, (unsigned char *)b, n) : cli_write(1, b, n) != n;
        if (app_yield()) {
            status = 130;
            break;
        }
        if (status)
            break;
        if (n <= 0) {
            if (n < 0) {
                errno = read_error;
                status = cat_error("cat read: ");
            }
            break;
        }
    }
    if (!standard && cli_file_close(stream) && !status)
        status = cat_error("cat close input: ");
    return status;
}

/* Standard commands are built separately so loading one never pulls in
   another command's code. The developer image still dispatches by name. */
#ifdef CLARICE_TOOL
#define TOOL_IS(s) (__builtin_strcmp(CLARICE_TOOL, s) == 0)
#else
#define TOOL_IS(s) (!strcmp(name, s))
#endif
int clarice_main(int argc, char **av) {
    int i, status = 0;
#ifndef CLARICE_TOOL
    const char *name = strrchr(av[0], '/');
    name = name ? name + 1 : av[0];
#endif
    if (TOOL_IS("ls"))
        return ls_command(argc, av);
    int help = argc == 2 && !strcmp(av[1], "--help");
    if (TOOL_IS("lsblk"))
        return storage_command(argc, help, BLOCKS);
    if (TOOL_IS("mount"))
        return storage_command(argc, help, MOUNTS);
    if (TOOL_IS("df")) {
        if (help)
            return help_output(
                1, "Usage: df [-h|-k] [--] [path ...]\n"
                   "\n"
                   "Show space by path or /dev/drive.N. Device is the first column, Mounted on the "
                   "last. Unknown sources use -.\n"
                   "\n"
                   "Options:\n"
                   "  -h\tUse readable size units.\n"
                   "  -k\tUse KiB (default).\n"
                   "A dash marks an unknown device.\n"
                   "\n"
                   "Example:\n"
                   "  df -h /home\n"
                   "\n"
                   "Exit status: 0 success, 1 file error, 2 usage, 130 interrupted.\n");
        return df_command(argc, av);
    }
    if (TOOL_IS("cat")) {
        if (help)
            return help_output(1,
                               "Usage: cat [-AbEenstvTu] [--] [file ...]\n"
                               "\n"
                               "Copy data forks to stdout. Read stdin with - or with no files.\n"
                               "\n"
                               "Options:\n"
                               "  -n, -b\tNumber all lines or just nonempty lines (-b wins).\n"
                               "  -s\tSqueeze repeated empty lines.\n"
                               "  -v, -E, -T\tShow nonprinting bytes, line ends, tabs.\n"
                               "  -e, -t, -A\tEquivalent to -vE, -vT, -vET.\n"
                               "  -u\tAccepted for compatibility; output is already unbuffered.\n"
                               "\n"
                               "Example:\n"
                               "  cat -n notes\n"
                               "\n"
                               "Exit status: 0 success, 1 file error, 2 usage, 130 interrupted.\n");
        Cat state = {.number = "               0\t", .start = 1};
        int files = 0, options = 1;
        for (i = 1; i < argc; i++) {
            if (options && !strcmp(av[i], "--")) {
                options = 0;
                continue;
            }
            if (options && av[i][0] == '-' && av[i][1]) {
                int flags = cat_options(av[i] + 1);
                if (flags < 0) {
                    errsay("usage: cat [-AbEenstvTu] [--] [file ...]\n");
                    return 2;
                }
                state.flags |= flags;
                continue;
            }
            files++;
            int e = cat_file(av[i], &state);
            if (e == 130)
                return e;
            if (e)
                status = e;
        }
        return files ? status : cat_file("-", &state);
    }
    int scan = TOOL_IS("benchscan");
    if (scan || TOOL_IS("benchls")) {
        if (help)
            return help_output(
                1, "Usage: benchls [directory]\n"
                   "       benchscan [directory]\n"
                   "\n"
                   "Run three listing or catalog-only timing passes. Emulator ticks do not predict "
                   "real-hardware performance.\n");
        char report[320];
        unsigned long totals[3], first[3], entries = 0, p0, e0, p1, e1;
        app_profile(&p0, &e0);
        for (i = 0; i < 3; i++) {
            status = list(argc > 1 ? av[1] : ".", scan ? -1 : 1, 1, 0, 0, LIST_ONE);
            totals[i] = list_ticks;
            first[i] = list_first;
            entries = list_entries;
            if (status)
                break;
        }
        if (!status) {
            app_profile(&p1, &e1);
            snprintf(
                report, sizeof report,
                "ls -la benchmark: %lu entries, 3 runs\nFirst entry ticks: %lu %lu %lu\nTotal ticks: %lu %lu %lu (60 ticks/sec)\n",
                entries, first[0], first[1], first[2], totals[0], totals[1], totals[2]);
            say(report);
            snprintf(report, sizeof report, "Three-run paint %lu ticks; events %lu ticks\n",
                     p1 - p0, e1 - e0);
            say(report);
        }
    } else
        return 127;
    return status;
}
