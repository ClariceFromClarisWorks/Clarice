/* Read-only native Resource Manager inspection. Optional CLX command. */
#include "mac-files.h"
#include <Resources.h>
#include <stdint.h>

enum { RSRC_MALFORMED = 1, RSRC_UNSUPPORTED, RSRC_OPEN, RSRC_CHANGED, RSRC_DIRECTORY };
typedef struct {
    uint32_t data, data_length, map, map_length;
    uint32_t types, resources, selected_offset, selected_length;
    int selected;
} ResourceMap;
typedef struct {
    short file;
    Boolean load;
} ResourceState;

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
                        ResourceMap *r) {
    unsigned char header[16];
    unsigned char *map = NULL;
    int e = 0;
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
    if (types < 28 || (types & 1) || !within(types, 2, r->map_length) || names > r->map_length ||
        be32(map + 16) || be16(map + 20)) {
        e = RSRC_MALFORMED;
        goto done;
    }
    /* The map's first 16 bytes are reserved, not a required header copy.
       On-disk links and resource handles, unlike that copy, must be null. */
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
            const unsigned char *entry = map + refs + j * 12;
            unsigned name = be16(entry + 2), attributes = entry[4];
            uint32_t data = be32(entry + 4) & 0x00ffffff;
            unsigned char size[4];
            if (attributes & 0x81) {
                e = RSRC_UNSUPPORTED;
                break;
            }
            if ((attributes & 2) || be32(entry + 8) || !within(data, 4, r->data_length) ||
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
done:
    cli_free(map);
    return e;
}

/* Native read of the documented SDK global, avoiding GCC's fixed-low-address
   array-bounds diagnostic. Change the state only through SetResLoad. */
static Boolean resource_load(void) {
    Boolean value;
    const Boolean *address = &LMGetResLoad();
    __asm__ volatile("move.b (%1),%0" : "=d"(value) : "a"(address));
    return value;
}

static int resource_restore(const ResourceState *state, int error) {
    UseResFile(state->file);
    int restored = ResError();
    SetResLoad(state->load);
    return error ? error : restored;
}

static int resource_select(short ref) {
    SetResLoad(0);
    UseResFile(ref);
    return ResError();
}

static int resource_close(short ref, const ResourceState *state) {
    CloseResFile(ref);
    int e = ResError();
    return resource_restore(state, e);
}

static int file_identity(short ref, FCBPBRec *identity) {
    memset(identity, 0, sizeof *identity);
    identity->ioRefNum = ref;
    return PBGetFCBInfoSync(identity);
}
/* Refuse other open access paths instead of guessing ownership of a map
   OpenRFPerm might return. The preflight read reference is ours and excluded. */
static int other_owner(const FCBPBRec *identity, short own) {
    for (long i = 1; i <= 32767; i++) {
        FCBPBRec pb;
        memset(&pb, 0, sizeof pb);
        pb.ioFCBIndx = (short)i;
        pb.ioVRefNum = identity->ioFCBVRefNum;
        int e = PBGetFCBInfoSync(&pb);
        if (e == fnOpnErr)
            return 0;
        if (e)
            return e;
        if (pb.ioFCBFlNm == identity->ioFCBFlNm && pb.ioRefNum != own)
            return RSRC_OPEN;
    }
    return paramErr;
}

static int unchanged(const char *native, const CInfoPBRec *before, const FCBPBRec *identity) {
    CInfoPBRec now;
    int e = info(native, &now);
    if (e)
        return e;
    if (isdir(&now) || now.hFileInfo.ioVRefNum != identity->ioFCBVRefNum ||
        now.hFileInfo.ioDirID != identity->ioFCBFlNm ||
        now.hFileInfo.ioFlRLgLen != before->hFileInfo.ioFlRLgLen ||
        now.hFileInfo.ioFlMdDat != before->hFileInfo.ioFlMdDat)
        return RSRC_CHANGED;
    return 0;
}

/* No output/event service occurs with the target current or loading disabled.
   Only handles proved to belong to our new map are released here. */
static int resource_info(short ref, const ResourceState *state, ResType type, short index,
                         int by_id, short *id, Str255 name, long *size) {
    int e = resource_select(ref), owned = 0;
    Handle h = NULL;
    if (!e) {
        h = by_id ? Get1Resource(type, index) : Get1IndResource(type, index);
        e = ResError();
    }
    if (!h && !e)
        e = resNotFound;
    if (h) {
        short home = HomeResFile(h);
        int home_error = ResError();
        owned = !home_error && home == ref;
        if (!e)
            e = home_error ? home_error : !owned ? RSRC_UNSUPPORTED : 0;
        if (!e && *h)
            e = RSRC_UNSUPPORTED;
        if (!e) {
            ResType found;
            GetResInfo(h, id, &found, name);
            e = ResError();
            if (!e && found != type)
                e = RSRC_MALFORMED;
        }
        if (!e) {
            *size = GetResourceSizeOnDisk(h);
            e = ResError();
            if (!e && *size < 0)
                e = RSRC_MALFORMED;
        }
    }
    if (owned) {
        ReleaseResource(h);
        int released = ResError();
        if (!e)
            e = released;
    }
    return resource_restore(state, e);
}

static char *escaped(char *out, const unsigned char *bytes, unsigned length) {
    static const char hex[] = "0123456789ABCDEF";
    *out++ = '"';
    for (unsigned i = 0; i < length; i++) {
        unsigned c = bytes[i];
        if (c >= 32 && c <= 126 && c != '"' && c != '\\')
            *out++ = (char)c;
        else {
            *out++ = '\\';
            *out++ = 'x';
            *out++ = hex[c >> 4];
            *out++ = hex[c & 15];
        }
    }
    *out++ = '"';
    return out;
}

static int write_all(const void *bytes, unsigned long length) {
    const unsigned char *p = bytes;
    while (length) {
        long n = cli_write(1, p, length);
        if (n <= 0 || (unsigned long)n > length)
            return ioErr;
        p += n;
        length -= n;
        int e = poll();
        if (e)
            return e;
    }
    return 0;
}

static int list_resources(short ref, const ResourceState *state, const ResourceMap *map) {
    int e = resource_select(ref);
    short types = 0;
    if (!e) {
        types = Count1Types();
        e = ResError();
    }
    e = resource_restore(state, e);
    if (!e && (types < 0 || (uint32_t)types != map->types))
        e = RSRC_MALFORMED;
    uint32_t total = 0;
    for (int i = 1; !e && i <= types; i++) {
        ResType type = 0;
        e = resource_select(ref);
        if (!e) {
            Get1IndType(&type, (short)i);
            e = ResError();
        }
        short count = 0;
        if (!e) {
            count = Count1Resources(type);
            e = ResError();
        }
        e = resource_restore(state, e);
        if (!e && count <= 0)
            e = RSRC_MALFORMED;
        for (int j = 1; !e && j <= count; j++) {
            Str255 name;
            short id;
            long size;
            e = resource_info(ref, state, type, (short)j, 0, &id, name, &size);
            if (e)
                break;
            unsigned char bytes[4] = {type >> 24, type >> 16, type >> 8, type};
            char row[1088], *p = escaped(row, bytes, 4);
            p += sprintf(p, "\t%d\t", (int)id);
            p = escaped(p, name + 1, name[0]);
            p += sprintf(p, "\t%ld\n", size);
            e = write_all(row, (unsigned long)(p - row));
            total++;
        }
    }
    if (!e && total != map->resources)
        e = RSRC_MALFORMED;
    return e;
}

static int extract_resource(short ref, const ResourceState *state, const ResourceMap *map,
                            ResType type, short wanted) {
    Str255 name;
    short id;
    long size;
    int e = resource_info(ref, state, type, wanted, 1, &id, name, &size);
    if (e)
        return e;
    if (!map->selected || id != wanted || (uint32_t)size != map->selected_length)
        return RSRC_MALFORMED;
    /* The native file reference is also a File Manager access path. Its mark
       may be moved after metadata lookup; CloseResFile alone owns its close. */
    uint32_t offset = map->selected_offset, remaining = map->selected_length;
    unsigned char buffer[1024];
    while (!e && remaining) {
        uint32_t n = remaining > sizeof buffer ? sizeof buffer : remaining;
        e = read_at(ref, offset, buffer, n);
        if (!e)
            e = write_all(buffer, n);
        offset += n;
        remaining -= n;
    }
    return e;
}

static int hex_value(unsigned c) {
    if (c >= '0' && c <= '9')
        return (int)c - '0';
    if (c >= 'a' && c <= 'f')
        return (int)c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return (int)c - 'A' + 10;
    return -1;
}

static int parse_type(const char *text, uint32_t *type) {
    size_t n = strlen(text);
    if (n == 4) {
        *type = be32((const unsigned char *)text);
        return 1;
    }
    if (n != 10 || text[0] != '0' || text[1] != 'x')
        return 0;
    *type = 0;
    for (unsigned i = 2; i < 10; i++) {
        int digit = hex_value((unsigned char)text[i]);
        if (digit < 0)
            return 0;
        *type = (*type << 4) | (unsigned)digit;
    }
    return 1;
}

static int parse_id(const char *text, short *id) {
    int negative = *text == '-';
    if (*text == '-' || *text == '+')
        text++;
    if (!*text)
        return 0;
    unsigned value = 0;
    while (*text) {
        if (*text < '0' || *text > '9')
            return 0;
        value = value * 10 + (unsigned)(*text++ - '0');
        if (value > (negative ? 32768u : 32767u))
            return 0;
    }
    *id = (short)(negative ? -(int)value : (int)value);
    return 1;
}

static void usage(void) {
    say("Usage: rsrc list FILE\n       rsrc extract TYPE ID FILE\n"
        "List target-only resources: quoted type, signed ID, escaped name, bytes.\n"
        "Extract writes only payload bytes to stdout; errors use stderr.\n"
        "Redirect to a different file: the shell can truncate output before rsrc runs.\n"
        "TYPE is exactly four bytes (quote spaces), or 0x plus eight hex digits.\n"
        "Names/type bytes outside safe ASCII are shown as \\xHH. ID: -32768..32767.\n"
        "Empty resource forks list successfully. Files are opened read-only.\n"
        "Already-open files, system references and compressed resources are unsupported.\n"
        "Status: 0 success, 1 failure, 2 usage, 130 cancellation.\n");
}

static int failure(int e) {
    if (e == userCanceledErr)
        return 130;
    if (e == RSRC_MALFORMED)
        errsay("rsrc: malformed resource fork\n");
    else if (e == RSRC_UNSUPPORTED)
        errsay("rsrc: unsupported resource attributes or loading behavior\n");
    else if (e == RSRC_OPEN)
        errsay("rsrc: file is already open; close it before inspection\n");
    else if (e == RSRC_CHANGED)
        errsay("rsrc: file changed during inspection\n");
    else if (e == RSRC_DIRECTORY)
        errsay("rsrc: expected a file, not a directory\n");
    else
        error("rsrc", e);
    return 1;
}

int clarice_main(int argc, char **argv) {
    uint32_t type = 0;
    short id = 0;
    int extract = argc == 5 && !strcmp(argv[1], "extract");
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        usage();
        return output_error ? 1 : 0;
    }
    if ((!extract && !(argc == 3 && !strcmp(argv[1], "list"))) ||
        (extract && (!parse_type(argv[2], &type) || !parse_id(argv[3], &id)))) {
        errsay("rsrc: expected list FILE or extract TYPE ID FILE; use --help\n");
        return 2;
    }
    char native[PATH_CAP], canonical[PATH_CAP];
    CInfoPBRec before;
    FCBPBRec identity;
    ResourceMap map;
    short raw = -1, ref = -1;
    int e = resolve_ex(argv[argc - 1], native, canonical, 1);
    if (!e)
        e = info(native, &before);
    if (!e && isdir(&before))
        e = RSRC_DIRECTORY;
    if (!e)
        e = poll();
    if (!e)
        e = cli_native_open(native, 1, 0, &raw);
    long length = 0;
    if (!e)
        e = GetEOF(raw, &length);
    if (!e)
        e = file_identity(raw, &identity);
    if (!e && (length < 0 || length != before.hFileInfo.ioFlRLgLen ||
               identity.ioFCBVRefNum != before.hFileInfo.ioVRefNum ||
               identity.ioFCBFlNm != before.hFileInfo.ioDirID))
        e = RSRC_CHANGED;
    if (!e && length)
        e = other_owner(&identity, raw);
    if (!e)
        e = validate_map(raw, length, type, id, extract, &map);
    if (!e)
        e = unchanged(native, &before, &identity);
    if (!e && length)
        e = other_owner(&identity, raw);
    /* No handoff between the final identity/ownership proof and native open. */
    if (raw >= 0) {
        int closed = cli_native_close(raw);
        if (!e)
            e = closed;
    }
    if (e)
        return failure(e);
    if (!length)
        return extract ? failure(resNotFound) : 0;
    ResourceState state = {CurResFile(), resource_load()};
    unsigned char name[256];
    size_t n = strlen(native);
    if (n > 255)
        return failure(bdNamErr);
    name[0] = (unsigned char)n;
    memcpy(name + 1, native, n);
    SetResLoad(0);
    ref = OpenRFPerm(name, identity.ioFCBVRefNum, fsRdPerm);
    e = ResError();
    e = resource_restore(&state, e);
    if (ref < 0 && !e)
        e = resFNotFound;
    if (ref >= 0) {
        FCBPBRec opened;
        int checked = file_identity(ref, &opened);
        int owned = !checked && opened.ioFCBVRefNum == identity.ioFCBVRefNum &&
                    opened.ioFCBFlNm == identity.ioFCBFlNm;
        if (!e && !owned)
            e = checked ? checked : RSRC_CHANGED;
        if (owned) {
            if (!e)
                e = extract ? extract_resource(ref, &state, &map, type, id)
                            : list_resources(ref, &state, &map);
            int closed = resource_close(ref, &state);
            if (!e)
                e = closed;
        }
        /* An unexpected/unqueryable reference is not proof of ownership.
           Preserve it rather than closing another application's resource map. */
    }
    /* If a damaged native resource chain prevents restoration even after
       closing our map, do not render diagnostics through that foreign state. */
    if (CurResFile() != state.file || resource_load() != state.load)
        return 1;
    return e ? failure(e) : 0;
}
