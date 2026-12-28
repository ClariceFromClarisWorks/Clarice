/* Small HTTP/1.0 downloader for the trusted development LAN. Not GNU wget.
 * No shell-resident networking. Native HFS services are shared with file tools.
 */
#include "mac-files.h"
#include "network/native.h"
#include <strings.h>
#include "http-filename.h"
extern int cli_isatty(int);
#define progress_clock cli_ticks
#define progress_tty() (cli_isatty(1) && cli_isatty(2))
#define progress_row app_progress
#define progress_columns app_columns
#define PROGRESS_ETA 1
#include "progress.h"
#include "../help-output.h"
#include "../display-size.h"
static NetConn net;
enum { RECEIVE_BYTES = 2048 };
#ifdef CLARICE_WGET_REDIRECTS
/* Keep empty transfer space off disk. One buffer serves all hops. */
static unsigned char *buffer;
#else
static unsigned char buffer[RECEIVE_BYTES];
#endif
static unsigned used, available;
static unsigned long last_data;
static int cancelled, input_error;
static unsigned long download_limit;
static const char *input_failure;
static int poll_input(void) {
    /* Buffered headers need bounded event checks, not one yield per byte.
    Refills always check; body processing remains bounded by the 2 KiB buffer. */
    if ((used == available || !(used & 255)) && app_yield()) {
        cancelled = 1;
        return -1;
    }
    if (used < available)
        return 1;
    long n = NetAvailable(&net);
    if (n < 0) {
        input_error = n;
        input_failure = "connection closed before response completed";
        return -1;
    }
    if (!n) {
        if (cli_ticks() - last_data > 1800UL) {
            input_failure = "response timed out after 30 seconds without data";
            return -1;
        }
        if (cli_pause_ticks(1)) {
            cancelled = 1;
            return -1;
        }
        return 0;
    }
    if (n > (long)RECEIVE_BYTES)
        n = RECEIVE_BYTES;
    n = NetRecv(&net, buffer, (unsigned short)n, 1);
    if (n <= 0) {
        if (n < 0)
            input_error = n;
        input_failure = "network receive failed";
        return -1;
    }
    used = 0;
    available = (unsigned)n;
    last_data = cli_ticks();
    return 1;
}
#include "http-response.inc"
static int number(const char *s, unsigned long *out) {
    unsigned long n = 0;
    int digits = 0;
    while (*s == ' ' || *s == '\t')
        s++;
    while (*s >= '0' && *s <= '9') {
        if (n > 214748364UL || (n == 214748364UL && *s > '7'))
            return 0;
        n = n * 10 + *s++ - '0';
        digits = 1;
    }
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s || !digits)
        return 0;
    *out = n;
    return 1;
}

/* Share the authority rules between the initial request and HTTP redirects. */
static int authority(const char *start, size_t n, char *host, unsigned short *port) {
    if (!n || n >= 260)
        return 0;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)start[i] <= 32 || (unsigned char)start[i] >= 127)
            return 0;
    memcpy(host, start, n);
    host[n] = 0;
    if (strpbrk(host, "?#@\\"))
        return 0;
    *port = 80;
    char *colon = strchr(host, ':');
    if (colon) {
        unsigned long p;
        *colon++ = 0;
        if (!number(colon, &p) || !p || p > 65535)
            return 0;
        *port = (unsigned short)p;
    }
    return *host != 0;
}

#ifdef CLARICE_WGET_REDIRECTS
/* Resolve in the two existing request and display buffers. Only literal
 * dot segments navigate. Preserve encoded names, repeated slashes and query. */
