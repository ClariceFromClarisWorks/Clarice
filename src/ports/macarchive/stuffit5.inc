/* StuffIt 5 uses CRC-16/ARC on its headers with the stored CRC field zeroed.
 * The first directory offset covers the optional archive header bytes too. */
typedef struct Sit5Stream {
    FILE *file;
    uint32_t total, offset;
} Sit5Stream;

typedef struct Sit5Fork {
    uint32_t length, packed;
    uint16_t crc;
    unsigned char method;
} Sit5Fork;

typedef struct Sit5Folder {
    struct Sit5Folder *parent;
    uint32_t offset, first, last, next;
    uint32_t marker, marker_previous;
    uint32_t created, modified;
    unsigned count, seen, path_length;
    uint16_t flags;
} Sit5Folder;

static int sit5_read(Sit5Stream *stream, void *data, unsigned size) {
    if (size > stream->total - stream->offset)
        return paramErr;
    int error = read_exact(stream->file, data, size);
    if (!error)
        stream->offset += size;
    return error;
}

static int sit5_skip(Sit5Stream *stream, uint32_t size, uint16_t *crc) {
    if (size > stream->total - stream->offset)
        return paramErr;
    while (size) {
        unsigned take = size < sizeof buffer ? size : sizeof buffer;
        int error = sit5_read(stream, buffer, take);
        if (error)
            return error;
        if (crc)
            *crc = sit_crc(*crc, buffer, take);
        size -= take;
    }
    return 0;
}

static int sit5_utf8(const unsigned char **input, const unsigned char *end, uint32_t *value) {
    const unsigned char *p = *input;
    unsigned lead = *p++;
    unsigned extra = 0;
    uint32_t minimum = 0;
    if (lead < 0x80)
        *value = lead;
    else if (lead >= 0xc2 && lead < 0xe0) {
        extra = 1;
        minimum = 0x80;
        *value = lead & 0x1f;
    } else if (lead >= 0xe0 && lead < 0xf0) {
        extra = 2;
        minimum = 0x800;
        *value = lead & 0x0f;
    } else if (lead >= 0xf0 && lead <= 0xf4) {
        extra = 3;
        minimum = 0x10000;
        *value = lead & 7;
    } else
        return 0;
    if ((size_t)(end - p) < extra)
        return 0;
    while (extra--) {
        if ((*p & 0xc0) != 0x80)
            return 0;
        *value = (*value << 6) | (*p++ & 0x3f);
    }
    if (*value < minimum || *value > 0x10ffff || (*value >= 0xd800 && *value <= 0xdfff))
        return 0;
    *input = p;
    return 1;
}

/* Some StuffIt 5 writers use UTF-8 names. Prefer valid UTF-8 and otherwise
 * retain the archive's MacRoman bytes. Refuse names HFS cannot represent. */
static int sit5_name(char name[32], const unsigned char *raw, unsigned length) {
    static const uint16_t mac_roman[] = {
        0x00c4, 0x00c5, 0x00c7, 0x00c9, 0x00d1, 0x00d6, 0x00dc, 0x00e1, 0x00e0, 0x00e2, 0x00e4,
        0x00e3, 0x00e5, 0x00e7, 0x00e9, 0x00e8, 0x00ea, 0x00eb, 0x00ed, 0x00ec, 0x00ee, 0x00ef,
        0x00f1, 0x00f3, 0x00f2, 0x00f4, 0x00f6, 0x00f5, 0x00fa, 0x00f9, 0x00fb, 0x00fc, 0x2020,
        0x00b0, 0x00a2, 0x00a3, 0x00a7, 0x2022, 0x00b6, 0x00df, 0x00ae, 0x00a9, 0x2122, 0x00b4,
        0x00a8, 0x2260, 0x00c6, 0x00d8, 0x221e, 0x00b1, 0x2264, 0x2265, 0x00a5, 0x00b5, 0x2202,
        0x2211, 0x220f, 0x03c0, 0x222b, 0x00aa, 0x00ba, 0x03a9, 0x00e6, 0x00f8, 0x00bf, 0x00a1,
        0x00ac, 0x221a, 0x0192, 0x2248, 0x2206, 0x00ab, 0x00bb, 0x2026, 0x00a0, 0x00c0, 0x00c3,
        0x00d5, 0x0152, 0x0153, 0x2013, 0x2014, 0x201c, 0x201d, 0x2018, 0x2019, 0x00f7, 0x25ca,
        0x00ff, 0x0178, 0x2044, 0x20ac, 0x2039, 0x203a, 0xfb01, 0xfb02, 0x2021, 0x00b7, 0x201a,
        0x201e, 0x2030, 0x00c2, 0x00ca, 0x00c1, 0x00cb, 0x00c8, 0x00cd, 0x00ce, 0x00cf, 0x00cc,
        0x00d3, 0x00d4, 0xf8ff, 0x00d2, 0x00da, 0x00db, 0x00d9, 0x0131, 0x02c6, 0x02dc, 0x00af,
        0x02d8, 0x02d9, 0x02da, 0x00b8, 0x02dd, 0x02db, 0x02c7,
    };
    unsigned char converted[31];
    unsigned used = 0;
    int representable = 1;
    const unsigned char *p = raw;
    while (p != raw + length) {
        uint32_t value;
        if (!sit5_utf8(&p, raw + length, &value))
            return file_name(name, raw, length);
        unsigned byte = (unsigned)value;
        if (value >= 128) {
            unsigned i = 0;
            while (i < sizeof mac_roman / sizeof mac_roman[0] && mac_roman[i] != value)
                ++i;
            byte = 128 + i;
        }
        if (byte > 255 || used == sizeof converted)
            representable = 0;
        else
            converted[used++] = byte;
    }
    return representable ? file_name(name, converted, used) : bdNamErr;
}

