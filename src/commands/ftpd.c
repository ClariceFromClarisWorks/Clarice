/* FTP over native MacTCP. Command behavior follows RFC 959/2428.
 * Reuses the qualified libtelnet NVT parser and the native HFS APIs. */
#include "ftpd-hfs.h"
#include "network/native.h"
#include "network/telnet-engine.h"
#include "vendor/mactcp/nettcp-passive.h"
#include "../help-output.h"
#include "../session.h"
#include "../service.h"
#include "../remote-settings.h"
#include "../peer-rule.h"
#include "../update/vendor/sha256.h"

extern int cli_isatty(int);
extern long cli_read(int, void *, unsigned long);

enum { FTP_IDLE = 1800, FTP_CONTROL_RING = 4096, FTP_DATA_RING = 8192 };

typedef struct {
    FtpRoot root;
    NetPassive control, data;
    telnet_t *telnet;
    unsigned long allowed, peer, address, control_tick, passive_tick;
    unsigned short prefix;
    unsigned long allocation;
    unsigned short port, passive_port;
    int write_enabled, replace_enabled, binary, epsv_only;
    int authenticated, user_seen, user_allowed, attempts, quit, cancelled;
    int control_error, control_eof, transferring, aborted, download_closed;
    int line_ready, bad_line, after_cr, allocation_set;
    unsigned line_used, wire_at, wire_count;
    unsigned char secret[SHA256_DIGEST_LENGTH];
    char wire[512], line[FTP_PATH_CAP + 16], buffer[2048], cwd[FTP_PATH_CAP];
    char rename_from[FTP_PATH_CAP];
    long rename_id;
    unsigned long rename_date;
    int rename_directory;
} FtpServer;

static FtpServer server;

/* The service retains one CLX image, including the server, only while enabled.
 * Active and foreground instances have separate images. Transfer state must
 * outlive a single poll, including the native send and any staged HFS file. */
enum FilePhase { DATA_OPEN, DATA_IO, DATA_FINISH, DATA_CLOSED, COPY_FORK };
typedef struct {
    FtpUpload upload;
    short file, source, destination;
    int storing, listing, names_only, known;
    unsigned long expected, total, last;
    long index;
    enum FilePhase phase;
} FileTask;
typedef struct {
    NetOutput control, data;
    FileTask task;
    char replies[1024];
    unsigned queued;
    int draining, last_error, stopping;
    unsigned long next;
} FtpService;

static FtpService *background;
extern void *cli_alloc(unsigned long);
extern void cli_free(void *);

static void ftp_wipe(void *bytes, size_t length) {
    volatile unsigned char *p = bytes;
    while (length--)
        *p++ = 0;
}

static void ftp_digest(const char *password, size_t length, unsigned char *out) {
    struct sha256 context;
    sha256_init(&context);
    sha256_update(&context, password, length);
    sha256_sum(&context, out);
    ftp_wipe(&context, sizeof context);
}

static int ftp_password(void) {
    char password[128];
    size_t n = 0;
    int terminated = 0, valid = 1;
    for (;;) {
        unsigned char ch;
        long count = cli_read(0, &ch, 1);
        if (count < 0 || app_yield()) {
            valid = 0;
            break;
        }
        if (!count || ch == '\n')
            break;
        if (terminated || n == sizeof password - 1 || (ch < 32 && ch != '\r') || ch > 126) {
            valid = 0;
            break;
        }
        if (ch == '\r')
            terminated = 1;
        else
            password[n++] = ch;
    }
    if (valid && n)
        ftp_digest(password, n, server.secret);
    ftp_wipe(password, sizeof password);
    return valid && n;
}

static int ftp_decimal(const char *text, unsigned long max, unsigned long *number) {
    if (!*text)
        return 0;
    unsigned long result = 0;
    while (*text) {
        unsigned char ch = *text++;
        if (ch < '0' || ch > '9' || result > (max - (ch - '0')) / 10)
            return 0;
        result = 10 * result + ch - '0';
    }
    *number = result;
    return 1;
}

static void ftp_event(telnet_t *telnet, telnet_event_t *event, void *context) {
    (void)telnet;
    (void)context;
    switch (event->type) {
        case TELNET_EV_SEND:
            if (background) {
                if (event->data.size > sizeof background->replies - background->queued)
                    server.control_error = memFullErr;
                else {
                    memcpy(background->replies + background->queued, event->data.buffer,
                           event->data.size);
                    background->queued += event->data.size;
                }
            } else if (!server.control_error)
                server.control_error =
                    NetSend(&server.control.conn, event->data.buffer, event->data.size);
            break;
        case TELNET_EV_IAC:
            if (event->iac.cmd == TELNET_IP && server.transferring)
                server.aborted = 1;
            break;
        case TELNET_EV_DATA:
            for (size_t i = 0; i < event->data.size; ++i) {
                unsigned char ch = event->data.buffer[i];
                if (ch == '\n' && server.after_cr) {
                    server.line[server.line_used] = 0;
                    server.line_ready = 1;
                    break;
                }
                if (server.after_cr || ch == '\n') {
                    /* Reject broken framing and resynchronise at the next LF. */
                    server.bad_line = 1;
                    if (ch == '\n') {
                        server.line_ready = 1;
                        break;
                    }
                }
                server.after_cr = ch == '\r';
                if (!server.after_cr && !server.bad_line) {
                    if (ch < 32 || ch == 127 || server.line_used == sizeof server.line - 1)
                        server.bad_line = 1;
                    else
                        server.line[server.line_used++] = ch;
                }
            }
            break;
        case TELNET_EV_ERROR:
            server.control_error = ioErr;
            break;
        default:
            break;
    }
}

static void ftp_reply(int code, const char *message) {
    if (server.control_error || server.control_eof)
        return;
    char reply[2 * FTP_PATH_CAP + 32];
    int size = snprintf(reply, sizeof reply, "%d %s\r\n", code, message);
    if (size < 0 || (size_t)size >= sizeof reply) {
        server.control_error = paramErr;
        return;
    }
    telnet_send(server.telnet, reply, size);
}

static void ftp_reset_line(void) {
    ftp_wipe(server.line, server.line_used);
    server.line_used = server.line_ready = server.bad_line = server.after_cr = 0;
}

