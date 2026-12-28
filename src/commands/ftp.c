/* Clarice's small passive FTP client. Independent implementation of RFC 959/2428.
 * Uses the existing native transport and HFS services; no socket emulation. */
#include "mac-files.h"
#include "network/native.h"
extern long cli_read(int, void *, unsigned long);
extern int cli_isatty(int), cli_read_password(char *, unsigned);
#define progress_clock cli_ticks
#define progress_tty() (cli_isatty(1) && cli_isatty(2))
#define progress_row app_progress
#define progress_columns app_columns
#define PROGRESS_ETA 1
#include "progress.h"
#include "../help-output.h"
static NetConn control, data;
/* Uninitialized transfer storage need not be read from the CLX image. */
static struct {
    unsigned char cb[512], buffer[2048];
    char reply_text[1024];
} *io;

static unsigned at, have;
static unsigned long activity;
static int cancelled, mac_error;
static const char *failure;

static int poll(void) {
    if (app_yield()) {
        cancelled = 1;
        failure = "cancelled";
        return 0;
    }
    return 1;
}
/* Only empty native reads sleep; buffered reply parsing checks every 256 bytes. */
static int idle(void) {
    if (cli_pause_ticks(1)) {
        cancelled = 1;
        failure = "cancelled";
        return 0;
    }
    return 1;
}

static int clean(const char *s) {
    for (; *s; s++)
        if ((unsigned char)*s < 32 || (unsigned char)*s == 127)
            return 0;
    return 1;
}

static int decimal(const char *s, unsigned long *n) {
    unsigned long v = 0;
    if (!*s)
        return 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || v > 214748364UL || (v == 214748364UL && *s > '7'))
            return 0;
        v = v * 10 + *s - '0';
    }
    *n = v;
    return 1;
}

static int line(void) {
    unsigned n = 0;
    int cr = 0;
    for (;;) {
        if ((at == have || !(at & 255)) && !poll())
            return 0;
        if (at == have) {
            long k = NetAvailable(&control);
            if (k < 0) {
                mac_error = k;
                failure =
                    k == connectionClosing ? "control connection closed" : "control status failed";
                return 0;
            }
            if (!k) {
                if (cli_ticks() - activity > 1800UL) {
                    failure = "control response timeout";
                    return 0;
                }
                if (!idle())
                    return 0;
                continue;
            }
            if (k > (long)sizeof io->cb)
                k = sizeof io->cb;
            k = NetRecv(&control, io->cb, (unsigned short)k, 1);
            if (k <= 0) {
                if (k < 0)
                    mac_error = k;
                failure = "control receive failed";
                return 0;
            }
            at = 0;
            have = k;
            activity = cli_ticks();
        }
        unsigned char c = io->cb[at++];
        if (c == '\n' && cr) {
            io->reply_text[n] = 0;
            return 1;
        }
        if (cr || (!c) || (c < 32 && c != '\r' && c != '\t') || c == 127 ||
            n + 1 >= sizeof io->reply_text) {
            failure = "invalid or oversized FTP reply";
            return 0;
        }
        if (c == '\r')
            cr = 1;
        else
            io->reply_text[n++] = c;
    }
}

static int reply(void) {
    int first = 0;
    unsigned lines = 0;
    unsigned long began = cli_ticks();
    for (;;) {
        if (++lines > 256 || cli_ticks() - began > 1800UL) {
            failure = "FTP reply limit exceeded";
            return -1;
        }
        if (!line())
            return -1;
        size_t n = strlen(io->reply_text);
        int code = 0;
        if (n >= 4 && io->reply_text[0] >= '1' && io->reply_text[0] <= '5' &&
            io->reply_text[1] >= '0' && io->reply_text[1] <= '9' && io->reply_text[2] >= '0' &&
            io->reply_text[2] <= '9')
            code = (io->reply_text[0] - '0') * 100 + (io->reply_text[1] - '0') * 10 +
                   io->reply_text[2] - '0';
        if (!first) {
            if (!code || (io->reply_text[3] != ' ' && io->reply_text[3] != '-')) {
                failure = "malformed FTP reply";
                return -1;
            }
            if (io->reply_text[3] == ' ')
                return code;
            first = code;
        } else if (code == first && io->reply_text[3] == ' ')
            return code;
    }
}

