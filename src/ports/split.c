/* Adapted from sbase split.c, revision c546c3a. See src/vendor/sbase/LICENSE.
 * The Macintosh port exclusively creates data forks and never overwrites a chunk. */
#include "../help-output.h"
#include "util.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void) {
    eprintf("usage: split [-a length] [-d] [-b bytes | -l lines] [file [prefix]]\n");
}

/* Increment characters in place so even long HFS suffixes cannot overflow a counter. */
static int advance(char *suffix, int length, char first, char last) {
    while (length) {
        char *c = suffix + --length;
        if (*c != last) {
            ++*c;
            return 1;
        }
        *c = first;
    }
    return 0;
}

int upstream_main(int argc, char *argv[]) {
    FILE *in = stdin, *out = NULL;
    const char *file = "-", *prefix = "x";
    char first = 'a', last = 'z';
    int bytes = 0, length = 2, available = 1, status = 0;
    long size = 1000, count = 0;
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1,
            "Usage: split [-a length] [-d] [-b bytes | -l lines] [file [prefix]]\n"
            "\n"
            "Split a data fork or stdin (-) into new files. Default: 1000 lines, prefix x.\n"
            "\n"
            "Options:\n"
            "  -b N\tPositive decimal bytes per chunk.\n"
            "  -l N\tNewline-delimited lines per chunk.\n"
            "  -a N\tSuffix length (default 2).\n"
            "  -d\tUse digits instead of lowercase letters.\n"
            "Existing files are preserved. On failure or cancellation keep completed chunks; "
            "the last new chunk may be incomplete. Empty input creates no chunks.\n"
            "Wrap a forked file in MacBinary first to retain both forks and Finder information.\n"
            "\n"
            "Example:\n"
            "  split -l 100 notes part\n");
    ARGBEGIN {
        case 'a':
            length = estrtonum(EARGF(usage()), 1, 31);
            break;
        case 'd':
            first = '0';
            last = '9';
            break;
        case 'b':
            bytes = 1;
            size = estrtonum(EARGF(usage()), 1, LONG_MAX);
            break;
        case 'l':
            bytes = 0;
            size = estrtonum(EARGF(usage()), 1, LONG_MAX);
            break;
        default:
            usage();
    }
    ARGEND
    if (*argv)
        file = *argv++;
    if (*argv)
        prefix = *argv++;
    if (*argv)
        usage();

    const char *leaf = strrchr(prefix, '/');
    size_t plen = strlen(prefix);
    if (strlen(leaf ? leaf + 1 : prefix) + length > 31)
        eprintf("split: chunk name exceeds 31 bytes\n");
    char *name = malloc(plen + length + 1);
    if (!name)
        eprintf("split: insufficient memory\n");
    memcpy(name, prefix, plen);
    memset(name + plen, first, length);
    name[plen + length] = 0;
    if (strcmp(file, "-") && !(in = fopen(file, "r")))
        eprintf("split: %s:", file);

    int ch;
    while ((ch = getc(in)) != EOF) {
        if (!out) {
            if (!available)
                eprintf("split: suffixes exhausted\n");
            if (!(out = fopen(name, "x")))
                eprintf("split: %s:", name);
        }
        if (putc(ch, out) == EOF)
            eprintf("split: write %s:", name);
        if (bytes || ch == '\n')
            count++;
#if defined(__NEWLIB__) || defined(__APPLE__)
        /* As in head, consume only bytes already buffered by stdio. Stop at
           the chunk boundary so a failed exclusive create cannot lose output
           from the preceding chunk. getc retains refill and EOF handling. */
        if (count < size && in->_r > 0) {
            const unsigned char *start = in->_p;
            long take = in->_r;
            if (bytes) {
                if (take > size - count)
                    take = size - count;
                count += take;
            } else {
                const unsigned char *p = start, *end = start + take;
                while (p < end) {
                    const unsigned char *lf = memchr(p, '\n', end - p);
                    if (!lf)
                        break;
                    p = lf + 1;
                    if (++count == size) {
                        take = p - start;
                        break;
                    }
                }
            }
            if (fwrite(start, 1, take, out) != (size_t)take)
                eprintf("split: write %s:", name);
            in->_p += take;
            in->_r -= take;
        }
#endif
        if (count == size) {
            if (fshut(out, name)) {
                status = 1;
                out = NULL;
                break;
            }
            out = NULL;
            count = 0;
            available = advance(name + plen, length, first, last);
        }
    }
    if (fshut(in, file))
        status = 1;
    if (out && fshut(out, name))
        status = 1;
    free(name);
    return status;
}
