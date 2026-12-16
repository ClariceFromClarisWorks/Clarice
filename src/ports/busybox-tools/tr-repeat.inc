/* Extend BusyBox expand() at a literal '['. Quantities never need to
   materialise more than the remaining mapping plus one byte for -s. */
static const char *repeat_end(const char *p, unsigned *quantity, unsigned char *byte) {
    if (!*p)
        return NULL;
    if (*p == '\\') {
        p++;
        *byte = bb_process_escape_sequence(&p);
    } else
        *byte = *p++;
    if (*p++ != '*')
        return NULL;
    unsigned count = 0, base = *p == '0' ? 8 : 10;
    while (*p >= '0' && *p <= '9') {
        unsigned digit = *p++ - '0';
        if (digit >= base || count > (UINT_MAX - digit) / base)
            bb_simple_error_msg_and_die("invalid repeat count");
        count = count * base + digit;
    }
    if (*p != ']')
        return NULL;
    *quantity = count;
    return p + 1;
}
