/* Streaming byte inspection and native pager; no retained input-sized buffers. */
#include "mac-files.h"
#include "../help-output.h"
extern long cli_read(int, void *, unsigned long);
extern int cli_isatty(int), open_path(const char *, short, short *);
extern int app_pager_begin(void), app_pager_end(int);
static int index_arg, argc_in;
static char **argv_in;
static short ref = -1;
static int opened, read_failed;

static int close_input(void) {
    int close_error = opened && ref >= 0 ? cli_native_close(ref) : 0;
    opened = 0;
    ref = -1;
    return close_error;
}

static void report_input_close(int close_error) {
    if (close_error && !read_failed && !output_error) {
        error("close input", close_error);
        read_failed = 1;
    }
}

static long read_input(void *out, unsigned long size) {
    for (;;) {
        if (!opened) {
            if (index_arg >= argc_in)
                return 0;
            const char *name = argv_in[index_arg++];
            int e = 0;
            if (!strcmp(name, "-"))
                ref = -1;
            else
                e = open_path(name, fsRdPerm, &ref);
            if (e) {
                error(name, e);
                read_failed = 1;
                continue;
            }
            opened = 1;
        }
        long n = size;
        int e = 0;
        if (ref < 0) {
            n = cli_read(0, out, size);
            if (n < 0)
                e = ioErr;
        } else
            e = cli_native_read(ref, out, &n);
        if (e && e != eofErr) {
            error("read", e);
            read_failed = 1;
            n = 0;
        }
        if (n > 0)
            return n;
        report_input_close(close_input());
    }
}

static int number(const char *s, unsigned long *out) {
    char *end;
    if (!*s || *s == '-')
        return 0;
    *out = strtoul(s, &end, 0);
    return !*end;
}

static void address(unsigned long n, char mode) {
    char b[32];
    if (mode == 'n')
        return;
    snprintf(b, sizeof b, mode == 'x' ? "%07lx" : mode == 'd' ? "%07lu" : "%07lo", n);
    say(b);
}

static void od_line(unsigned char *buf, int n, unsigned long at, char addr, char type, int width) {
    /* The widest row has 16 signed bytes, each with a space and four
       columns. Keep the address separate and send the fields in one write. */
    char row[16 * 5 + 1], *p = row;
    address(at, addr);
    for (int i = 0; i < n; i += width) {
        unsigned v = buf[i];
        if (width == 2)
            v = (v << 8) | (i + 1 < n ? buf[i + 1] : 0);
        *p++ = ' ';
        if (type == 'd' || type == 'u') {
            if (type == 'd') {
                int signed_v = width == 1 ? (signed char)v : (short)v;
                snprintf(p, sizeof row - (p - row), width == 1 ? "%4d" : "%6d", signed_v);
            } else
                snprintf(p, sizeof row - (p - row), width == 1 ? "%3u" : "%5u", v);
            p += (width == 1 ? 3 : 5) + (type == 'd');
            continue;
        }
        if (type == 'c') {
            const char *escape = v == 0     ? "\\0"
                                 : v == '\n' ? "\\n"
                                 : v == '\r' ? "\\r"
                                 : v == '\t' ? "\\t"
                                 : v == '\b' ? "\\b"
                                 : v == '\f' ? "\\f"
                                             : NULL;
            if (escape || (v >= 32 && v < 127)) {
                *p++ = ' ';
                *p++ = escape ? escape[0] : ' ';
                *p++ = escape ? escape[1] : (char)v;
                continue;
            }
        }
        /* Nonprinting characters use the same three octal digits as -b. */
        int shift = type == 'x' ? 4 : 3;
        char *first = p;
        p += width * (type == 'x' ? 2 : 3);
        for (char *q = p; q != first; v >>= shift)
            *--q = "0123456789abcdef"[v & ((1U << shift) - 1)];
    }
    *p++ = '\n';
    emit(row, p - row);
}

static int usage(const char *name, int fd) {
    const char *text;
    if (same_name(name, "more"))
        text = "Usage: more [--] [file ...]\n"
               "\n"
               "Page through text locally. Read stdin with - or no file. Remote sessions "
               "and redirected output stream without paging.\n"
               "\n"
               "Local keys: Space for a screen, Return for a line, Q to finish and Ctrl+C to "
               "interrupt.\n"
               "No search or backward file navigation.\n"
               "\n"
               "Example:\n"
               "  ls --help | more\n";
    else
        text = "Usage: od [-v] [-b | -c | -x | -t TYPE] [-A d|o|x|n] [-j BYTES] [-N BYTES] "
               "[--] [file ...]\n"
               "\n"
               "Dump data-fork bytes. Default: octal 16-bit words in 68000 big-endian order. "
               "Read stdin with - or no file. Multiple files form one stream.\n"
               "Give options separately. The last format wins.\n"
               "\n"
               "Options:\n"
               "  -A MODE\tAddress radix: decimal, octal, hex or none.\n"
               "  -t TYPE\tUse o1, o2, x1, x2, u1, u2, d1, d2 or c.\n"
               "  -j BYTES\tSkip input bytes.\n"
               "  -N BYTES\tLimit input bytes.\n"
               "  -b, -c, -x\tOctal bytes, characters or hex words.\n"
               "  -v\tAccepted; all rows are shown.\n"
               "No floating-point or 32/64-bit formats.\n"
               "\n"
               "Example:\n"
               "  od -t x1 -N 16 sample\n";
    int rc = help_output(fd, text);
    if (rc)
        return rc;
    return help_output(fd, "\nExit status: 0 success, 1 file error, 2 usage, 130 interrupted.\n");
}

