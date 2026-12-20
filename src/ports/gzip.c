/* SPDX-License-Identifier: GPL-2.0-only
 * Clarice stream and HFS adapter for unmodified zlib 1.4 (RFC 1951/1952).
 * A .gz member carries bytes, never authority to select a destination. */
#include "../commands/mac-files.h"
#include "../help-output.h"
#include <zlib.h>

extern int cli_isatty(int), cli_file_open(const char *, const char *), cli_file_close(int);
extern long cli_read(int, void *, unsigned long), cli_file_read(int, void *, unsigned long);

static const char usage[] =
    "Usage: gzip [-d] [-c | -o NEW] [--] [FILE|-]\n"
    "       gunzip [-c | -o NEW] [--] [FILE|-]\n"
    "       gzip -t [--] [FILE|-]\n\n"
    "Read one data fork or stdin. Keep the input. Wrap forked files in MacBinary first.\n"
    "  -c\tWrite to stdout (default). Avoid redirecting over existing files.\n"
    "  -o NEW\tCreate a new file only after success.\n"
    "  -d\tDecompress all members in order. Ignore embedded names.\n"
    "  -t\tCheck every member without writing. Reject trailing bytes.\n"
    "  -k\tKeep the input (always enabled).\n\n"
    "Examples:\n  gzip -o notes.gz notes\n  gunzip -o copy notes.gz\n"
    "  gzip -t notes.gz\n\n"
    "Exit 0 on success, 1 on failure, 2 for usage, 130 on cancellation.\n";

typedef struct {
    unsigned char input[4096], output[4096];
    char target[PATH_CAP], stage[PATH_CAP];
    CInfoPBRec created;
    short writer;
} Transfer;

static int failure(const char *reason) {
    errsay("gzip: ");
    errsay(reason);
    errsay("\n");
    return 1;
}

static voidpf reserve(voidpf unused, uInt count, uInt bytes) {
    (void)unused;
    if (!count || !bytes || count > 65536UL / bytes)
        return NULL;
    return cli_alloc((unsigned long)count * bytes);
}

static void discard(voidpf unused, voidpf p) {
    (void)unused;
    cli_free(p);
}

/* Do not truncate an existing destination. Keep the stage in its directory
   so HRename can commit after both the gzip trailer and HFS close succeed. */
static int prepare(Transfer *t, const char *path) {
    char canonical[PATH_CAP];
    int e = checked(path, t->target, canonical, 0);
    if (e)
        return e;
    e = info(t->target, &t->created);
    if (e != fnfErr)
        return e ? e : dupFNErr;
    strcpy(t->stage, t->target);
    char *leaf = strrchr(t->stage, ':');
    if (!leaf || !leaf[1] || strlen(leaf + 1) > 31 || leaf - t->stage + 16 > 255)
        return bdNamErr;
    for (int i = 0; i < 32; ++i) {
        snprintf(leaf + 1, 16, "Clv gz %08lx", cli_ticks() + i);
        if (same_name(t->stage, t->target))
            continue;
        e = cli_native_create(t->stage, 'BINA', '????');
        if (e == dupFNErr)
            continue;
        if (e)
            return e;
        e = info(t->stage, &t->created);
        if (!e)
            e = cli_native_open(t->stage, 0, 1, &t->writer);
        if (e && cli_native_delete(t->stage))
            failure("cannot remove new staging file");
        return e;
    }
    return dupFNErr;
}

static int finish(Transfer *t, int status) {
    int e = cli_native_close(t->writer);
    if (e) {
        error("gzip: close", e);
        status = 1;
    }
    if (!status && app_yield())
        status = 130;
    CInfoPBRec now;
    e = info(t->stage, &now);
    if (e || isdir(&now) || now.hFileInfo.ioVRefNum != t->created.hFileInfo.ioVRefNum ||
        now.hFileInfo.ioDirID != t->created.hFileInfo.ioDirID)
        return failure("staging file changed or unavailable");
    if (!status) {
        e = cli_native_rename(t->stage, t->target);
        if (!e)
            return 0;
        error("gzip: rename", e);
        status = 1;
    }
    e = cli_native_delete(t->stage);
    if (e)
        error("gzip: remove incomplete stage", e);
    return status;
}

