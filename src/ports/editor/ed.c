/* Adapted from sbase ed.c c546c3a5724c81cee9a11d816a38ccdf17472129. See LICENSE file for copyright and license details. */
#include "compat.h"
#include "safe-save.h"
void *begin_checked(const char *, char *, unsigned long);
int finish_checked(void *);
#include <regex.h>
#include <limits.h>
#include <stdint.h>
#include <ctype.h>
static void *grow(void *p, size_t n, size_t w) {
    return n > SIZE_MAX / w ? NULL : realloc(p, n * w);
}
#define reallocarray grow

#define REGEXSIZE  100
#define LINESIZE    80
#define NUMLINES    32
#define CACHESIZ  4096
#define AFTER     0
#define BEFORE    1

typedef struct {
    char *str;
    size_t cap;
    size_t siz;
} String;

struct hline {
    off_t seek;
    char global;
    int next, prev;
};

struct undo {
    int curln, lastln;
    size_t nr, cap;
    struct link {
        int to1, from1;
        int to2, from2;
    } *vec;
};

static char *prompt = "*";
static regex_t *pattern;
static regmatch_t matchs[10];
static String lastre;

static int optverbose, optprompt, exstatus, optdiag = 1;
static int marks['z' - 'a' + 1];
static int nlines, line1, line2;
static int curln, lastln, ocurln, olastln;

static char *lasterr;
static size_t idxsize, lastidx;
static struct hline *zero;
static String text;
static char savfname[FILENAME_MAX];
/* Store offsets, not pointers, so scratch can grow without invalidating undo. */
static char *store;
static size_t used, capacity;
static int pflag, modflag, uflag, gflag;

static String cmdline;
static char *ocmdline;
static int inputidx;
static char *rhs;
static char *lastmatch;
static struct undo udata;
static int newcmd;

static void undo(void);

static void error(char *msg) {
    exstatus = 1;
    lasterr = msg;
    puts("?");

    if (optverbose)
        puts(msg);
    port_exit(1);
}

static int nextln(int line) {
    ++line;
    return (line > lastln) ? 0 : line;
}

static int prevln(int line) {
    --line;
    return (line < 0) ? lastln : line;
}

static String *copystring(String *s, char *from) {
    size_t len;
    char *t;

    if ((t = strdup(from)) == NULL)
        error("out of memory");
    len = strlen(t);

    free(s->str);
    s->str = t;
    s->siz = len;
    s->cap = len;

    return s;
}

static String *string(String *s) {
    free(s->str);
    s->str = NULL;
    s->siz = 0;
    s->cap = 0;

    return s;
}

static char *addchar(char c, String *s) {
    size_t cap = s->cap, siz = s->siz;
    char *t = s->str;

    if (siz >= cap && (cap > SIZE_MAX - LINESIZE || (t = realloc(t, cap += LINESIZE)) == NULL))
        error("out of memory");
    t[siz++] = c;
    s->siz = siz;
    s->cap = cap;
    s->str = t;
    return t;
}

static void chksignals(void);

static int input(void) {
    int ch;

    chksignals();

    ch = cmdline.str[inputidx];
    if (ch != '\0')
        inputidx++;
    return ch;
}

static int back(int c) {
    if (c == '\0')
        return c;
    return cmdline.str[--inputidx] = c;
}

static int makeline(char *s, int *off) {
    struct hline *lp;
    size_t len;
    char *begin = s;
    int c;

    if (lastidx >= idxsize) {
        lp = NULL;
        if (idxsize <= SIZE_MAX - NUMLINES)
            lp = reallocarray(zero, idxsize + NUMLINES, sizeof(*lp));
        if (!lp)
            error("out of memory");
        idxsize += NUMLINES;
        zero = lp;
    }
    lp = zero + lastidx;
    lp->global = 0;

    if (!s) {
        lp->seek = -1;
        len = 0;
    } else {
        while ((c = *s++) && c != '\n')
            ;
        len = s - begin;
        if (len > SIZE_MAX - used)
            error("too large");
        if (used + len > capacity) {
            size_t n = capacity ? capacity : 1024;
            while (n < used + len) {
                if (n > SIZE_MAX / 2)
                    error("too large");
                n *= 2;
            }
            char *p = realloc(store, n);
            if (!p)
                error("out of memory");
            store = p;
            capacity = n;
        }
        lp->seek = used;
        memcpy(store + used, begin, len);
        used += len;
    }
    if (off)
        *off = len;
    ++lastidx;
    return lp - zero;
}

