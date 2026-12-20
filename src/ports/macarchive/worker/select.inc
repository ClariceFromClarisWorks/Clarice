/* Extraction hints only. Never allocate from a declared size or skip a
 * decoder's own checks. Bound the amount of work before the first handoff. */
enum ArchiveRoute { IN_PROCESS, PREFER_SMALL, NEED_SMALL, NEED_LARGE };
enum { PROBE_RECORDS = 64 };

/* Only the first read starts at zero, on a freshly opened fork. */
static int probe_bytes(Input *input, uint32_t pos, unsigned count) {
    if (count > sizeof buffer || pos > input->size || count > input->size - pos)
        return 0;
    long got = count;
    input->error = poll_input();
    if (!input->error && pos)
        input->error = SetFPos(input->ref, fsFromStart, pos);
    if (!input->error)
        input->error = cli_native_read(input->ref, buffer, &got);
    if (!input->error && got != (long)count)
        input->error = ioErr;
    return !input->error;
}

static int add_lengths(uint32_t *total, uint32_t a, uint32_t b) {
    if (a > UINT32_MAX - *total || b > UINT32_MAX - *total - a)
        return 0;
    *total += a + b;
    return 1;
}

static enum ArchiveRoute route_sit(Input *in) {
    if (in->size < 134 || memcmp(buffer + 10, "rLau", 4) || update_be32(buffer + 6) != in->size ||
        !(buffer[14] == 1 || (buffer[14] == 2 && update_be32(buffer + 16) == 22)))
        return IN_PROCESS;
    unsigned files = 0, depth = 0, roots = 0, expected = word(buffer + 4);
    uint32_t total = 0, pos = 22;
    for (unsigned i = 0; pos < in->size && i < PROBE_RECORDS; i++) {
        const unsigned char *h = buffer + 22;
        if (i) {
            if (!probe_bytes(in, pos, 112))
                return IN_PROCESS;
            h = buffer;
        }
        pos += 112;
        int open = h[0] == 32 && h[1] == 32, close = h[0] == 33 && h[1] == 33;
        if (!open && !close) {
            uint32_t r = update_be32(h + 84), d = update_be32(h + 88);
            if ((r && h[0] != 13) || (d && h[1] != 13) || (!r && !d) ||
                !add_lengths(&total, r, d) ||
                !add_lengths(&pos, update_be32(h + 92), update_be32(h + 96)) || pos > in->size)
                return IN_PROCESS;
            files++;
        }
        if (!i)
            sit_crc_init();
        if (sit_crc(0, h, 110) != word(h + 110))
            return IN_PROCESS;
        if (close) {
            if (!depth)
                return IN_PROCESS;
            depth--;
        } else {
            if (!depth)
                roots++;
            if (open)
                depth++;
        }
    }
    return pos == in->size && !depth && roots == expected && total >= 72 * 1024UL &&
                   total >= files * (16 * 1024UL)
               ? PREFER_SMALL
               : IN_PROCESS;
}

/* Compact Pro's directory is at EOF. Inspect at most one existing buffer. */
static enum ArchiveRoute route_cpt(Input *in) {
    uint32_t offset = update_be32(buffer + 4);
    if (buffer[1] != 1 || offset < 8 || offset > in->size || in->size - offset > sizeof buffer)
        return IN_PROCESS;
    unsigned n = in->size - offset;
    if (n < 7 || !probe_bytes(in, offset, n))
        return IN_PROCESS;
    unsigned count = word(buffer + 4), p = 7 + buffer[6];
    uint32_t total = 0, next = 8;
    int lzh = 0;
    for (unsigned i = 0; i < count; i++) {
        if (p >= n || !buffer[p] || buffer[p] > 31)
            return IN_PROCESS;
        p += 1 + buffer[p];
        if (p + 45 > n)
            return IN_PROCESS;
        const unsigned char *m = buffer + p;
        unsigned flags = word(m + 27);
        if (m[0] != 1 || (flags & ~6U) || update_be32(m + 1) != next ||
            !add_lengths(&next, update_be32(m + 37), update_be32(m + 41)) ||
            !add_lengths(&total, update_be32(m + 29), update_be32(m + 33)))
            return IN_PROCESS;
        lzh |= flags;
        p += 45;
    }
    if (next != offset || p != n || !lzh || total < 10 * 1024UL || total < count * 4096UL)
        return IN_PROCESS;
    UpdateCRC32 crc;
    update_crc32_init(&crc);
    update_crc32_bytes(&crc, buffer + 4, n - 4);
    return crc.value == update_be32(buffer) ? PREFER_SMALL : IN_PROCESS;
}

