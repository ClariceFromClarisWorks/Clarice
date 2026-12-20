/* find predicates for the existing HFS walk. Patterns remain borrowed from argv. */
#include "../vendor/musl-fnmatch/fnmatch.h"
extern int clarice_fnmatch(const char *, const char *, int);

enum {
    FIND_NAME,
    FIND_INAME,
    FIND_PATH,
    FIND_TYPE,
    FIND_EMPTY,
    FIND_SIZE,
    FIND_MTIME,
    FIND_DEPTH,
    FIND_FTYPE,
    FIND_CREATOR,
    FIND_HASRSRC,
    FIND_INVISIBLE,
    FIND_LOCKED,
    FIND_PRINT,
    FIND_OPEN,
    FIND_CLOSE,
    FIND_OR
};
typedef struct {
    unsigned char kind, negate, shift;
    char comparison;
    union {
        const char *text;
        unsigned long number;
        int group;
    } value;
} FindTest;
static FindTest *tests;
static int test_count, explicit_print;
static unsigned long find_time;

static int parse_count(FindTest *p, const char *s) {
    char *end;
    if (*s == '+' || *s == '-')
        p->comparison = *s++;
    if (*s < '0' || *s > '9')
        return 0;
    errno = 0;
    p->value.number = strtoul(s, &end, 10);
    if (errno || p->value.number > 0xffffffffUL)
        return 0;
    if (p->kind == FIND_MTIME) {
        if (!find_time)
            find_time = cli_mac_time();
        return !*end;
    }
    /* Size is rounded up to the requested unit. c selects exact bytes. */
    if (!*end || !strcmp(end, "b"))
        p->shift = 9;
    else if (!strcmp(end, "k"))
        p->shift = 10;
    else if (strcmp(end, "c"))
        return 0;
    return 1;
}

/* Compile once, including branches that will be short-circuited. An opening
   test links to its parent until ')' replaces that link with the closing index.
   Neither parsing nor evaluation recurses on the small Macintosh stack. */
static int parse_tests(int argc, char **av) {
    static const char *const names[] = {"-name",    "-iname",     "-path",     "-type",  "-empty",
                                        "-size",    "-mtime",     "-maxdepth", "-ftype", "-creator",
                                        "-hasrsrc", "-invisible", "-locked",   "-print"};
    int group = -1, need_test = 1, negate = 0, logic = 0;
    for (int i = 0; i < argc; i++) {
        const char *s = av[i];
        if (!strcmp(s, "!")) {
            negate ^= 1;
            need_test = logic = 1;
            continue;
        }
        if (!strcmp(s, "-a")) {
            if (need_test)
                return 0;
            need_test = logic = 1;
            continue;
        }
        FindTest *p = &tests[test_count];
        memset(p, 0, sizeof *p);
        if (!strcmp(s, "-o")) {
            if (need_test)
                return 0;
            p->kind = FIND_OR;
            p->value.group = group;
            need_test = logic = 1;
        } else if (!strcmp(s, "(")) {
            p->kind = FIND_OPEN;
            p->value.group = group;
            p->negate = negate;
            group = test_count;
            need_test = logic = 1;
        } else if (!strcmp(s, ")")) {
            if (group < 0 || need_test)
                return 0;
            p->kind = FIND_CLOSE;
            p->negate = tests[group].negate;
            int parent = tests[group].value.group;
            tests[group].value.group = test_count;
            group = parent;
        } else {
            unsigned op = 0;
            while (op <= FIND_PRINT && strcmp(s, names[op]))
                op++;
            if (op > FIND_PRINT)
                return 0;
            p->kind = op;
            p->negate = negate;
            need_test = 0;
            if (op == FIND_PRINT)
                explicit_print = 1;
            else if (op != FIND_EMPTY && op != FIND_HASRSRC && op != FIND_INVISIBLE &&
                     op != FIND_LOCKED) {
                if (++i == argc)
                    return 0;
                const char *v = av[i];
                if (op == FIND_FTYPE || op == FIND_CREATOR) {
                    if (!parse_finder_code(v, &p->value.number))
                        return 0;
                } else if (op == FIND_DEPTH) {
                    char *end;
                    errno = 0;
                    long n = strtol(v, &end, 10);
                    if (errno || *end || !*v || n < 0 || n > 2147483647L)
                        return 0;
                    maxdepth = n;
                } else if (op == FIND_MTIME || op == FIND_SIZE) {
                    if (!parse_count(p, v))
                        return 0;
                } else {
                    if (op == FIND_TYPE && (strlen(v) != 1 || !strchr("fdl", *v)))
                        return 0;
                    p->value.text = v;
                }
            }
        }
        test_count++;
        negate = 0;
    }
    /* Old conjunctive invocations print a matching path just once, even
       with a leading -print. In boolean expressions -print is an action. */
    explicit_print &= logic;
    return group < 0 && !need_test;
}