static int getindex(int line) {
    struct hline *lp;
    int n;

    if (line == -1)
        line = 0;
    for (n = 0, lp = zero; n != line; n++)
        lp = zero + lp->next;

    return lp - zero;
}

static char *text_at(int index) {

    struct hline *lp;
    off_t off;

    lp = zero + index;
    text.siz = 0;
    off = lp->seek;

    if (off == (off_t)-1)
        return addchar('\0', &text);

    chksignals();
    while (off < used && store[off] && store[off] != '\n')
        addchar(store[off++], &text);

    addchar('\n', &text);
    addchar('\0', &text);
    return text.str;
}

static char *gettxt(int line) {
    return text_at(getindex(line));
}

static void setglobal(int i, int v) {
    zero[getindex(i)].global = v;
}

static void clearundo(void) {
    free(udata.vec);
    udata.vec = NULL;
    newcmd = udata.nr = udata.cap = 0;
    modflag = 0;
}

static void newundo(int from1, int from2) {
    struct link *p;

    if (newcmd) {
        clearundo();
        udata.curln = ocurln;
        udata.lastln = olastln;
    }
    if (udata.nr >= udata.cap) {
        size_t siz = (udata.cap + 10) * sizeof(struct link);
        if ((p = realloc(udata.vec, siz)) == NULL)
            error("out of memory");
        udata.vec = p;
        udata.cap = udata.cap + 10;
    }
    p = &udata.vec[udata.nr++];
    p->from1 = from1;
    p->to1 = zero[from1].next;
    p->from2 = from2;
    p->to2 = zero[from2].prev;
}

/*
 * relink: to1   <- from1
 *         from2 -> to2
 */
static void relink(int to1, int from1, int from2, int to2) {
    newundo(from1, from2);
    zero[from1].next = to1;
    zero[from2].prev = to2;
    modflag = 1;
}

static void undo(void) {
    struct link *p;

    if (udata.nr == 0)
        return;
    for (p = &udata.vec[udata.nr - 1]; udata.nr > 0; --p) {
        --udata.nr;
        zero[p->from1].next = p->to1;
        zero[p->from2].prev = p->to2;
    }
    free(udata.vec);
    udata.vec = NULL;
    udata.cap = 0;
    curln = udata.curln;
    lastln = udata.lastln;
}

static void inject(char *s, int where) {
    int off, k, begin, end;

    if (where == BEFORE) {
        begin = getindex(curln - 1);
        end = getindex(nextln(curln - 1));
    } else {
        /* The sentinel already links to the tail when loading a file. */
        begin = curln == lastln ? zero[0].prev : getindex(curln);
        end = getindex(nextln(curln));
    }
    while (*s) {
        k = makeline(s, &off);
        s += off;
        relink(k, begin, k, begin);
        relink(end, k, end, k);
        ++lastln;
        ++curln;
        begin = k;
    }
}

static void clearbuf(void) {
    free(store);
    store = NULL;
    used = capacity = 0;
    free(zero);
    zero = NULL;
    idxsize = lastidx = curln = lastln = 0;
    modflag = lastln = curln = 0;
}

static void setscratch(void) {
    int k;

    clearbuf();
    clearundo();

    if ((k = makeline(NULL, NULL)))
        error("input/output error in scratch file");
    relink(k, k, k, k);
    clearundo();
}

