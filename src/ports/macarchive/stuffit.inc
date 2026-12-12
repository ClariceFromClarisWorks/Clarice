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
    if (method != 0 && method != 2)
        return paramErr;
    if (!packed && !length)
        return expected ? paramErr : 0;
    if (!packed || !length || (!method && packed != length))
        return paramErr;
    short ref;
    int e = cli_native_open(path, fork, 1, &ref);
    if (e)
        return e;
    ForkSource s = {fp, packed, 0};
    FILE *bounded = NULL;
    void *decoder = NULL;
    if (method == 2) {
        bounded = funopen(&s, packed_read, NULL, NULL, NULL);
        if (bounded)
            decoder = archive_lzw_open(bounded);
        if (!decoder)
            e = memFullErr;
    }
    uint16_t crc = 0;
    while (!e && length) {
        int n = length < sizeof buffer ? length : sizeof buffer;
        if (decoder) {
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
    if (decoder) {
        if (!e && (archive_lzw_read(decoder, buffer, 1) != 0 || s.left || ferror(bounded)))
            e = paramErr;
        archive_lzw_close(decoder);
    }
    if (bounded && fclose(bounded) && !e)
        e = ioErr;
    if (!e && crc != expected)
        e = paramErr;
    return close_ref(ref, e);
}

static int extract_sit(FILE *fp, uint32_t total, const char *dir, const unsigned char prefix[4]) {
    unsigned char h[112];
    char current[256], path[256];
    unsigned roots = 0;
    memcpy(h, prefix, 4);
    int e = read_exact(fp, h + 4, 18);
    if (e)
        return e;
    if (memcmp(h, "SIT!", 4) || memcmp(h + 10, "rLau", 4) || h[14] != 1 ||
        update_be32(h + 6) != total)
        return paramErr;
    sit_crc_init();
    unsigned expected = word(h + 4);
    uint32_t left = total - 22;
    strcpy(current, dir);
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
            if (!strcmp(current, dir))
                return paramErr;
            *strrchr(current, ':') = 0;
            continue;
        }
        Entry f = {0};
        e = file_name(f.name, h + 3, h[2]);
        if (e)
            break;
        if (!strcmp(current, dir) && ++roots > expected)
            return paramErr;
        if (h[0] == 32 && h[1] == 32) {
            e = child(current, f.name);
            if (!e)
                e = create_owned(current, 1, 0, 0);
        } else {
            uint32_t packed[2] = {update_be32(h + 92), update_be32(h + 96)};
            if (packed[0] > left || packed[1] > left - packed[0])
                return paramErr;
            left -= packed[0] + packed[1];
            memcpy(f.finder, h + 66, 8);
            f.flags = word(h + 74);
            f.created = update_be32(h + 76);
            f.modified = update_be32(h + 80);
            e = output_file(current, &f, path);
            for (unsigned i = 0; !e && i < 2; ++i)
                e = extract_sit_fork(fp, path, 1 - i, h[i], packed[i], update_be32(h + 84 + 4 * i),
                                     word(h + 100 + 2 * i));
            if (!e)
                e = metadata(path, &f);
        }
        if (!e)
            e = poll_input();
    }
    return e ? e : (roots != expected || strcmp(current, dir) ? paramErr : 0);
}
