/* Byte offsets match sbase's field and skip logic. Compare embedded NUL
   as data, and never fold MacRoman high bytes through the host locale. */
static size_t width = (size_t)-1, prev_capacity;
static int ignore_case;

static int same_line(const struct line *l, size_t offset) {
    size_t n = MIN(width, l->len - offset);
    if (n != MIN(width, prevl.len - prevoff))
        return 0;
    const unsigned char *p = (unsigned char *)l->data + offset;
    const unsigned char *q = (unsigned char *)prevl.data + prevoff;
    if (!ignore_case)
        return !memcmp(p, q, n);
    for (size_t i = 0; i < n; i++) {
        port_poll();
        unsigned a = p[i], b = q[i];
        if (a != b && ((a ^ b) != 32 || (a | 32) < 'a' || (a | 32) > 'z'))
            return 0;
    }
    return 1;
}