static void compile(int delim) {
    int n, ret, c, bracket;
    static char buf[BUFSIZ];

    if (!isgraph(delim))
        error("invalid pattern delimiter");

    bracket = lastre.siz = 0;
    for (n = 0;; ++n) {
        c = input();
        if (c == delim && !bracket || c == '\0') {
            break;
        } else if (c == '\\') {
            addchar(c, &lastre);
            c = input();
        } else if (c == '[') {
            bracket = 1;
        } else if (c == ']') {
            bracket = 0;
        }
        addchar(c, &lastre);
    }
    if (n == 0) {
        if (!pattern)
            error("no previous pattern");
        return;
    }
    addchar('\0', &lastre);

    if (pattern)
        regfree(pattern);
    if (!pattern && (!(pattern = malloc(sizeof(*pattern)))))
        error("out of memory");
    if ((ret = regcomp(pattern, lastre.str, 0))) {
        regerror(ret, pattern, buf, sizeof(buf));
        error(buf);
    }
}

static int match(int num) {
    int r;

    lastmatch = gettxt(num);
    text.str[text.siz - 2] = '\0';
    r = !regexec(pattern, lastmatch, 10, matchs, 0);
    text.str[text.siz - 2] = '\n';

    return r;
}

static int rematch(int num) {
    regoff_t off = matchs[0].rm_eo;
    regmatch_t *m;
    int r;

    text.str[text.siz - 2] = '\0';
    r = !regexec(pattern, lastmatch + off, 10, matchs, REG_NOTBOL);
    text.str[text.siz - 2] = '\n';

    if (!r)
        return 0;

    if (matchs[0].rm_eo > 0) {
        lastmatch += off;
        return 1;
    }

    /* Zero width match was found at the end of the input, done */
    if (lastmatch[off] == '\n') {
        lastmatch += off;
        return 0;
    }

    /* Zero width match at the current posiion, find the next one */
    text.str[text.siz - 2] = '\0';
    r = !regexec(pattern, lastmatch + off + 1, 10, matchs, REG_NOTBOL);
    text.str[text.siz - 2] = '\n';

    if (!r)
        return 0;

    /* Re-adjust matches to account for +1 in regexec */
    for (m = matchs; m < &matchs[10]; m++) {
        m->rm_so += 1;
        m->rm_eo += 1;
    }
    lastmatch += off;

    return 1;
}

static int search(int way) {
    int i;

    i = curln;
    do {
        chksignals();

        i = (way == '?') ? prevln(i) : nextln(i);
        if (i > 0 && match(i))
            return i;
    } while (i != curln);

    error("invalid address");
    return -1; /* not reached */
}

static void skipblank(void) {
    char c;

    while ((c = input()) == ' ' || c == '\t')
        ;
    back(c);
}

static void ensureblank(void) {
    char c;

    switch ((c = input())) {
        case ' ':
        case '\t':
            skipblank();
        case '\0':
            back(c);
            break;
        default:
            error("unknown command");
    }
}

static int getnum(void) {
    int ln, n, c;

    for (ln = 0; isdigit(c = input()); ln += n) {
        if (ln > INT_MAX / 10)
            goto invalid;
        n = c - '0';
        ln *= 10;
        if (INT_MAX - ln < n)
            goto invalid;
    }
    back(c);
    return ln;

invalid:
    error("invalid address");
    return -1; /* not reached */
}

static int linenum(int *line) {
    int ln, c;

    skipblank();

    switch (c = input()) {
        case '.':
            ln = curln;
            break;
        case '\'':
            skipblank();
            if (!islower(c = input()))
                error("invalid mark character");
            if (!(ln = marks[c - 'a']))
                error("invalid address");
            break;
        case '$':
            ln = lastln;
            break;
        case '?':
        case '/':
            compile(c);
            ln = search(c);
            break;
        case '^':
        case '-':
        case '+':
            ln = curln;
            back(c);
            break;
        default:
            back(c);
            if (isdigit(c))
                ln = getnum();
            else
                return 0;
            break;
    }
    *line = ln;
    return 1;
}

