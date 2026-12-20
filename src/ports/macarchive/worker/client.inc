#include "protocol.h"
#include "launch.inc"

typedef struct {
    const char *root;
    char path[256];
    Entry entry;
    uint32_t lengths[2];
    short refs[2];
    int action, active, folder;
} Destination;

static int close_member(Destination *out, int error) {
    for (int i = 0; i < 2; i++)
        if (out->refs[i] != -1) {
            error = close_ref(out->refs[i], error);
            out->refs[i] = -1;
        }
    out->active = 0;
    return error;
}

/* Existing directories are allowed only when created by this invocation.
 * Check after each handoff before opening a fork or applying metadata. */
static int check_owned(const char *path, int folder) {
    CInfoPBRec cat;
    int e = info(path, &cat);
    if (e)
        return e;
    for (Owned *item = owned; item; item = item->previous) {
        if (item->id == (uint32_t)cat.hFileInfo.ioDirID && same_name(item->path, path) &&
            folder == isdir(&cat))
            return 0;
    }
    return fBsyErr;
}

static void member_info(Entry *f, const Member *m) {
    put32(f->finder, m->type);
    put32(f->finder + 4, m->creator);
    f->flags = m->flags;
    f->created = m->created;
    f->modified = m->modified;
}

static int begin_member(Destination *out, const Member *m) {
    if (out->active || !m->length || m->length > 255 || m->folder > 1)
        return paramErr;
    out->active = 1;
    out->folder = m->folder;
    member_info(&out->entry, m);
    for (int i = 0; i < 2; i++) {
        out->entry.length[i] = m->sizes[i];
        out->lengths[i] = 0;
    }
    member_total = 0;
    if (!m->folder) {
        file_count++;
        member_start = unpacked;
        if (m->sizes[0] <= INT32_MAX && m->sizes[1] <= INT32_MAX)
            member_total = m->sizes[0] + m->sizes[1];
    }
    int extract = out->action == MX_EXTRACT;
    strcpy(out->path, extract ? out->root : "");
    int e = extract ? check_owned(out->path, 1) : 0;
    unsigned start = 0;
    for (unsigned i = 0; !e && i <= m->length; i++) {
        if (i < m->length && m->name[i] != '/') {
            if (!m->name[i] || (m->utf8 && m->name[i] >= 128))
                return bdNamErr;
            continue;
        }
        if (i == start || i - start > 31)
            return bdNamErr;
        char part[32];
        memcpy(part, m->name + start, i - start);
        part[i - start] = 0;
        if (!strcmp(part, ".") || !strcmp(part, ".."))
            return bdNamErr;
        /* MacExtract escapes a literal Mac slash as colon within a component.
         * There must never be a native separator inside a name. */
        for (char *s = part; *s; s++)
            if (*s == ':')
                *s = '/';
        e = child(out->path, part);
        if (!e && extract) {
            int folder = i < m->length || m->folder;
            e = create_owned(out->path, folder, m->type, m->creator);
            if (e == dupFNErr && folder)
                e = check_owned(out->path, 1);
        }
        start = i + 1;
    }
    if (!e && out->action == MX_LIST)
        e = list_name(out->path, m->folder);
    return e;
}
static int accept_packet(Destination *out, short job, const Frame *p) {
    if (p->kind == MX_BEGIN || p->kind == MX_INFO) {
        Member m;
        if (p->length != sizeof m)
            return paramErr;
        int e = exchange_io(job, DATA_AT, &m, sizeof m, 0);
        if (e)
            return e;
        if (p->kind == MX_BEGIN)
            return begin_member(out, &m);
        if (!out->active)
            return paramErr;
        member_info(&out->entry, &m);
        return 0;
    }
    if (!out->active)
        return paramErr;
    int extract = out->action == MX_EXTRACT;
    if (p->kind == MX_END) {
        if (p->length)
            return paramErr;
        int e = close_member(out, 0);
        if (e || !extract || out->folder)
            return e;
        for (int i = 0; i < 2; i++)
            if (out->entry.length[i] != UINT32_MAX && out->lengths[i] != out->entry.length[i])
                return ioErr;
        e = check_owned(out->path, 0);
        return e ? e : metadata(out->path, &out->entry);
    }
    if (!extract || out->folder || (p->kind != MX_DATA && p->kind != MX_RESOURCE) || !p->length ||
        p->length > MX_LIMIT)
        return paramErr;
    int fork = p->kind == MX_RESOURCE;
    if (out->lengths[fork] > (uint32_t)INT32_MAX - p->length)
        return paramErr;
    if (out->refs[fork] < 0) {
        int e = check_owned(out->path, 0);
        if (!e)
            e = cli_native_open(out->path, fork, 1, &out->refs[fork]);
        if (e)
            return e;
    }
    for (unsigned i = 0; i < p->length;) {
        unsigned n = p->length - i;
        if (n > sizeof buffer)
            n = sizeof buffer;
        int e = exchange_io(job, DATA_AT + i, buffer, n, 0);
        if (!e)
            e = write_exact(out->refs[fork], buffer, n);
        if (e)
            return e;
        i += n;
    }
    out->lengths[fork] += p->length;
    return 0;
}