static int command(const char *verb, const char *arg) {
    char out[1024];
    size_t v = strlen(verb), a = arg ? strlen(arg) : 0;
    if (!poll())
        return -1;
    if ((arg && !clean(arg)) || v + a + 4 > sizeof out) {
        failure = "invalid or oversized FTP argument";
        return -1;
    }
    /* Lengths are already checked. Clear the entire sent line, including PASS. */
    memcpy(out, verb, v);
    if (arg) {
        out[v++] = ' ';
        memcpy(out + v, arg, a);
        v += a;
    }
    out[v++] = '\r';
    out[v++] = '\n';
    mac_error = NetSend(&control, out, v);
    memset(out, 0, v);
    if (mac_error) {
        failure = "sending FTP command";
        return -1;
    }
    activity = cli_ticks();
    return reply();
}

static int expected(int got, int code) {
    if (got == code)
        return 1;
    if (got >= 0)
        failure = io->reply_text;
    return 0;
}

static int passive(unsigned long ip) {
    int c = command("EPSV", 0);
    unsigned long port = 0;
    char *p, *end;
    if (c == 229) {
        p = strchr(io->reply_text, '(');
        if (!p || strlen(p) < 7 || p[2] != p[1] || p[3] != p[1])
            goto bad;
        char delim = p[1];
        p += 4;
        end = strchr(p, delim);
        if (!end || end[1] != ')')
            goto bad;
        *end = 0;
        if (!decimal(p, &port))
            goto bad;
    } else if (c == 500 || c == 501 || c == 502 || c == 504 || c == 522) {
        if (!expected(command("PASV", 0), 227))
            return 0;
        p = strchr(io->reply_text, '(');
        if (!p)
            goto bad;
        p++;
        unsigned vals[6];
        for (int i = 0; i < 6; i++) {
            unsigned v = 0, n = 0;
            while (*p >= '0' && *p <= '9') {
                if (++n > 3)
                    goto bad;
                v = v * 10 + *p++ - '0';
            }
            if (!n || v > 255 || *p != (i == 5 ? ')' : ','))
                goto bad;
            vals[i] = v;
            p++;
        }
        port = vals[4] * 256 + vals[5];
    } else {
        if (c >= 0)
            failure = io->reply_text;
        return 0;
    }
    if (!port || port > 65535)
        goto bad;
    /* Always use the control peer, never a server-supplied third-party address. */
    mac_error = NetConnect(&data, ip, (unsigned short)port);
    if (mac_error) {
        failure = "opening passive data connection";
        return 0;
    }
    return poll();
bad:
    failure = "invalid passive endpoint";
    return 0;
}

static int login(const char *host, unsigned short port, const char *user, char *password,
                 unsigned long *ip) {
    failure = "system hostname resolution";
    mac_error = NetResolve(host, ip, app_yield, 1800);
    if (mac_error) {
        if (mac_error == userCanceledErr)
            cancelled = 1;
        return 0;
    }
    failure = "control connection";
    mac_error = NetConnect(&control, *ip, port);
    if (mac_error)
        return 0;
    activity = cli_ticks();
    int c = reply();
    if (c == 120)
        c = reply();
    if (!expected(c, 220))
        return 0;
    c = command("USER", user);
    if (c == 331)
        c = command("PASS", password);
    memset(password, 0, 512);
    if (!expected(c, 230) || !expected(command("TYPE", "I"), 200))
        return 0;
    return 1;
}

enum Request { FAILED, FINISHED, DOWNLOAD, UPLOAD, LISTING, UPLOAD_LEAF };

struct Session {
    char line[1024];
    char directory[PATH_CAP];
};

/* Keep local FTP navigation private to the session. Absolute and native paths
 * retain the shell's normal meaning even after lcd. */
static const char *local_path(const char *directory, const char *path, char *joined) {
    if (!directory[0] || path[0] == '/' || !strncmp(path, "native:", 7))
        return path;
    return join_path(directory, path, joined) ? NULL : joined;
}

static int local_directory(struct Session *session, const char *path) {
    char joined[PATH_CAP], native[PATH_CAP], canonical[PATH_CAP];
    CInfoPBRec pb;
    path = local_path(session->directory, path, joined);
    if (!path || resolve_ex(path, native, canonical, 1) || info(native, &pb) || !isdir(&pb))
        return 0;
    strcpy(session->directory, canonical);
    say(canonical);
    say("\n");
    return 1;
}