static int address(int *line) {
    int ln, sign, c, num;

    if (!linenum(&ln))
        return 0;

    for (;;) {
        skipblank();
        if ((c = input()) != '+' && c != '-' && c != '^')
            break;
        sign = c == '+' ? 1 : -1;
        num = isdigit(back(input())) ? getnum() : 1;
        num *= sign;
        if (INT_MAX - ln < num)
            goto invalid;
        ln += num;
    }
    back(c);

    if (ln < 0 || ln > lastln)
        error("invalid address");
    *line = ln;
    return 1;

invalid:
    error("invalid address");
    return -1; /* not reached */
}

static void getlst(void) {
    int ln, c;

    if ((c = input()) == ',') {
        line1 = 1;
        line2 = lastln;
        nlines = lastln;
        return;
    } else if (c == ';') {
        line1 = curln;
        line2 = lastln;
        nlines = lastln - curln + 1;
        return;
    }
    back(c);
    line2 = curln;
    for (nlines = 0; address(&ln);) {
        line1 = line2;
        line2 = ln;
        ++nlines;

        skipblank();
        if ((c = input()) != ',' && c != ';') {
            back(c);
            break;
        }
        if (c == ';')
            curln = line2;
    }
    if (nlines > 2)
        nlines = 2;
    else if (nlines <= 1)
        line1 = line2;
}

static void deflines(int def1, int def2) {
    if (!nlines) {
        line1 = def1;
        line2 = def2;
    }
    if (line1 > line2 || line1 < 0 || line2 > lastln)
        error("invalid address");
}

static void quit(void) {
    clearbuf();
    exit(exstatus);
}

static void setinput(char *s) {
    copystring(&cmdline, s);
    inputidx = 0;
}

static void getinput(void) {
    int ch;

    string(&cmdline);

    while ((ch = getc(stdin)) != '\n' && ch != EOF) {
        if (ch == '\\') {
            if ((ch = getc(stdin)) == EOF)
                break;
            if (ch != '\n')
                addchar('\\', &cmdline);
        }
        addchar(ch, &cmdline);
    }

    addchar('\0', &cmdline);
    inputidx = 0;

    if (ch == EOF) {
        chksignals();
        if (ferror(stdin)) {
            exstatus = 1;
            fputs("ed: error reading input\n", stderr);
        }
        quit();
    }
}

static int moreinput(void) {
    if (!uflag)
        return cmdline.str[inputidx] != '\0';

    getinput();
    return 1;
}

static void dowrite(const char *, int);

static void chksignals(void) {
    port_poll();
}
static void dowrite(const char *fname, int trunc) {
    char path[264];
    if (!trunc || *fname == '!')
        error("unsupported");
    void *token = begin_checked(fname, path, sizeof path);
    if (!token)
        error("stage");
    FILE *out = fopen(path, "w");
    int failed = !out;
    int index = failed || line1 > line2 ? 0 : getindex(line1);
    for (int i = line1; !failed && i <= line2; ++i) {
        text_at(index);
        index = zero[index].next;
        size_t n = text.siz - 1;
        failed = fwrite(text.str, 1, n, out) != n;
    }
    if (out && fclose(out))
        failed = 1;
    if (failed) {
        cli_replace_abort(token);
        error("write");
    }
    port_poll();
    if (finish_checked(token))
        error("commit");
    if (fname != savfname)
        strcpy(savfname, fname);
    if (line1 == 1 && line2 == lastln)
        modflag = 0;
}

static void doread(const char *fname) {
    int r;
    size_t cnt;
    ssize_t len;
    char *p;
    FILE *aux;
    static size_t n;

    static char *s;
    static FILE *fp;

    if (*fname == '!' || !(fp = fopen(fname, "r")))
        error("read");

    curln = line2;
    for (cnt = 0; (len = getline(&s, &n, fp)) > 0; cnt += (size_t)len) {
        chksignals();
        if (memchr(s, 0, len))
            error("binary input");
        if (s[len - 1] != '\n') {
            if (len + 1 >= n) {
                if (n == SIZE_MAX || !(p = realloc(s, ++n)))
                    error("out of memory");
                s = p;
            }
            s[len] = '\n';
            s[len + 1] = '\0';
        }
        inject(s, AFTER);
    }
    if (optdiag)
        printf("%zu\n", cnt);

    aux = fp;
    fp = NULL;
    r = ferror(aux) || !feof(aux);
    if (fclose(aux))
        r = 1;
    if (r)
        error("input/output error");
}

