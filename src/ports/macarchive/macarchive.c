/* Optional native archive command. All output is staged on the destination
 * HFS volume and published with one non-replacing rename. */
#include "../../commands/mac-files.h"
#include "../../help-output.h"
#include "../../update/package.h"
#include "codecs.h"
#include <stdint.h>
#include "sit-crc.h"

typedef struct Entry {
    char name[32];
    unsigned char finder[8];
    unsigned short flags;
    uint32_t created, modified, length[2];
} Entry;
typedef struct Owned {
    struct Owned *previous;
    uint32_t id;
    char path[];
} Owned;
typedef struct Input {
    short ref;
    uint32_t left;
    int error;
} Input;
typedef struct ForkSource {
    FILE *archive;
    uint32_t left;
    unsigned prefix;
} ForkSource;

static Owned *owned;
static unsigned char buffer[4096];
static int cancelled;
static int poll_input(void) {
    if (app_yield())
        cancelled = 1;
    return cancelled ? userCanceledErr : 0;
}

static int input_read(void *cookie, char *bytes, int count) {
    Input *in = cookie;
    if ((uint32_t)count > in->left)
        count = in->left;
    if (!count)
        return 0;
    long n = count;
    in->error = poll_input();
    if (!in->error)
        in->error = cli_native_read(in->ref, bytes, &n);
    if (in->error || n != count) {
        if (!in->error)
            in->error = ioErr;
        return -1;
    }
    in->left -= n;
    return n;
}

static int read_exact(FILE *fp, void *p, unsigned n) {
    return fread(p, 1, n, fp) == n ? 0 : (cancelled ? userCanceledErr : ioErr);
}

static int write_exact(short ref, const void *p, unsigned n) {
    long written = n;
    int e = cli_native_write(ref, p, &written);
    return e ? e : (written == (long)n ? 0 : ioErr);
}

static int close_ref(short ref, int e) {
    int result = cli_native_close(ref);
    return e ? e : result;
}

static uint16_t word(const unsigned char *p) {
    return (p[0] << 8) | p[1];
}

static void put32(unsigned char *p, uint32_t n) {
    p[0] = n >> 24;
    p[1] = n >> 16;
    p[2] = n >> 8;
    p[3] = n;
}

static int file_name(char out[32], const unsigned char *p, unsigned n) {
    if (!n || n > 31 || memchr(p, ':', n) || memchr(p, 0, n))
        return bdNamErr;
    memcpy(out, p, n);
    out[n] = 0;
    return 0;
}

static int child(char path[256], const char *name) {
    size_t n = strlen(path), m = strlen(name);
    if (n + 1 + m > 255)
        return bdNamErr;
    path[n++] = ':';
    memcpy(path + n, name, m + 1);
    return 0;
}

static int create_owned(const char *path, int folder, uint32_t type, uint32_t creator) {
    Owned *f = cli_alloc(sizeof *f + strlen(path) + 1);
    if (!f)
        return memFullErr;
    int e = folder ? cli_native_mkdir(path) : cli_native_create(path, type, creator);
    if (e) {
        cli_free(f);
        return e;
    }
    /* Creation succeeded even if the identity query fails. Keep the pathname
     * for cleanup reporting, but never adopt an identity discovered later. */
    f->id = 0;
    strcpy(f->path, path);
    f->previous = owned;
    owned = f;
    CInfoPBRec c;
    e = info(path, &c);
    if (e)
        return e;
    f->id = c.hFileInfo.ioDirID;
    return 0;
}

static void dispose_output(int remove_files) {
    while (owned) {
        Owned *f = owned;
        owned = f->previous;
        if (remove_files) {
            CInfoPBRec c;
            int e = info(f->path, &c);
            if (!e) {
                if (f->id && (uint32_t)c.hFileInfo.ioDirID == f->id)
                    e = cli_native_delete(f->path);
                else
                    e = fBsyErr;
            }
            if (e && e != fnfErr) {
                errsay("Staged output retained: ");
                errsay(f->path);
                errsay("\n");
            }
        }
        cli_free(f);
    }
}

static int stage_at(const char *dest, char stage[256], int folder) {
    CInfoPBRec c;
    int e = info(dest, &c);
    if (e != fnfErr)
        return e ? e : dupFNErr;
    const char *leaf = strrchr(dest, ':');
    if (!leaf || !leaf[1])
        return bdNamErr;
    size_t prefix = leaf + 1 - dest;
    if (prefix + 11 > 255)
        return bdNamErr;
    memcpy(stage, dest, prefix);
    for (uint32_t n = cli_ticks();; ++n) {
        snprintf(stage + prefix, 256 - prefix, ".ma%08lx", (unsigned long)n);
        if (!same_name(stage, dest)) {
            e = create_owned(stage, folder, 'BINA', 'CLRC');
            if (e != dupFNErr)
                return e;
        }
        if (poll_input())
            return userCanceledErr;
    }
}