static int ftp_read_line(void) {
    if (server.line_ready)
        return 1;
    if (server.wire_at == server.wire_count) {
        long n = NetAvailable(&server.control.conn);
        if (n == connectionClosing)
            server.control_eof = 1;
        else if (n < 0)
            server.control_error = n;
        if (n <= 0)
            return 0;
        if (n > (long)sizeof server.wire)
            n = sizeof server.wire;
        n = background ? NetReceiveReady(&server.control, server.wire, n)
                       : NetRecv(&server.control.conn, server.wire, n, 1);
        if (n <= 0) {
            server.control_error = n ? n : ioErr;
            return 0;
        }
        server.control_tick = cli_ticks();
        server.wire_at = 0;
        server.wire_count = n;
    }
    while (server.wire_at < server.wire_count && !server.line_ready && !server.control_error) {
        char *ch = server.wire + server.wire_at++;
        telnet_recv(server.telnet, ch, 1);
        *ch = 0;
    }
    return server.line_ready;
}

static int ftp_wait(void) {
    if (!cli_pause_ticks(1))
        return 1;
    server.cancelled = 1;
    return 0;
}

static int ftp_poll_transfer(void) {
    if (!background && app_yield()) {
        server.cancelled = 1;
        return 0;
    }
    if (!server.aborted && ftp_read_line()) {
        if (server.bad_line)
            ftp_reply(500, "Invalid command line.");
        else if (!strcasecmp(server.line, "ABOR"))
            server.aborted = 1;
        else if (!strcasecmp(server.line, "QUIT"))
            server.aborted = server.quit = 1;
        else
            ftp_reply(503, "Transfer in progress.");
        ftp_reset_line();
    }
    return !server.aborted && !server.control_eof && !server.control_error;
}

static void ftp_reset_data(int abort_connection) {
    if (background) {
        if (NetPassiveDetach(&server.data, &background->data, abort_connection))
            server.control_error = ioErr;
        return;
    }
    OSErr e = NetPassiveClose(&server.data, abort_connection);
    if (e == userCanceledErr)
        server.cancelled = 1;
}

static void ftp_passive(int extended) {
    if (!extended && server.epsv_only) {
        ftp_reply(501, "EPSV ALL is in effect.");
        return;
    }
    ftp_reset_data(1);
    if (server.control_error || NetPassiveBegin(&server.data, server.passive_port, FTP_DATA_RING)) {
        if (background && server.data.conn.stream)
            ftp_reset_data(1);
        ftp_reply(425, "Cannot open passive port.");
        return;
    }
    server.passive_tick = cli_ticks();
    char message[85];
    unsigned port = server.passive_port;
    if (extended) {
        snprintf(message, sizeof message, "Entering Extended Passive Mode (|||%u|).", port);
        ftp_reply(229, message);
    } else {
        unsigned long address = server.address;
        snprintf(message, sizeof message, "Entering Passive Mode (%lu,%lu,%lu,%lu,%u,%u).",
                 (address >> 24) & 255, (address >> 16) & 255, (address >> 8) & 255, address & 255,
                 port >> 8, port & 255);
        ftp_reply(227, message);
    }
}

static int ftp_data_connect(void) {
    if (!server.data.submitted) {
        ftp_reply(425, "Use PASV or EPSV first.");
        return 0;
    }
    ftp_reply(150, "Opening data connection.");
    while (ftp_poll_transfer()) {
        unsigned long peer;
        OSErr e = NetPassivePoll(&server.data, &peer);
        if (!e && peer == server.peer) {
            return 1;
        }
        if (e != 1 || cli_ticks() - server.passive_tick >= FTP_IDLE || !ftp_wait())
            break;
    }
    ftp_reset_data(1);
    ftp_reply(server.aborted ? 426 : 425, "Data connection refused or interrupted.");
    if (server.aborted && !server.quit)
        ftp_reply(226, "Abort complete.");
    return 0;
}

static int ftp_validated_path(const char *input, char path[FTP_PATH_CAP], FtpPath *target) {
    int e = ftp_normalize(server.cwd, input, path);
    if (!e)
        e = ftp_lookup(&server.root, path, target);
    return e;
}

static int ftp_send_data(const char *data, unsigned length) {
    return ftp_poll_transfer() && !NetSend(&server.data.conn, data, length);
}