static int sit5_list_name(const char *path, int folder) {
    unsigned used = 0;
    for (const unsigned char *p = (const unsigned char *)path + 1; *p; ++p) {
        if (*p == ':')
            buffer[used++] = '/';
        else if (*p < 32 || *p == 127 || *p == '/' || *p == '\\') {
            static const char hex[] = "0123456789abcdef";
            buffer[used++] = '\\';
            buffer[used++] = 'x';
            buffer[used++] = hex[*p >> 4];
            buffer[used++] = hex[*p & 15];
        } else
            buffer[used++] = *p;
    }
    if (folder)
        buffer[used++] = '/';
    buffer[used++] = '\n';
    return cli_write(1, buffer, used) == (long)used ? 0 : ioErr;
}

static int sit5_fork(Sit5Stream *stream, const Sit5Fork *fork, const char *path, int resource,
                     int listing) {
    if (!fork->length)
        return (fork->packed || fork->method || fork->crc) ? paramErr : 0;
    if (fork->packed > stream->total - stream->offset ||
        (fork->method == 0 && fork->packed != fork->length) ||
        (fork->method == 15 && (!fork->packed || fork->crc)) ||
        (fork->method != 0 && fork->method != 15))
        return paramErr;
    if (listing)
        return sit5_skip(stream, fork->packed, NULL);

    if (!fork->method) {
        int error = extract_sit_fork(stream->file, path, resource, 0, fork->packed, fork->length,
                                     fork->crc);
        if (!error)
            stream->offset += fork->packed;
        return error;
    }
    short out;
    int error = cli_native_open(path, resource, 1, &out);
    if (!error)
        error = close_ref(out, arsenic_fork(stream->file, fork->packed, fork->length, out));
    if (!error)
        stream->offset += fork->packed;
    return error;
}

static int sit5_read_os(Sit5Stream *stream, unsigned char os[50], int folder, Sit5Fork *resource) {
    int error = sit5_read(stream, os, 36);
    if (error)
        return error;
    unsigned flags = word(os);
    if ((flags & ~0x11) || (folder && (flags & 1)))
        return paramErr;
    unsigned size = 36;
    if (flags & 1) {
        error = sit5_read(stream, os + size, 14);
        if (error)
            return error;
        size += 14;
        if (os[49])
            return paramErr;
        *resource = (Sit5Fork){update_be32(os + 36), update_be32(os + 40), word(os + 44), os[48]};
    }
    uint16_t expected = word(os + 2);
    os[2] = os[3] = 0;
    return sit_crc(0, os, size) == expected ? 0 : paramErr;
}

static int sit5_folder_meta(const char *path, const Sit5Folder *folder) {
    CInfoPBRec catalog;
    int error = info(path, &catalog);
    if (error)
        return error;
    if (!isdir(&catalog))
        return paramErr;
    catalog.dirInfo.ioDrUsrWds.frFlags = folder->flags;
    if (folder->created)
        catalog.dirInfo.ioDrCrDat = folder->created;
    if (folder->modified)
        catalog.dirInfo.ioDrMdDat = folder->modified;
    return cli_native_set(path, &catalog);
}

