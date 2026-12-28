/* Adapted from sbase join.c, c546c3a5724c81cee9a11d816a38ccdf17472129.
 * Copyright the sbase contributors. See ../../vendor/sbase/LICENSE.
 * Stream left records and pack only matching right rows to fit MultiFinder. */
#include "../compat.h"
#include <stdint.h>
typedef struct {
    char *s;
    size_t cap, n;
} Buf;
typedef struct {
    Buf line, prev;
    FILE *f;
    int live;
    size_t column;
} Row;

static char sep;
static size_t columns[2] = {1, 1};
static char *replacement = "", *layout;
static int unmatched[2], only;
static void usage(void) {
    puts("Usage: join [OPTIONS] FILE1 FILE2\n"
         "Match byte-sorted text by field 1. One FILE may be - for stdin.\n"
         "  -1 N  -2 N   key field for each file (count from 1)\n"
         "  -j N         set both keys\n"
         "  -t C         single-byte separator (default: spaces and tabs)\n"
         "  -a SIDE      also print unmatched rows from 1 or 2\n"
         "  -v SIDE      only unmatched rows (repeat for both sides)\n"
         "  -o LIST      comma or blank separated fields, e.g. 0,1.2,2.3\n"
         "               0 is the key. -e TEXT fills empty output fields.\n"
         "Equal keys produce all pairs. Right duplicates must fit RAM.\n"
         "Example: join -t : -a 1 users roles");
}