static int ftp_list_line(const CInfoPBRec *catalog, const FtpLeaf leaf, int names_only, char *line,
                         size_t capacity) {
    if (names_only)
        return snprintf(line, capacity, "%.*s\r\n", (int)leaf[0], leaf + 1);
    static const char months[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int directory = isdir(catalog);
    DateTimeRec date;
    SecondsToDate(directory ? catalog->dirInfo.ioDrMdDat : catalog->hFileInfo.ioFlMdDat, &date);
    const char *month = date.month >= 1 && date.month <= 12 ? months[date.month - 1] : "Jan";
    long size = directory ? 0 : catalog->hFileInfo.ioFlLgLen;
    const char *mode;
    if (directory)
        mode = server.write_enabled ? "drwx------" : "dr-x------";
    else
        mode = server.write_enabled && !(catalog->hFileInfo.ioFlAttrib & 1) ? "-rw-------"
                                                                            : "-r--------";
    /* Keep LIST field positions without suggesting HFS has Unix accounts. */
    return snprintf(line, capacity, "%s 1 - - %ld %s %2d %4d %.*s\r\n", mode, size, month, date.day,
                    date.year, (int)leaf[0], leaf + 1);
}

static int ftp_list(const FtpPath *target, int names_only) {
    char line[128];
    if (!isdir(&target->catalog)) {
        int n = ftp_list_line(&target->catalog, target->name, names_only, line, sizeof line);
        return n > 0 && (size_t)n < sizeof line && ftp_send_data(line, n);
    }
    long directory = target->catalog.dirInfo.ioDrDirID;
    unsigned used = 0;
    for (long index = 1; index <= 32767; ++index) {
        if (index % 16 == 1) {
            if (!ftp_poll_transfer() || ftp_inside(&server.root, directory))
                return 0;
        }
        FtpLeaf name;
        CInfoPBRec catalog;
        int e = ftp_catalog(&server.root, directory, name, index, &catalog);
        if (e == fnfErr)
            return !used || ftp_send_data(server.buffer, used);
        if (e)
            return 0;
        if (!ftp_leaf_ok((const char *)name + 1, name[0]) || ftp_link(&catalog) ||
            (name[0] == 1 && name[1] == '.') || (name[0] == 2 && name[1] == '.' && name[2] == '.'))
            continue;
        int n = ftp_list_line(&catalog, name, names_only, line, sizeof line);
        if (n <= 0 || (size_t)n >= sizeof line)
            return 0;
        if (used + n > sizeof server.buffer) {
            if (!ftp_send_data(server.buffer, used) || ftp_inside(&server.root, directory))
                return 0;
            used = 0;
        }
        memcpy(server.buffer + used, line, n);
        used += n;
    }
    return 0; /* Classic File Manager has a signed 16-bit catalog index. */
}

/* A passive connect can yield to Finder. Revalidate the opened name before
 * touching its fork or reporting an individual entry. */
static int ftp_refresh_read_target(FtpPath *target) {
    if (!target->name[0])
        return !ftp_inside(&server.root, server.root.cnid);
    if (ftp_inside(&server.root, target->parent))
        return 0;
    CInfoPBRec current;
    if (ftp_catalog(&server.root, target->parent, target->name, 0, &current) ||
        ftp_link(&current) || isdir(&current) != isdir(&target->catalog))
        return 0;
    if (isdir(&current)) {
        if (current.dirInfo.ioDrDirID != target->catalog.dirInfo.ioDrDirID ||
            current.dirInfo.ioDrCrDat != target->catalog.dirInfo.ioDrCrDat)
            return 0;
    } else if (!ftp_same_file(&current, &target->catalog))
        return 0;
    target->catalog = current;
    return 1;
}

static int ftp_download(const FtpPath *target) {
    short file;
    int e =
        HOpen(server.root.volume, target->parent, (unsigned char *)target->name, fsRdPerm, &file);
    if (e)
        return 0;
    int success = 0;
    while (ftp_poll_transfer()) {
        long n = sizeof server.buffer;
        e = FSRead(file, &n, server.buffer);
        if (e && e != eofErr)
            break;
        if (n && !ftp_send_data(server.buffer, n))
            break;
        if (e == eofErr || !n) {
            success = 1;
            break;
        }
    }
    return !FSClose(file) && success;
}

static int ftp_receive_file(short file, int known, unsigned long expected, int *mac_error) {
    unsigned long total = 0, last = cli_ticks();
    while (ftp_poll_transfer()) {
        long n = NetAvailable(&server.data.conn);
        if (n == connectionClosing)
            return !known || total == expected;
        if (n < 0 || cli_ticks() - last >= FTP_IDLE)
            return 0;
        if (!n) {
            if (!ftp_wait())
                return 0;
            continue;
        }
        if (n > (long)sizeof server.buffer)
            n = sizeof server.buffer;
        n = NetRecv(&server.data.conn, server.buffer, n, 1);
        if (n <= 0 || (unsigned long)n > 2147483647UL - total ||
            (known && (unsigned long)n > expected - total))
            return 0;
        long wrote = n;
        *mac_error = FSWrite(file, &wrote, server.buffer);
        if (*mac_error || wrote != n)
            return 0;
        total += n;
        last = cli_ticks();
    }
    return 0;
}

/* Finish local I/O before either publication or removal of a stage. Never
 * discard a live transport buffer on an abort or a failed release. */
static int ftp_close_ref(short *file) {
    if (!*file)
        return 0;
    int e = FSClose(*file);
    *file = 0;
    return e;
}

static void ftp_end_task(int error) {
    FileTask *t = &background->task;
    int a = ftp_close_ref(&t->file), b = ftp_close_ref(&t->source),
        c = ftp_close_ref(&t->destination);
    if (!error && (a || b || c))
        error = ioErr;
    if (!error && t->storing)
        error = ftp_upload_commit(&server.root, &t->upload);
    ftp_upload_abort(&server.root, &t->upload);
    if (error) {
        ftp_reset_data(1);
        server.download_closed = 0;
    }
    if (!background->draining) {
        if (error == dskFulErr || error == dirFulErr)
            ftp_reply(452, "Insufficient HFS space.");
        else if (error)
            ftp_reply(426, "Transfer failed or interrupted.");
        else
            ftp_reply(226, "Transfer complete.");
        if (server.aborted && !server.quit)
            ftp_reply(226, "Abort complete.");
    }
    ftp_wipe(t, sizeof *t);
    server.transferring = server.aborted = 0;
    /* Give the client a full command interval after the final reply. */
    server.control_tick = cli_ticks();
}

static void ftp_begin_task(FtpUpload *upload, int storing, int listing, int names_only, int known,
                           unsigned long expected) {
    if (!server.data.submitted) {
        ftp_reply(425, "Use PASV or EPSV first.");
        return;
    }
    FileTask *t = &background->task;
    t->upload = *upload;
    t->upload.target.catalog.hFileInfo.ioNamePtr = t->upload.target.name;
    t->storing = storing;
    t->listing = listing;
    t->names_only = names_only;
    t->known = known;
    t->expected = expected;
    t->index = 1;
    t->last = cli_ticks();
    server.transferring = 1;
    ftp_reply(150, "Opening data connection.");
}

/* Cap both emitted bytes and skipped catalog entries per pass. */
static int ftp_listing_step(FileTask *t, long *size) {
    FtpPath *target = &t->upload.target;
    if (!isdir(&target->catalog)) {
        *size = ftp_list_line(&target->catalog, target->name, t->names_only, server.buffer,
                              sizeof server.buffer);
        t->phase = DATA_FINISH;
        return *size <= 0 || (unsigned long)*size >= sizeof server.buffer ? ioErr : 0;
    }
    long directory = target->catalog.dirInfo.ioDrDirID;
    int e = ftp_inside(&server.root, directory);
    if (e)
        return e;
    for (int i = 0; i < 8; i++) {
        if (t->index > 32767)
            return paramErr;
        FtpLeaf name;
        CInfoPBRec cat;
        e = ftp_catalog(&server.root, directory, name, t->index++, &cat);
        if (e == fnfErr) {
            t->phase = DATA_FINISH;
            break;
        }
        if (e)
            return e;
        if (!ftp_leaf_ok((const char *)name + 1, name[0]) || ftp_link(&cat) ||
            (name[0] == 1 && name[1] == '.') || (name[0] == 2 && name[1] == '.' && name[2] == '.'))
            continue;
        int n = ftp_list_line(&cat, name, t->names_only, server.buffer + *size, 128);
        if (n <= 0 || n >= 128)
            return ioErr;
        *size += n;
    }
    return 0;
}

static int ftp_receive_step(FileTask *t) {
    long n = NetAvailable(&server.data.conn);
    if (n == connectionClosing) {
        if (t->known && t->total != t->expected)
            return ioErr;
        int e = ftp_close_ref(&t->file);
        if (!e)
            t->phase = DATA_FINISH;
        return e;
    }
    if (!n && cli_ticks() - t->last >= FTP_IDLE)
        return commandTimeout;
    if (n <= 0)
        return n;
    if (n > (long)sizeof server.buffer)
        n = sizeof server.buffer;
    n = NetReceiveReady(&server.data, server.buffer, n);
    if (n <= 0 || (unsigned long)n > 2147483647UL - t->total ||
        (t->known && (unsigned long)n > t->expected - t->total))
        return ioErr;
    long wrote = n;
    int e = FSWrite(t->file, &wrote, server.buffer);
    if (e || n != wrote)
        return e ? e : ioErr;
    t->total += n;
    t->last = cli_ticks();
    return 0;
}

static int ftp_step_file(FileTask *t) {
    FtpPath *target = &t->upload.target;
    int e = NetOutputPoll(&server.data, &background->data);
    if (e)
        return e == 1 ? 0 : e;
    /* Local commands suspend HFS service. Time out only a peer still
     * waiting to connect or supply bytes. NetOutputPoll handles stalled
     * sends, including a send that completed while we were suspended. */
    if (t->phase == DATA_OPEN) {
        unsigned long peer;
        e = NetPassivePoll(&server.data, &peer);
        if (e == 1)
            return cli_ticks() - t->last >= FTP_IDLE ? commandTimeout : 0;
        if (e || peer != server.peer)
            return permErr;
        t->last = cli_ticks();
        t->phase = DATA_IO;
        if (t->storing)
            return ftp_upload_open(&server.root, &t->upload, &t->file);
        if (!ftp_refresh_read_target(target))
            return permErr;
        if (!t->listing)
            return HOpen(server.root.volume, target->parent, target->name, fsRdPerm, &t->file);
        return 0;
    }
    if (t->phase == DATA_IO) {
        if (t->storing)
            return ftp_receive_step(t);
        long n = 0;
        if (t->listing)
            e = ftp_listing_step(t, &n);
        else {
            n = sizeof server.buffer;
            e = FSRead(t->file, &n, server.buffer);
            if (e == eofErr || (!e && !n)) {
                e = ftp_close_ref(&t->file);
                t->phase = DATA_FINISH;
            }
        }
        if (e || !n)
            return e;
        return NetOutputBegin(&server.data, &background->data, server.buffer, n);
    }
    if (t->phase == DATA_FINISH) {
        t->phase = DATA_CLOSED;
        return NetOutputBegin(&server.data, &background->data, NULL, 0);
    }
    if (t->phase == DATA_CLOSED) {
        if (!t->storing) {
            /* Match foreground handoff. Wait for the next command or the
             * existing idle deadline before releasing a finished download. */
            server.download_closed = 1;
            server.passive_tick = cli_ticks();
            ftp_end_task(0);
            return 0;
        }
        e = NetPassiveDetach(&server.data, &background->data, 0);
        if (e)
            return e;
        if (!t->upload.replacing) {
            ftp_end_task(0);
            return 0;
        }
        e = ftp_target_unchanged(&server.root, &t->upload);
        CInfoPBRec stage;
        if (!e)
            e = ftp_stage_owned(&server.root, &t->upload, &stage);
        if (!e)
            e = HOpenRF(server.root.volume, target->parent, target->name, fsRdPerm, &t->source);
        if (!e)
            e = HOpenRF(server.root.volume, target->parent, t->upload.stage, fsWrPerm,
                        &t->destination);
        t->phase = COPY_FORK;
        return e;
    }
    long n = sizeof server.buffer;
    e = FSRead(t->source, &n, server.buffer);
    int end = e == eofErr || !n;
    if (e && e != eofErr)
        return e;
    if (n) {
        long wrote = n;
        e = FSWrite(t->destination, &wrote, server.buffer);
        if (e || n != wrote)
            return e ? e : ioErr;
    }
    if (end) {
        if (ftp_close_ref(&t->source) || ftp_close_ref(&t->destination))
            return ioErr;
        e = ftp_apply_metadata(&server.root, &t->upload);
        if (!e)
            ftp_end_task(0);
    }
    return e;
}

static void ftp_transfer(const char *verb, const char *input) {
    int storing = !strcmp(verb, "STOR");
    int names_only = !strcmp(verb, "NLST");
    int listing = names_only || !strcmp(verb, "LIST");
    int known = server.allocation_set;
    unsigned long expected = server.allocation;
    if (storing)
        server.allocation_set = 0;
    if (listing && (!strcmp(input, "-l") || !strcmp(input, "-a") || !strcmp(input, "-al") ||
                    !strcmp(input, "-la")))
        input = "";
    FtpUpload upload = {0};
    char path[FTP_PATH_CAP];
    int e = ftp_validated_path(input, path, &upload.target);
    int exists = !e;
    int safe_name = *input && input[strlen(input) - 1] != '/' && upload.target.name[0];
    if (storing && (!server.write_enabled || !safe_name || (e && e != fnfErr) ||
                    (exists && (!server.replace_enabled || !known ||
                                (upload.target.catalog.hFileInfo.ioFlAttrib & 17))))) {
        ftp_reset_data(1);
        ftp_reply(550, "Upload refused. Replacement requires --replace and ALLO size.");
        return;
    }
    if (!storing && (e || (!listing && (!safe_name || isdir(&upload.target.catalog))))) {
        ftp_reset_data(1);
        ftp_reply(550, "Requested path is unavailable.");
        return;
    }
    if (!listing && !server.binary) {
        ftp_reset_data(1);
        ftp_reply(504, "Select binary TYPE I before transferring files.");
        return;
    }

    upload.replacing = storing && exists;
    if (background) {
        ftp_begin_task(&upload, storing, listing, names_only, known, expected);
        return;
    }
    server.transferring = 1;
    server.aborted = 0;
    if (!ftp_data_connect())
        goto done;
    int success;
    if (storing) {
        short file;
        e = ftp_upload_open(&server.root, &upload, &file);
        success = !e;
        if (success) {
            success = ftp_receive_file(file, known, expected, &e);
            int close_error = FSClose(file);
            if (close_error) {
                if (!e)
                    e = close_error;
                success = 0;
            }
        }
    } else if (!ftp_refresh_read_target(&upload.target))
        success = 0;
    else if (listing)
        success = ftp_list(&upload.target, names_only);
    else
        success = ftp_download(&upload.target);
    OSErr close_error;
    if (success && !storing) {
        /* Close before replying 226. Open Transport can drop TCPStatus
         * immediately after FIN, while the client still drains the file.
         * Keep this ring until the next command or a bounded idle wait. */
        close_error = NetPassiveFinishSend(&server.data);
        if (close_error)
            ftp_reset_data(1);
        else {
            server.download_closed = 1;
            server.passive_tick = cli_ticks();
        }
    } else
        close_error = NetPassiveClose(&server.data, !success);
    if (close_error) {
        if (close_error == userCanceledErr)
            server.cancelled = 1;
        success = 0;
    }
    if (success)
        success = ftp_poll_transfer();
    if (!success && server.download_closed) {
        ftp_reset_data(1);
        server.download_closed = 0;
    }
    if (success && upload.replacing) {
        e = ftp_copy_metadata(&server.root, &upload, server.buffer, sizeof server.buffer,
                              ftp_poll_transfer);
        success = !e;
    }
    if (success && storing) {
        success = ftp_poll_transfer();
        if (success) {
            e = ftp_upload_commit(&server.root, &upload);
            success = !e;
        }
    }
    ftp_upload_abort(&server.root, &upload);
    if (e == dskFulErr || e == dirFulErr)
        ftp_reply(452, "Insufficient HFS space. Upload was not completed.");
    else
        ftp_reply(success ? 226 : 426,
                  success ? "Transfer complete." : "Transfer failed or interrupted.");
    if (!success && server.aborted && !server.quit)
        ftp_reply(226, "Abort complete.");
done:
    server.transferring = 0;
    server.aborted = 0;
}

static void ftp_login(const char *verb, const char *argument) {
    if (!strcmp(verb, "USER")) {
        ftp_reset_data(1);
        server.binary = 0;
        server.authenticated = 0;
        server.user_seen = 1;
        server.user_allowed = !strcmp(argument, "clarice");
        strcpy(server.cwd, "/");
        server.allocation_set = 0;
        ftp_reply(331, "Password required.");
        return;
    }
    if (!server.user_seen) {
        ftp_reply(503, "Send USER before PASS.");
        return;
    }
    unsigned char digest[SHA256_DIGEST_LENGTH];
    ftp_digest(argument, strlen(argument), digest);
    unsigned diff = 0;
    for (unsigned i = 0; i < sizeof digest; ++i)
        diff |= digest[i] ^ server.secret[i];
    ftp_wipe(digest, sizeof digest);
    server.user_seen = 0;
    if (!diff && server.user_allowed) {
        server.authenticated = 1;
        ftp_reply(230, "Logged in.");
        return;
    }
    ftp_reply(530, "Login incorrect.");
    if (++server.attempts >= 3)
        server.quit = 1;
}

static void ftp_pwd(void) {
    char reply[2 * FTP_PATH_CAP + 3];
    char *out = reply;
    *out++ = '"';
    for (const char *ch = server.cwd; *ch; ++ch) {
        if (*ch == '"')
            *out++ = '"';
        *out++ = *ch;
    }
    *out++ = '"';
    *out = 0;
    ftp_reply(257, reply);
}

static long ftp_catalog_id(const CInfoPBRec *catalog) {
    return isdir(catalog) ? catalog->dirInfo.ioDrDirID : catalog->hFileInfo.ioDirID;
}

static unsigned long ftp_catalog_date(const CInfoPBRec *catalog) {
    return isdir(catalog) ? catalog->dirInfo.ioDrCrDat : catalog->hFileInfo.ioFlCrDat;
}

static int ftp_current_directory(long id) {
    FtpPath cwd;
    if (ftp_lookup(&server.root, server.cwd, &cwd))
        return 1; /* An externally moved cwd must be recovered with CWD. */
    long current = cwd.catalog.dirInfo.ioDrDirID;
    for (unsigned depth = 0; depth <= FTP_PATH_CAP / 2; ++depth) {
        if (current == id)
            return 1;
        if (current == server.root.cnid)
            return 0;
        CInfoPBRec catalog;
        if (ftp_catalog(&server.root, current, NULL, -1, &catalog) ||
            catalog.dirInfo.ioDrParID == current || catalog.dirInfo.ioDrParID < 2)
            return 1;
        current = catalog.dirInfo.ioDrParID;
    }
    return 1;
}

static void ftp_rename(const char *verb, const char *input) {
    char path[FTP_PATH_CAP];
    FtpPath target;
    int e = ftp_validated_path(input, path, &target);
    if (!strcmp(verb, "RNFR")) {
        if (e || !*input || !target.name[0] ||
            (isdir(&target.catalog) && ftp_current_directory(ftp_catalog_id(&target.catalog)))) {
            ftp_reply(550, "Rename source is unavailable.");
            return;
        }
        strcpy(server.rename_from, path);
        server.rename_id = ftp_catalog_id(&target.catalog);
        server.rename_date = ftp_catalog_date(&target.catalog);
        server.rename_directory = isdir(&target.catalog);
        ftp_reply(350, "Send RNTO with a new name in the same directory.");
        return;
    }
    if (!server.rename_from[0]) {
        ftp_reply(503, "Send RNFR before RNTO.");
        return;
    }
    FtpPath source;
    int old_error = ftp_lookup(&server.root, server.rename_from, &source);
    server.rename_from[0] = 0;
    if (e != fnfErr || old_error || !*input || input[strlen(input) - 1] == '/' ||
        source.parent != target.parent || ftp_catalog_id(&source.catalog) != server.rename_id ||
        ftp_catalog_date(&source.catalog) != server.rename_date ||
        isdir(&source.catalog) != server.rename_directory) {
        ftp_reply(550, "Rename requires the original source and a new same-directory name.");
        return;
    }
    e = ftp_rename_leaf(&server.root, source.parent, source.name, target.name);
    if (!e)
        e = FlushVol(NULL, server.root.volume);
    ftp_reply(e ? 550 : 250, e ? "Rename failed." : "Renamed.");
}

static void ftp_file_operation(const char *verb, const char *argument) {
    if (!server.write_enabled) {
        ftp_reply(550, "This export is read-only.");
        return;
    }
    if (!strcmp(verb, "RNFR") || !strcmp(verb, "RNTO")) {
        ftp_rename(verb, argument);
        return;
    }
    char path[FTP_PATH_CAP];
    FtpPath target;
    int e = ftp_validated_path(argument, path, &target);
    int mkdir = !strcmp(verb, "MKD"), rmdir = !strcmp(verb, "RMD");
    if (mkdir && e == fnfErr && *argument)
        e = ftp_mkdir(&server.root, &target);
    else if (!mkdir && !e && *argument && target.name[0] && isdir(&target.catalog) == rmdir &&
             (!rmdir || !ftp_current_directory(ftp_catalog_id(&target.catalog)))) {
        /* HDelete rejects nonempty directories and locked files. */
        e = ftp_delete(&server.root, target.parent, target.name);
    } else
        e = permErr;
    if (!e)
        e = FlushVol(NULL, server.root.volume);
    ftp_reply(e       ? 550
              : mkdir ? 257
                      : 250,
              e       ? "File operation refused or failed."
              : mkdir ? "Directory created."
                      : "Removed.");
}

static void ftp_dispatch(char *command) {
    char *argument = strchr(command, ' ');
    if (argument)
        *argument++ = 0;
    else
        argument = command + strlen(command);
    for (char *p = command; *p; ++p)
        if (*p >= 'a' && *p <= 'z')
            *p -= 'a' - 'A';
    if (strcmp(command, "RNTO"))
        server.rename_from[0] = 0;
    if (!strcmp(command, "QUIT")) {
        ftp_reply(221, "Goodbye.");
        server.quit = 1;
    } else if (!strcmp(command, "NOOP"))
        ftp_reply(200, "OK.");
    else if (!strcmp(command, "SYST"))
        ftp_reply(215, "UNIX Type: L8 (Clarice HFS)");
    else if (!strcmp(command, "FEAT")) {
        const char features[] = "211-Features\r\n EPSV\r\n SIZE\r\n211 End\r\n";
        telnet_send(server.telnet, features, sizeof features - 1);
    } else if (!strcmp(command, "USER") || !strcmp(command, "PASS"))
        ftp_login(command, argument);
    else if (!strcmp(command, "AUTH") || !strcmp(command, "PORT") || !strcmp(command, "EPRT"))
        ftp_reply(502, "TLS and active data connections are unavailable.");
    else if (!server.authenticated)
        ftp_reply(530, "Log in with USER and PASS.");
    else if (!strcmp(command, "PWD") || !strcmp(command, "XPWD"))
        ftp_pwd();
    else if (!strcmp(command, "CWD") || !strcmp(command, "CDUP")) {
        char path[FTP_PATH_CAP];
        FtpPath target;
        const char *name = !strcmp(command, "CDUP") ? ".." : argument;
        if (!*name || ftp_validated_path(name, path, &target) || !isdir(&target.catalog))
            ftp_reply(550, "Directory is unavailable.");
        else {
            strcpy(server.cwd, path);
            ftp_reply(250, "Directory changed.");
        }
    } else if (!strcmp(command, "PASV"))
        ftp_passive(0);
    else if (!strcmp(command, "EPSV")) {
        if (!strcasecmp(argument, "ALL")) {
            ftp_reset_data(1);
            server.epsv_only = 1;
            ftp_reply(200, "EPSV ALL accepted.");
        } else if (!*argument || !strcmp(argument, "1"))
            ftp_passive(1);
        else
            ftp_reply(522, "Only IPv4 is supported (1).");
    } else if (!strcmp(command, "TYPE")) {
        if (!strcasecmp(argument, "I") || !strcasecmp(argument, "L 8")) {
            server.binary = 1;
            ftp_reply(200, "Binary type selected.");
        } else if (!strcasecmp(argument, "A") || !strcasecmp(argument, "A N")) {
            server.binary = 0;
            ftp_reply(200, "ASCII type selected for listings only.");
        } else
            ftp_reply(504, "Supported types: I and A for listings.");
    } else if (!strcmp(command, "MODE"))
        ftp_reply(!strcasecmp(argument, "S") ? 200 : 504, "Only stream mode is supported.");
    else if (!strcmp(command, "STRU"))
        ftp_reply(!strcasecmp(argument, "F") ? 200 : 504, "Only file structure is supported.");
    else if (!strcmp(command, "SIZE")) {
        char path[FTP_PATH_CAP], length[16];
        FtpPath target;
        if (!server.binary || !*argument || ftp_validated_path(argument, path, &target) ||
            isdir(&target.catalog))
            ftp_reply(550, "Binary file size is unavailable.");
        else {
            snprintf(length, sizeof length, "%ld", target.catalog.hFileInfo.ioFlLgLen);
            ftp_reply(213, length);
        }
    } else if (!strcmp(command, "ALLO")) {
        server.allocation_set =
            server.write_enabled && ftp_decimal(argument, 2147483647UL, &server.allocation);
        ftp_reply(server.allocation_set ? 200 : 504, server.allocation_set
                                                         ? "Expected upload size recorded."
                                                         : "Send ALLO with a byte count.");
    } else if (!strcmp(command, "ABOR")) {
        ftp_reset_data(1);
        server.allocation_set = 0;
        ftp_reply(225, "No transfer in progress.");
    } else if (!strcmp(command, "LIST") || !strcmp(command, "NLST") || !strcmp(command, "RETR") ||
               !strcmp(command, "STOR"))
        ftp_transfer(command, argument);
    else if (!strcmp(command, "MKD") || !strcmp(command, "RMD") || !strcmp(command, "DELE") ||
             !strcmp(command, "RNFR") || !strcmp(command, "RNTO"))
        ftp_file_operation(command, argument);
    else
        ftp_reply(502, "Command is unsupported.");
}

/* A network admits a control connection, never a second computer on
   its passive data port. Pin the data peer until the session drains. */
static int ftp_accept_peer(unsigned long address) {
    if (!peer_matches(server.allowed, server.prefix, address))
        return 0;
    server.peer = address;
    return 1;
}

static int ftp_accept_control(void) {
    unsigned long start = cli_ticks();
    while (cli_ticks() - start < FTP_IDLE) {
        if (!server.control.submitted &&
            NetPassiveBegin(&server.control, server.port, FTP_CONTROL_RING))
            return 0;
        unsigned long peer;
        OSErr e = NetPassivePoll(&server.control, &peer);
        if (!e && ftp_accept_peer(peer))
            return 1;
        if (e != 1)
            NetPassiveClose(&server.control, 1);
        if (!ftp_wait())
            return 0;
    }
    return 0;
}

static int ftp_greet(void) {
    static const telnet_telopt_t options[] = {{-1, 0, 0}};
    server.telnet = telnet_init(options, ftp_event, 0, NULL);
    if (!server.telnet)
        return 0;
    ftp_reply(220, "Clarice FTP ready. Plaintext connection.");
    server.control_tick = cli_ticks();
    return 1;
}

static void ftp_process_line(void) {
    if (server.bad_line) {
        ftp_reset_line();
        ftp_reply(500, "Invalid or oversized command line.");
    } else {
        /* Dispatch may read the control stream to handle ABOR. */
        char command[sizeof server.line];
        size_t length = server.line_used + 1;
        memcpy(command, server.line, length);
        ftp_reset_line();
        ftp_dispatch(command);
        ftp_wipe(command, length);
    }
}

/* Each opportunity advances one control line, a bounded catalog batch or one
 * fork block. Native operations retain their buffers across event-loop turns. */
static int ftp_status(void) {
    if (background->last_error < 0)
        return background->last_error;
    if (background->draining || !server.control.submitted)
        return SERVICE_RETRYING;
    if (server.transferring)
        return SERVICE_TRANSFERRING;
    return server.telnet ? SERVICE_CONNECTED : SERVICE_LISTENING;
}

static void ftp_service_reset(void) {
    background->draining = 1;
    if (server.transferring)
        ftp_end_task(userCanceledErr);
    int d = NetPassiveDetach(&server.data, &background->data, !server.download_closed);
    int c = NetPassiveDetach(&server.control, &background->control,
                             server.control.conn.isOpen || !server.telnet);
    if (d || c) {
        background->last_error = d < 0 ? d : c < 0 ? c : 0;
        return;
    }
    if (server.telnet)
        telnet_free(server.telnet);
    server.telnet = NULL;
    /* Keep only the export, endpoint policy and password digest. */
    server.peer = 0;
    server.binary = server.epsv_only = server.authenticated = server.user_seen =
        server.user_allowed = 0;
    server.attempts = server.quit = server.cancelled = server.aborted = server.download_closed = 0;
    server.control_error = server.control_eof = server.allocation_set = 0;
    server.wire_at = server.wire_count = 0;
    server.rename_from[0] = 0;
    strcpy(server.cwd, "/");
    ftp_reset_line();
    ftp_wipe(server.wire, sizeof server.wire);
    background->queued = background->draining = 0;
}

static int ftp_stop(void) {
    if (!background)
        return 0;
    background->stopping = 1;
    ftp_service_reset();
    if (background->draining)
        return -1;
    ftp_wipe(&server, sizeof server);
    ftp_wipe(background, sizeof *background);
    cli_free(background);
    background = NULL;
    return 0;
}

static void ftp_service_poll(int execute) {
    (void)execute;
    FtpService *bg = background;
    unsigned long now = cli_ticks();
    if ((long)(now - bg->next) < 0)
        return;
    bg->next = now + 1;
    if (bg->draining || bg->stopping) {
        ftp_service_reset();
        return;
    }
    if (!server.telnet) {
        if (!server.control.submitted) {
            int e = NetPassiveBegin(&server.control, server.port, FTP_CONTROL_RING);
            bg->last_error = e;
            if (e) {
                bg->next = now + 60;
                ftp_service_reset();
                return;
            }
        }
        unsigned long peer;
        int e = NetPassivePoll(&server.control, &peer);
        if (e == 1)
            return;
        if (e || !ftp_accept_peer(peer)) {
            bg->last_error = e;
            ftp_service_reset();
            if (e)
                bg->next = now + 60;
            return;
        }
        if (!ftp_greet()) {
            bg->last_error = memFullErr;
            ftp_service_reset();
            bg->next = now + 60;
        }
        return;
    }

    int e = NetOutputPoll(&server.control, &bg->control);
    if (e == 1)
        return;
    if (e || server.control_error || server.control_eof) {
        bg->last_error = e ? e : server.control_error;
        ftp_service_reset();
        return;
    }
    if (bg->queued) {
        server.control_error =
            NetOutputBegin(&server.control, &bg->control, bg->replies, bg->queued);
        bg->queued = 0;
        return;
    }
    if (server.quit) {
        if (server.control.conn.isOpen) {
            server.control_error = NetOutputBegin(&server.control, &bg->control, NULL, 0);
            server.control_tick = now;
        } else if (NetPassivePeerClosed(&server.control) || now - server.control_tick >= 300)
            ftp_service_reset();
        return;
    }
    if (server.transferring) {
        e = ftp_poll_transfer() ? ftp_step_file(&bg->task) : userCanceledErr;
        if (e)
            ftp_end_task(e);
        return;
    }
    if (server.data.submitted && now - server.passive_tick >= FTP_IDLE)
        ftp_reset_data(1);
    int ready = ftp_read_line();
    if (server.download_closed && (ready || now - server.passive_tick >= 300)) {
        server.download_closed = 0;
        ftp_reset_data(0);
    }
    if (server.control_error || server.control_eof)
        return;
    if (ready)
        ftp_process_line();
    /* A partial line can refresh control_tick after this turn began. */
    else if (cli_ticks() - server.control_tick >= FTP_IDLE) {
        ftp_reply(421, "Control connection timed out.");
        server.quit = 1;
    }
}

static int ftp_ports_available(void) {
    if (!cli_service_ports(FTP_SLOT, server.port, server.passive_port))
        return 1;
    errsay("ftpd: FTP is active or a requested port is in use by Telnet.\n");
    return 0;
}

static int ftp_preferences(void) {
    ClariceFTPSettings s = {0};
    if (cli_remote_wire(0, NULL, 0) > 0)
        return 1;
    int result = app_ftp_settings_network(&s, &server.prefix);
    if (result <= 0) {
        ftp_wipe(&s, sizeof s);
        return result < 0;
    }
    if (!s.login.enabled) {
        ftp_wipe(&s, sizeof s);
        return cli_service_stop_slot(FTP_SLOT) ? 1 : 0;
    }
    if (!s.login.password[0] || !server.prefix || server.prefix > 32) {
        ftp_wipe(&s, sizeof s);
        errsay("ftpd: a password and a valid address or network are required.\n");
        return 1;
    }
    ftp_digest(s.login.password, strlen(s.login.password), server.secret);
    ftp_wipe(s.login.password, sizeof s.login.password);
    server.allowed = NetParseIP(s.login.peer);
    server.port = s.login.port;
    server.passive_port = s.data_port;
    server.write_enabled = s.write_enabled;
    server.replace_enabled = s.replace_enabled;
    unsigned long mask;
    if (!server.allowed || server.allowed >= 0xe0000000UL || !server.port || !server.passive_port ||
        server.port == server.passive_port || (server.replace_enabled && !server.write_enabled) ||
        ftp_root_init(&server.root, s.folder) || NetAddress(&server.address, &mask) ||
        !server.address) {
        errsay("ftpd: check the peer, shared folder and MacTCP configuration.\n");
        goto fail;
    }
    if (!ftp_ports_available())
        goto fail;
    background = cli_alloc(sizeof *background);
    if (!background)
        goto fail;
    memset(background, 0, sizeof *background);
    /* Register before opening any stream so failed cleanup always has an
     * owner. A failed passive open is retryable from the service poll. */
    ClariceService callbacks = {ftp_service_poll, ftp_stop};
    if (cli_service_register_status_slot(FTP_SLOT, &callbacks, ftp_status)) {
        ftp_stop();
        return 1;
    }
    server.control.background = server.data.background = 1;
    background->next = cli_ticks();
    return 0;
fail:
    ftp_wipe(server.secret, sizeof server.secret);
    return 1;
}

static const char ftp_help[] =
    "Usage: ftpd --peer IPv4 --password-stdin [OPTIONS] FOLDER\n"
    "       ftpd --preferences\n"
    "\n"
    "On the server: ftpd --preferences (choose a folder, client and password)\n"
    "On the client: ftp clarice@server 2121 (use the configured port)\n"
    "Client default is 21. Type bye at ftp> to disconnect.\n\n"
    "Share one folder with one FTP client. Read-only by default. Log in as clarice.\n"
    "Use a trusted network. Passwords and files travel in clear text.\n"
    "\n"
    "Background:\n"
    "  Use ftpd --preferences or Preferences > FTP to start or stop FTP alone. "
    "Long local commands can pause transfers.\n"
    "  Allow one address or a network such as 192.168.1.0/24. A password is required. "
    "Data connections must come from the same computer as the control connection.\n"
    "  Check with remote status. The remote off command stops FTP, Telnet and Serial. An "
    "active session can prevent shutdown.\n"
    "\n"
    "Foreground:\n"
    "  Use the local terminal. Command-period stops this server.\n"
    "  --peer IPv4\tAllow one client address.\n"
    "  --password-stdin\tRedirect one line of 1 to 127 printable ASCII bytes from a private file.\n"
    "  --port N\tControl port (default 2121).\n"
    "  --data-port N\tPassive data port (default 2122).\n"
    "  --write\tAllow new files, mkdir, same-folder rename and deletion.\n"
    "  --replace\tWith --write, accept an unlocked replacement only after ALLO with its "
    "byte count.\n"
    "\n"
    "Passive mode only. No aliases or links. Use MacBinary for both forks.\n"
    "Idle timeout 30 seconds.\n"
    "\n"
    "Example:\n"
    "  ftpd --peer 192.0.2.1 --password-stdin pub <pw\n"
    "\n"
    "Exit status: 0 normal end, 1 failure, 2 usage, 130 cancelled.\n";

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, ftp_help);
    memset(&server, 0, sizeof server);
    strcpy(server.cwd, "/");
    server.prefix = 32;
    server.port = 2121;
    server.passive_port = 2122;
    if (argc == 2 && !strcmp(argv[1], "--preferences"))
        return ftp_preferences();
    int password_input = 0, i = 1;
    for (; i < argc && argv[i][0] == '-'; ++i) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--")) {
            ++i;
            break;
        }
        if (!strcmp(arg, "--write"))
            server.write_enabled = 1;
        else if (!strcmp(arg, "--replace"))
            server.replace_enabled = 1;
        else if (!strcmp(arg, "--password-stdin"))
            password_input = 1;
        else if (!strcmp(arg, "--peer") && i + 1 < argc)
            server.allowed = NetParseIP(argv[++i]);
        else if ((!strcmp(arg, "--port") || !strcmp(arg, "--data-port")) && i + 1 < argc) {
            unsigned long port;
            if (!ftp_decimal(argv[++i], 65535, &port) || !port) {
                errsay("ftpd: expected a port from 1 to 65535.\n");
                return 2;
            }
            if (!strcmp(arg, "--port"))
                server.port = port;
            else
                server.passive_port = port;
        } else {
            errsay("ftpd: invalid or incomplete option. See ftpd --help.\n");
            return 2;
        }
    }
    if (i + 1 != argc || !server.allowed || !password_input || cli_isatty(0) ||
        server.port == server.passive_port || (server.replace_enabled && !server.write_enabled)) {
        errsay("ftpd: use --help for peer, redirected password and folder requirements.\n");
        return 2;
    }
    if (cli_remote_wire(0, NULL, 0) > 0) {
        errsay("ftpd: start the foreground server from the local terminal.\n");
        return 2;
    }

    if (!ftp_ports_available())
        return 1;
    int e = ftp_root_init(&server.root, argv[i]);
    if (e) {
        errsay("ftpd: export folder is unavailable.\n");
        return 1;
    }
    if (!ftp_password()) {
        errsay("ftpd: expected one password line of 1 to 127 printable ASCII bytes.\n");
        return app_yield() ? 130 : 1;
    }

    int result = 1;
    unsigned long mask;
    if (NetAddress(&server.address, &mask) || !server.address) {
        errsay("ftpd: can't read the MacTCP address.\n");
        goto cleanup;
    }
    errsay(
        "ftpd: plaintext FTP for one allowed peer. Command-period stops the foreground server.\n");
    if (!ftp_accept_control()) {
        if (!server.cancelled)
            errsay("ftpd: unable to accept the configured peer before timeout.\n");
        goto cleanup;
    }
    if (!ftp_greet()) {
        errsay("ftpd: insufficient memory for the FTP control parser.\n");
        goto cleanup;
    }
    while (!server.quit && !server.control_error && !server.control_eof && !server.cancelled) {
        if (server.data.submitted && cli_ticks() - server.passive_tick >= FTP_IDLE)
            ftp_reset_data(1);
        int ready = ftp_read_line();
        if (server.download_closed && (ready || cli_ticks() - server.passive_tick >= 300)) {
            server.download_closed = 0;
            e = NetPassiveClose(&server.data, 0);
            if (e) {
                server.control_error = e;
                break;
            }
        }
        if (ready) {
            ftp_process_line();
        } else if (cli_ticks() - server.control_tick >= FTP_IDLE) {
            ftp_reply(421, "Control connection timed out.");
            server.control_error = commandTimeout;
        } else if (!ftp_wait())
            break;
    }
    result = server.control_error != 0;

cleanup:
    if (server.download_closed) {
        e = NetPassiveClose(&server.data, 0);
        if (e && !server.control_error)
            server.control_error = e;
    } else
        ftp_reset_data(1);
    if (server.telnet)
        telnet_free(server.telnet);
    e = NetPassiveClose(&server.control, server.control_error || server.cancelled);
    ftp_wipe(server.secret, sizeof server.secret);
    ftp_wipe(server.wire, sizeof server.wire);
    ftp_wipe(server.line, sizeof server.line);
    if (server.control_error && server.control_error != userCanceledErr) {
        char diagnostic[72];
        snprintf(diagnostic, sizeof diagnostic, "ftpd: control connection ended (Mac error %d).\n",
                 server.control_error);
        errsay(diagnostic);
    }
    if (server.cancelled || server.control_error == userCanceledErr || e == userCanceledErr)
        return 130;
    return result || e ? 1 : 0;
}