static int extract_sit5(FILE *file, uint32_t total, const unsigned char prefix[4],
                        const char *directory, int listing) {
    enum { MAIN_HEADER = 100, ENTRY_HEADER = 48 };
    unsigned char header[MAIN_HEADER];
    memcpy(header, prefix, 4);
    Sit5Stream stream = {file, total, 4};
    int error = sit5_read(&stream, header + 4, MAIN_HEADER - 4);
    if (error)
        return error;
    if (memcmp(header, "StuffIt (c)1997-", 16) || memcmp(header + 69, "/StuffIt/\r\n\032", 12) ||
        header[81] || header[82] != 5 || (header[83] & ~0x10) || update_be32(header + 84) != total)
        return paramErr;
    uint32_t first = update_be32(header + 88);
    if (first < MAIN_HEADER || first > total || update_be32(header + 94) != first)
        return paramErr;

    sit_crc_init();
    uint16_t expected = word(header + 98);
    header[98] = header[99] = 0;
    uint16_t crc = sit_crc(0, header, MAIN_HEADER);
    error = sit5_skip(&stream, first - MAIN_HEADER, &crc);
    if (error)
        return error;
    if (crc != expected)
        return paramErr;

    Sit5Folder root = {.first = first, .count = word(header + 92)};
    Sit5Folder *top = &root;
    char path[256];
    strcpy(path, listing ? "" : directory);
    while (!error && stream.offset < total) {
        uint32_t offset = stream.offset;
        error = sit5_read(&stream, header, ENTRY_HEADER);
        if (error)
            break;
        unsigned flags = header[9], size = word(header + 6);
        unsigned name_size = word(header + 30);
        uint32_t previous = update_be32(header + 18), next = update_be32(header + 22);
        uint32_t first_child = update_be32(header + 34);
        int folder = (flags & 0x40) != 0;
        int marker = folder && first_child == UINT32_MAX;
        if (update_be32(header) != UINT32_C(0xa5a5a5a5) || header[4] != 1 || (flags & ~0x58) ||
            (marker && flags != 0x40) || size < ENTRY_HEADER || name_size > size - ENTRY_HEADER ||
            update_be32(header + 26) != top->offset || (!folder && header[47])) {
            error = paramErr;
            break;
        }

        unsigned char raw_name[31 * 3];
        if (name_size > sizeof raw_name) {
            error = bdNamErr;
            break;
        }
        expected = word(header + 32);
        header[32] = header[33] = 0;
        crc = sit_crc(0, header, ENTRY_HEADER);
        error = sit5_read(&stream, raw_name, name_size);
        if (!error) {
            crc = sit_crc(crc, raw_name, name_size);
            error = sit5_skip(&stream, size - ENTRY_HEADER - name_size, &crc);
        }
        if (error)
            break;
        if (crc != expected) {
            error = paramErr;
            break;
        }

        if (marker) {
            if (top == &root || top->marker || name_size || next || size != ENTRY_HEADER ||
                (top->seen != top->count && (top->seen || stream.offset != top->first))) {
                error = paramErr;
                break;
            }
            top->marker = offset;
            top->marker_previous = previous;
        } else {
            if (top->seen >= top->count || offset != (top->seen ? top->next : top->first) ||
                previous != (top->seen ? top->last : top->offset)) {
                error = paramErr;
                break;
            }
            ++top->seen;
            top->last = offset;
            top->next = next;

            Entry entry = {0};
            error = sit5_name(entry.name, raw_name, name_size);
            if (error)
                break;
            entry.created = update_be32(header + 10);
            entry.modified = update_be32(header + 14);
            Sit5Fork data = {first_child, update_be32(header + 38), word(header + 42), header[46]};
            Sit5Fork resource = {0};
            unsigned char os[50];
            error = sit5_read_os(&stream, os, folder, &resource);
            if (error)
                break;
            entry.flags = word(os + 12);
            unsigned path_length = strlen(path);
            error = child(path, entry.name);
            if (!error && listing)
                error = sit5_list_name(path, folder);
            if (error)
                break;

            if (folder) {
                if (first_child < stream.offset || first_child > total) {
                    error = paramErr;
                    break;
                }
                Sit5Folder *opened = cli_alloc(sizeof *opened);
                if (!opened) {
                    error = memFullErr;
                    break;
                }
                *opened = (Sit5Folder){.parent = top,
                                       .offset = offset,
                                       .first = first_child,
                                       .count = word(header + 46),
                                       .created = entry.created,
                                       .modified = entry.modified,
                                       .path_length = path_length,
                                       .flags = entry.flags};
                top = opened;
                if (!listing)
                    error = create_owned(path, 1, 0, 0);
            } else {
                memcpy(entry.finder, os + 4, sizeof entry.finder);
                if (!listing)
                    error = create_owned(path, 0, update_be32(entry.finder),
                                         update_be32(entry.finder + 4));
                if (!error)
                    error = sit5_fork(&stream, &resource, path, 1, listing);
                if (!error)
                    error = sit5_fork(&stream, &data, path, 0, listing);
                if (!error && !listing)
                    error = metadata(path, &entry);
                path[path_length] = 0;
            }
        }

        while (!error && top != &root && top->marker && top->seen == top->count) {
            if (top->marker_previous != (top->seen ? top->last : top->offset) ||
                (top->next && top->next != top->marker)) {
                error = paramErr;
                break;
            }
            Sit5Folder *closed = top;
            if (!listing)
                error = sit5_folder_meta(path, closed);
            path[closed->path_length] = 0;
            top = closed->parent;
            cli_free(closed);
        }
        if (!error)
            error = poll_input();
    }
    if (!error && (top != &root || root.seen != root.count || root.next))
        error = paramErr;
    while (top != &root) {
        Sit5Folder *closed = top;
        top = closed->parent;
        cli_free(closed);
    }
    return error;
}
