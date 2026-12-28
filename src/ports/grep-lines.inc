/* Adapted from sbase grep.c. Copyright, permission and disclaimer in
   ../vendor/sbase/LICENSE. The normal matcher keeps the no-subexpressions
   path. Only -o needs byte ranges and only -B stores unprinted input. */
static void add_argument(char *s) {
    if (!strchr(s, '\n')) {
        addpattern(s);
        return;
    }
    FILE *fp = fmemopen(s, strlen(s) + 1, "r");
    if (!fp)
        eprintf("fmemopen:");
    addpatternfile(fp);
    efshut(fp, s);
}

static unsigned long before_count, after_count, match_limit = ~0UL;
static unsigned char only_matches, group_printed;

static unsigned long grep_count(const char *arg) {
    char *end;
    errno = 0;
    unsigned long n = strtoul(arg, &end, 10);
    if (*arg < '0' || *arg > '9' || *end || errno || n > 2147483647UL)
        enprintf(Error, "invalid count: %s\n", arg);
    return n;
}

/* Only unescaped ASCII alphanumerics are literals under both BRE and
   ERE. Keep the compiled expression for long and non-ASCII input. */
static const char *plain_pattern;
static void check_literal(void) {
    struct pattern *node = SLIST_FIRST(&phead);
    if (xflag || iflag || only_matches || !node || SLIST_NEXT(node, entry))
        return;
    const char *p = node->pattern;
    while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9'))
        p++;
    if (!*p && p != node->pattern && p - node->pattern <= 15)
        plain_pattern = node->pattern;
}

/* Both -o and ordinary fixed matching use the same case and whole-line
   rules. A fixed whole-line match ends at NUL, so -o always stops
   after the first such match, even on an empty line. */
static char *fixed_match(char *p, const char *pattern) {
    if (xflag)
        return (iflag ? strcasecmp : strcmp)(p, pattern) ? NULL : p;
    return (iflag ? strcasestr : strstr)(p, pattern);
}

static int selected_line(char *buf, ssize_t len) {
    struct pattern *node;
    if (plain_pattern && len <= 256) {
        /* Stop before high bytes so the regex engine retains ownership of
           non-ASCII rows. Only a possible start needs a substring search. */
        const signed char *p = (const signed char *)buf;
        while (*p > 0 && *p != *plain_pattern)
            p++;
        if (!*p)
            return 0;
        const char *start = (const char *)p;
        if (!Fflag)
            while (*p > 0)
                p++;
        if (Fflag || !*p)
            return strstr(start, plain_pattern) != NULL;
    }
    SLIST_FOREACH(node, &phead, entry) {
        if (Fflag) {
            if (fixed_match(buf, node->pattern))
                return 1;
        } else {
            int rc = regexec(&node->preg, buf, 0, NULL, 0);
            if (!rc)
                return 1;
            if (rc != REG_NOMATCH) {
                weprintf("regex execution failed (code %d)\n", rc);
                return -1;
            }
        }
    }
    return 0;
}

static void print_grep_line(const char *path, long line, char sep, const char *s) {
    if (!hflag && (many || Hflag))
        printf("%s%c", path, sep);
    if (mode == 'n')
        printf("%ld%c", line, sep);
    puts(s);
}

/* -o chooses the leftmost non-overlapping match across all expressions.
   Empty matches select the line but print nothing and must advance. */
static int print_matches(const char *path, long line, char *buf) {
    char *p = buf;
    int found = 0;
    for (;;) {
        port_poll();
        struct pattern *node;
        char *first = NULL, *last = NULL;
        SLIST_FOREACH(node, &phead, entry) {
            char *start, *end;
            if (Fflag) {
                start = fixed_match(p, node->pattern);
                if (!start)
                    continue;
                end = start + strlen(node->pattern);
            } else {
                regmatch_t match;
                int rc = regexec(&node->preg, p, 1, &match, p == buf ? 0 : REG_NOTBOL);
                if (rc == REG_NOMATCH)
                    continue;
                if (rc) {
                    weprintf("regex execution failed (code %d)\n", rc);
                    return -1;
                }
                start = p + match.rm_so;
                end = p + match.rm_eo;
            }
            if (!first || start < first || (start == first && end > last)) {
                first = start;
                last = end;
            }
        }
        if (!first)
            break;
        found = 1;
        if (first != last) {
            char saved = *last;
            *last = 0;
            print_grep_line(path, line, ':', first);
            *last = saved;
            if (!saved)
                break;
            p = last;
        } else {
            if (!*last)
                break;
            p = last + 1;
        }
    }
    return found;
}