static void doprint(void) {
    int i, c;
    char *s, *str;

    if (line1 <= 0 || line2 > lastln)
        error("incorrect address");
    /* Printing cannot edit links. Walk the range once, including after undo. */
    int index = getindex(line1);
    for (i = line1; i <= line2; ++i) {
        chksignals();
        if (pflag == 'n')
            printf("%d\t", i);
        s = text_at(index);
        index = zero[index].next;
        for (; (c = *s) != '\n'; ++s) {
            if (pflag != 'l')
                goto print_char;
            switch (c) {
                case '$':
                    str = "\\$";
                    goto print_str;
                case '\t':
                    str = "\\t";
                    goto print_str;
                case '\b':
                    str = "\\b";
                    goto print_str;
                case '\\':
                    str = "\\\\";
                    goto print_str;
                default:
                    if (!isprint(c)) {
                        printf("\\x%x", 0xFF & c);
                        break;
                    }
                print_char:
                    putchar(c);
                    break;
                print_str:
                    fputs(str, stdout);
                    break;
            }
        }
        if (pflag == 'l')
            fputs("$", stdout);
        putc('\n', stdout);
    }
    curln = i - 1;
}

static void dohelp(void) {
    if (lasterr)
        puts(lasterr);
}

static void chkprint(int flag) {
    int c;

    if (flag) {
        if ((c = input()) == 'p' || c == 'l' || c == 'n')
            pflag = c;
        else
            back(c);
    }
    if ((c = input()) != '\0' && c != '\n')
        error("invalid command suffix");
}

static char *getfname(int comm) {
    int c;
    char *bp;
    static char fname[FILENAME_MAX];

    skipblank();
    if ((c = input()) == '!') {
        return strcpy(fname, "!");
    }
    back(c);
    for (bp = fname; bp < &fname[FILENAME_MAX]; *bp++ = c) {
        if ((c = input()) == '\0')
            break;
    }
    if (bp == fname) {
        if (savfname[0] == '\0')
            error("no current filename");
        return savfname;
    }
    if (bp == &fname[FILENAME_MAX])
        error("file name too long");
    *bp = '\0';

    if (fname[0] == '!')
        return fname;
    if (savfname[0] == '\0' || comm == 'e' || comm == 'f')
        strcpy(savfname, fname);
    return fname;
}

static void append(int num) {
    int ch;
    static String line;

    curln = num;
    while (moreinput()) {
        string(&line);
        while ((ch = input()) != '\n' && ch != '\0')
            addchar(ch, &line);
        addchar('\n', &line);
        addchar('\0', &line);

        if (!strcmp(line.str, ".\n") || !strcmp(line.str, "."))
            break;
        inject(line.str, AFTER);
    }
}

static void delete(int from, int to) {
    int lto, lfrom;

    if (!from)
        error("incorrect address");

    lfrom = getindex(prevln(from));
    lto = getindex(nextln(to));
    lastln -= to - from + 1;
    curln = (from > lastln) ? lastln : from;
    ;
    relink(lto, lfrom, lto, lfrom);
}

static void move(int where) {
    int before, after, lto, lfrom;

    if (!line1 || (where >= line1 && where <= line2))
        error("incorrect address");

    before = getindex(prevln(line1));
    after = getindex(nextln(line2));
    lfrom = getindex(line1);
    lto = getindex(line2);
    relink(after, before, after, before);

    if (where < line1) {
        curln = where + line1 - line2 + 1;
    } else {
        curln = where;
        where -= line1 - line2 + 1;
    }
    before = getindex(where);
    after = getindex(nextln(where));
    relink(lfrom, before, lfrom, before);
    relink(after, lto, after, lto);
}