/* A derived name must mean the same literal leaf on both systems. Explicit
 * paths still use the full Clarice path grammar, including percent escapes. */
static const char *transfer_leaf(const char *path) {
    const char *leaf = strrchr(path, '/');
    leaf = leaf ? leaf + 1 : path;
    size_t n = strlen(leaf);
    if (!n || n > 31 || !strcmp(leaf, ".") || !strcmp(leaf, "..") || leaf[0] == ' ' ||
        leaf[n - 1] == ' ' || strpbrk(leaf, ":%\\*?[]"))
        return NULL;
    return leaf;
}

/* SIZE can detect an existing file, but 550 does not guarantee that STOR
 * will create a new file. Require a deliberate choice for inferred uploads. */
static int confirm_upload(const char *remote) {
    if (!cli_isatty(0) || !cli_isatty(2)) {
        failure = "specify the remote name for a scripted upload";
        return -1;
    }
    int code = command("SIZE", remote);
    if (code < 0 || code == 421)
        return -1;
    if (code != 550) {
        errsay(code == 213 ? "ftp: remote file exists. Use an explicit destination.\n"
                           : "ftp: cannot check remote name. Specify the destination.\n");
        return 0;
    }
    errsay("Upload as ");
    errsay(remote);
    errsay("? Server may overwrite [y/N] ");
    if (output_error)
        return -1;
    char answer[1024];
    long n = cli_read(0, answer, sizeof answer);
    if (n < 0) {
        poll();
        failure = "reading upload confirmation";
        return -1;
    }
    if (n == 2 && (answer[0] == 'y' || answer[0] == 'Y') && answer[1] == '\n')
        return 1;
    say("Upload skipped.\n");
    return 0;
}

/* Commands use at most two operands. Quotes are for literal spaces only.
 * Do not pass remote filenames to the shell or expand wildcards. */
static int split_request(char *s, char **v) {
    int n = 0;
    while (*s) {
        while (*s == ' ' || *s == '\t')
            s++;
        if (!*s)
            break;
        if (n == 3)
            return -1;
        char quote = (*s == '"' || *s == '\'') ? *s++ : 0;
        v[n++] = s;
        while (*s && (quote ? *s != quote : *s != ' ' && *s != '\t'))
            s++;
        if (s == v[n - 1] || (quote && (!*s || (s[1] && s[1] != ' ' && s[1] != '\t'))))
            return -1;
        if (*s)
            *s++ = 0;
        if (!clean(v[n - 1]))
            return -1;
    }
    return n;
}

static int wildcard(const char *path) {
    for (; *path; path++)
        if (*path == '*' || *path == '?' || *path == '[' || *path == ']')
            return 1;
    return 0;
}

