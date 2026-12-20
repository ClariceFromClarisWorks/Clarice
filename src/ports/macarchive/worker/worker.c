/* Decode only. The calling CLX owns all naming, HFS writes and publication.
 * An unacknowledged request, including double-clicking this APPL, does no work. */
#include <Multiverse.h>
#include <macextract.h>
#include <stdlib.h>
#include "../../../update/identity.h"
#include "protocol.h"

static Request request;
static Frame packet;
static short job, reply, source;
static uint32_t position, last_event, last_check;
static int stopped, failed;
static unsigned char block[MX_LIMIT];
static unsigned used;
static int stream;

static int send_frame(int kind, void *data, unsigned size, int status) {
    if (failed || stopped)
        return -1;
    packet.seq++;
    packet.kind = kind;
    packet.length = size;
    packet.error = status;
    packet.heartbeat = TickCount();
    if ((size && exchange_io(reply, DATA_AT, data, size, 1)) ||
        exchange_io(reply, FRAME_AT, &packet, sizeof packet, 1)) {
        failed = 1;
        return -1;
    }
    return 0;
}

/* WaitNextEvent gives the foreground its turn even when no input arrives.
 * Do not touch the exchange file on every byte-sized decoder callback. */
static int service(int wait) {
    while (!failed && !stopped) {
        uint32_t now = TickCount();
        if (!wait && now - last_event < 2)
            return 1;
        EventRecord ev;
        last_event = now;
        if (WaitNextEvent(everyEvent, &ev, wait ? 1 : 0, NULL)) {
            if (ev.what == keyDown && (((ev.modifiers & cmdKey) && (ev.message & 255) == '.') ||
                                       (ev.message & 255) == 3)) {
                stopped = 1;
                break;
            }
            if (ev.what == mouseDown) {
                WindowPtr w;
                if (FindWindow(ev.where, &w) == inSysWindow)
                    SystemClick(&ev, w);
            }
        }
        now = TickCount();
        if (!wait && now - last_check < 8)
            return 1;
        last_check = now;
        MxControl c;
        if (exchange_io(job, CONTROL_AT, &c, sizeof c, 0) || c.ticket != request.ticket ||
            now - c.heartbeat > 1800) {
            failed = 1;
            break;
        }
        if (c.stop) {
            stopped = 1;
            break;
        }
        if (wait && c.ack != packet.seq)
            continue;
        if (now - packet.heartbeat >= 30) {
            packet.heartbeat = now;
            if (exchange_io(reply, FRAME_AT, &packet, sizeof packet, 1)) {
                failed = 1;
                break;
            }
        }
        return 1;
    }
    return 0;
}

static int message(int kind, void *data, unsigned size) {
    return send_frame(kind, data, size, 0) || !service(1) ? -1 : 0;
}

static int32_t read_bytes(void *ctx, void *buf, int32_t len) {
    if (len < 0 || !service(0))
        return -1;
    if ((uint32_t)len > request.size - position)
        len = request.size - position;
    if (!len)
        return 0;
    long n = len;
    if (FSRead(source, &n, buf) || n != len)
        return -1;
    position += n;
    if (position > packet.consumed)
        packet.consumed = position;
    return n;
}
static int seek_bytes(void *ctx, unc_off_t at) {
    if (at > request.size || !service(0) || (at != position && SetFPos(source, fsFromStart, at)))
        return -1;
    position = at;
    return 0;
}
static unc_off_t tell_bytes(void *ctx) {
    return position;
}
static unc_off_t file_size(void *ctx) {
    return request.size;
}
static void *allocate(void *ctx, uint32_t n) {
    return n > 0x7fffffffUL ? NULL : malloc(n);
}
static void release(void *ctx, void *p) {
    free(p);
}
static int progress(void *ctx, uint32_t n, uint32_t total) {
    return service(0);
}
static int flush_data(void) {
    unsigned n = used;
    used = 0;
    return n ? message(stream, block, n) : 0;
}
static int write_bytes(void *ctx, UncFork fork, const void *p, int32_t len) {
    const unsigned char *s = p;
    int kind = fork == UNC_FORK_DATA ? MX_DATA : MX_RESOURCE;
    if (len < 0 || !service(0))
        return -1;
    /* Test goes through the same decode path, but no fork bytes reach the
     * mailbox. Report actual decompressed volume on the next heartbeat. */
    if (request.action == MX_TEST) {
        if ((uint32_t)len > UINT32_MAX - packet.tested)
            packet.tested = UINT32_MAX;
        else
            packet.tested += len;
        return 0;
    }
    if (stream != kind && flush_data())
        return -1;
    stream = kind;
    while (len) {
        unsigned n = sizeof block - used;
        if (n > (unsigned)len)
            n = len;
        memcpy(block + used, s, n);
        used += n;
        s += n;
        len -= n;
        if (used == sizeof block && flush_data())
            return -1;
    }
    return 0;
}
static int member(const UncEntryInfo *entry, int kind) {
    if (entry->name_truncated || entry->name_len > 255 || flush_data())
        return -1;
    Member m = {.type = entry->type,
                .creator = entry->creator,
                .flags = entry->finder_flags,
                .created = entry->create_date,
                .modified = entry->mod_date,
                .sizes = {entry->data_size, entry->rsrc_size},
                .folder = entry->is_dir,
                .utf8 = entry->name_utf8,
                .length = entry->name_len};
    memcpy(m.name, entry->name, m.length);
    return message(kind, &m, sizeof m);
}
static int begin(void *ctx, const UncEntryInfo *entry) {
    return member(entry, MX_BEGIN);
}
static int late_info(void *ctx, const UncEntryInfo *entry) {
    return member(entry, MX_INFO);
}
static int entry_error;
static int finish(void *ctx, int status) {
    if (status) {
        entry_error = status;
        return -1;
    }
    return flush_data() ? -1 : message(MX_END, NULL, 0);
}