static int redirect(char *ref, const char *current, char *path, char *host, unsigned short *port) {
    ref[strcspn(ref, "#")] = 0;
    if (!*ref || strchr(ref, '\\'))
        return 0;
    for (const unsigned char *p = (unsigned char *)ref; *p; p++)
        if (*p <= 32 || *p >= 127)
            return 0;
    size_t keep = 0;
    if (!strncasecmp(ref, "http://", 7) || !strncmp(ref, "//", 2)) {
        ref += *ref == '/' ? 2 : 7;
        size_t n = strcspn(ref, "/?");
        if (!authority(ref, n, host, port))
            return 0;
        ref += n;
        if (*ref != '/')
            keep = 1;
    } else if (*ref != '/') {
        if (ref[strcspn(ref, ":/?")] == ':')
            return 0;
        keep = strcspn(current, "?");
        if (*ref != '?')
            while (keep && current[keep - 1] != '/')
                keep--;
    }
    if (keep + strlen(ref) > 512)
        return 0;
    if (path != current)
        memcpy(path, current, keep);
    strcpy(path + keep, ref);
    char *in = path, *out = path;
    while (*in == '/') {
        char *segment = ++in;
        in += strcspn(in, "/?");
        size_t n = (size_t)(in - segment);
        if ((n == 1 && *segment == '.') || (n == 2 && !memcmp(segment, "..", 2))) {
            if (n == 2)
                while (out > path && *--out != '/')
                    ;
            if (*in != '/')
                *out++ = '/';
        } else {
            *out++ = '/';
            memmove(out, segment, n);
            out += n;
        }
    }
    memmove(out, in, strlen(in) + 1);
    return 1;
}
#endif

static int download_destination(const char *output, char *native, char *canonical,
                                const char **why) {
    CInfoPBRec pb;
    *why = "destination resolution";
    int e = checked(output, native, canonical, 0);
    if (e)
        return e;
    if (strlen(native) > 255)
        return bdNamErr;
    e = info(native, &pb);
    if (!e) {
        *why = "destination exists (not overwritten)";
        return dupFNErr;
    }
    return e == fnfErr ? 0 : e;
}

int clarice_main(int argc, char **argv) {
    /* Also callable sequentially by the updater within one command invocation. */
    memset(&net, 0, sizeof net);
    used = available = cancelled = input_error = 0;
    last_data = 0;
    input_failure = 0;
    progress_enabled = 0;
    const char *url = 0, *output = 0;
    char automatic[96], filename[32];
    int disposition = 0;
    char host[260], request[1024], header[1024];
    char http_status[128];
    char native[PATH_CAP], canonical[PATH_CAP], stage[PATH_CAP];
    unsigned short port = 80;
    unsigned long size = 0, written = 0;
    short file = -1;
    int owned = 0, e = 0, result = 1, have_length = 0, chunked = 0;
    const char *why = "invalid arguments";
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: wget [OPTIONS] http://HOST[:PORT]/PATH\n"
               "\n"
               "Download to a new file. A trailing slash selects index.html.\n"
               "Use MacBinary to transfer a complete Macintosh file.\n"
               "\n"
               "Options:\n"
               "  -O NEW_FILE\tChoose a name instead of the URL filename.\n"
               "  --content-disposition\tPrefer a safe server name unless -O is set.\n"
               "\n"
               "Automatic names must be 1 to 31 ASCII bytes. Unsafe server names fall back to the "
               "original URL. Follow up to five HTTP redirects.\n"
               "Requires Content-Length or chunked data and headers up to 8 KiB.\n"
               "No HTTPS, authentication or resume. Idle timeout 30 seconds.\n"
               "Ctrl+C cancels after pending DNS work. If cleanup fails, the temporary path is "
               "printed.\n"
               "\n"
               "Example:\n"
               "  wget -O /tmp/notes http://server/notes.txt\n");
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-O") && i + 1 < argc && !output)
            output = argv[++i];
        else if (!strcmp(argv[i], "--content-disposition"))
            disposition = 1;
        else if (!url && argv[i][0] != '-')
            url = argv[i];
        else
            goto done;
    }
    if (!url || strncmp(url, "http://", 7))
        goto done;
    const char *path = strchr(url + 7, '/');
    if (path && strlen(path) > 512)
        goto done;
    size_t hn = path ? (size_t)(path - url - 7) : strlen(url + 7);
    if (!authority(url + 7, hn, host, &port))
        goto done;
    if (!path)
        path = "/";
    for (const char *p = path; *p; p++)
        if ((unsigned char)*p <= 32 || (unsigned char)*p >= 127 || *p == '#')
            goto done;
    unsigned long ip;
    int server_name = disposition && !output;
    if (!output && !server_name) {
        why = "cannot infer a safe HFS filename; use -O NEW_FILE";
        if (!download_url_name(path, filename) ||
            encode_name(filename, automatic, sizeof automatic))
            goto done;
        output = automatic;
    }
    if (output && (e = download_destination(output, native, canonical, &why)))
        goto done;
    char *location = NULL;
