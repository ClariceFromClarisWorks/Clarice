/* A single local MultiFinder job. The parent writes the data fork and the
 * worker writes the resource fork. Publish payload before sequence number.
 * The ready challenge must be answered before any AWK program can run. */
#include <Events.h>
#include <Multiverse.h>
#include "worker-io.h"
enum { AW_READY = 3, AW_EXIT, AW_PULSE, AW_BLOCK = 2048, AW_ARGS = 16384 };
typedef struct {
    uint32_t build, ticket;
    long image;
    unsigned long modified;
    short volume, argc, tty;
    char cwd[PATH_CAP], words[AW_ARGS];
} AwJob;
typedef struct {
    uint32_t ticket, sequence, challenge;
    short op, count;
} AwFrame;
enum { AW_CTL = sizeof(AwJob), AW_INPUT = AW_CTL + sizeof(AwFrame) };
static int aw_path(char *out, const char *leaf) {
    return snprintf(out, 256, "%setc:clarice:%s", root_path, leaf) >= 256 ? bdNamErr : 0;
}
static int aw_image(AwJob *j, int check) {
    char path[PATH_CAP];
    CInfoPBRec c;
    if (native_path("/bin/awk", path) || update_info(path, &c))
        return paramErr;
    if (check)
        return j->volume != c.hFileInfo.ioVRefNum || j->image != c.hFileInfo.ioDirID ||
               j->modified != c.hFileInfo.ioFlMdDat;
    j->volume = c.hFileInfo.ioVRefNum;
    j->image = c.hFileInfo.ioDirID;
    j->modified = c.hFileInfo.ioFlMdDat;
    return 0;
}
#ifdef CLARICE_AWK_WORKER
static short aw_in = -1, aw_out = -1;
static AwFrame aw_request, aw_ack;
static unsigned long aw_last;
static int aw_failed, aw_interrupted;
static void aw_yield(void) {
    EventRecord ev;
    if (WaitNextEvent(keyDownMask, &ev, 1, NULL)) {
        int key = ev.message & charCodeMask;
        if (key == 3 || ((ev.modifiers & cmdKey) && key == '.'))
            aw_interrupted = 1;
    }
}
static int aw_send(int op, void *bytes, short n) {
    if (aw_failed)
        return -1;
    aw_request.op = op;
    aw_request.count = n;
    aw_request.sequence++;
    if ((op == 1 || op == 2) && exchange_io(aw_out, sizeof(AwFrame), bytes, n, 1))
        goto fail;
    if (exchange_io(aw_out, 0, &aw_request, sizeof aw_request, 1))
        goto fail;
    if (op == AW_EXIT)
        return 0;
    unsigned long start = TickCount();
    for (;;) {
        aw_yield();
        if (exchange_io(aw_in, AW_CTL, &aw_ack, sizeof aw_ack, 0) ||
            aw_ack.ticket != aw_request.ticket || TickCount() - start > 3600)
            goto fail;
        if (aw_ack.sequence != aw_request.sequence)
            continue;
        if (aw_ack.challenge != aw_request.challenge || aw_ack.op < 0 || aw_ack.count < 0 ||
            aw_ack.count > n)
            goto fail;
        if (op == 0 && aw_ack.count && exchange_io(aw_in, AW_INPUT, bytes, aw_ack.count, 0))
            goto fail;
        aw_last = TickCount();
        return aw_ack.count;
    }
fail:
    aw_failed = 1;
    return -1;
}
int awk_worker_poll(void) {
    if (!aw_failed && TickCount() - aw_last >= 15)
        aw_send(AW_PULSE, NULL, 0);
    return aw_failed || aw_interrupted;
}
long awk_worker_io(int fd, void *data, unsigned long count) {
    if (fd < 0 || fd > 2)
        return -1;
    unsigned long used = 0;
    while (used < count) {
        short n = count - used > AW_BLOCK ? AW_BLOCK : count - used;
        int got = aw_send(fd, (char *)data + used, n);
        if (got < 0)
            return -1;
        used += got;
        if (!fd || got < n)
            break;
    }
    return used;
}
static int aw_execute(AwJob *j) {
    char *args[129], native[PATH_CAP], canonical[PATH_CAP];
    if (j->build != CLARICE_AWK_BUILD || j->argc < 2 || j->argc > 128 || j->words[AW_ARGS - 1] ||
        j->cwd[PATH_CAP - 1] || aw_image(j, 1) || resolve_directory(j->cwd, native, canonical))
        return 126;
    apply_directory(native, canonical);
    input_ref = j->tty & 1 ? -1 : 0;
    output_ref = j->tty & 2 ? -1 : 0;
    error_ref = j->tty & 4 ? -3 : 0;
    sh_env_defaults = 0;
    char *p = j->words, *end = p + AW_ARGS;
    for (int i = 0; i < j->argc; i++) {
        if (p >= end)
            return 126;
        args[i] = p;
        p += strlen(p) + 1;
    }
    args[j->argc] = NULL;
    if (strcmp(args[0], "/bin/awk"))
        return 126;
    while (p < end && *p) {
        if (env_set(p))
            return 126;
        p += strlen(p) + 1;
    }
    return module_load("/bin/awk", j->argc, args, 1);
}
int awk_worker_main(void) {
    InstallLocations locations;
    char path[256];
    if (locations_load(&locations))
        return 1;
    strcpy(root_path, locations.data);
    AwJob *j = malloc(sizeof *j);
    int rc = 126;
    /* Opening the application from Finder must never write to an unrelated
       file or execute a stale exchange without a live acknowledgement. */
    CInfoPBRec c;
    AwFrame initial;
    if (j && !aw_path(path, "AWK Exchange") && !update_info(path, &c) &&
        !(c.hFileInfo.ioFlAttrib & 16) && c.hFileInfo.ioFlFndrInfo.fdType == 'DATA' &&
        c.hFileInfo.ioFlFndrInfo.fdCreator == 'CAWK' &&
        c.hFileInfo.ioFlLgLen == AW_INPUT + AW_BLOCK &&
        c.hFileInfo.ioFlRLgLen == sizeof initial + AW_BLOCK && !update_open(path, 0, 0, &aw_in) &&
        !exchange_io(aw_in, 0, j, sizeof *j, 0) && j->build == CLARICE_AWK_BUILD &&
        !exchange_io(aw_in, AW_CTL, &initial, sizeof initial, 0) && initial.ticket == j->ticket &&
        !initial.sequence && !update_open(path, 1, 1, &aw_out)) {
        aw_request.ticket = j->ticket;
        aw_request.challenge = TickCount() | 1;
        if (!aw_send(AW_READY, NULL, 0)) {
            rc = aw_execute(j);
            aw_send(AW_EXIT, NULL, aw_interrupted ? 130 : rc);
        }
    }
    if (aw_in >= 0)
        FSClose(aw_in);
    if (aw_out >= 0)
        FSClose(aw_out);
    free(j);
    return rc;
}
#endif
#ifdef CLARICE_AWK_CLIENT
#include "awk-compat.h"
#include "ports/macarchive/worker/launch.inc"

