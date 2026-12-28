/* Adapted 2026-12-23. FreeBSD usr.bin/bintrans (uuencode.c, 7aa01f36)
 * block and wrapping strategy, BusyBox 1.37.0 encoding and sbase
 * uudecode.c (c546c3a5) decoding. See THIRD_PARTY.md and licenses/.
 * The three CLXs share the codecs but keep no resident service state. */
#include <limits.h>
#include <stdbool.h>
#include "../compat.h"
#include "../safe-save.h"
#include "../../help-output.h"
#ifdef __m68k__
#include "../../commands/mac-files.h"
#endif
#include "uuencode.inc"
#include "decode-table.inc"

#define RAW 1
#define ENCODE 2
#define DECODE 3

#if TOOL == RAW
#define COMMAND "base64"
#define USAGE "[-d] [-w N] [-o FILE] [INPUT]\n\n" \
 "Encode bytes as Base64, or decode with -d.\n" \
 "  -d, --decode\tCheck alphabet and padding. Ignore ASCII whitespace.\n" \
 "  -w N, --wrap=N\tWrap after N characters (default 76). Zero disables wrapping.\n" \
 "Example\n  base64 -d -o photo photo.b64\n"
#elif TOOL == ENCODE
#define COMMAND "uuencode"
#define USAGE "[-m] [-o FILE] [INPUT] NAME\n\n" \
 "Write a uuencoded message. NAME is a plain filename for the header.\n" \
 "  -m\tUse a begin-base64 header and ==== trailer.\n" \
 "Example\n  uuencode sample.bin sample.bin > message\n"
#elif TOOL == DECODE
#define COMMAND "uudecode"
#define USAGE "[-p | -o FILE] [INPUT]\n\n" \
 "Decode one message beginning with begin or begin-base64. Checks its trailer. " \
 "Header names and modes never select the output. Paths in headers are rejected.\n" \
 "  -p\tWrite to stdout (default).\n" \
 "Example\n  uudecode -o sample.bin message\n"
#else
#error Select an encoding command
#endif

static const char help[] =
    "Usage: " COMMAND " " USAGE
    "  -o FILE\tCreate a new file on success. Existing names are refused.\n"
    "Omit INPUT or use - for stdin. Output defaults to stdout. A failed command can "
    "leave partial stdout, including when redirected with >. "
    "Only data fork bytes travel. Use MacBinary first to carry both forks.\n"
    "Exit codes are 0 success, 1 data or file error, 2 usage, 130 cancelled.\n";

static FILE *input, *output;
static void fail(int status, const char *message) __attribute__((noreturn));
static void fail(int status, const char *message) {
    fprintf(stderr, COMMAND ": %s\n", message);
    exit(status);
}

static void invalid(void) __attribute__((noreturn));
static void invalid(void) {
    fail(1, "invalid or incomplete input");
}

static void emit_bytes(const void *p, size_t n) {
    if (n && fwrite(p, 1, n, output) != n)
        fail(1, "write failed");
}

/* Never interpret a label as an HFS path, an escaped component or a mode. */
static bool safe_name(const char *name) {
    if (!*name || !strcmp(name, ".") || !strcmp(name, ".."))
        return false;
    size_t n = 0;
    while (*name) {
        unsigned char c = *name++;
        if (c < 32 || c == 127 || c == '/' || c == ':' || c == '%' || c == '\\' || ++n > 255)
            return false;
    }
    return true;
}

static void encode(bool traditional, unsigned long columns, const char *name) {
    /* Whole 24-bit groups except at EOF. Leave space for the traditional
     * line length byte, newline, and the codec's terminating NUL. */
    static unsigned char buf[1023];
    static char encoded[4 * (sizeof(buf) / 3) + 3];
    unsigned long carry = 0;
    size_t n;
    if (name && fprintf(output, "begin%s 600 %s\n", traditional ? "" : "-base64", name) < 0)
        fail(1, "cannot write header");
    while ((n = fread(buf, 1, traditional ? 45 : sizeof(buf), input))) {
        size_t count = 4 * ((n + 2) / 3);
        if (traditional) {
            encoded[0] = ' ' + n;
            bb_uuencode(encoded + 1, buf, n, bb_uuenc_tbl_std);
            encoded[count + 1] = '\n';
            emit_bytes(encoded, count + 2);
        } else {
            bb_uuencode(encoded, buf, n, bb_uuenc_tbl_base64);
            size_t i = 0;
            while (i < count) {
                size_t written = count - i;
                if (columns && written > columns - carry)
                    written = columns - carry;
                emit_bytes(encoded + i, written);
                i += written;
                if (columns && (carry += written) == columns) {
                    emit_bytes("\n", 1);
                    carry = 0;
                }
            }
        }
    }
    if (ferror(input))
        fail(1, "read failed");
    if (carry)
        emit_bytes("\n", 1);
    if (name)
        emit_bytes(traditional ? "`\nend\n" : "====\n", traditional ? 6 : 5);
}

