/* Shared raw resource-fork validation. Never open a Resource Manager map
   while verifying the two forks of a cross-volume folder move. */
#ifndef CLARICE_RESOURCE_MAP_H
#define CLARICE_RESOURCE_MAP_H
#include <stdint.h>

enum { RSRC_MALFORMED = 1, RSRC_UNSUPPORTED, RSRC_OPEN, RSRC_CHANGED, RSRC_DIRECTORY };
typedef struct {
    uint32_t data, data_length, map, map_length;
    uint32_t types, resources, selected_offset, selected_length;
    int selected;
} ResourceMap;

static uint16_t be16(const unsigned char *p) {
    return (uint16_t)((unsigned)p[0] << 8 | p[1]);
}

static uint32_t be32(const unsigned char *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int within(uint32_t offset, uint32_t length, uint32_t end) {
    return offset <= end && length <= end - offset;
}

static int poll(void) {
    return app_yield() ? userCanceledErr : 0;
}

static int read_at(short ref, uint32_t offset, void *bytes, uint32_t length) {
    int e = SetFPos(ref, fsFromStart, (long)offset);
    unsigned char *p = bytes;
    while (!e && length) {
        long n = length > 1024 ? 1024 : (long)length;
        long requested = n;
        e = cli_native_read(ref, p, &n);
        if (!e && n != requested)
            e = eofErr;
        if (e)
            break;
        p += n;
        length -= n;
        e = poll();
    }
    return e;
}

static int compare_id(const void *a, const void *b) {
    unsigned x = be16(a), y = be16(b);
    return (x > y) - (x < y);
}

static int compare_type(const void *a, const void *b) {
    uint32_t x = be32(a), y = be32(b);
    return (x > y) - (x < y);
}

/* Only scratch bytes are sorted. Disk order and the input fork never change.
   Names follow the reference lists; this native 16-bit offset also bounds the
   amount of duplicate-check sorting, without a separate count ceiling. */
static int validate_map(short ref, long length, uint32_t wanted_type, short wanted_id, int extract,
                        ResourceMap *r, unsigned char **legacy) {
    unsigned char header[16];
    unsigned char *map = NULL;
    int stale = 0;
    int e = 0;
    if (legacy)
        *legacy = NULL;
    memset(r, 0, sizeof *r);
    if (!length)
        return 0;
    if (length < 256)
        return RSRC_MALFORMED;
    e = read_at(ref, 0, header, sizeof header);
    if (e)
        return e;
    r->data = be32(header);
    r->map = be32(header + 4);
    r->data_length = be32(header + 8);
    r->map_length = be32(header + 12);
    if (r->data < 256 || r->map < 256 || r->map_length < 30 ||
        !within(r->data, r->data_length, (uint32_t)length) ||
        !within(r->map, r->map_length, (uint32_t)length) ||
        (r->data < r->map + r->map_length && r->map < r->data + r->data_length))
        return RSRC_MALFORMED;
    map = cli_alloc(r->map_length);
    if (!map)
        return memFullErr;
    e = read_at(ref, r->map, map, r->map_length);
    if (e)
        goto done;
    uint32_t types = be16(map + 24), names = be16(map + 26);
    if (types < 28 || (types & 1) || !within(types, 2, r->map_length) || names > r->map_length) {
        e = RSRC_MALFORMED;
        goto done;
    }
    /* Some early applications saved live map links, file numbers and handles.
       Only read-only inspection may consume these maps. Keep them out of the
       Resource Manager and retain the stricter cross-volume move policy. */
    stale = be32(map + 16) || be16(map + 20);
    r->types = (uint32_t)be16(map + types) + 1;
    if (r->types == 65536)
        r->types = 0;
    uint32_t end = types + 2 + r->types * 8;
    if (r->types > 32767 || end > names) {
        e = RSRC_MALFORMED;
        goto done;
    }
    for (uint32_t i = 0; i < r->types && !e; i++) {
        const unsigned char *type = map + types + 2 + i * 8;
        uint32_t code = be32(type), count = (uint32_t)be16(type + 4) + 1;
        uint32_t refs = types + be16(type + 6);
        if (count > 32767 || refs < end || (refs & 1) || !within(refs, count * 12, names)) {
            e = RSRC_MALFORMED;
            break;
        }
        end = refs + count * 12;
        r->resources += count;
        for (uint32_t j = 0; j < count && !e; j++) {
            unsigned char *entry = map + refs + j * 12;
            unsigned name = be16(entry + 2), attributes = entry[4];
            uint32_t data = be32(entry + 4) & 0x00ffffff;
            unsigned char size[4];
            if (attributes & 0x81) {
                e = RSRC_UNSUPPORTED;
                break;
            }
            if ((attributes & 2) || !within(data, 4, r->data_length) ||
                (name != 0xffff && (!within(names, name + 1, r->map_length) ||
                                    !within(names + name + 1, map[names + name], r->map_length)))) {
                e = RSRC_MALFORMED;
                break;
            }
            e = read_at(ref, r->data + data, size, sizeof size);
            if (e)
                break;
            uint32_t payload = be32(size);
            if (!within(data + 4, payload, r->data_length)) {
                e = RSRC_MALFORMED;
                break;
            }
            if (be32(entry + 8))
                stale = 1;
            /* The scratch handle slot now holds a checked size, never an address. */
            if (legacy)
                memcpy(entry + 8, size, 4);
            if (extract && code == wanted_type && (short)be16(entry) == wanted_id) {
                r->selected = 1;
                r->selected_offset = r->data + data + 4;
                r->selected_length = payload;
            }
        }
        if (!e) {
            qsort(map + refs, count, 12, compare_id);
            for (uint32_t j = 1; j < count; j++) {
                if (!compare_id(map + refs + (j - 1) * 12, map + refs + j * 12)) {
                    e = RSRC_MALFORMED;
                    break;
                }
            }
            if (!e)
                e = poll();
        }
    }
    if (!e) {
        qsort(map + types + 2, r->types, 8, compare_type);
        for (uint32_t i = 1; i < r->types; i++) {
            if (!compare_type(map + types + 2 + (i - 1) * 8, map + types + 2 + i * 8)) {
                e = RSRC_MALFORMED;
                break;
            }
        }
    }
    if (!e && stale) {
        if (!legacy)
            e = RSRC_MALFORMED;
        else {
            *legacy = map;
            return 0;
        }
    }
done:
    cli_free(map);
    return e;
}

#endif
