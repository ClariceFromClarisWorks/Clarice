/* Automatic names are one portable HFS component, never a server-selected path.
 * Keep explicit -O under the existing namespace policy. Percent decoding here
 * is URL/extended-header decoding; encode_name then quotes literal '%' for the
 * shell namespace so it cannot be interpreted a second time. */
#ifndef CLARICE_HTTP_FILENAME_H
#define CLARICE_HTTP_FILENAME_H
static int download_name_equal(const char *s, size_t n, const char *word) {
    return strlen(word) == n && !strncasecmp(s, word, n);
}
static int download_hex(unsigned char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}
static int download_name(const char *s, size_t n, int percent, char out[32]) {
    unsigned used = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = s[i];
        if (percent && c == '%') {
            if (i + 2 >= n)
                return 0;
            int a = download_hex(s[i + 1]), b = download_hex(s[i + 2]);
            if (a < 0 || b < 0)
                return 0;
            c = a * 16 + b;
            i += 2;
        }
        /* Automatic non-ASCII conversion is intentionally not guessed: use -O
         * for a native Macintosh name whose character encoding is known. */
        if (c < 32 || c >= 127 || c == '/' || c == '\\' || c == ':' || used == 31)
            return 0;
        out[used++] = c;
    }
    out[used] = 0;
    return used && strcmp(out, ".") && strcmp(out, "..");
}
static int download_url_name(const char *path, char out[32]) {
    size_t n = strcspn(path, "?#"), leaf = n;
    if (!n || path[n - 1] == '/') {
        strcpy(out, "index.html");
        return 1;
    }
    while (leaf && path[leaf - 1] != '/')
        leaf--;
    return download_name(path + leaf, n - leaf, 1, out);
}
static int download_token(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           (c && strchr("!#$%&'*+-.^_`|~", c));
}
/* RFC 6266 filename and ASCII-compatible RFC 5987 filename*. Unsupported
 * encodings or unsafe names fall back to the URL, not to a truncated name.
 * Ambiguous duplicate parameters invalidate the complete suggestion. */
static int download_disposition(const char *s, size_t n, char out[32]) {
    size_t i = 0, begin;
    char plain[32] = "", extended[32] = "";
    int have_plain = 0, have_extended = 0;
    while (i < n && (s[i] == ' ' || s[i] == '\t'))
        i++;
    begin = i;
    while (i < n && download_token(s[i]))
        i++;
    if (!download_name_equal(s + begin, i - begin, "attachment") &&
        !download_name_equal(s + begin, i - begin, "inline"))
        return 0;
    for (;;) {
        while (i < n && (s[i] == ' ' || s[i] == '\t'))
            i++;
        if (i == n)
            break;
        if (s[i++] != ';')
            return 0;
        while (i < n && (s[i] == ' ' || s[i] == '\t'))
            i++;
        begin = i;
        while (i < n && download_token(s[i]))
            i++;
        if (begin == i)
            return 0;
        int kind = download_name_equal(s + begin, i - begin, "filename")    ? 1
                   : download_name_equal(s + begin, i - begin, "filename*") ? 2
                                                                            : 0;
        while (i < n && (s[i] == ' ' || s[i] == '\t'))
            i++;
        if (i == n || s[i++] != '=')
            return 0;
        while (i < n && (s[i] == ' ' || s[i] == '\t'))
            i++;
        char value[128];
        size_t used = 0;
        int quoted = i < n && s[i] == '"', closed = !quoted;
        if (quoted)
            i++;
        while (i < n) {
            unsigned char c = s[i];
            if (quoted && c == '"') {
                i++;
                closed = 1;
                break;
            }
            if (!quoted && !download_token(c))
                break;
            i++;
            if (quoted && c == '\\') {
                if (i == n)
                    return 0;
                c = s[i++];
            }
            if (c < 32 || c == 127)
                return 0;
            if (kind && used < sizeof value - 1)
                value[used] = c;
            used++;
        }
        if (!closed || (!quoted && !used))
            return 0;
        if (!kind)
            continue;
        if ((kind == 1 && have_plain++) || (kind == 2 && have_extended++))
            return 0;
        if (used >= sizeof value)
            continue;
        value[used] = 0;
        if (kind == 1) {
            if (!download_name(value, used, 0, plain))
                plain[0] = 0;
        } else if (!quoted) {
            char *first = strchr(value, '\''), *second = first ? strchr(first + 1, '\'') : 0;
            if (second && (download_name_equal(value, first - value, "UTF-8") ||
                           download_name_equal(value, first - value, "US-ASCII")))
                if (!download_name(second + 1, strlen(second + 1), 1, extended))
                    extended[0] = 0;
        }
    }
    strcpy(out, *extended ? extended : plain);
    return !!*out;
}
#endif
