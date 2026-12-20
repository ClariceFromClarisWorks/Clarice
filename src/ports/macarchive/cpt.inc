/* Single-volume flat archives only.
 * The primary stream supplies the directory. Replay reads each compressed
 * member and restores the native mark behind the directory's stdio buffer. */
#include "cpt-codec.inc"
static int cpt_byte(void *opaque, int *byte) {
    ForkSource *s = opaque;
    if (!s->left)
        return 0;
    *byte = getc(s->archive);
    if (*byte == EOF)
        return 0;
    --s->left;
    return 1;
}
static int cpt_fork(FILE *fp, const char *path, unsigned fork, uint32_t packed, uint32_t length,
                    int lzh, UpdateCRC32 *crc) {
    if (!packed || !length)
        return packed || length ? paramErr : 0;
    cp_rle_t r;
    cp_lzh_t *lz = NULL;
    ForkSource s = {fp, packed, 0};
    short ref;
    int e = open_output_fork(path, fork, &ref);
    if (e)
        return e;
    if (lzh) {
        lz = cli_alloc(sizeof *lz);
        if (!lz)
            return close_output_fork(ref, memFullErr);
        cp_lzh_init(lz, cpt_byte, &s);
        cp_rle_init(&r, cp_lzh_adapter, lz);
    } else
        cp_rle_init(&r, cpt_byte, &s);
    while (!e && length) {
        unsigned n = length > 1024 ? 1024 : length;
        for (unsigned i = 0; !e && i < n; i += 128) {
            unsigned count = n - i > 128 ? 128 : n - i;
            if (cp_rle_read(&r, buffer + i, count) != (int)count)
                e = paramErr;
            if (!e && i + count < n)
                e = poll_input();
        }
        if (!e) {
            update_crc32_bytes(crc, buffer, n);
            e = write_exact(ref, buffer, n);
        }
        if (!e)
            e = poll_input();
        length -= n;
    }
    if (!e && (r.run_left || r.escape_pending || (lz && lz->match_rem) || s.left > (lzh ? 3U : 0U)))
        e = paramErr;
    if (!e)
        e = skip(fp, s.left);
    if (lz)
        cli_free(lz);
    return close_output_fork(ref, e);
}

static int cpt_directory(FILE *fp, Input *index, uint32_t offset, const char *dir) {
    unsigned char h[7], raw[31], m[45];
    int e = read_exact(fp, h, sizeof h);
    if (e)
        return e;
    uint32_t left = index->size - offset - sizeof h;
    UpdateCRC32 dc, fc;
    update_crc32_init(&dc);
    update_crc32_bytes(&dc, h + 4, 3);
    if (left < h[6])
        return paramErr;
    if (h[6]) {
        e = read_exact(fp, buffer, h[6]);
        if (e)
            return e;
        update_crc32_bytes(&dc, buffer, h[6]);
        left -= h[6];
    }
    unsigned count = word(h + 4);
    uint32_t next = 8;
    while (count--) {
        unsigned char n;
        if (!left)
            return paramErr;
        e = read_exact(fp, &n, 1);
        if (e)
            return e;
        if (!n || n > 31 || left < 1 + n + sizeof m)
            return paramErr;
        e = read_exact(fp, raw, n);
        if (!e)
            e = read_exact(fp, m, sizeof m);
        if (e)
            return e;
        left -= 1 + n + sizeof m;
        update_crc32_bytes(&dc, &n, 1);
        update_crc32_bytes(&dc, raw, n);
        update_crc32_bytes(&dc, m, sizeof m);
        uint32_t resource = update_be32(m + 37), data = update_be32(m + 41);
        unsigned flags = word(m + 27);
        if (m[0] != 1 || (flags & ~6U) || update_be32(m + 1) != next || resource > offset - next ||
            data > offset - next - resource)
            return paramErr;
        Entry f = {0};
        e = file_name(f.name, raw, n);
        if (e)
            return e;
        if (!dir) {
            e = list_member("", f.name);
            if (e)
                return e;
            next += resource + data;
            if (poll_input())
                return userCanceledErr;
            continue;
        }
        memcpy(f.finder, m + 5, 8);
        f.created = update_be32(m + 13);
        f.modified = update_be32(m + 17);
        f.flags = word(m + 21);
        char path[256];
        e = output_file(dir, &f, path);
        if (e)
            return e;
        ReplayInput part = {.source = index, .offset = next, .length = resource + data};
        FILE *payload = NULL;
        e = replay_open(&part, part.length, &payload);
        if (e)
            return e;
        update_crc32_init(&fc);
        e = cpt_fork(payload, path, 1, resource, update_be32(m + 29), flags & 2, &fc);
        if (!e)
            e = cpt_fork(payload, path, 0, data, update_be32(m + 33), flags & 4, &fc);
        e = replay_close(&part, payload, e);
        if (e)
            return e;
        if (fc.value != update_be32(m + 23))
            return paramErr;
        e = metadata(path, &f);
        if (e)
            return e;
        next += resource + data;
        if (poll_input())
            return userCanceledErr;
    }
    return left || next != offset || dc.value != update_be32(h) ? paramErr : 0;
}
static int extract_cpt(FILE *fp, Input *in, const char *dir) {
    unsigned char h[8];
    int e = read_exact(fp, h, 8);
    if (e)
        return e;
    uint32_t offset = update_be32(h + 4);
    if (h[0] != 1 || h[1] != 1 || offset < 8 || offset > in->size - 7)
        return paramErr;
    /* The directory lives at EOF. Only member reads measure extraction
       progress; seeking to the directory does not complete the payload. */
    Input index = {.directory = 1, .ref = in->ref, .size = in->size, .left = in->size - offset};
    e = SetFPos(in->ref, fsFromStart, offset);
    if (e)
        return e;
    FILE *directory = funopen(&index, input_read, NULL, NULL, NULL);
    if (!directory)
        return memFullErr;
    e = cpt_directory(directory, &index, offset, dir);
    if (fclose(directory) && !e)
        e = ioErr;
    return index.error ? index.error : e;
}