static enum Request next_request(struct Session *session, const char **local, const char **remote) {
    char *input = session->line;
    int tty = cli_isatty(0);
    for (;;) {
        unsigned n = 0;
        int eof = 0;
        char *args[3];
        if (tty)
            say("ftp> ");
        for (;;) {
            char c;
            long got = cli_read(0, &c, 1);
            if (!got) {
                eof = 1;
                break;
            }
            if (got > 0 && c == '\n')
                break;
            if (got < 0) {
                poll();
                failure = "reading commands";
                return FAILED;
            }
            if (!((n + 1) & 255) && !poll())
                return FAILED;
            if (n == 1023 || !c) {
                failure = "invalid or oversized command";
                return FAILED;
            }
            input[n++] = c;
        }
        if (n && input[n - 1] == '\r')
            n--;
        input[n] = 0;
        int count = split_request(input, args);
        if (!count) {
            if (!eof)
                continue;
            return FINISHED;
        }
        if (count == 1 && (!strcmp(args[0], "quit") || !strcmp(args[0], "bye")))
            return expected(command("QUIT", NULL), 221) ? FINISHED : FAILED;
        if (count == 1 && !strcmp(args[0], "help")) {
            say("pwd, cd DIR, ls [DIR], lpwd, lcd DIR, get REMOTE [NEW_LOCAL],\n"
                "put LOCAL [REMOTE], mkdir DIR, rmdir DIR, delete FILE, rename OLD NEW, bye, quit\n");
            continue;
        }
        if ((count == 1 && !strcmp(args[0], "lpwd")) || (count == 2 && !strcmp(args[0], "lcd"))) {
            if (!local_directory(session, count == 1 ? "." : args[1])) {
                failure = "local directory unavailable";
                if (!tty)
                    return FAILED;
                errsay("ftp: local directory unavailable\n");
            }
            continue;
        }
        const char *verb = NULL;
        int code = 250;
        if (count == 1 && !strcmp(args[0], "pwd")) {
            verb = "PWD";
            code = 257;
        } else if (count == 2 && !strcmp(args[0], "cd"))
            verb = "CWD";
        else if (count == 2 && !strcmp(args[0], "mkdir")) {
            verb = "MKD";
            code = 257;
        } else if (count == 2 && !strcmp(args[0], "rmdir"))
            verb = "RMD";
        else if (count == 2 && !strcmp(args[0], "delete"))
            verb = "DELE";
        else if (count == 3 && !strcmp(args[0], "rename"))
            verb = "RNFR";
        if (verb) {
            /* Do not give a server a pattern to expand. Validate both
               names before putting a rename into its intermediate state. */
            for (int i = 1; i < count; i++) {
                if (strlen(args[i]) > 900 || (strcmp(verb, "CWD") && wildcard(args[i]))) {
                    failure = "use a single explicit remote path";
                    return FAILED;
                }
            }
            int c = command(verb, count == 1 ? NULL : args[1]);
            if (count == 3) {
                /* Don't reuse an ambiguous session or retry a mutation. */
                if (!expected(c, 350))
                    return FAILED;
                c = command("RNTO", args[2]);
                if (!expected(c, 250))
                    return FAILED;
            }
            if (!expected(c, code)) {
                if (!tty || c < 400 || c == 421)
                    return FAILED;
                errsay(io->reply_text);
                errsay("\n");
            } else {
                say(io->reply_text + 4);
                say("\n");
            }
            continue;
        }
        if ((count == 1 || count == 2) && !strcmp(args[0], "ls")) {
            *remote = count == 2 ? args[1] : NULL;
            return LISTING;
        }
        if ((count == 2 || count == 3) && (!strcmp(args[0], "put") || !strcmp(args[0], "get"))) {
            int put = args[0][0] == 'p';
            const char *target = count == 3 ? args[2] : transfer_leaf(args[1]);
            if (!target) {
                failure = "specify an unambiguous destination";
                if (!tty)
                    return FAILED;
                errsay("ftp: specify an unambiguous destination\n");
                continue;
            }
            *remote = put ? target : args[1];
            *local = put ? args[1] : target;
            if (strlen(*remote) <= 900)
                return !put ? DOWNLOAD : count == 2 ? UPLOAD_LEAF : UPLOAD;
        }
        failure = "invalid command (try help)";
        if (!tty)
            return FAILED;
        errsay("ftp: invalid command (try help)\n");
    }
}

/* LIST data is for display only. Collapse CRLF even across receives. */
static int display_listing(unsigned char *bytes, long size, int *cr) {
    long used = 0;
    for (long i = 0; i < size; i++) {
        unsigned char c = bytes[i];
        int skip = *cr && c == '\n';
        *cr = c == '\r';
        if (!skip)
            bytes[used++] = *cr ? '\n' : (c == 127 || (c < 32 && c != '\t' && c != '\n')) ? '?' : c;
    }
    return !used || cli_write(1, bytes, used) == used;
}