static unsigned little16(const unsigned char *p) {
    return p[0] | (unsigned)p[1] << 8;
}
static uint32_t little32(const unsigned char *p) {
    return little16(p) | (uint32_t)little16(p + 2) << 16;
}

/* ShrinkIt selects a codec per thread. A small compressed file can still
 * need a large BZip2 inverse transform. Uncertain cases get the larger
 * partition and are validated by the decoder, never retried in place. */
static enum ArchiveRoute route_nufx(Input *in) {
    if (in->size < 48 || update_crc(buffer + 8, 40) != little16(buffer + 6))
        return NEED_LARGE;
    uint32_t records = little32(buffer + 8), pos = 48;
    if (records > PROBE_RECORDS)
        return NEED_LARGE;
    while (records--) {
        if (!probe_bytes(in, pos, 58))
            return NEED_LARGE;
        unsigned attr = little16(buffer + 6);
        uint32_t threads = little32(buffer + 10);
        if (memcmp(buffer, "\x4e\xf5\x46\xd8", 4) || attr < 58 || attr > 256 || threads > 16 ||
            !probe_bytes(in, pos, attr))
            return NEED_LARGE;
        unsigned names = little16(buffer + attr - 2);
        if (names > 1024)
            return NEED_LARGE;
        unsigned header = attr + names + 16 * threads;
        if (!probe_bytes(in, pos, header) ||
            update_crc(buffer + 6, header - 6) != little16(buffer + 4))
            return NEED_LARGE;
        pos += header;
        const unsigned char *t = buffer + attr + names;
        for (unsigned j = 0; j < threads; j++, t += 16) {
            if (little16(t + 2) == 7 && (little16(t + 4) == 1 || little32(t + 8) > 32768UL))
                return NEED_LARGE;
            if (!add_lengths(&pos, little32(t + 12), 0) || pos > in->size)
                return NEED_LARGE;
        }
    }
    return NEED_SMALL;
}

static enum ArchiveRoute archive_route(Input *in) {
    unsigned n = in->size > 1024 ? 1024 : in->size;
    if (n < 4 || !probe_bytes(in, 0, n))
        return IN_PROCESS;
    if (!memcmp(buffer, "SIT!", 4))
        return route_sit(in);
    if (!memcmp(buffer, "Stuf", 4))
        return IN_PROCESS;
    if (buffer[0] == 1 && n >= 8)
        return route_cpt(in);
    if (!buffer[0])
        return buffer[1] == 5 && buffer[2] == 0x16 && (buffer[3] == 0 || buffer[3] == 7)
                   ? NEED_SMALL
                   : IN_PROCESS;
    if (n >= 6 && !memcmp(buffer, "\x4e\xf5\x46\xe9\x6c\xe5", 6))
        return route_nufx(in);
    /* Wrapped ShrinkIt files can have a distant master header. */
    if (!memcmp(buffer, "\x0a\x47\x4c", 3) || !memcmp(buffer, "\xa2\x2e\x00", 3))
        return NEED_LARGE;
    /* Mail headers may precede BinHex. Match the same 40-byte prefix as
     * the local hfsutils reader without relying on a filename extension. */
    static const char banner[] = "(This file must be converted with BinHex";
    for (unsigned i = 0; i + sizeof banner - 1 <= n; i++)
        if (buffer[i] == '(' && !memcmp(buffer + i, banner, sizeof banner - 1))
            return in->size >= 208 * 1024UL ? PREFER_SMALL : IN_PROCESS;
    if (!memcmp(buffer, "PK\003\004", 4) || !memcmp(buffer, "\037\213", 2) ||
        (n >= 262 && !memcmp(buffer + 257, "ustar", 5)))
        return NEED_SMALL;
    /* A longer preamble can hide a valid BinHex banner. Keep the
     * original reader available when there is no optional helper. */
    return PREFER_SMALL;
}
