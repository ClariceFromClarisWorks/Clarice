/* Native archive command. All output is staged on the destination
 * HFS volume and published with one non-replacing rename. */
#include "../../commands/mac-files.h"
#include "../../help-output.h"
#include "../../update/package.h"
#include <OSUtils.h>
#include <Traps.h>
#include <Events.h>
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
    uint32_t start, size, left;
    int error;
    int directory;
} Input;
typedef struct ReplayInput {
    Input *source;
    Input slice;
    uint32_t offset, length;
} ReplayInput;
typedef struct ForkSource {
    FILE *archive;
    uint32_t left;
    unsigned prefix;
} ForkSource;

static Owned *owned;
static unsigned char buffer[4096];
static int cancelled, test_only, macbinary_input;
static uint32_t archive_size, archive_read;
extern int cli_isatty(int), script_depth;

static uint32_t unpacked;
static unsigned phase;
static uint32_t file_count, member_start, member_total;
static int using_worker, worker_error;

static int archive_progress_columns(void) {
    int columns = app_columns();
    return columns - (columns >= 40 ? 10 : columns >= 8 ? 2 : 0);
}

static void archive_progress_row(const char *row, int finish) {
    char line[144];
    int width = app_columns() - 1;
    const char *label = width >= 39 ? (test_only ? "Testing " : "Extract ") : "";
    if (width < 7)
        app_progress(row, finish);
    else {
        char marker = finish ? ' ' : "|/-\\"[phase++ & 3];
        snprintf(line, sizeof line, "%s%c %s", label, marker, row);
        app_progress(line, finish);
    }
}

#define progress_clock cli_ticks
#define progress_tty() (!script_depth && cli_isatty(0) && cli_isatty(1) && cli_isatty(2))
#define progress_columns archive_progress_columns
#define progress_row archive_progress_row
#define PROGRESS_NO_RATE 1
#define PROGRESS_PENDING_COMMIT 1
#include "../../commands/progress.h"

/* Input can be fully buffered while the decoder still has minutes of
 * work. Count decoded bytes independently. Paint at most once a second. */
static void show_archive_progress(int done) {
    uint32_t now = cli_ticks();
    if (!progress_enabled || (!done && now - progress_last < 60))
        return;
    progress_last = now;
    int known = done > 0 || (!using_worker && archive_size) || member_total;
    unsigned pc = done > 0       ? 100
                  : member_total ? progress_percent(unpacked - member_start, member_total)
                  : using_worker ? 0
                                 : progress_percent(archive_read, archive_size);
    if (!done && pc > 99)
        pc = 99;
    int width = archive_progress_columns() - 1;
    if (width < 1)
        width = 1;
    if (width > 130)
        width = 130;
    char amount[24], info[64];
    progress_size(amount, unpacked);
    if (done < 0)
        strcpy(info, cancelled ? "Cancelled" : "Failed");
    else if (using_worker && !done) {
        if (!file_count)
            strcpy(info, "Opening archive");
        else if (member_total)
            snprintf(info, sizeof info, "File %lu: %u%%  %s decoded", (unsigned long)file_count, pc,
                     amount);
        else
            snprintf(info, sizeof info, "File %lu  %s decoded", (unsigned long)file_count, amount);
        if ((int)strlen(info) > width)
            snprintf(info, sizeof info, "%s", amount);
    } else {
        snprintf(info, sizeof info, "%u%% read  %s decoded", pc, amount);
        if ((int)strlen(info) > width)
            snprintf(info, sizeof info, "%u%% %s", pc, amount);
        if ((int)strlen(info) > width)
            snprintf(info, sizeof info, "%u%%", pc);
    }
    progress_paint(info, pc, known, done, (now - progress_started) / 60, width);
}

static int poll_input(void) {
    if (app_yield())
        cancelled = 1;
    if (!cancelled && archive_size && progress_enabled)
        show_archive_progress(0);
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
    if (in->directory)
        return n;
    uint32_t read = in->start + in->size - in->left;
    if (read > archive_read)
        archive_read = read;
    return n;
}

static int replay_open(ReplayInput *replay, uint32_t packed_left, FILE **file) {
    if (packed_left > replay->length)
        return paramErr;
    uint32_t position = replay->offset + replay->length - packed_left;
    replay->slice = (Input){
        .ref = replay->source->ref, .start = position, .size = packed_left, .left = packed_left};
    *file = funopen(&replay->slice, input_read, NULL, NULL, NULL);
    if (!*file)
        return memFullErr;
    int error = SetFPos(replay->source->ref, fsFromStart, position);
    if (error) {
        fclose(*file);
        *file = NULL;
    }
    return error;
}