static int test_entry(const FindTest *p, const char *path, const char *base, const CInfoPBRec *pb) {
    int dir = isdir(pb);
    switch (p->kind) {
        case FIND_TYPE:
            return *p->value.text == (dir ? 'd' : is_link(pb) ? 'l' : 'f');
        case FIND_NAME:
        case FIND_INAME:
        case FIND_PATH:
            return clarice_fnmatch(p->value.text, p->kind == FIND_PATH ? path : base,
                                   p->kind == FIND_INAME ? FNM_CASEFOLD : 0) == 0;
        /* The indexed walk supplies these fields even when the data fork is empty.
           Never inspect the file side of the catalog union for a directory. */
        case FIND_FTYPE:
            return !dir && (unsigned long)pb->hFileInfo.ioFlFndrInfo.fdType == p->value.number;
        case FIND_CREATOR:
            return !dir && (unsigned long)pb->hFileInfo.ioFlFndrInfo.fdCreator == p->value.number;
        case FIND_HASRSRC:
            return !dir && pb->hFileInfo.ioFlRLgLen > 0;
        case FIND_INVISIBLE:
            return ((dir ? pb->dirInfo.ioDrUsrWds.frFlags : pb->hFileInfo.ioFlFndrInfo.fdFlags) &
                    0x4000) != 0;
        case FIND_LOCKED:
            return !dir && (pb->hFileInfo.ioFlAttrib & 1);
        case FIND_EMPTY:
            return dir ? !pb->dirInfo.ioDrNmFls
                       : !pb->hFileInfo.ioFlLgLen && !pb->hFileInfo.ioFlRLgLen && !is_link(pb);
        case FIND_PRINT:
            if (explicit_print)
                walk_line(path);
            return 1;
        case FIND_DEPTH:
            return 1;
    }
    unsigned long count;
    if (p->kind == FIND_SIZE) {
        count =
            dir ? 0
                : (unsigned long)pb->hFileInfo.ioFlLgLen + (unsigned long)pb->hFileInfo.ioFlRLgLen;
        if (count)
            count = 1 + ((count - 1) >> p->shift);
    } else {
        unsigned long modified = dir ? pb->dirInfo.ioDrMdDat : pb->hFileInfo.ioFlMdDat;
        if (modified > find_time)
            return p->comparison == '-';
        count = (find_time - modified) / 86400UL;
    }
    return p->comparison == '+'   ? count > p->value.number
           : p->comparison == '-' ? count < p->value.number
                                  : count == p->value.number;
}

static int selected(const char *path, const char *base, const CInfoPBRec *pb) {
    int ok = 1;
    for (int i = 0; i < test_count; i++) {
        FindTest *p = &tests[i];
        if (p->kind == FIND_OR) {
            if (ok) {
                /* Finish this group, applying its negation at the close. */
                if (p->value.group < 0)
                    break;
                i = tests[p->value.group].value.group - 1;
            } else
                ok = 1;
        } else if (p->kind == FIND_CLOSE)
            ok ^= p->negate;
        else if (p->kind == FIND_OPEN) {
            if (!ok)
                i = p->value.group;
        } else if (ok)
            ok = test_entry(p, path, base, pb) ^ p->negate;
    }
    return ok && !explicit_print;
}