static int decode(void) {
    UncIO io = {NULL, read_bytes, seek_bytes, tell_bytes, file_size};
    UncAlloc alloc = {NULL, allocate, release};
    UncSink sink = {NULL, begin, write_bytes, finish, NULL, late_info};
    UncProgress prog = {NULL, progress};
    char *leaf = strrchr(request.input, ':') + 1, *suffix = strrchr(leaf, '.');
    UncOptions opt = {.list_only = request.action == MX_LIST,
                      .name_hint = (uint8_t *)leaf,
                      .name_hint_len =
                          suffix && suffix != leaf ? (size_t)(suffix - leaf) : strlen(leaf)};
    UncFormat format = unc_sniff(&io);
    if (format == UNC_FORMAT_UNKNOWN)
        return UNC_ERR_FORMAT;
    /* A valid CRC does not make a damaged version III signature valid.
     * The engine otherwise accepts this as version II. Keep the same
     * signature check as the ordinary command before starting any entry. */
    if (format == UNC_FORMAT_MACBINARY) {
        unsigned char header[128];
        if (seek_bytes(NULL, 0) || read_bytes(NULL, header, sizeof header) != sizeof header)
            return UNC_ERR_TRUNCATED;
        if (header[122] == 130 && (header[123] != 129 || memcmp(header + 102, "mBIN", 4)))
            return UNC_ERR_FORMAT;
    }
    if (format == UNC_FORMAT_SITSEG || format == UNC_FORMAT_ZIPSEG || format == UNC_FORMAT_DDSEG)
        return UNC_ERR_SEGMENTED;
    int result = unc_extract_as(format, &io, &sink, &alloc, &prog, &opt);
    return entry_error ? entry_error : result;
}

static int run(void) {
    CInfoPBRec cat;
    short v;
    if (update_volume(request.input, &v) || v != request.volume ||
        update_info(request.input, &cat) || cat.hFileInfo.ioDirID != request.id ||
        cat.hFileInfo.ioFlMdDat != request.modified || cat.hFileInfo.ioFlLgLen != request.size ||
        update_open(request.input, 0, 0, &source))
        return UNC_ERR_IO;
    int rc = decode();
    if (FSClose(source) && !rc)
        rc = UNC_ERR_IO;
    return rc;
}

int main(void) {
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    char app[256], path[256];
    unsigned char name[256];
    short v;
    if (update_application_path(app) || job_name(app, path, MX_JOB) || update_volume(path, &v))
        return 1;
    update_pstr(name, path);
    if (HOpen(v, 0, name, fsRdPerm, &job))
        return 1;
    int rc = UNC_ERR_IO;
    if (!exchange_io(job, 0, &request, sizeof request, 0) && request.magic == MX_MAGIC &&
        TickCount() - request.ticket < 1800 && memchr(request.input, 0, sizeof request.input) &&
        strchr(request.input, ':') && request.action >= MX_LIST && request.action <= MX_EXTRACT) {
        CInfoPBRec rec;
        if (!job_name(app, path, MX_REPLY) && !update_info(path, &rec) &&
            rec.hFileInfo.ioFlFndrInfo.fdType == 'DATA' &&
            rec.hFileInfo.ioFlFndrInfo.fdCreator == 'CaMx' && !update_open(path, 0, 1, &reply)) {
            if (!check_exchange(reply, request.reply_id, v, DATA_AT + MX_LIMIT)) {
                packet.ticket = request.ticket;
                if (!message(MX_READY, NULL, 0))
                    rc = run();
                if (!failed) {
                    if (stopped)
                        rc = UNC_ERR_ABORTED;
                    stopped = 0;
                    send_frame(MX_DONE, NULL, 0, rc);
                }
            }
            FSClose(reply);
        }
    }
    FSClose(job);
    return rc ? 1 : 0;
}