static int replay_close(ReplayInput *replay, FILE *file, int error) {
    Input *source = replay->source;
    int closed = fclose(file);
    /* The original stdio buffer still owns its unread bytes. Restore the
     * native position after that buffer before any further primary reads. */
    int restored = SetFPos(source->ref, fsFromStart, source->size - source->left);
    if (!error)
        error = replay->slice.error;
    return error ? error : restored ? restored : closed ? ioErr : 0;
}

static int read_exact(FILE *fp, void *p, unsigned n) {
    return fread(p, 1, n, fp) == n ? 0 : (cancelled ? userCanceledErr : ioErr);
}

/* Testing uses the extraction decoders and their length and CRC checks.
 * Only the destination operations are suppressed. The source always owns
 * a real file reference, including during Compact Pro and Arsenic replay. */
static int open_output_fork(const char *path, int fork, short *ref) {
    if (test_only) {
        *ref = -1;
        return 0;
    }
    return cli_native_open(path, fork, 1, ref);
}

static int write_exact(short ref, const void *p, unsigned n) {
    if (archive_size)
        unpacked = unpacked > UINT32_MAX - n ? UINT32_MAX : unpacked + n;
    if (test_only)
        return 0;
    long written = n;
    int e = cli_native_write(ref, p, &written);
    return e ? e : (written == (long)n ? 0 : ioErr);
}

static int close_ref(short ref, int e) {
    int result = cli_native_close(ref);
    return e ? e : result;
}

static int close_output_fork(short ref, int error) {
    return test_only ? error : close_ref(ref, error);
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
    if (test_only)
        return 0;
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
        if (remove_files)
            app_yield();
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
    if (test_only)
        return 0;
    CInfoPBRec c;
    int e = info(path, &c);
    if (e)
        return e;
    memcpy(&c.hFileInfo.ioFlFndrInfo.fdType, f->finder, 8);
    c.hFileInfo.ioFlFndrInfo.fdFlags = f->flags;
    /* Finder must register a new application on the destination volume. */
    if (c.hFileInfo.ioFlFndrInfo.fdType == 'APPL')
        c.hFileInfo.ioFlFndrInfo.fdFlags &= ~0x0100;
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

/* A null output directory selects a read-only header walk. Paths start
 * with a native colon. Escape literal separators and control characters. */
static int list_name(const char *path, int folder) {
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

static int list_member(const char *parent, const char *name) {
    char path[256];
    strcpy(path, parent);
    int e = child(path, name);
    return e ? e : list_name(path, 0);
}

#include "macbinary.inc"
#include "stuffit.inc"
#include "arsenic.inc"
#include "stuffit5.inc"
#include "binhex.inc"
#include "cpt.inc"

#include "worker/client.inc"
#include "worker/select.inc"

/* Only extraction selects a decoder automatically. A local decoder keeps the
 * same open fork after probing. A worker rechecks the source identity. */
static int read_archive(const char *path, const CInfoPBRec *catalog, const char *directory,
                        int listing) {
    uint32_t size = catalog->hFileInfo.ioFlLgLen;
    Input input = {.size = size, .left = size};
    int error = cli_native_open(path, 0, 0, &input.ref);
    if (error)
        return error;
    if (directory && !test_only && multifinder()) {
        enum ArchiveRoute route = archive_route(&input);
        if (input.error)
            return close_ref(input.ref, input.error);
        if (route != IN_PROCESS) {
            char native[PATH_CAP];
            CInfoPBRec app;
            int large = route == NEED_LARGE;
            error = locate_worker(NULL, large, native, &app);
            if (!error) {
                error = close_ref(input.ref, 0);
                using_worker = 1;
                return error ? error
                             : start_worker(native, &app, path, catalog, directory, MX_EXTRACT);
            }
            if (route != PREFER_SMALL) {
                errsay(large ? "macarchive: requires a matching ArchiveWorker1M in /etc/clarice.\n"
                             : "macarchive: requires a matching ArchiveWorker in /etc/clarice.\n");
                worker_error = 1;
                return close_ref(input.ref, error);
            }
        }
        error = SetFPos(input.ref, fsFromStart, 0);
        if (error)
            return close_ref(input.ref, error);
    }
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
                error = extract_sit5(file, &input, size, prefix, directory, listing);
            else if (!memcmp(prefix, "SIT!", 4))
                error = extract_sit(file, size, directory, prefix);
            else
                error = paramErr;
        }
    } else if (first == 1)
        error = extract_cpt(file, &input, directory);
    else if (!first) {
        macbinary_input = 1;
        error = extract_macbinary(file, size, directory);
    } else
        error = extract_hqx(file, directory);

    if (input.error)
        error = input.error;
    if (fclose(file) && !error)
        error = ioErr;
    return close_ref(input.ref, error);
}