static void join(void) {
    int i;
    char *t, c;
    static String s;

    string(&s);
    for (i = line1;; i = nextln(i)) {
        chksignals();
        for (t = gettxt(i); (c = *t) != '\n'; ++t)
            addchar(*t, &s);
        if (i == line2)
            break;
    }

    addchar('\n', &s);
    addchar('\0', &s);
    delete(line1, line2);
    inject(s.str, BEFORE);
}

static void scroll(int num) {
    int max, ln, cnt;

    if (!line1 || line1 == lastln)
        error("incorrect address");

    ln = line1;
    max = line1 + num;
    if (max > lastln)
        max = lastln;
    for (cnt = line1; cnt < max; cnt++) {
        chksignals();
        fputs(gettxt(ln), stdout);
        ln = nextln(ln);
    }
    curln = ln;
}

static void copy(int where) {

    if (!line1)
        error("incorrect address");
    curln = where;

    while (line1 <= line2) {
        chksignals();
        inject(gettxt(line1), AFTER);
        if (line2 >= curln)
            line2 = nextln(line2);
        line1 = nextln(line1);
        if (line1 >= curln)
            line1 = nextln(line1);
    }
}

static void execsh(void) {
    error("shell disabled");
}

static void getrhs(int delim) {
    int c;
    static String s;

    string(&s);
    while ((c = input()) != '\0' && c != delim)
        addchar(c, &s);
    addchar('\0', &s);
    if (c == '\0') {
        pflag = 'p';
        back(c);
    }

    if (!strcmp("%", s.str)) {
        if (!rhs)
            error("no previous substitution");
        free(s.str);
    } else {
        free(rhs);
        rhs = s.str;
    }
    s.str = NULL;
}

static int getnth(void) {
    int c;

    if ((c = input()) == 'g') {
        return -1;
    } else if (isdigit(c)) {
        if (c == '0')
            return -1;
        return c - '0';
    } else {
        back(c);
        return 1;
    }
}

static void addpre(String *s) {
    char *p;

    for (p = lastmatch; p < lastmatch + matchs[0].rm_so; ++p)
        addchar(*p, s);
}

static void addpost(String *s) {
    char c, *p;

    for (p = lastmatch + matchs[0].rm_eo; (c = *p); ++p)
        addchar(c, s);
    addchar('\0', s);
}

static int addsub(String *s, int nth, int nmatch) {
    char *end, *q, *p, c;
    int sub;

    if (nth != nmatch && nth != -1) {
        q = lastmatch + matchs[0].rm_so;
        end = lastmatch + matchs[0].rm_eo;
        while (q < end)
            addchar(*q++, s);
        return 0;
    }

    for (p = rhs; (c = *p); ++p) {
        switch (c) {
            case '&':
                sub = 0;
                goto copy_match;
            case '\\':
                if ((c = *++p) == '\0')
                    return 1;
                if (!isdigit(c))
                    goto copy_char;
                sub = c - '0';
            copy_match:
                q = lastmatch + matchs[sub].rm_so;
                end = lastmatch + matchs[sub].rm_eo;
                while (q < end)
                    addchar(*q++, s);
                break;
            default:
            copy_char:
                addchar(c, s);
                break;
        }
    }
    return 1;
}

static int subline(int num, int nth) {
    int i, m, changed;
    static String s;

    string(&s);
    i = changed = 0;
    for (m = match(num); m; m = (nth < 0 || i < nth) && rematch(num)) {
        chksignals();
        addpre(&s);
        changed |= addsub(&s, nth, ++i);
    }
    if (!changed)
        return 0;
    addpost(&s);
    delete(num, num);
    curln = prevln(num);
    inject(s.str, AFTER);
    return 1;
}