/* sbase's six-bit decoding, with strict final padding and independent
 * trailer handling. A full group is written only after validation. */
typedef struct {
    unsigned char values[4];
    int used;
    bool done;
} Decoder;

static size_t decode_bytes(Decoder *d, const unsigned char *p, size_t n, unsigned char *out) {
    unsigned char *start = out;
    while (n--) {
        unsigned char c = *p++;
        int v = b64dt[c];
        if (v == -2)
            continue;
        if (v < 0 || d->done || (c == '=' && d->used < 2))
            invalid();
        unsigned char *a = d->values;
        a[d->used++] = c == '=' ? 64 : v;
        if (d->used != 4)
            continue;
        if (a[2] == 64 && (a[3] != 64 || (a[1] & 15)))
            invalid();
        if (a[3] == 64 && a[2] != 64 && (a[2] & 3))
            invalid();
        *out++ = (a[0] << 2) | (a[1] >> 4);
        if (a[2] != 64) {
            *out++ = (a[1] << 4) | (a[2] >> 2);
            if (a[3] != 64)
                *out++ = (a[2] << 6) | a[3];
        }
        d->done = a[3] == 64;
        d->used = 0;
    }
    return (size_t)(out - start);
}

static void raw_decode(void) {
    static unsigned char buf[1024], out[768];
    Decoder d = {0};
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, input)))
        emit_bytes(out, decode_bytes(&d, buf, n, out));
    if (d.used)
        invalid();
}

/* Read one envelope record without allocating from an embedded length.
 * Accept LF, CRLF, and classic Mac CR. */
static size_t record(unsigned char *line, size_t size) {
    size_t n = 0;
    int c;
    while ((c = fgetc(input)) != EOF) {
        if (c == '\n')
            break;
        if (c == '\r') {
            c = fgetc(input);
            if (c != EOF && c != '\n' && ungetc(c, input) == EOF)
                fail(1, "read failed");
            break;
        }
        if (!c || n + 1 >= size)
            invalid();
        line[n++] = c;
    }
    if (c == EOF && !n)
        invalid();
    line[n] = 0;
    return n;
}

static size_t traditional_line(unsigned char *line, size_t n, unsigned char *out) {
    if (!n)
        invalid();
    for (size_t i = 0; i < n; i++)
        if (line[i] < ' ' || line[i] > '`')
            invalid();
    size_t len = (line[0] - ' ') & 63;
    if (n != 1 + 4 * ((len + 2) / 3))
        invalid();
    for (size_t i = 1; i < n; i += 4) {
        unsigned char *p = line + i;
        for (int j = 0; j < 4; j++)
            p[j] = (p[j] - ' ') & 63;
        *out++ = (p[0] << 2) | (p[1] >> 4);
        *out++ = (p[1] << 4) | (p[2] >> 2);
        *out++ = (p[2] << 6) | p[3];
    }
    return len;
}

static void envelope(void) {
    static unsigned char line[1025], out[768];
    Decoder d = {0};
    record(line, sizeof line);
    char *s = (char *)line;
    bool base64 = !strncmp(s, "begin-base64 ", 13);
    if (!base64 && strncmp(s, "begin ", 6))
        invalid();
    s += base64 ? 13 : 6;
    int digits = 0;
    while (*s >= '0' && *s <= '7') {
        digits++;
        s++;
    }
    if (digits < 3 || digits > 4 || *s != ' ' || !safe_name(s + 1))
        invalid();
    for (;;) {
        size_t n = record(line, sizeof line);
        if (base64) {
            if (!strcmp((char *)line, "====")) {
                if (d.used)
                    invalid();
                break;
            }
            emit_bytes(out, decode_bytes(&d, line, n, out));
        } else {
            size_t bytes = traditional_line(line, n, out);
            if (!bytes) {
                record(line, sizeof line);
                if (strcmp((char *)line, "end"))
                    invalid();
                break;
            }
            emit_bytes(out, bytes);
        }
    }
    int c;
    while ((c = fgetc(input)) != EOF)
        if (c != '\r' && c != '\n' && c != ' ' && c != '\t')
            invalid();
}