static int receive_archive(short job, short reply, const Request *req, const char *dir) {
    Destination out = {.root = dir, .refs = {-1, -1}, .action = req->action};
    MxControl ctl = {.ticket = req->ticket, .heartbeat = req->ticket};
    uint32_t last = cli_ticks() - 2, seen = req->ticket;
    int result = 0;
    for (;;) {
        if (poll_input() && !result)
            result = userCanceledErr;
        /* The shell stops pumping once cancellation is latched. Let the
         * helper observe stop and close its handle before cleanup. */
        if (cancelled) {
            EventRecord event;
            WaitNextEvent(0, &event, 0, NULL);
        }
        uint32_t now = cli_ticks();
        if (now - last < 2)
            continue;
        last = now;
        Frame p;
        int e = exchange_io(reply, FRAME_AT, &p, sizeof p, 0);
        if (e || p.ticket != req->ticket || now - seen > 1800) {
            if (!result)
                result = e ? e : ioErr;
            break;
        }
        int send = now - ctl.heartbeat >= 30 || (result && !ctl.stop);
        if (p.seq) {
            seen = p.heartbeat;
            if (p.consumed <= req->size)
                archive_read = p.consumed;
            if (test_only)
                unpacked = p.tested;
            if (p.kind == MX_DONE) {
                if (!result && p.error == -8)
                    cancelled = 1;
                if (!result && p.error) {
                    if (!cancelled) {
                        const char *reason;
                        switch (p.error) {
                            case -1:
                                reason = "unrecognized archive";
                                break;
                            case -2:
                                reason = "read or seek failed";
                                break;
                            case -3:
                                reason = "insufficient worker memory";
                                break;
                            case -4:
                                reason = "checksum mismatch";
                                break;
                            case -5:
                                reason = "truncated archive";
                                break;
                            case -7:
                            case -12:
                                reason = "encrypted archive";
                                break;
                            case -11:
                                reason = "multiple volumes required";
                                break;
                            default:
                                reason = "unsupported or damaged archive";
                                break;
                        }
                        char msg[100];
                        snprintf(msg, sizeof msg, "macarchive: %s (MacExtract %d)\n", reason,
                                 p.error);
                        errsay(msg);
                        worker_error = 1;
                    }
                    result = cancelled ? userCanceledErr : p.error == -3 ? memFullErr : paramErr;
                }
                if (!result && (p.seq != ctl.ack + 1 || !ctl.ack || out.active))
                    result = ioErr;
                break;
            }
            if (p.seq != ctl.ack && !result) {
                if (p.seq != ctl.ack + 1 || ((p.kind == MX_READY) != (ctl.ack == 0)))
                    result = ioErr;
                else if (p.kind != MX_READY)
                    result = accept_packet(&out, reply, &p);
                ctl.ack = p.seq;
                send = 1;
            }
        }
        if (send) {
            ctl.stop = !!result;
            ctl.heartbeat = cli_ticks();
            e = exchange_io(job, CONTROL_AT, &ctl, sizeof ctl, 1);
            if (e) {
                if (!result)
                    result = e;
                break;
            }
        }
    }
    return close_member(&out, result);
}

/* A shared writable HFS fork is unsafe here. Allocate both extents before
 * launch. The application writes only the reply. Neither writer extends
 * its file while the second application has the other reference open. */
typedef struct {
    char path[256];
    uint32_t id;
    short ref, volume;
} Mailbox;

static int create_mailbox(Mailbox *box, const char *app, const char *leaf, long bytes) {
    CInfoPBRec cat;
    int e = job_name(app, box->path, leaf);
    if (!e)
        e = update_volume(box->path, &box->volume);
    if (e)
        return e;
    unsigned char name[256];
    update_pstr(name, box->path);
    e = HCreate(box->volume, 0, name, 'CaMx', 'DATA');
    if (e)
        return e;
    e = update_info(box->path, &cat);
    if (e) {
        /* Without an identity we must not delete a replacement by name. */
        errsay("Cannot verify the new archive exchange file. Retained beside the helper.\n");
        return e;
    }
    box->id = cat.hFileInfo.ioDirID;
    e = HOpen(box->volume, 0, name, fsWrPerm, &box->ref);
    if (!e)
        e = SetEOF(box->ref, bytes);
    if (!e)
        e = check_exchange(box->ref, box->id, box->volume, bytes);
    return e;
}
static int remove_mailbox(Mailbox *box, int result) {
    if (box->ref != -1)
        result = close_ref(box->ref, result);
    if (!box->id)
        return result;
    CInfoPBRec cat;
    int e = update_info(box->path, &cat);
    if (!e) {
        unsigned char name[256];
        update_pstr(name, box->path);
        e = cat.hFileInfo.ioVRefNum == box->volume && box->id == (uint32_t)cat.hFileInfo.ioDirID
                ? HDelete(box->volume, 0, name)
                : fBsyErr;
    }
    if (e)
        errsay("Archive exchange file retained beside the helper.\n");
    return result ? result : e;
}