#ifdef CLARICE_WGET_REDIRECTS
    const char *initial = path;
    unsigned hops = 0;
    if (!download_limit)
        location = request;
    buffer = cli_alloc(RECEIVE_BYTES);
    if (!buffer) {
        why = "insufficient memory for download";
        goto done;
    }
#endif
    for (;;) {
        why = "system hostname resolution";
        e = NetResolve(host, &ip, app_yield, 1800);
        if (e) {
            if (e == userCanceledErr)
                cancelled = 1;
            goto done;
        }
        why = "MacTCP connect";
        e = NetConnect(&net, ip, port);
        if (e)
            goto done;
        if (app_yield()) {
            cancelled = 1;
            goto done;
        }
        snprintf(
            request, sizeof request,
            "GET %.512s HTTP/1.0\r\nHost: %s:%u\r\nConnection: close\r\nAccept-Encoding: identity\r\n\r\n",
            path, host, port);
        why = "HTTP request";
        e = NetSend(&net, request, strlen(request));
        if (e)
            goto done;
        last_data = cli_ticks();
        why = "invalid, incomplete or timed-out HTTP headers";
        int response = response_headers(&size, &chunked, http_status, sizeof http_status, &why,
                                        server_name ? filename : 0, location);
        if (!response)
            goto done;
        if (response == 1)
            break;
#ifdef CLARICE_WGET_REDIRECTS
        why = "too many redirects";
        if (++hops > 5)
            goto done;
        why = "invalid redirect (HTTP only)";
        if (!redirect(location, path, header, host, &port))
            goto done;
        path = header;
        why = "closing redirect connection";
        e = NetClose(&net);
        if (e)
            goto done;
        used = available = 0;
#else
        goto done;
#endif
    }
#ifdef CLARICE_WGET_REDIRECTS
    path = initial;