static void fail(const char *why) {
    fprintf(stderr, "join: %s\n", why);
    exit(1);
}
static void append(Buf *b, char *s, size_t n) {
    if (n > SIZE_MAX - b->n)
        fail("overflow");
    if (b->cap < b->n + n) {
        size_t z = b->n + n;
        if (z < SIZE_MAX / 2)
            z += z / 2;
        char *p = realloc(b->s, z);
        if (!p)
            fail("memory");
        b->s = p;
        b->cap = z;
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
}

typedef struct {
    const char *p;
    size_t n;
} Field;
static Field field(const char *s, size_t n) {
    if (!s || (!sep && !*s))
        return (Field){0};
    while (--n) {
        s = strchr(s, sep ? sep : ' ');
        if (!s)
            return (Field){0};
        s++;
    }
    const char *end = strchr(s, sep ? sep : ' ');
    return (Field){s, end ? (size_t)(end - s) : strlen(s)};
}
static int compare(Field a, Field b) {
    int c = a.n && b.n ? memcmp(a.p, b.p, a.n < b.n ? a.n : b.n) : 0;
    return c ? c : (a.n > b.n) - (a.n < b.n);
}
static Field rowkey(Row *r) {
    return field(r->line.s, r->column);
}
static void next(Row *r) {
    port_poll();
    char **s = &r->line.s;
    ssize_t n = getline(s, &r->line.cap, r->f);
    if (n < 0) {
        if (ferror(r->f) || !feof(r->f))
            fail("read");
        r->live = 0;
        return;
    }
    if (n && (*s)[n - 1] == '\n')
        n--;
    (*s)[n] = 0;
    if (strlen(*s) != (size_t)n)
        fail("binary");
    if (!sep) {
        char *p = *s, *q = p;
        int gap = 0;
        while (*p) {
            if (*p == ' ' || *p == '\t')
                gap = q > *s;
            else {
                if (gap)
                    *q++ = ' ';
                gap = 0;
                *q++ = *p;
            }
            p++;
        }
        *q = 0;
    }

    Field key = rowkey(r);
    if (r->live && compare((Field){r->prev.s, r->prev.n}, key) > 0)
        fail("input is not sorted by key");
    r->prev.n = 0;
    if (key.n)
        append(&r->prev, (char *)key.p, key.n);
    r->live = 1;
}
static size_t number(const char **p) {
    size_t n = 0;
    while (**p >= '0' && **p <= '9') {
        unsigned digit = *(*p)++ - '0';
        if (n > (SIZE_MAX - digit) / 10)
            fail("field number overflow");
        n = n * 10 + digit;
    }
    if (!n)
        fail("expected a positive field number");
    return n;
}
static void output(Field f, int *first) {
    if (!*first && putchar(sep ? sep : ' ') == EOF)
        fail("write error");
    *first = 0;
    if (!f.n) {
        if (fputs(replacement, stdout) < 0)
            fail("write error");
    } else if (fwrite(f.p, 1, f.n, stdout) != f.n)
        fail("write error");
}
/* Parse once for validation and reuse the list without a second allocation. */
static void selected(const char **rows, Field key) {
    const char *p = layout;
    int first = 1;
    for (;;) {
        Field f = key;
        if (*p == '0')
            p++;
        else {
            if ((*p != '1' && *p != '2') || p[1] != '.')
                fail("expected 0, 1.N or 2.N");
            int side = *p - '1';
            p += 2;
            size_t n = number(&p);
            if (rows)
                f = field(rows[side], n);
        }
        if (rows)
            output(f, &first);
        if (!*p)
            return;
        if (*p != ',' && *p != ' ' && *p != '\t')
            fail("invalid field list");
        while (*p == ',' || *p == ' ' || *p == '\t')
            p++;
    }
}
static void emit(const char *a, const char *b) {
    port_poll();
    const char *rows[] = {a, b};
    Field k = a ? field(a, columns[0]) : field(b, columns[1]);
    int first = 1;
    if (layout)
        selected(rows, k);
    else {
        output(k, &first);
        for (int i = 0; i < 2; i++) {
            const char *p = rows[i];
            if (!p || (!sep && !*p))
                continue;
            size_t n = 1;
            do {
                Field f = field(p, 1);
                if (n++ != columns[i])
                    output(f, &first);
                p += f.n;
            } while (*p++);
        }
    }
    if (putchar('\n') == EOF)
        fail("write error");
}
static void openrow(Row *r, char *s) {
    r->f = strcmp(s, "-") ? fopen(s, "r") : stdin;
    if (!r->f)
        fail("open");
    next(r);
}
int upstream_main(int argc, char **argv) {
    Row a = {0}, b = {0};
    Buf group = {0};

    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        usage();
        return 0;
    }
    while (argc > 1 && argv[1][0] == '-' && argv[1][1]) {
        char *opt = *++argv;
        argc--;
        if (!strcmp(opt, "--"))
            break;
        char *arg = opt + 2;
        if (!*arg) {
            if (argc < 2)
                fail("missing option argument");
            arg = *++argv;
            argc--;
        }
        const char *p = arg;
        switch (opt[1]) {
            case '1':
            case '2':
            case 'j': {
                size_t n = number(&p);
                if (*p)
                    fail("invalid field number");
                if (opt[1] != '2')
                    columns[0] = n;
                if (opt[1] != '1')
                    columns[1] = n;
                break;
            }
            case 'a':
            case 'v':
                if ((*arg != '1' && *arg != '2') || arg[1])
                    fail("expected side 1 or 2");
                unmatched[*arg - '1'] = 1;
                if (opt[1] == 'v')
                    only = 1;
                break;
            case 't':
                if (strlen(arg) != 1)
                    fail("expected one separator byte");
                sep = *arg;
                break;
            case 'e':
                replacement = arg;
                break;
            case 'o':
                layout = arg;
                selected(NULL, (Field){0});
                break;
            default:
                fail("unknown option (see join --help)");
        }
    }
    a.column = columns[0];
    b.column = columns[1];
    if (argc != 3 || (!strcmp(argv[1], "-") && !strcmp(argv[2], "-")))
        fail("operands");
    openrow(&a, argv[1]);
    openrow(&b, argv[2]);
    while (a.live || b.live) {
        int c = !a.live ? 1 : !b.live ? -1 : compare(rowkey(&a), rowkey(&b));
        if (c < 0) {
            if (unmatched[0])
                emit(a.line.s, NULL);
            next(&a);
        } else if (c > 0) {
            if (unmatched[1])
                emit(NULL, b.line.s);
            next(&b);
        } else {
            group.n = 0;
            do {
                append(&group, b.line.s, strlen(b.line.s) + 1);
                next(&b);
            } while (b.live && !compare(rowkey(&a), rowkey(&b)));
            do {
                if (!only)
                    for (size_t i = 0; i < group.n;) {
                        char *p = group.s + i;
                        emit(a.line.s, p);
                        i += strlen(p) + 1;
                    }
                next(&a);
            } while (a.live && !compare(rowkey(&a), field(group.s, b.column)));
        }
    }
    int bad = fflush(stdout) || ferror(stdout);
    if (a.f != stdin && fclose(a.f))
        bad = 1;
    if (b.f != stdin && fclose(b.f))
        bad = 1;
    if (bad)
        fail("write or close error");
    return 0;
}