static int aw_verify(const char *path, CInfoPBRec *cat) {
    short ref;
    if (update_info(path, cat) || cat->hFileInfo.ioFlAttrib & 16 ||
        cat->hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        cat->hFileInfo.ioFlFndrInfo.fdCreator != 'CAWK' || cat->hFileInfo.ioFlLgLen ||
        (cat->hFileInfo.ioFlRLgLen != AW_SIZE && cat->hFileInfo.ioFlRLgLen != AW_2209_SIZE) ||
        update_open(path, 1, 0, &ref))
        return -1;
    UpdateCRC32 crc;
    update_crc32_init(&crc);
    unsigned char block[4096];
    long size = cat->hFileInfo.ioFlRLgLen;
    long left = size;
    while (left) {
        long n = left > 4096 ? 4096 : left;
        if (FSRead(ref, &n, block) || n <= 0 || app_yield())
            break;
        /* The Resource Manager owns bytes 16 through 127. Match the installer. */
        if (left == size) {
            if (n < 128)
                break;
            update_crc32_bytes(&crc, block, 16);
            update_crc32_bytes(&crc, block + 128, n - 128);
        } else
            update_crc32_bytes(&crc, block, n);
        left -= n;
    }
    if (FSClose(ref) || left)
        return -1;
    uint32_t sum = update_crc32_sum(&crc);
    return !((size == AW_SIZE && sum == AW_CRC) ||
             (size == AW_2209_SIZE && sum == AW_2209_CRC));
}

/* Forward the original streams on demand. No consumption before admission
 * and no fallback after launch, even if the worker fails to respond. */
static int aw_wait(short job, short reply, uint32_t ticket) {
    AwFrame ack = {0}, msg;
    unsigned char buf[AW_BLOCK];
    unsigned long last = TickCount();
    int stop = 0;
    for (;;) {
        if (app_yield())
            stop = 130;
        if (TickCount() - last > 3600) {
            errsay("awk: worker timed out; not retried\n");
            return stop ? stop : 126;
        }
        if (exchange_io(reply, 0, &msg, sizeof msg, 0))
            return 126;
        if (!msg.sequence || msg.sequence == ack.sequence)
            continue;
        if (msg.ticket != ticket || msg.sequence != ack.sequence + 1 ||
            (!ack.sequence ? msg.op != AW_READY : msg.challenge != ack.challenge))
            return 126;
        last = TickCount();
        if (msg.op == AW_EXIT)
            return stop ? stop : msg.count;
        if (msg.count < 0 || msg.count > AW_BLOCK)
            return 126;
        ack = msg;
        if (!stop) {
            long n = msg.count;
            if (msg.op == 0) {
                n = cli_read(0, buf, n);
                if (n > 0 && exchange_io(job, AW_INPUT, buf, n, 1))
                    return 126;
            } else if (msg.op == 1 || msg.op == 2) {
                if (exchange_io(reply, sizeof msg, buf, n, 0))
                    return 126;
                n = cli_write(msg.op, buf, n);
                if (n != msg.count)
                    stop = 1;
            } else if (msg.op != AW_READY && msg.op != AW_PULSE)
                return 126;
            if (n < 0)
                stop = 1;
            ack.count = n;
        }
        if (stop)
            ack.op = -1;
        if (exchange_io(job, AW_CTL, &ack, sizeof ack, 1))
            return 126;
        if (stop)
            return stop;
    }
}

