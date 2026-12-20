/* Read-only native Resource Manager inspection. */
#include "mac-files.h"
#include "../help-output.h"
#include <Resources.h>
#include "resource-map.h"

typedef struct {
    short file;
    Boolean load;
} ResourceState;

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

/* A row needs only a signed resource ID and an unpadded byte count.
   Build the digits backwards without a general formatting pass. */
static char *decimal(char *p, long value) {
    char digits[10], *end = digits + sizeof digits, *first = end;
    unsigned long n = (unsigned long)value;
    if (value < 0) {
        *p++ = '-';
        n = 0UL - n;
    }
    do {
        *--first = '0' + n % 10;
        n /= 10;
    } while (n);
    while (first != end)
        *p++ = *first++;
    return p;
}

static int write_entry(uint32_t type, short id, const unsigned char *name, long size) {
    unsigned char bytes[4] = {type >> 24, type >> 16, type >> 8, type};
    char row[1088], *p = escaped(row, bytes, 4);
    *p++ = '\t';
    p = decimal(p, id);
    *p++ = '\t';
    p = escaped(p, name + 1, name[0]);
    *p++ = '\t';
    p = decimal(p, size);
    *p++ = '\n';
    return write_all(row, (unsigned long)(p - row));
}

/* validate_map checked every offset, name, payload and duplicate before
   transferring this scratch copy. Never interpret a persisted handle. */
static int list_legacy(const unsigned char *map, uint32_t count) {
    const unsigned char *types = map + be16(map + 24);
    const unsigned char *names = map + be16(map + 26);
    for (uint32_t i = 0; i < count; i++) {
        const unsigned char *type = types + 2 + 8 * i;
        const unsigned char *entry = types + be16(type + 6);
        uint32_t resources = (uint32_t)be16(type + 4) + 1;
        for (uint32_t j = 0; j < resources; j++, entry += 12) {
            unsigned offset = be16(entry + 2);
            const unsigned char *name =
                offset == 0xffff ? (const unsigned char *)"" : names + offset;
            int e = write_entry(be32(type), (short)be16(entry), name, (long)be32(entry + 8));
            if (e)
                return e;
        }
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
            e = write_entry(type, id, name, size);
            total++;
        }
    }
    if (!e && total != map->resources)
        e = RSRC_MALFORMED;
    return e;
}

static int write_payload(short ref, const ResourceMap *map) {
    int e = 0;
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
    return write_payload(ref, map);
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

static int usage(void) {
    return help_output(
        1, "Usage: rsrc list FILE\n"
           "       rsrc extract TYPE ID FILE\n"
           "\n"
           "List target-only resources: quoted type, signed ID, escaped name, bytes.\n"
           "Extract writes only payload bytes to stdout; errors use stderr.\n"
           "Redirect to a different file: the shell can truncate output before rsrc runs.\n"
           "TYPE is exactly four bytes (quote spaces), or 0x plus eight hex digits.\n"
           "Names/type bytes outside safe ASCII are shown as \\xHH. ID: -32768..32767.\n"
           "Empty resource forks list successfully. Files are opened read-only.\n"
           "Already-open files, system references and compressed resources are unsupported.\n"
           "\n"
           "Example:\n"
           "  rsrc list MyApp\n"
           "\n"
           "Exit status: 0 success, 1 failure, 2 usage, 130 cancellation.\n");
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
        return usage();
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
    unsigned char *legacy = NULL;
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
        e = validate_map(raw, length, type, id, extract, &map, &legacy);
    if (!e)
        e = unchanged(native, &before, &identity);
    if (!e && length)
        e = other_owner(&identity, raw);
    if (legacy) {
        if (!e && !extract)
            e = list_legacy(legacy, map.types);
        cli_free(legacy);
        if (!e && extract)
            e = map.selected ? write_payload(raw, &map) : resNotFound;
        if (!e)
            e = unchanged(native, &before, &identity);
        int closed = cli_native_close(raw);
        if (!e)
            e = closed;
        return e ? failure(e) : 0;
    }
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
