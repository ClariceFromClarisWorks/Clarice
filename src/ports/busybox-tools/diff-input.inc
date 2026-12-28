/* BusyBox diff needs seekable byte streams. HFS file metadata cannot
 * substitute for opening and comparing the two data forks. */
#include <Files.h>

extern int cli_resolve_info(const char *, char *, char *, CInfoPBRec *);
unsigned long isqrt(unsigned long long);
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

static FILE *diff_input(const char *path) {
    if (!LONE_DASH(path)) {
        CInfoPBRec info;
        char native[512];
        int err = cli_resolve_info(path, native, NULL, &info);
        if (err)
            bb_error_msg_and_die("%s: cannot open (HFS %d)", path, err);
        if (info.hFileInfo.ioFlAttrib & 16)
            bb_error_msg_and_die("%s: expected a file", path);
        return xfopen(path, "r");
    }

    /* The runtime owns the temporary file even on error or cancellation. */
    const char *name = port_temp_new();
    if (!name)
        bb_simple_error_msg_and_die("cannot create temporary file");
    FILE *fp = xfopen(name, "w+");
    size_t n;
    while ((n = fread(bb_common_bufsiz1, 1, COMMON_BUFSIZE, stdin)) != 0) {
        if (fwrite(bb_common_bufsiz1, 1, n, fp) != n)
            bb_simple_error_msg_and_die("cannot copy stdin");
    }
    die_if_ferror(stdin, "stdin");
    if (fflush(fp) || fseek(fp, 0, SEEK_SET))
        bb_simple_error_msg_and_die("cannot rewind stdin copy");
    return fp;
}
