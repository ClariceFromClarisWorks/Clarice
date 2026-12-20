static int extract_hqx(FILE *fp, const char *dir) {
    if (archive_hqx_open(fp))
        return paramErr;
    Entry f = {0};
    char path[256];
    unsigned char n, header[19], name[32];
    if (archive_hqx_read(&n, 1) != 1 || !n || n > 31 || archive_hqx_read(name, n) != n ||
        archive_hqx_read(header, sizeof header) != sizeof header || header[0] || archive_hqx_crc())
        return paramErr;
    int e = file_name(f.name, name, n);
    if (!dir)
        return e ? e : list_member("", f.name);
    memcpy(f.finder, header + 1, 8);
    f.flags = word(header + 9);
    f.length[0] = update_be32(header + 11);
    f.length[1] = update_be32(header + 15);
    if (!e)
        e = output_file(dir, &f, path);
    for (unsigned k = 0; !e && k < 2; ++k) {
        short ref;
        e = open_output_fork(path, k, &ref);
        if (e)
            break;
        uint32_t left = f.length[k];
        while (!e && left) {
            int want = left < sizeof buffer ? left : sizeof buffer;
            for (int i = 0; !e && i < want; i += 256) {
                int count = want - i > 256 ? 256 : want - i;
                if (archive_hqx_read(buffer + i, count) != count)
                    e = paramErr;
                if (!e && i + count < want)
                    e = poll_input();
            }
            if (!e)
                e = write_exact(ref, buffer, want);
            if (!e)
                e = poll_input();
            left -= want;
        }
        e = close_output_fork(ref, e);
        if (!e && archive_hqx_crc())
            e = paramErr;
    }
    if (!e && archive_hqx_end())
        e = paramErr;
    return e ? e : metadata(path, &f);
}