static void subst(int nth) {
    int i, line, next, changed = 0;

    line = line1;
    for (i = 0; i < line2 - line1 + 1; i++) {
        chksignals();

        next = getindex(nextln(line));
        changed |= subline(line, nth);

        /*
		 * The substitution command can add lines, so
		 * we have to skip lines until we find the
		 * index that we saved before the substitution
		 */
        do
            line = nextln(line);
        while (getindex(line) != next);
    }
    if (!changed && !gflag)
        error("no match");
}

static void docmd(void) {

    int cmd, c, line3, num, trunc;

repeat:
    skipblank();
    cmd = input();
    trunc = pflag = 0;
    switch (cmd) {
        case '&':
            skipblank();
            chkprint(0);
            if (!ocmdline)
                error("no previous command");
            setinput(ocmdline);
            getlst();
            goto repeat;
        case '!':
            execsh();
            break;
        case '\0':
            num = gflag ? curln : curln + 1;
            deflines(num, num);
            line1 = line2;
            pflag = 'p';
            goto print;
        case 'l':
        case 'n':
        case 'p':
            back(cmd);
            chkprint(1);
            deflines(curln, curln);
            goto print;
        case 'g':
        case 'G':
        case 'v':
        case 'V':
            error("cannot nest global commands");
        case 'H':
            if (nlines > 0)
                goto unexpected;
            chkprint(0);
            optverbose ^= 1;
            break;
        case 'h':
            if (nlines > 0)
                goto unexpected;
            chkprint(0);
            dohelp();
            break;
        case 'w':
            trunc = 1;
        case 'W':
            ensureblank();
            deflines(nextln(0), lastln);
            dowrite(getfname(cmd), trunc);
            break;
        case 'r':
            ensureblank();
            if (nlines > 1)
                goto bad_address;
            deflines(lastln, lastln);
            doread(getfname(cmd));
            break;
        case 'd':
            chkprint(1);
            deflines(curln, curln);
            delete(line1, line2);
            break;
        case '=':
            if (nlines > 1)
                goto bad_address;
            chkprint(1);
            deflines(lastln, lastln);
            printf("%d\n", line1);
            break;
        case 'u':
            if (nlines > 0)
                goto bad_address;
            chkprint(1);
            if (udata.nr == 0)
                error("nothing to undo");
            undo();
            break;
        case 's':
            deflines(curln, curln);
            c = input();
            compile(c);
            getrhs(c);
            num = getnth();
            chkprint(1);
            subst(num);
            break;
        case 'i':
            if (nlines > 1)
                goto bad_address;
            chkprint(1);
            deflines(curln, curln);
            if (!line1)
                line1++;
            append(prevln(line1));
            break;
        case 'a':
            if (nlines > 1)
                goto bad_address;
            chkprint(1);
            deflines(curln, curln);
            append(line1);
            break;
        case 'm':
            deflines(curln, curln);
            if (!address(&line3))
                line3 = curln;
            chkprint(1);
            move(line3);
            break;
        case 't':
            deflines(curln, curln);
            if (!address(&line3))
                line3 = curln;
            chkprint(1);
            copy(line3);
            break;
        case 'c':
            chkprint(1);
            deflines(curln, curln);
            delete(line1, line2);
            append(prevln(line1));
            break;
        case 'j':
            chkprint(1);
            deflines(curln, curln + 1);
            if (line1 != line2 && curln != 0)
                join();
            break;
        case 'z':
            if (nlines > 1)
                goto bad_address;

            num = 0;
            if (isdigit(back(input())))
                num = getnum();

            if (num <= 0)
                num = 23;
            chkprint(1);
            deflines(curln, curln);
            scroll(num);
            break;
        case 'k':
            if (nlines > 1)
                goto bad_address;
            if (!islower(c = input()))
                error("invalid mark character");
            chkprint(1);
            deflines(curln, curln);
            marks[c - 'a'] = line1;
            break;
        case 'P':
            if (nlines > 0)
                goto unexpected;
            chkprint(1);
            optprompt ^= 1;
            break;
        case 'x':
            trunc = 1;
        case 'X':
            ensureblank();
            if (nlines > 0)
                goto unexpected;
            exstatus = 0;
            deflines(nextln(0), lastln);
            dowrite(getfname(cmd), trunc);
        case 'Q':
        case 'q':
            if (nlines > 0)
                goto unexpected;
            if (cmd != 'Q' && modflag)
                goto modified;
            modflag = 0;
            quit();
            break;
        case 'f':
            ensureblank();
            if (nlines > 0)
                goto unexpected;
            if (back(input()) != '\0')
                getfname(cmd);
            else
                puts(savfname);
            chkprint(0);
            break;
        case 'E':
        case 'e':
            ensureblank();
            if (nlines > 0)
                goto unexpected;
            if (cmd == 'e' && modflag)
                goto modified;
            setscratch();
            deflines(curln, curln);
            doread(getfname(cmd));
            clearundo();
            modflag = 0;
            break;
        default:
            error("unknown command");
        bad_address:
            error("invalid address");
        modified:
            modflag = 0;
            error("warning: file modified");
        unexpected:
            error("unexpected address");
    }

    if (!pflag)
        return;
    line1 = line2 = curln;

print:
    doprint();
}

