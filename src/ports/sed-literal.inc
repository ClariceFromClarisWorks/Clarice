/* A short alphanumeric sequence in the parsed regex is literal in both BRE
 * and ERE. Keep its bytes beside the compiled regex so // still refers to
 * a normal regex and upstream free_s_arg keeps a single owner. */
static regex_t *compile_substitution_regex(Sarg *arg, char *pattern, int flags) {
    size_t n = 0;
    while (n < 15 &&
           ((pattern[n] >= 'a' && pattern[n] <= 'z') || (pattern[n] >= 'A' && pattern[n] <= 'Z') ||
            (pattern[n] >= '0' && pattern[n] <= '9')))
        n++;
    arg->literal_length = pattern[n] == '\0' ? n : 0;
    size_t extra = arg->literal_length ? n + 1 : 0;
    regex_t *re = emalloc(sizeof(*re) + extra);
    eregcomp(re, pattern, flags);
    if (extra)
        memcpy(re + 1, pattern, extra);
    return re;
}

/* Leave multibyte/invalid input to the regex engine. Bound both this check
 * and the uninterruptible libc search; long lines retain normal regex polls. */
static const char *substitution_literal(const Sarg *arg, const char *line) {
    if (arg->re && arg->literal_length) {
        for (size_t i = 0; i <= 256; i++) {
            if (!line[i])
                return (const char *)(arg->re + 1);
            if ((unsigned char)line[i] >= 0x80)
                break;
        }
    }
    return NULL;
}

static int literal_match(const char *haystack, const char *needle, size_t n, regmatch_t *match) {
    const char *p = strstr(haystack, needle);
    if (!p)
        return 0;
    match->rm_so = p - haystack;
    match->rm_eo = match->rm_so + n;
    return 1;
}