/* Keep only pending leading context. Never size an allocation from an option. */
typedef struct PriorLine {
    struct PriorLine *next;
    char text[];
} PriorLine;

/* The same newlib buffer contract as port_getline. A complete buffered
   row is consumed in place before the next read. No borrowed address
   survives that read. Leading context takes a separate copy. */
static char *grep_row(FILE *fp, ssize_t *length) {
    static char *owned;
    static size_t capacity;
#if defined(__NEWLIB__) || defined(__APPLE__)
    if (fp->_r > 0) {
        unsigned char *start = fp->_p;
        unsigned char *end = memchr(start, '\n', fp->_r);
        if (end) {
            if (app_yield())
                exit(130);
            *length = end - start;
            fp->_r -= *length + 1;
            fp->_p = end + 1;
            *end = 0;
            return (char *)start;
        }
    }
#endif
    ssize_t len = getline(&owned, &capacity, fp);
    if (len <= 0)
        return NULL;
    if (owned[len - 1] == '\n')
        owned[--len] = 0;
    *length = len;
    return owned;
}

static int grep(FILE *fp, const char *str) {
    char *buf;
    ssize_t len;
    long n = 0, last = 0;
    unsigned long count = 0, after = 0, kept = 0;
    PriorLine *head = NULL, **tail = &head;
    int result = NoMatch;
    int context = (!mode || mode == 'n') && !only_matches && (before_count || after_count);
    while ((count < match_limit || after) && (buf = grep_row(fp, &len)) != NULL) {
        n++;
        int match = count < match_limit;
        if (match) {
            if (only_matches && !vflag && (!mode || mode == 'n'))
                match = print_matches(str, n, buf);
            else {
                match = selected_line(buf, len);
                if (match >= 0)
                    match = match != vflag;
            }
            if (match < 0) {
                /* Match failure is local to this input, even for -v. */
                result = Error;
                break;
            }
        }
        if (match) {
            count++;
            if (mode == 'q')
                exit(Match);
            if (mode == 'l') {
                puts(str);
                break;
            }
            if (mode == 'c' || only_matches)
                continue;
            if (context) {
                if (group_printed && (!last || n - kept > last + 1))
                    puts("--");
                group_printed = 1;
                while (head) {
                    port_poll();
                    PriorLine *item = head;
                    head = item->next;
                    print_grep_line(str, n - kept, '-', item->text);
                    free(item);
                    kept--;
                }
                tail = &head;
                after = after_count;
            }
            print_grep_line(str, n, ':', buf);
            last = n;
        } else if (after) {
            print_grep_line(str, n, '-', buf);
            last = n;
            after--;
        } else if (context && before_count) {
            if (kept == before_count) {
                PriorLine *item = head;
                head = item->next;
                if (!head)
                    tail = &head;
                free(item);
                kept--;
            }
            PriorLine *item = enmalloc(Error, sizeof *item + len + 1);
            item->next = NULL;
            memcpy(item->text, buf, len + 1);
            *tail = item;
            tail = &item->next;
            kept++;
        }
    }
    while (head) {
        PriorLine *item = head;
        head = item->next;
        free(item);
    }
    if (result == Error)
        return Error;
    if (mode == 'c') {
        if (recursive && !hflag && (many || Hflag))
            printf("%s:", str);
        printf("%lu\n", count);
    }
    if (ferror(fp)) {
        weprintf("%s: read error:", str);
        return Error;
    }
    return count ? Match : NoMatch;
}