int clarice_main(int argc, char **av) {
    const char *name = strrchr(av[0], '/');
    name = name ? name + 1 : av[0];
    int pager = same_name(name, "more"), i = 1;
    unsigned long skip = 0, limit = ~0UL;
    char addr = 'o', type = 'o';
    int width = 2;
    if (argc == 2 && !strcmp(av[1], "--help"))
        return usage(name, 1);
    for (; i < argc && av[i][0] == '-' && av[i][1]; i++) {
        const char *s = av[i];
        if (!strcmp(s, "--")) {
            i++;
            break;
        }
        if (pager) {
            usage(name, 2);
            return 2;
        }
        if (!strcmp(s, "-v"))
            continue;
        if (!strcmp(s, "-b")) {
            type = 'o';
            width = 1;
            continue;
        }
        if (!strcmp(s, "-c")) {
            type = 'c';
            width = 1;
            continue;
        }
        if (!strcmp(s, "-x")) {
            type = 'x';
            width = 2;
            continue;
        }
        if (i + 1 >= argc) {
            usage(name, 2);
            return 2;
        }
        const char *value = av[++i];
        if (!strcmp(s, "-A")) {
            if (strlen(value) != 1 || !strchr("doxn", *value)) {
                usage(name, 2);
                return 2;
            }
            addr = *value;
        } else if (!strcmp(s, "-j")) {
            if (!number(value, &skip)) {
                usage(name, 2);
                return 2;
            }
        } else if (!strcmp(s, "-N")) {
            if (!number(value, &limit)) {
                usage(name, 2);
                return 2;
            }
        } else if (!strcmp(s, "-t")) {
            if (!strcmp(value, "c")) {
                type = 'c';
                width = 1;
            } else if (strlen(value) == 2 && strchr("oxud", value[0]) && strchr("12", value[1])) {
                type = value[0];
                width = value[1] - '0';
            } else {
                usage(name, 2);
                return 2;
            }
        } else {
            usage(name, 2);
            return 2;
        }
    }
    char *standard[] = {"-"};
    argv_in = i == argc ? standard : av + i;
    argc_in = i == argc ? 1 : argc - i;
    index_arg = read_failed = 0;
    int status = 0;
    if (pager) {
        int paging_enabled = cli_isatty(1);
        int saved = paging_enabled ? app_pager_begin() : 0;
        unsigned char buf[256];
        long n;
        while ((n = read_input(buf, sizeof buf)) > 0) {
            if (!paging_enabled) {
                emit((char *)buf, n);
                if (output_error)
                    status = 1;
            } else {
                for (long j = 0; j < n; j++) {
                    emit((char *)buf + j, 1);
                    if (app_page()) {
                        status = 130;
                        break;
                    }
                    if (output_error) {
                        status = 1;
                        break;
                    }
                }
            }
            if (status || app_yield()) {
                if (!status)
                    status = 130;
                break;
            }
        }
        if (paging_enabled && app_pager_end(saved) && status == 130)
            status = 0; /* Normal pager quit. Still report a subsequent close failure. */
    } else {
        unsigned char buf[256], row[16];
        unsigned long at = 0, left = skip;
        while (left) {
            long n = read_input(buf, left < sizeof buf ? left : sizeof buf);
            if (n <= 0)
                break;
            left -= n;
            at += n;
            if (app_yield()) {
                status = 130;
                break;
            }
        }
        if (!status && left) {
            errsay("od: skip exceeds input\n");
            status = 1;
        }
        int used = 0;
        while (!status && limit) {
            unsigned long want = limit < sizeof buf ? limit : sizeof buf;
            long n = read_input(buf, want);
            if (n <= 0)
                break;
            for (long j = 0; j < n; j++) {
                row[used++] = buf[j];
                if (used == 16) {
                    od_line(row, used, at, addr, type, width);
                    at += used;
                    used = 0;
                }
            }
            limit -= n;
            if (output_error) {
                status = 1;
                break;
            }
            if (app_yield()) {
                status = 130;
                break;
            }
        }
        if (!status) {
            if (used) {
                od_line(row, used, at, addr, type, width);
                at += used;
            }
            if (addr != 'n') {
                address(at, addr);
                say("\n");
            }
        }
    }
    int close_error = close_input();
    if (!status)
        report_input_close(close_error);
    return status ? status : read_failed || output_error ? 1 : 0;
}