static int stream(Transfer *t, z_stream *z, int input, int decode, int test, int named) {
    int eof = 0, boundary = 0;
    for (;;) {
        if (app_yield())
            return 130;
        if (!eof && !z->avail_in) {
            long n = input < 0 ? cli_read(0, t->input, sizeof t->input)
                               : cli_file_read(input, t->input, sizeof t->input);
            if (n < 0)
                return failure("read failed");
            eof = !n;
            z->next_in = t->input;
            z->avail_in = n;
        }
        /* EOF is valid only between complete gzip members. Reset retains
           unread input, including a second header in the same buffer. */
        if (boundary) {
            if (eof && !z->avail_in)
                return 0;
            if (inflateReset(z) != Z_OK)
                return failure("cannot reset decoder");
            boundary = 0;
        }
        z->next_out = t->output;
        z->avail_out = sizeof t->output;
        int rc = decode ? inflate(z, Z_NO_FLUSH) : deflate(z, eof ? Z_FINISH : Z_NO_FLUSH);
        if (rc == Z_MEM_ERROR)
            return failure("insufficient memory");
        if (rc == Z_BUF_ERROR && decode && eof)
            return failure("truncated gzip stream");
        if (rc != Z_OK && rc != Z_STREAM_END)
            return failure(decode ? "invalid gzip header, data, CRC or size"
                                  : "compression failed");
        long n = sizeof t->output - z->avail_out;
        if (n && !test) {
            if (named) {
                long wrote = n;
                int e = cli_native_write(t->writer, t->output, &wrote);
                if (e) {
                    error("gzip: write", e);
                    return 1;
                }
                if (wrote != n)
                    return failure("short write");
            } else if (cli_write(1, t->output, n) != n)
                return failure("stdout write failed");
        }
        if (rc == Z_STREAM_END) {
            if (!decode)
                return 0;
            boundary = 1;
        }
    }
}

int clarice_main(int argc, char **av) {
    const char *leaf = strrchr(av[0], '/'), *dest = NULL;
    int decode = !strcmp(leaf ? leaf + 1 : av[0], "gunzip"), test = 0, console = 0;
    int i = 1;
    if (argc == 2 && !strcmp(av[1], "--help"))
        return help_output(1, usage);
    for (; i < argc && av[i][0] == '-' && av[i][1]; ++i) {
        if (!strcmp(av[i], "--")) {
            ++i;
            break;
        }
        if (!strcmp(av[i], "-o")) {
            if (dest || ++i == argc || !*av[i])
                goto invalid;
            dest = av[i];
            continue;
        }
        for (const char *p = av[i] + 1; *p; ++p) {
            if (*p == 'd')
                decode = 1;
            else if (*p == 't')
                decode = test = 1;
            else if (*p == 'c')
                console = 1;
            else if (*p != 'k')
                goto invalid;
        }
    }
    if (argc - i > 1 || (dest && (test || console)) || (test && console))
        goto invalid;
    if (!test && !decode && !dest && cli_isatty(1))
        return failure("use -o NEW or redirect compressed output");
    int input = -1;
    if (i < argc && strcmp(av[i], "-")) {
        input = cli_file_open(av[i], "rb");
        if (input < 0)
            return failure("cannot open input");
    }
    Transfer *t = cli_alloc(sizeof *t);
    z_stream z = {0};
    z.zalloc = reserve;
    z.zfree = discard;
    /* A 4 KiB compressor window bounds memory. Readers still accept the
       full 32 KiB DEFLATE window from other hosts. Require gzip framing. */
    int rc = !t       ? Z_MEM_ERROR
             : decode ? inflateInit2(&z, 31)
                      : deflateInit2(&z, 1, Z_DEFLATED, 28, 4, Z_DEFAULT_STRATEGY);
    int status = 1, staged = 0;
    if (rc == Z_OK) {
        int e = dest ? prepare(t, dest) : 0;
        if (e)
            error("gzip: output", e);
        else {
            staged = dest != NULL;
            status = stream(t, &z, input, decode, test, staged);
        }
        rc = decode ? inflateEnd(&z) : deflateEnd(&z);
        if (rc != Z_OK && !status)
            status = failure("codec close failed");
    } else
        failure(rc == Z_MEM_ERROR ? "insufficient memory" : "codec initialization failed");
    if (input >= 0 && cli_file_close(input))
        status = failure("input close failed");
    if (staged)
        status = finish(t, status);
    if (t)
        cli_free(t);
    return status;
invalid:
    errsay("gzip: invalid arguments. See gzip --help\n");
    return 2;
}