int clarice_main(int argc, char **argv) {
    memset(&control, 0, sizeof control);
    memset(&data, 0, sizeof data);
    at = have = cancelled = mac_error = 0;
    progress_enabled = 0;
    failure = "invalid arguments";
    const char *user = NULL, *host, *remote = NULL, *local = NULL;
    struct Session *session = NULL;
    const char *name = strrchr(argv[0], '/');
    name = name ? name + 1 : argv[0];
    int get_alias = !strcasecmp(name, "ftpget"), put_alias = !strcasecmp(name, "ftpput");
    int interactive = 0, inferred_upload = 0;
    char password[512] = "clarice@";
    unsigned short port = 0;
    int from_stdin = 0, put = 0, owned = 0, started = 0, result = 1, i = 1;
    short file = -1;
    char native[PATH_CAP], canonical[PATH_CAP], stage[PATH_CAP], msg[160];
    unsigned long ip = 0, total = 0, done = 0;
    int known = 0;
    CInfoPBRec pb;
    if (argc == 2 && !strcmp(argv[1], "--help") && (get_alias || put_alias))
        return help_output(1,
                           "Usage: ftpget [OPTIONS] HOST [NEW_LOCAL] REMOTE\n"
                           "       ftpput [OPTIONS] HOST [REMOTE] LOCAL\n\n"
                           "The source comes last. Quote names containing spaces.\n"
                           "  ftpget server /tmp/copy.bin archive.bin\n"
                           "  ftpput server backup.bin /tmp/copy.bin\n\n"
                           "  -P PORT           Server port (default 21).\n"
                           "  -u USER           Default anonymous. Named logins prompt privately.\n"
                           "  --password-stdin  Read the password from the first input line.\n\n"
                           "Omit the destination to use a simple leaf of up to 31 bytes.\n"
                           "Downloads never replace. Uploads may overwrite remote files.\n"
                           "Inferred uploads need confirmation. Scripts must give both names.\n"
                           "Passive binary FTP sends data forks only. Use MacBinary for both.\n"
                           "Passwords and files travel in clear text. Use a trusted network.\n"
                           "Exit status: 0 success, 1 failure, 2 usage, 130 cancelled.\n");
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: ftp [OPTIONS] [USER@]HOST [PORT]\n"
               "       ftp [OPTIONS] get HOST REMOTE NEW_LOCAL\n"
               "       ftp [OPTIONS] put HOST LOCAL REMOTE\n"
               "\n"
               "Between Clarice Macs on a trusted network:\n"
               "  Server: ftpd --preferences (share a folder and allow the client)\n"
               "  Client: ftp clarice@server 2121 (use the configured port)\n"
               "  At ftp> try ls, get sample.bin, then bye.\n\n"
               "Transfer binary data forks. Use MacBinary for both forks.\n"
               "Use a trusted network. Passwords and files travel in clear text.\n"
               "\n"
               "Options:\n"
               "  -u USER\tDefault anonymous. Named users get a hidden terminal prompt.\n"
               "  -P PORT\tUse instead of a positional port. Default 21.\n"
               "  --password-stdin\tRead the first line as the password for scripts (up to 511 "
               "bytes). In session mode, later lines are commands.\n"
               "\n"
               "At the FTP prompt:\n"
               "  pwd, cd DIR, ls [DIR], lpwd, lcd DIR\n"
               "  get REMOTE [NEW_LOCAL], put LOCAL [REMOTE]\n"
               "  mkdir DIR, rmdir DIR, rename OLD NEW, delete FILE, help, bye, quit\n"
               "\n"
               "Quote spaces. Use one command per line (up to 1023 bytes).\n"
               "Omit a name to use the last path component. Downloads never replace.\n"
               "For put with one name, confirm with y. Scripts need both names.\n"
               "Uploads may overwrite remote files. lcd affects this FTP session only.\n"
               "Failure ends the session and may leave a partial upload.\n"
               "An unverified upload returns 1. Check the server before retrying.\n"
               "Passive FTP only. Idle timeout 30 seconds. DNS can delay Ctrl+C.\n"
               "\n"
               "Example:\n"
               "  ftp get server archive.bin /tmp/copy.bin\n"
               "\n"
               "Exit status: 0 success, 1 failure, 2 usage, 130 cancelled.\n");
    while (i < argc && argv[i][0] == '-') {
        if (!strcmp(argv[i], "--password-stdin"))
            from_stdin = 1;
        else if (!strcmp(argv[i], "-u") && i + 1 < argc)
            user = argv[++i];
        else if (!strcmp(argv[i], "-P") && i + 1 < argc) {
            unsigned long n;
            if (!decimal(argv[++i], &n) || !n || n > 65535) {
                result = 2;
                goto done;
            }
            port = n;
        } else {
            result = 2;
            goto done;
        }
        i++;
    }
    if (get_alias || put_alias) {
        if (argc - i != 2 && argc - i != 3) {
            result = 2;
            goto done;
        }
        /* BusyBox places the optional destination before the source.
         * Normalise once, then follow the same one-shot transfer path. */
        host = argv[i++];
        put = put_alias;
        const char *source = argv[argc - 1];
        int inferred = i == argc - 1;
        const char *destination = inferred ? transfer_leaf(source) : argv[i];
        if (!destination || !*destination || !*source || !clean(source) || !clean(destination)) {
            failure = "specify a valid source and destination";
            result = 2;
            goto done;
        }
        local = put ? source : destination;
        remote = put ? destination : source;
        inferred_upload = put && inferred;
        if (strlen(remote) > 900 || (inferred_upload && (!cli_isatty(0) || !cli_isatty(2)))) {
            failure = inferred_upload ? "specify the remote name for a scripted upload"
                                      : "remote path too long";
            result = 2;
            goto done;
        }
    } else if ((argc - i == 1 || argc - i == 2) && strcmp(argv[i], "get") &&
               strcmp(argv[i], "put")) {
        interactive = 1;
        host = argv[i];
        if (argc - i == 2) {
            unsigned long n;
            if (port || !decimal(argv[i + 1], &n) || !n || n > 65535) {
                failure = "expected one port from 1 to 65535";
                result = 2;
                goto done;
            }
            port = n;
        }
    } else {
        if (argc - i != 4 || (!strcmp(argv[i], "get") ? 0 : strcmp(argv[i], "put"))) {
            result = 2;
            goto done;
        }
        put = !strcmp(argv[i++], "put");
        host = argv[i++];
        local = argv[i + (put ? 0 : 1)];
        remote = argv[i + (put ? 1 : 0)];
        if (!*remote || !clean(remote) || strlen(remote) > 900) {
            result = 2;
            goto done;
        }
    }
    if (!port)
        port = 21;
    io = cli_alloc(sizeof *io + (interactive ? sizeof *session : 0));
    if (!io) {
        failure = "insufficient memory";
        goto done;
    }
    if (interactive) {
        session = (struct Session *)(io + 1);
        session->directory[0] = 0;
        const char *separator = strchr(host, '@');
        if (separator) {
            size_t length = separator - host;
            if (user || !length || length > 500 || strchr(host, ':')) {
                failure = "use one username and no inline password";
                result = 2;
                goto done;
            }
            /* The first command line is read only after login returns. */
            memcpy(session->line, host, length);
            session->line[length] = 0;
            user = session->line;
            host = separator + 1;
        }
    }
    if (!user)
        user = "anonymous";
    if (!*user || !clean(user) || strlen(user) > 500 || !*host || !clean(host) ||
        strpbrk(host, "@: /")) {
        result = 2;
        goto done;
    }
    if ((strcmp(user, "anonymous") || from_stdin) && cli_isatty(0)) {
        failure = "hidden password input unavailable or incomplete";
        if (cli_read_password(password, sizeof password) || !clean(password)) {
            poll();
            goto done;
        }
    } else if (!from_stdin && strcmp(user, "anonymous")) {
        failure = "non-anonymous login requires --password-stdin with redirected input";
        result = 2;
        goto done;
    } else if (from_stdin) {
        unsigned n = 0;
        for (;;) {
            char c;
            long k = cli_read(0, &c, 1);
            if (!poll())
                goto done;
            if (k < 0) {
                failure = "reading password";
                goto done;
            }
            if (!k || c == '\n')
                break;
            if (!c || n + 1 >= sizeof password) {
                failure = "invalid or oversized password";
                goto done;
            }
            password[n++] = c;
        }
        if (n && password[n - 1] == '\r')
            n--;
        password[n] = 0;
        if (!clean(password)) {
            failure = "invalid password";
            goto done;
        }
    }
    if (interactive) {
        if (!login(host, port, user, password, &ip))
            goto done;
    }
    for (;;) {
        int listing = 0, cr = 0;
        if (interactive) {
            enum Request request = next_request(session, &local, &remote);
            if (request == FAILED)
                goto done;
            if (request == FINISHED) {
                result = 0;
                break;
            }
            put = request == UPLOAD || request == UPLOAD_LEAF;
            listing = request == LISTING;
            if (!listing) {
                local = local_path(session->directory, local, stage);
                if (!local) {
                    failure = "local path too long";
                    goto done;
                }
            }
            if (request == UPLOAD_LEAF) {
                int approved = confirm_upload(remote);
                if (approved < 0)
                    goto done;
                if (!approved)
                    continue;
            }
        }
        if (!listing) {
            failure = "local path";
            mac_error = checked(local, native, canonical, put);
            if (mac_error)
                goto done;
            mac_error = info(native, &pb);
            if (put) {
                if (mac_error || isdir(&pb)) {
                    if (!mac_error)
                        mac_error = ioErr;
                    goto done;
                }
                total = (unsigned long)pb.hFileInfo.ioFlLgLen;
                known = 1;
                mac_error = cli_native_open(native, 0, 0, &file);
                if (mac_error)
                    goto done;
            } else {
                if (!mac_error) {
                    failure = "destination exists (not overwritten)";
                    if (interactive && cli_isatty(0)) {
                        errsay("ftp: destination exists. Choose a new local name.\n");
                        continue;
                    }
                    goto done;
                }
                if (mac_error != fnfErr)
                    goto done;
                mac_error = 0;
            }
        }
        if (!interactive && !login(host, port, user, password, &ip))
            goto done;
        if (inferred_upload) {
            int approved = confirm_upload(remote);
            if (approved <= 0) {
                if (!approved)
                    failure = "upload not confirmed";
                goto done;
            }
        }
        int c;
        if (!put && !listing) {
            c = command("SIZE", remote);
            if (c == 213) {
                if (!decimal(io->reply_text + 4, &total)) {
                    failure = "invalid SIZE reply";
                    goto done;
                }
                known = 1;
            } else if (c < 0 || c == 421) {
                if (c == 421)
                    failure = io->reply_text;
                goto done;
            }
        }
        if (!passive(ip))
            goto done;
        /* STOR may truncate remotely before its preliminary reply reaches us. */
        if (put)
            started = 1;
        c = command(listing ? "LIST" : put ? "STOR" : "RETR", remote);
        if (c != 125 && c != 150) {
            if (c >= 0)
                failure = io->reply_text;
            goto done;
        }
        started = 1;
        if (!put && !listing) {
            strcpy(stage, native);
            char *leaf = strrchr(stage, ':');
            if (!leaf || (size_t)(leaf - stage) + 20 >= 255) {
                failure = "temporary path too long";
                goto done;
            }
            failure = "creating temporary file";
            for (unsigned j = 0; j < 16; j++) {
                snprintf(leaf + 1, 20, ".ftp-%08lx-%x", cli_ticks(), j);
                mac_error = cli_native_create(stage, 'BINA', 'CLRC');
                if (mac_error != dupFNErr)
                    break;
            }
            if (mac_error)
                goto done;
            owned = 1;
            mac_error = cli_native_open(stage, 0, 1, &file);
            if (mac_error)
                goto done;
        }
        if (!listing)
            progress_begin();
        /* NetSend owns its blocking wait; uploads have no live idle observation. */
        progress_estimates = !put;
        activity = cli_ticks();
        failure = "data transfer";
        for (;;) {
            if (!poll())
                goto done;
            long n = sizeof io->buffer;
            if (put) {
                mac_error = cli_native_read(file, io->buffer, &n);
                if (mac_error && mac_error != eofErr)
                    goto done;
                mac_error = 0;
                if (!n)
                    break;
                if ((unsigned long)n > total - done) {
                    failure = "local file changed during upload";
                    goto done;
                }
                mac_error = NetSend(&data, io->buffer, n);
                if (mac_error)
                    goto done;
            } else {
                n = NetAvailable(&data);
                if (n == connectionClosing)
                    break;
                if (n < 0) {
                    mac_error = n;
                    failure = "data status failed";
                    goto done;
                }
                /* After the last possible block, some MacTCP-compatible drivers
                 * report an established stream until a receive observes FIN.
                 * Wait cooperatively for data or EOF with the usual idle limit.
                 * Keep progress updates while a known-size file is incomplete. */
                if (!n && done && (!known || done == total)) {
                    n = NetRecv(&data, io->buffer, sizeof io->buffer, 30);
                } else if (!n) {
                    unsigned long now = cli_ticks();
                    if (now - activity > 1800UL) {
                        failure = "data timeout";
                        goto done;
                    }
                    progress_update_at(done, total, known, 0, (uint32_t)now);
                    if (!idle())
                        goto done;
                    continue;
                } else {
                    if (n > (long)sizeof io->buffer)
                        n = sizeof io->buffer;
                    n = NetRecv(&data, io->buffer, n, 1);
                }
                if (n == connectionClosing)
                    break;
                if (n <= 0) {
                    if (n < 0)
                        mac_error = n;
                    failure = "data receive failed";
                    goto done;
                }
                if ((unsigned long)n > 2147483647UL - done ||
                    (known && ((unsigned long)n > total - done))) {
                    failure = "download exceeds declared/platform size";
                    goto done;
                }
                if (listing) {
                    if (!display_listing(io->buffer, n, &cr)) {
                        failure = "writing directory listing";
                        goto done;
                    }
                } else {
                    long want = n;
                    mac_error = cli_native_write(file, io->buffer, &n);
                    if (mac_error || n != want) {
                        if (!mac_error)
                            mac_error = ioErr;
                        goto done;
                    }
                }
            }
            done += n;
            activity = cli_ticks();
            progress_update_at(done, total, known, 0, (uint32_t)activity);
        }
        progress_settling(done, total, known);
        if (known && done != total) {
            failure = "incomplete transfer (size mismatch)";
            goto done;
        }
        failure = "closing data connection";
        mac_error = put ? NetFinishSend(&data) : NetClose(&data);
        if (mac_error)
            goto done;
        activity = cli_ticks();
        c = reply();
        if (c != 226 && c != 250) {
            if (c >= 0)
                failure = io->reply_text;
            goto done;
        }
        if (!poll())
            goto done;
        /* A successful STOR reply alone cannot detect a premature data EOF.
         * Check the stored length in binary mode before reporting success. */
        if (put) {
            /* Releasing before the server finishes STOR can reset a pending
             * upload on Open Transport. Earlier exits release via cleanup. */
            mac_error = NetClose(&data);
            if (mac_error)
                goto done;
            unsigned long stored;
            c = command("SIZE", remote);
            if (c < 0)
                goto done;
            if (c != 213 || !decimal(io->reply_text + 4, &stored)) {
                failure = "upload unverified (no valid remote SIZE)";
                goto done;
            }
            if (stored != done) {
                failure = "upload incomplete (remote size mismatch)";
                goto done;
            }
            if (!poll())
                goto done;
        }
        if (!listing) {
            failure = "closing local file";
            mac_error = cli_native_close(file);
            file = -1;
            if (mac_error)
                goto done;
            if (!put) {
                failure = "committing download";
                mac_error = cli_native_rename(stage, native);
                if (mac_error)
                    goto done;
                owned = 0;
            }
            progress_update(done, total, known, 1);
            progress_enabled = 0;
            if (interactive) {
                snprintf(msg, sizeof msg, "%s %lu bytes\n", put ? "Uploaded" : "Downloaded", done);
                say(msg);
            }
        }
        if (!interactive) {
            result = 0;
            break;
        }
        started = known = 0;
        done = total = 0;
    }