static unsigned long width(const char *s) {
    char *end;
    errno = 0;
    unsigned long n = strtoul(s, &end, 10);
    if (*s < '0' || *s > '9' || *end || errno || n > LONG_MAX)
        fail(2, "invalid wrap width");
    return n;
}

static void new_destination(const char *path) {
    const char *p = path;
    while (*p) {
        if ((p == path || p[-1] == '/') && p[0] == '.' && p[1] == '.' && (!p[2] || p[2] == '/'))
            fail(2, "parent path in output");
        if (*p == '%' || *p == ':')
            fail(2, "use a plain output path");
        p++;
    }
#ifdef __m68k__
    char native[PATH_CAP], canonical[PATH_CAP];
    CInfoPBRec pb;
    if (checked(path, native, canonical, 0) || info(native, &pb) != fnfErr)
        fail(1, "output must be a new regular file");
#endif
}

int upstream_main(int argc, char **argv) {
    bool decode = TOOL == DECODE, modern = TOOL == RAW, options = true, wrap = false;
    const char *path = NULL, *label = NULL, *dest = NULL;
    unsigned long columns = 76;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (options && *a == '-' && a[1]) {
            if (!strcmp(a, "--help") && argc == 2)
                return help_output(1, help);
            if (!strcmp(a, "--version") && argc == 2)
                return help_output(1, COMMAND " (Clarice)\n");
            if (!strcmp(a, "--"))
                options = false;
            else if (TOOL == RAW && (!strcmp(a, "-d") || !strcmp(a, "--decode")))
                decode = true;
            else if (TOOL == RAW &&
                     (!strncmp(a, "-w", 2) || !strcmp(a, "--wrap") || !strncmp(a, "--wrap=", 7))) {
                if (!strncmp(a, "--wrap=", 7))
                    a += 7;
                else if (a[1] == 'w' && a[2])
                    a += 2;
                else if (++i < argc)
                    a = argv[i];
                else
                    fail(2, "expected wrap width");
                columns = width(a);
                wrap = true;
            } else if (TOOL == ENCODE && !strcmp(a, "-m"))
                modern = true;
            else if (TOOL == DECODE && !strcmp(a, "-p") && !dest)
                dest = "-";
            else if (!strcmp(a, "-o") && !dest && ++i < argc)
                dest = argv[i];
            else
                fail(2, "invalid option (see --help)");
        } else if (!path)
            path = a;
        else if (TOOL == ENCODE && !label)
            label = a;
        else
            fail(2, "too many operands");
    }
    if (TOOL == ENCODE && !label) {
        label = path;
        path = NULL;
    }
    if (TOOL == ENCODE && (!label || !safe_name(label)))
        fail(2, "supply a plain header name");
    if (decode && wrap)
        fail(2, "wrap applies to encoding only");
    input = !path || !strcmp(path, "-") ? stdin : fopen(path, "r");
    if (!input)
        fail(1, "cannot open input");
    output = stdout;
    void *token = NULL;
    if (dest && strcmp(dest, "-")) {
        char stage[264];
        new_destination(dest);
        token = cli_replace_begin(dest, stage, sizeof stage);
        if (!token)
            fail(errno == EINTR ? 130 : 1, "cannot stage output");
        output = fopen(stage, "w");
        if (!output)
            fail(1, "cannot open output");
    }
    if (!decode)
        encode(!modern, columns, label);
    else if (TOOL == RAW)
        raw_decode();
    else
        envelope();
    if (ferror(input) || (input != stdin && fclose(input)))
        fail(1, "input failed");
    if (ferror(output) || fflush(output))
        fail(1, "output failed");
    if (token && (fclose(output) || cli_replace_commit(token)))
        fail(errno == EINTR ? 130 : 1, "cannot commit output");
    return 0;
}
