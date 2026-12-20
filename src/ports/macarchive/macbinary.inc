static int copy_native(short in, short out, uint32_t length) {
    while (length) {
        long n = length < sizeof buffer ? length : sizeof buffer;
        long actual = n;
        int e = cli_native_read(in, buffer, &actual);
        if (!e && actual != n)
            e = ioErr;
        if (!e)
            e = write_exact(out, buffer, n);
        if (!e)
            e = poll_input();
        if (e)
            return e;
        length -= n;
    }
    return 0;
}

static int encode_macbinary(const char *src, const char *stage, const CInfoPBRec *old) {
    unsigned char h[128] = {0}, zero[128] = {0};
    const char *leaf = strrchr(src, ':');
    if (!leaf || !leaf[1] || strlen(++leaf) > 31)
        return bdNamErr;
    h[1] = strlen(leaf);
    memcpy(h + 2, leaf, h[1]);
    memcpy(h + 65, &old->hFileInfo.ioFlFndrInfo.fdType, 8);
    uint16_t flags = old->hFileInfo.ioFlFndrInfo.fdFlags;
    h[73] = flags >> 8;
    h[101] = flags;
    uint32_t lengths[] = {old->hFileInfo.ioFlLgLen, old->hFileInfo.ioFlRLgLen};
    put32(h + 83, lengths[0]);
    put32(h + 87, lengths[1]);
    put32(h + 91, old->hFileInfo.ioFlCrDat);
    put32(h + 95, old->hFileInfo.ioFlMdDat);
    h[122] = h[123] = 129;
    uint16_t crc = update_crc(h, 124);
    h[124] = crc >> 8;
    h[125] = crc;
    short out;
    int e = cli_native_open(stage, 0, 1, &out);
    if (e)
        return e;
    e = write_exact(out, h, sizeof h);
    for (int f = 0; !e && f < 2; ++f) {
        short in;
        e = cli_native_open(src, f, 0, &in);
        if (!e)
            e = close_ref(in, copy_native(in, out, lengths[f]));
        if (!e && padding(lengths[f]))
            e = write_exact(out, zero, padding(lengths[f]));
    }
    CInfoPBRec now;
    if (!e)
        e = info(src, &now);
    if (!e && (old->hFileInfo.ioDirID != now.hFileInfo.ioDirID ||
               old->hFileInfo.ioFlMdDat != now.hFileInfo.ioFlMdDat ||
               old->hFileInfo.ioFlLgLen != now.hFileInfo.ioFlLgLen ||
               old->hFileInfo.ioFlRLgLen != now.hFileInfo.ioFlRLgLen ||
               memcmp(&old->hFileInfo.ioFlFndrInfo, &now.hFileInfo.ioFlFndrInfo, 10)))
        e = fBsyErr;
    return close_ref(out, e);
}

/* Retro68 leaves both version bytes zero, but supplies a header CRC.
 * Never retry a damaged header as an unchecked MacBinary I archive. */
static int macbinary_layout(const unsigned char *h, uint32_t total, Entry *f, uint32_t lengths[4],
                            unsigned pads[4]) {
    int classic = !h[122] && !h[123];
    int third = h[122] == 130 && h[123] == 129;
    if (total < 128 || h[0] || h[74] || h[82] ||
        (!classic && !third && (h[122] != 129 || h[123] != 129)) ||
        third != !memcmp(h + 102, "mBIN", 4) || word(h + 124) != update_crc(h, 124))
        return paramErr;
    if (classic) {
        for (unsigned i = 99; i < 122; i++)
            if (h[i])
                return paramErr;
        if (h[126] || h[127])
            return paramErr;
    }
    int e = file_name(f->name, h + 2, h[1]);
    if (e)
        return e;
    memcpy(f->finder, h + 65, 8);
    f->flags = (h[73] << 8) | h[101];
    f->created = update_be32(h + 91);
    f->modified = update_be32(h + 95);
    lengths[0] = word(h + 120);
    lengths[1] = f->length[0] = update_be32(h + 83);
    lengths[2] = f->length[1] = update_be32(h + 87);
    lengths[3] = word(h + 99);
    /* Some encoders omit final padding. Intermediate sections must align. */
    uint32_t remaining = total - 128;
    for (unsigned i = 0; i < 4; ++i) {
        if (lengths[i] > remaining)
            return paramErr;
        remaining -= lengths[i];
        pads[i] = remaining ? padding(lengths[i]) : 0;
        if (pads[i] > remaining)
            return paramErr;
        remaining -= pads[i];
    }
    return remaining ? paramErr : 0;
}

static int extract_macbinary(FILE *fp, uint32_t total, const char *dir) {
    Entry f = {0};
    unsigned char h[128];
    char path[256];
    uint32_t lengths[4];
    unsigned pads[4];
    int e = read_exact(fp, h, sizeof h);
    if (!e)
        e = macbinary_layout(h, total, &f, lengths, pads);
    if (e)
        return e;
    if (!dir)
        return list_member("", f.name);
    e = output_file(dir, &f, path);
    for (unsigned i = 0; !e && i < 4; ++i) {
        short ref = -1;
        if (i == 1 || i == 2)
            e = open_output_fork(path, i - 1, &ref);
        uint32_t left = lengths[i];
        while (!e && left) {
            unsigned n = left < sizeof buffer ? left : sizeof buffer;
            e = read_exact(fp, buffer, n);
            if (!e && ref >= 0)
                e = write_exact(ref, buffer, n);
            if (!e)
                e = poll_input();
            left -= n;
        }
        if (ref >= 0)
            e = close_output_fork(ref, e);
        if (!e)
            e = skip(fp, pads[i]);
    }
    return e ? e : metadata(path, &f);
}