#endif
    have_length = !chunked;
    if (download_limit && size > download_limit) {
        why = "response exceeds requested download limit";
        goto done;
    }
    if (server_name) {
        why = "cannot infer a safe HFS filename; use -O NEW_FILE";
        if ((!*filename && !download_url_name(path, filename)) ||
            encode_name(filename, automatic, sizeof automatic))
            goto done;
        output = automatic;
        if ((e = download_destination(output, native, canonical, &why)))
            goto done;
    }
    strcpy(stage, native);
    char *leaf = strrchr(stage, ':');
    if (!leaf) {
        why = "invalid native destination";
        goto done;
    }
    if ((size_t)(leaf - stage) + 1 + 17 > 255) {
        why = "temporary filename exceeds HFS path limit";
        e = bdNamErr;
        goto done;
    }
    why = "create temporary file";
    for (unsigned i = 0; i < 16; i++) {
        snprintf(leaf + 1, 32, ".wget-%08lx-%x", cli_ticks(), i);
        e = cli_native_create(stage, 'BINA', 'CLRC');
        if (e != dupFNErr)
            break;
    }
    if (e)
        goto done;
    owned = 1;
    e = cli_native_open(stage, 0, 1, &file);
    if (e)
        goto done;
    why = "incomplete download";
    progress_begin();
    struct phr_chunked_decoder decoder;
    memset(&decoder, 0, sizeof decoder);
    decoder.consume_trailer = 1;
    int complete = have_length && !size;
    while (!complete) {
        int ready = poll_input();
        if (ready < 0)
            goto done;
        if (!ready) {
            /* An empty receive must also retire a stale estimate; no extra read. */
            progress_update(written, size, have_length, 0);
            continue;
        }
        unsigned start = used;
        size_t decoded = available - used;
        if (chunked) {
            ssize_t remaining = phr_decode_chunked(&decoder, (char *)buffer + used, &decoded);
            used = available;
            if (remaining == -1) {
                why = "malformed chunked HTTP body";
                goto done;
            }
            if (remaining >= 0) {
                if (remaining) {
                    why = "unexpected data after chunked HTTP body";
                    goto done;
                }
                complete = 1;
            }
        } else {
            if (decoded > size - written)
                decoded = size - written;
            used += (unsigned)decoded;
            complete = decoded == size - written;
        }
        if (decoded > 2147483647UL - written ||
            (download_limit && (written > download_limit || decoded > download_limit - written))) {
            why = "response exceeds requested download limit or HFS capacity";
            goto done;
        }
        if (decoded) {
            long n = (long)decoded;
            e = cli_native_write(file, buffer + start, &n);
            if (e || n != (long)decoded) {
                if (!e)
                    e = ioErr;
                why = "writing download";
                goto done;
            }
            written += decoded;
            progress_update(written, size, have_length, 0);
        }
    }
    progress_settling(written, size, have_length);
    if (app_yield()) {
        cancelled = 1;
        goto done;
    }
    why = "closing download";
    e = cli_native_close(file);
    file = -1;
    if (e)
        goto done;
    why = "committing download";
    e = cli_native_rename(stage, native);
    if (e)
        goto done;
    owned = 0;
    progress_update(written, chunked ? written : size, 1, 1);
    progress_enabled = 0;
    char amount[32];
    display_size(amount, written);
    snprintf(header, sizeof header, "Downloaded %s to %s\n", amount, output);
    say(header);
    result = 0;
done:
    if (progress_enabled) {
        progress_update(written, size, have_length, -1);
        progress_enabled = 0;
    }
    if (input_failure && !cancelled)
        why = input_failure;
    if (input_error && !e)
        e = input_error;
    if (file >= 0) {
        int close_error = cli_native_close(file);
        if (close_error && !e)
            e = close_error;
    }
    int net_error = NetClose(&net);
    if (e == userCanceledErr || net_error == userCanceledErr)
        cancelled = 1;
    if (net_error) {
        snprintf(header, sizeof header,
                 "wget: MacTCP cleanup reported error %d (resources released)\n", net_error);
        errsay(header);
        if (!result) {
            result = 1;
            why = "download saved but network cleanup failed";
        }
    }
    if (owned) {
        int remove_error = cli_native_delete(stage);
        if (remove_error) {
            errsay("wget: cleanup failed; incomplete file retained at native:");
            errsay(stage);
            errsay("\n");
        }
    }
#ifdef CLARICE_WGET_REDIRECTS
    if (buffer) {
        cli_free(buffer);
        buffer = NULL;
    }
#endif
    if (result) {
        if (cancelled) {
            errsay("wget: cancelled\n");
            return 130;
        }
        errsay("wget: ");
        errsay(why);
        if (e) {
            snprintf(header, sizeof header, " (Mac error %d)", e);
            errsay(header);
        }
        errsay("\n");
    }
    return result;
}

/* Shared bounded downloader for the external updater, not a shell service. */
int wget_fetch(const char *url, const char *path, unsigned long maximum) {
    char *av[] = {"wget", "-O", (char *)path, (char *)url};
    download_limit = maximum;
    int result = clarice_main(4, av);
    download_limit = 0;
    return result;
}