int clarice_main(int argc, char **argv) {
    const char *worker = NULL;
    if (argc >= 3 && !strcmp(argv[1], "--worker")) {
        worker = argv[2];
        argc -= 2;
        argv += 2;
    }
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1,
            "Usage: macarchive list INPUT\n"
            "       macarchive test INPUT\n"
            "       macarchive extract INPUT NEW-FOLDER\n"
            "       macarchive encode FILE NEW.bin\n"
            "       macarchive --worker APPL list|test INPUT\n"
            "       macarchive --worker APPL extract INPUT NEW-FOLDER\n"
            "\n"
            "MultiFinder: extract automatically selects the local reader or a trusted "
            "ArchiveWorker (512 KiB) or ArchiveWorker1M in /etc/clarice. "
            "Use --worker to name an application explicitly. One job per folder. "
            "Use the normal command for StuffIt 5.\n"
            "\n"
            "List names, extract both forks or encode one file as MacBinary II.\n"
            "The destination must be new. Command-period cancels.\n"
            "\n"
            "Input formats:\n"
            "  StuffIt\tv1 stored/LZW, v2 method 13, v5 stored or non-randomized Arsenic.\n"
            "  Compact Pro\tFlat archives with RLE or LZH and RLE.\n"
            "  BinHex\tVersion 4.\n"
            "  MacBinary\tII, III or CRC-checked Retro68. Header checksum only.\n"
            "\n"
            "Use unencrypted single volumes. Extract a .sit.bin twice.\n"
            "Test decodes both forks without extracting files and checks available CRCs. It cannot "
            "check destination conflicts. Listing reads only headers. Check status even if names "
            "appeared before an error.\n"
            "\n"
            "Example:\n"
            "  macarchive test tools.sit\n"
            "  macarchive extract tools.sit Tools\n"
            "\n"
            "Exit status: 0 success, 1 file or format error, 2 usage, 130 cancelled.\n");

    int listing = argc == 3 && !strcmp(argv[1], "list");
    test_only = argc == 3 && !strcmp(argv[1], "test");
    int encode = argc == 4 && !strcmp(argv[1], "encode");
    int extract = argc == 4 && !strcmp(argv[1], "extract");
    int writing = encode || extract;
    using_worker = worker != NULL;
    if ((!listing && !test_only && !writing) || (worker && encode)) {
        errsay("Use macarchive --help.\n");
        return 2;
    }

    char src[PATH_CAP], dest[PATH_CAP], canonical[PATH_CAP], stage[256];
    int error_code = resolve(argv[2], src);
    if (!error_code && writing)
        error_code = checked(argv[3], dest, canonical, 0);
    CInfoPBRec catalog;
    if (!error_code)
        error_code = info(src, &catalog);
    if (!error_code && (isdir(&catalog) || (writing && strlen(dest) > 255)))
        error_code = paramErr;

    archive_size = 0;
    archive_read = 0;
    if (!error_code && listing)
        error_code = worker ? run_worker(worker, src, &catalog, NULL, MX_LIST)
                            : read_archive(src, &catalog, NULL, 1);
    int bad_archive = 0;
    if (!error_code && test_only) {
        progress_begin();
        archive_size = catalog.hFileInfo.ioFlLgLen;
        /* NULL selects the header-only list path. An empty root retains
           all member name and hierarchy validation without a staging path. */
        error_code = worker ? run_worker(worker, src, &catalog, NULL, MX_TEST)
                            : read_archive(src, &catalog, "", 0);
        bad_archive = error_code == paramErr;
        if (!error_code)
            error_code = poll_input();
    }
    if (writing) {
        uint32_t stage_id = 0;
        if (!error_code)
            error_code = stage_at(dest, stage, extract);
        if (!error_code)
            stage_id = owned->id;
        if (!error_code && encode)
            error_code = encode_macbinary(src, stage, &catalog);
        if (!error_code && extract) {
            progress_begin();
            archive_size = catalog.hFileInfo.ioFlLgLen;
            error_code = worker ? run_worker(worker, src, &catalog, stage, MX_EXTRACT)
                                : read_archive(src, &catalog, stage, 0);
        }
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
    if (archive_size && progress_shown)
        show_archive_progress(error_code ? -1 : 1);
    if (!error_code && test_only) {
        const char *result =
            worker            ? "Decoded successfully. Only available checksums were checked.\n"
            : macbinary_input ? "MacBinary header and lengths OK. Forks have no checksum.\n"
                              : "Archive data and checksums OK.\n";
        size_t length = strlen(result);
        if (cli_write(1, result, length) != (long)length)
            error_code = ioErr;
    }
    if (cancelled)
        return 130;
    if (worker_error)
        return 1;
    if (macbinary_input && (error_code == paramErr || error_code == eofErr))
        errsay("macarchive: invalid MacBinary header, checksum or fork lengths.\n");
    else if (bad_archive && !worker)
        errsay("macarchive: damaged or unsupported archive\n");
    else if (error_code)
        error("macarchive", error_code);
    return cancelled ? 130 : error_code ? 1 : 0;
}