static int metadata(const char *path, const Entry *f) {
    CInfoPBRec c;
    int e = info(path, &c);
    if (e)
        return e;
    memcpy(&c.hFileInfo.ioFlFndrInfo.fdType, f->finder, 8);
    c.hFileInfo.ioFlFndrInfo.fdFlags = f->flags;
    if (f->created)
        c.hFileInfo.ioFlCrDat = f->created;
    if (f->modified)
        c.hFileInfo.ioFlMdDat = f->modified;
    return cli_native_set(path, &c);
}

static int output_file(const char *dir, const Entry *f, char path[256]) {
    strcpy(path, dir);
    int e = child(path, f->name);
    return e ? e : create_owned(path, 0, update_be32(f->finder), update_be32(f->finder + 4));
}

static int skip(FILE *fp, unsigned n) {
    return n ? read_exact(fp, buffer, n) : 0;
}

static unsigned padding(uint32_t size) {
    return (-size) & 127;
}

#include "macbinary.inc"
#include "stuffit.inc"
#include "arsenic.inc"
#include "stuffit5.inc"
#include "binhex.inc"

static int read_archive(const char *path, uint32_t size, const char *directory, int listing) {
    Input input = {0};
    input.left = size;
    int error = cli_native_open(path, 0, 0, &input.ref);
    if (error)
        return error;
    FILE *file = funopen(&input, input_read, NULL, NULL, NULL);
    if (!file)
        return close_ref(input.ref, memFullErr);

    int first = getc(file);
    if (first == EOF || ungetc(first, file) == EOF)
        error = ioErr;
    else if (first == 'S') {
        unsigned char prefix[4];
        error = read_exact(file, prefix, sizeof prefix);
        if (!error) {
            if (!memcmp(prefix, "Stuf", 4))
                error = extract_sit5(file, size, prefix, directory, listing);
            else if (!listing && !memcmp(prefix, "SIT!", 4))
                error = extract_sit(file, size, directory, prefix);
            else
                error = paramErr;
        }
    } else if (listing)
        error = paramErr;
    else if (!first)
        error = extract_macbinary(file, size, directory);
    else
        error = extract_hqx(file, directory);

    if (input.error)
        error = input.error;
    if (fclose(file) && !error)
        error = ioErr;
    return close_ref(input.ref, error);
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage:\n"
               "  macarchive list INPUT\n"
               "  macarchive extract INPUT NEW-FOLDER\n"
               "  macarchive encode FILE NEW.bin\n"
               "List supported StuffIt 5 archives (headers only).\n"
               "Extract StuffIt v1 (stored/LZW), StuffIt 5 (stored/Arsenic),\n"
               "BinHex 4 or MacBinary II/III. StuffIt 5: unencrypted Macintosh\n"
               "archives, single volume and non-randomized blocks.\n"
               "Encode one HFS file as MacBinary II, preserving both forks and Finder codes.\n"
               "A .sit.bin unwraps to a .sit; extract that file for its contents.\n"
               "Both destinations must be new. No replacements. Command-period cancels.\n"
               "MacBinary has a header CRC only. Fork payload damage can go undetected.\n"
               "Exit: 0 success, 1 file/format error, 2 usage, 130 cancelled.\n");

    int listing = argc == 3 && !strcmp(argv[1], "list");
    int encode = argc == 4 && !strcmp(argv[1], "encode");
    int extract = argc == 4 && !strcmp(argv[1], "extract");
    if (!listing && !encode && !extract) {
        errsay("Use macarchive --help.\n");
        return 2;
    }

    char src[PATH_CAP], dest[PATH_CAP], canonical[PATH_CAP], stage[256];
    int error_code = resolve(argv[2], src);
    if (!error_code && !listing)
        error_code = checked(argv[3], dest, canonical, 0);
    CInfoPBRec catalog;
    if (!error_code)
        error_code = info(src, &catalog);
    if (!error_code && (isdir(&catalog) || (!listing && strlen(dest) > 255)))
        error_code = paramErr;

    if (!error_code && listing)
        error_code = read_archive(src, catalog.hFileInfo.ioFlLgLen, NULL, 1);
    if (!listing) {
        uint32_t stage_id = 0;
        if (!error_code)
            error_code = stage_at(dest, stage, extract);
        if (!error_code)
            stage_id = owned->id;
        if (!error_code && encode)
            error_code = encode_macbinary(src, stage, &catalog);
        if (!error_code && extract)
            error_code = read_archive(src, catalog.hFileInfo.ioFlLgLen, stage, 0);
        if (!error_code)
            error_code = poll_input();
        if (!error_code)
            error_code = info(stage, &catalog);
        if (!error_code && (uint32_t)catalog.hFileInfo.ioDirID != stage_id)
            error_code = fBsyErr;
        if (!error_code)
            error_code = cli_native_rename(stage, dest);
        dispose_output(error_code != 0);
    }
    if (error_code)
        error("macarchive", error_code);
    return cancelled ? 130 : error_code ? 1 : 0;
}