static int chkglobal(void) {
    int delim, c, dir, i, v;

    uflag = 1;
    gflag = 0;
    skipblank();

    switch (c = input()) {
        case 'g':
            uflag = 0;
        case 'G':
            dir = 1;
            break;
        case 'v':
            uflag = 0;
        case 'V':
            dir = 0;
            break;
        default:
            back(c);
            return 0;
    }
    gflag = 1;
    deflines(nextln(0), lastln);
    delim = input();
    compile(delim);

    for (i = 1; i <= lastln; ++i) {
        chksignals();
        if (i >= line1 && i <= line2)
            v = match(i) == dir;
        else
            v = 0;
        setglobal(i, v);
    }

    return 1;
}

static void savecmd(void) {
    int ch;

    skipblank();
    ch = input();
    if (ch != '&') {
        ocmdline = strdup(cmdline.str);
        if (ocmdline == NULL)
            error("out of memory");
    }
    back(ch);
}

static void doglobal(void) {
    int cnt, ln, k, idx, c;

    skipblank();
    gflag = 1;
    if (uflag)
        chkprint(0);

    ln = line1;
    for (cnt = 0; cnt < lastln;) {
        chksignals();
        k = getindex(ln);
        if (zero[k].global) {
            zero[k].global = 0;
            curln = ln;
            nlines = 0;

            if (!uflag) {
                idx = inputidx;
                getlst();
                for (;;) {
                    docmd();
                    if (!(c = input()))
                        break;
                    back(c);
                }
                inputidx = idx;
                continue;
            }

            line1 = line2 = ln;
            pflag = 0;
            doprint();

            for (;;) {
                getinput();
                if (strcmp(cmdline.str, "") == 0)
                    break;
                savecmd();
                getlst();
                docmd();
            }

        } else {
            cnt++;
            ln = nextln(ln);
        }
    }
}

static void edit(void) {
    for (;;) {
        newcmd = 1;
        ocurln = curln;
        olastln = lastln;
        if (optprompt) {
            fputs(prompt, stdout);
            fflush(stdout);
        }

        getinput();
        getlst();
        chkglobal() ? doglobal() : docmd();
    }
}

static void init(char *fname) {
    size_t len;

    setscratch();
    if (!fname)
        return;
    if ((len = strlen(fname)) >= FILENAME_MAX || len == 0)
        error("incorrect filename");
    memcpy(savfname, fname, len);
    doread(fname);
    clearundo();
}

int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        puts("Usage: ed [file] < script\n"
             "One command per line. 1,$p prints all lines. 1s/old/new/ replaces text on line 1.\n"
             "Use u to undo, w to save, q to quit or Q to discard.\n"
             "Text only. Scratch uses RAM. No shell escapes or append writes.\n"
             "Errors stop the script. Earlier saves remain in effect.");
        return 0;
    }
    optdiag = 0;
    if (argc > 2)
        return 2;
    init(argc == 2 ? argv[1] : NULL);
    edit();
    return 0;
}