done:
    memset(password, 0, sizeof password);
    if (progress_enabled) {
        progress_update(done, total, known, -1);
        progress_enabled = 0;
    }
    if (file >= 0) {
        int e = cli_native_close(file);
        if (e && !mac_error)
            mac_error = e;
    }
    int de = NetClose(&data), ce = NetClose(&control);
    if (mac_error == userCanceledErr || de == userCanceledErr || ce == userCanceledErr)
        cancelled = 1;
    if (!mac_error)
        mac_error = de ? de : ce;
    if (de || ce) {
        errsay("ftp: network cleanup reported an error (resources released)\n");
        if (!result) {
            result = 1;
            failure = "transfer finished but network cleanup failed";
        }
    }
    if (owned) {
        int e = cli_native_delete(stage);
        if (e) {
            errsay("ftp: cleanup failed; recover temporary file at native:");
            errsay(stage);
            errsay("\n");
        }
    }
    if (result) {
        errsay("ftp: ");
        errsay(cancelled ? "cancelled" : failure);
        if (mac_error) {
            snprintf(msg, sizeof msg, " (Mac error %d)", mac_error);
            errsay(msg);
        }
        errsay("\n");
        if (put && started) {
            errsay("ftp: remote upload may be partial: ");
            errsay(remote);
            errsay("\n");
        }
    } else if (!interactive) {
        snprintf(msg, sizeof msg, "%s %lu bytes\n", put ? "Uploaded" : "Downloaded", done);
        say(msg);
    }
    if (io) {
        cli_free(io);
        io = NULL;
    }
    return cancelled ? 130 : result;
}
