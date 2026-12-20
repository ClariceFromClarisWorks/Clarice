#include "sit13.inc"
/* StuffIt v1 stores the two compressed streams resource-first. Its method 2
 * is 14-bit block-mode compress with the three .Z header bytes omitted. */
static int packed_read(void *cookie, char *dst, int n) {
    const unsigned char header[] = {0x1f, 0x9d, 0x8e};
    ForkSource *s = cookie;
    int done = 0;
    while (done < n && s->prefix < sizeof header)
        dst[done++] = header[s->prefix++];
    unsigned want = n - done;
    if (want > s->left)
        want = s->left;
    if (want && read_exact(s->archive, dst + done, want))
        return -1;
    s->left -= want;
    return done + want;
}

static int extract_sit_fork(FILE *fp, const char *path, int fork, unsigned method, uint32_t packed,
                            uint32_t length, uint16_t expected) {
    if (method != 0 && method != 2 && method != 13)
        return paramErr;
    if (!packed && !length)
        return expected ? paramErr : 0;
    if (!packed || !length || (!method && packed != length))
        return paramErr;
    if (!path) {
        /* The next header follows both packed forks. Keep the same framing
         * checks as extraction without allocating a decoder. */
        while (packed) {
            unsigned n = packed < sizeof buffer ? packed : sizeof buffer;
            int error = skip(fp, n);
            if (error)
                return error;
            if (poll_input())
                return userCanceledErr;
            packed -= n;
        }
        return 0;
    }
    short ref;
    int e = open_output_fork(path, fork, &ref);
    if (e)
        return e;
    ForkSource s = {fp, packed, 0};
    FILE *bounded = NULL;
    void *decoder = NULL;
    m13_state_t *m = NULL;
    if (method == 13) {
        m = cli_alloc(sizeof *m);
        if (!m)
            e = memFullErr;
        else {
            m->br = (m13_bitrd_t){.fp = fp, .left = packed};
            if (m13_setup(m))
                e = m->br.error ? m->br.error : paramErr;
        }
    } else if (method == 2) {
        bounded = funopen(&s, packed_read, NULL, NULL, NULL);
        if (bounded)
            decoder = archive_lzw_open(bounded);
        if (!decoder)
            e = memFullErr;
    }
    uint16_t crc = 0;
    while (!e && length) {
        int n = length < sizeof buffer ? length : sizeof buffer;
        if (m) {
            if (n > 1024)
                n = 1024;
            for (int i = 0; !e && i < n; i += 128) {
                int count = n - i > 128 ? 128 : n - i;
                if (m13_output(m, buffer + i, count) != count || m->br.error)
                    e = m->br.error ? m->br.error : paramErr;
                if (!e && i + count < n)
                    e = poll_input();
            }
        } else if (decoder) {
            if (archive_lzw_read(decoder, buffer, n) != n)
                e = paramErr;
        } else
            e = read_exact(fp, buffer, n);
        if (!e) {
            crc = sit_crc(crc, buffer, n);
            e = write_exact(ref, buffer, n);
        }
        if (!e)
            e = poll_input();
        length -= n;
    }
    if (m) {
        /* Output ends at the declared length. Retained archives have 1-4
           unused lookahead bytes per fork. Never consume the next fork. */
        if (!e && (m->match_left || m->br.left + m->br.end - m->br.pos > 4))
            e = paramErr;
        if (!e && m->br.left)
            e = read_exact(fp, buffer, m->br.left);
        cli_free(m);
    }
    if (decoder) {
        if (!e && (archive_lzw_read(decoder, buffer, 1) != 0 || s.left || ferror(bounded)))
            e = paramErr;
        archive_lzw_close(decoder);
    }
    if (bounded && fclose(bounded) && !e)
        e = ioErr;
    if (!e && crc != expected)
        e = paramErr;
    return close_output_fork(ref, e);
}

static int extract_sit(FILE *fp, uint32_t total, const char *dir, const unsigned char prefix[4]) {
    unsigned char h[112];
    char current[256], path[256];
    unsigned roots = 0;
    memcpy(h, prefix, 4);
    int e = read_exact(fp, h + 4, 18);
    if (e)
        return e;
    if (memcmp(h, "SIT!", 4) || memcmp(h + 10, "rLau", 4) ||
        (h[14] != 1 && !(h[14] == 2 && update_be32(h + 16) == 22)) || update_be32(h + 6) != total)
        return paramErr;
    sit_crc_init();
    unsigned expected = word(h + 4);
    uint32_t left = total - 22;
    const char *root = dir ? dir : "";
    strcpy(current, root);
    while (!e && left) {
        if (left < sizeof h)
            return paramErr;
        e = read_exact(fp, h, sizeof h);
        if (e)
            break;
        left -= sizeof h;
        if (sit_crc(0, h, 110) != word(h + 110))
            return paramErr;
        if (h[0] == 33 && h[1] == 33) {
            if (!strcmp(current, root))
                return paramErr;
            *strrchr(current, ':') = 0;
            continue;
        }
        Entry f = {0};
        e = file_name(f.name, h + 3, h[2]);
        if (e)
            break;
        if (!strcmp(current, root) && ++roots > expected)
            return paramErr;
        if (h[0] == 32 && h[1] == 32) {
            e = child(current, f.name);
            if (!e)
                e = dir ? create_owned(current, 1, 0, 0) : list_name(current, 1);
        } else {
            uint32_t packed[2] = {update_be32(h + 92), update_be32(h + 96)};
            if (packed[0] > left || packed[1] > left - packed[0])
                return paramErr;
            left -= packed[0] + packed[1];
            memcpy(f.finder, h + 66, 8);
            f.flags = word(h + 74);
            f.created = update_be32(h + 76);
            f.modified = update_be32(h + 80);
            e = dir ? output_file(current, &f, path) : list_member(current, f.name);
            for (unsigned i = 0; !e && i < 2; ++i)
                e = extract_sit_fork(fp, dir ? path : NULL, 1 - i, h[i], packed[i],
                                     update_be32(h + 84 + 4 * i), word(h + 100 + 2 * i));
            if (!e && dir)
                e = metadata(path, &f);
        }
        if (!e)
            e = poll_input();
    }
    return e ? e : (roots != expected || strcmp(current, root) ? paramErr : 0);
}
