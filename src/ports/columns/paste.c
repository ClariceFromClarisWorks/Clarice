/* Adapted 2026-12-23 from sbase paste.c at c546c3a5724c81cee9a11d816a38ccdf17472129.
 * Copyright the sbase contributors. See ../../vendor/sbase/LICENSE.
 * Clarice uses byte-preserving CLX streams and checks read and write errors. */
#define COMMAND "paste"
#define HELP "Usage: paste [-s] [-d LIST] [FILE ...]\n" \
"Join corresponding lines with tabs. Short files leave empty fields. With no FILE, read stdin.\n" \
"  -s\tJoin the lines of each file into one row.\n" \
"  -d LIST\tCycle through delimiters. Use \\t for tab, \\n for newline, \\0 for none or \\\\ for backslash.\n" \
"Examples: paste names scores   or   paste -sd , names\n"
#include "common.h"
typedef struct {
    const char *bytes;
    unsigned length;
} Separator;
static Separator *list;
static int count;
static int separators(const char *p) {
    count = 0;
    list = calloc(strlen(p) + 1, sizeof(*list));
    if (!list)
        problem("out of memory");
    if (!*p)
        count = 1;
    while (*p) {
        Separator *s = list + count++;
        s->length = 1;
        s->bytes = p;
        unsigned char c = *p++;
        if (c == '\\') {
            switch (*p++) {
                case 't':
                    s->bytes = "\t";
                    break;
                case 'n':
                    s->bytes = "\n";
                    break;
                case '0':
                    s->length = 0;
                    break;
                case '\\':
                    break;
                default:
                    return 0;
            }
        } else if (c >= 0xc2 && c <= 0xf4) {
            /* Keep a UTF-8 delimiter together. Other bytes stand alone. */
            unsigned width = c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
            unsigned used = 1;
            while (used < width && (s->bytes[used] & 0xc0) == 0x80)
                ++used;
            if (used == width) {
                s->length = width;
                p += width - 1;
            }
        }
    }
    return 1;
}
static void separate(int *index) {
    Separator *s = list + *index;
    output(s->bytes, s->length);
    if (++*index == count)
        *index = 0;
}
static void serial(FILE *fp) {
    int last = 0, index = 0, c;
    while ((c = fgetc(fp)) != EOF) {
        if (last == '\n')
            separate(&index);
        if (c != '\n' && putchar(c) == EOF)
            problem("write failed");
        last = c;
        port_poll();
    }
    if (ferror(fp))
        problem("read failed");
    output("\n", 1);
}
/* Transfer only the current field. Leave the following bytes in the
   stream so repeated stdin operands continue at the next line. */
static int buffered_field(FILE *fp) {
#if defined(__NEWLIB__) || defined(__APPLE__)
    while (fp->_r > 0) {
        size_t n = fp->_r > 256 ? 256 : (size_t)fp->_r;
        unsigned char *end = memchr(fp->_p, '\n', n);
        size_t length = end ? (size_t)(end - fp->_p) : n;
        output((const char *)fp->_p, length);
        size_t used = length + (end != NULL);
        fp->_p += used;
        fp->_r -= used;
        if (end)
            return 1;
        if (app_yield())
            exit(130);
    }
#endif
    return 0;
}
static void parallel(FILE **files, int n) {
    for (;;) {
        int last = -1, index = 0;
        for (int i = 0; i < n; i++) {
            int c;
            while ((c = fgetc(files[i])) != EOF) {
                /* Delay leading empty columns until the row has data. */
                while (last + 1 < i) {
                    separate(&index);
                    ++last;
                }
                last = i;
                port_poll();
                if (c == '\n')
                    break;
                if (putchar(c) == EOF)
                    problem("write failed");
                if (buffered_field(files[i]))
                    break;
            }
            if (ferror(files[i]))
                problem("read failed");
            if (last != -1 && i < n - 1) {
                separate(&index);
                last = i;
            }
        }
        if (last == -1)
            break;
        output("\n", 1);
    }
}
int upstream_main(int argc, char **argv) {
    int sequential = 0;
    const char *delimiters = "\t";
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
            if (*p == 's')
                sequential = 1;
            else if (*p == 'd') {
                if (p[1])
                    delimiters = p + 1;
                else if (argc) {
                    delimiters = *argv++;
                    --argc;
                } else
                    return invalid();
                break;
            } else
                return invalid();
        }
    }
    if (!separators(delimiters))
        return invalid();
    char *dash = "-";
    if (!argc) {
        argc = 1;
        argv = &dash;
    }
    if (sequential) {
        for (int i = 0; i < argc; ++i) {
            FILE *fp = open_input(argv[i]);
            serial(fp);
            close_input(fp);
        }
    } else {
        FILE **files = calloc(argc, sizeof(*files));
        if (!files)
            problem("out of memory");
        for (int i = 0; i < argc; ++i)
            files[i] = open_input(argv[i]);
        parallel(files, argc);
        for (int i = 0; i < argc; ++i)
            if (files[i])
                close_input(files[i]);
        free(files);
    }
    free(list);
    if (ferror(stdout) || fflush(stdout))
        problem("write failed");
    return 0;
}