static int multifinder(void) {
    return NGetTrapAddress(0xa88f, 1) != NGetTrapAddress(0xa89f, 1);
}

/* Automatic launches are restricted to matching applications installed
 * in the existing settings directory. Build a native path from the root
 * to avoid following pseudo-filesystem links or searching PATH. */
static int locate_worker(const char *explicit_path, int large, char *path, CInfoPBRec *app) {
    int e;
    if (explicit_path)
        e = resolve(explicit_path, path);
    else {
        e = resolve("/", path);
        const char *leaf = large ? "etc:clarice:ArchiveWorker1M" : "etc:clarice:ArchiveWorker";
        if (!e) {
            size_t n = strlen(path);
            if (!n || path[n - 1] != ':' || n + strlen(leaf) > 255)
                return bdNamErr;
            strcat(path, leaf);
        }
    }
    if (!e)
        e = update_info(path, app);
    if (e)
        return e;
    const FInfo *finder = &app->hFileInfo.ioFlFndrInfo;
    if (isdir(app) || finder->fdType != 'APPL')
        return paramErr;
    if (!explicit_path)
        return finder->fdCreator == (large ? 'CaM1' : 'CaM5') ? 0 : paramErr;
    return finder->fdCreator == 'CaMx' || finder->fdCreator == 'CaM1' || finder->fdCreator == 'CaM5'
               ? 0
               : paramErr;
}

static int start_worker(const char *path, const CInfoPBRec *app, const char *src,
                        const CInfoPBRec *cat, const char *dir, int action) {
    Request req = {.magic = MX_MAGIC,
                   .ticket = cli_ticks(),
                   .id = cat->hFileInfo.ioDirID,
                   .size = cat->hFileInfo.ioFlLgLen,
                   .modified = cat->hFileInfo.ioFlMdDat,
                   .action = action};
    int e = update_volume(src, &req.volume);
    if (e)
        return e;
    strcpy(req.input, src);
    Mailbox job = {.ref = -1}, reply = {.ref = -1};
    e = create_mailbox(&job, path, MX_JOB, CONTROL_AT + sizeof(MxControl));
    if (!e)
        e = create_mailbox(&reply, path, MX_REPLY, DATA_AT + MX_LIMIT);
    req.reply_id = reply.id;
    MxControl ctl = {.ticket = req.ticket, .heartbeat = req.ticket};
    Frame initial = {.ticket = req.ticket};
    if (!e)
        e = exchange_io(job.ref, 0, &req, sizeof req, 1);
    if (!e)
        e = exchange_io(job.ref, CONTROL_AT, &ctl, sizeof ctl, 1);
    if (!e)
        e = exchange_io(reply.ref, FRAME_AT, &initial, sizeof initial, 1);
    if (!e) {
        e = FSClose(reply.ref);
        reply.ref = -1;
    }
    if (!e)
        e = update_open(reply.path, 0, 0, &reply.ref);
    if (!e)
        e = check_exchange(reply.ref, reply.id, reply.volume, DATA_AT + MX_LIMIT);
    if (!e)
        e = launch_worker(path, app);
    if (!e)
        e = receive_archive(job.ref, reply.ref, &req, dir);
    e = remove_mailbox(&reply, e);
    return remove_mailbox(&job, e);
}

static int run_worker(const char *worker, const char *src, const CInfoPBRec *cat, const char *dir,
                      int action) {
    if (!multifinder()) {
        errsay("ArchiveWorker requires MultiFinder.\n");
        return paramErr;
    }
    char path[PATH_CAP];
    CInfoPBRec app;
    int e = locate_worker(worker, 0, path, &app);
    /* Apply the local MacBinary policy before an explicit worker handoff.
     * AppleSingle and AppleDouble also start with zero, followed by 05 16. */
    if (!e && cat->hFileInfo.ioFlLgLen >= 128) {
        short ref;
        e = cli_native_open(src, 0, 0, &ref);
        if (e)
            return e;
        long got = 128;
        e = cli_native_read(ref, buffer, &got);
        e = close_ref(ref, e ? e : got == 128 ? 0 : ioErr);
        if (!e && !buffer[0] && buffer[1] && buffer[1] <= 63 &&
            !(buffer[1] == 5 && buffer[2] == 0x16 && (buffer[3] == 0 || buffer[3] == 7))) {
            Entry f = {0};
            uint32_t lengths[4];
            unsigned pads[4];
            macbinary_input = 1;
            e = macbinary_layout(buffer, cat->hFileInfo.ioFlLgLen, &f, lengths, pads);
        }
    }
    return e ? e : start_worker(path, &app, src, cat, dir, action);
}
