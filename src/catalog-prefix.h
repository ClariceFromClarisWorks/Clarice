/* Compare only ASCII letters and digits, whose relative order agrees with
   classic HFS after folding case. Stop comparing at an escape, wildcard, punctuation
   or non-ASCII byte. Other file systems keep the full enumeration. */
static unsigned catalog_alnum(unsigned char c) {
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
        return c;
    return 0;
}
static int catalog_past_prefix(const unsigned char *name, const char *prefix) {
    while (*name && *prefix) {
        unsigned a = catalog_alnum(*name++), b = catalog_alnum((unsigned char)*prefix++);
        if (!a || !b)
            return 0;
        if (a != b)
            return a > b;
    }
    return 0;
}