static int aw_run(AwJob *j) {
    char path[256], app[256];
    short vol, job = -1, reply = -1;
    CInfoPBRec cat, box, now;
    unsigned char name[256];
    if (app_yield())
        return 130;
    if (aw_path(app, "AwkWorker") || aw_verify(app, &cat)) {
        if (app_yield())
            return 130;
        errsay("awk: matching AwkWorker unavailable or damaged\n");
        return 126;
    }
    if (aw_path(path, "AWK Exchange") || update_volume(path, &vol))
        return 126;
    update_pstr(name, path);
    if (HCreate(vol, 0, name, 'CAWK', 'DATA')) {
        errsay("awk: cannot create AWK Exchange; check for an active job\n");
        return 126;
    }
    if (update_info(path, &box))
        return 126;
    AwFrame zero = {0};
    zero.ticket = j->ticket;
    int rc = 126;
    if (!update_open(path, 0, 1, &job) && !SetEOF(job, AW_INPUT + AW_BLOCK) &&
        !exchange_io(job, 0, j, sizeof *j, 1) && !exchange_io(job, AW_CTL, &zero, sizeof zero, 1) &&
        !update_open(path, 1, 1, &reply)) {
        int e = SetEOF(reply, sizeof zero + AW_BLOCK);
        if (!e)
            e = exchange_io(reply, 0, &zero, sizeof zero, 1);
        int closed = FSClose(reply);
        reply = -1;
        if (!e && !closed && !update_open(path, 1, 0, &reply) && !launch_worker(app, &cat))
            rc = aw_wait(job, reply, j->ticket);
        else
            errsay("awk: cannot launch worker; check available memory\n");
    }
    if (job >= 0) {
        /* The worker has copied the request. Drop exported values even if an
  * open handle prevents immediate deletion of the exchange. */
        if (SetEOF(job, 0) && !rc)
            rc = 1;
        if (FSClose(job) && !rc)
            rc = 1;
    }
    if (reply >= 0)
        FSClose(reply);
    unsigned long start = TickCount();
    int e;
    do {
        if (update_info(path, &now) || now.hFileInfo.ioDirID != box.hFileInfo.ioDirID ||
            now.hFileInfo.ioVRefNum != vol) {
            e = fBsyErr;
            break;
        }
        e = HDelete(vol, 0, name);
        if (e != fBsyErr)
            break;
        EventRecord ev;
        WaitNextEvent(0, &ev, 1, NULL);
    } while (TickCount() - start < 300);
    if (e) {
        errsay("awk: AWK Exchange retained; check worker before removal\n");
        if (!rc)
            rc = 1;
    }
    return rc;
}

static int awk_dispatch(int n, char **v, const char *native, short ref) {
    if (ref < 0) {
        errsay("awk: installed interpreter unavailable\n");
        return 126;
    }
    int rc = 126;
    AwJob *j = NULL;
    char fixed[PATH_CAP];
    if (session_io || NGetTrapAddress(0xa88f, 1) == NGetTrapAddress(0xa89f, 1)) {
        errsay("awk: --worker requires local MultiFinder\n");
        goto finish;
    }
    if (n == 3 && !strcmp(v[2], "--help")) {
        say("Usage: awk --worker program [file ...] or awk --worker -f script [file ...]\n"
            "Use a separate 1536 KiB MultiFinder process. Ordinary awk runs locally.\n");
        rc = 0;
        goto finish;
    }
    if (n < 3 || n > 129) {
        errsay("usage: awk --worker program [file ...]\n");
        rc = 2;
        goto finish;
    }
    if (native_path("/bin/awk", fixed) || strcmp(native, fixed))
        goto finish;
    j = calloc(1, sizeof *j);
    if (!j || aw_image(j, 0)) {
        errsay("awk: cannot prepare worker request\n");
        goto finish;
    }
    j->ticket = TickCount() | 1;
    j->build = CLARICE_AWK_BUILD;
    j->argc = n - 1;
    strcpy(j->cwd, unix_cwd);
    for (int fd = 0; fd < 3; fd++)
        if (cli_isatty(fd))
            j->tty |= 1 << fd;
    char *p = j->words, *end = p + AW_ARGS;
    for (int i = 1; i < n; i++) {
        const char *s = i == 1 ? "/bin/awk" : v[i];
        if (strlen(s) + 1 >= (size_t)(end - p))
            goto full;
        strcpy(p, s);
        p += strlen(s) + 1;
    }
    for (int i = 0;; i++) {
        int e = cli_environment(i, p, end - p);
        if (e < 0)
            goto full;
        if (!e)
            break;
        p += strlen(p) + 1;
    }
    rc = aw_run(j);
    goto finish;
full:
    errsay("awk: worker arguments and environment exceed 16 KiB\n");
    rc = 2;
finish:
    free(j);
    FSClose(ref);
    return rc;
}
#endif
