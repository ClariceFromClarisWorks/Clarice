/* Included by shell.c after its standard-descriptor state is declared.
 * Route through session_io first when a remote shell owns the invocation;
 * otherwise local screen ownership selects editor input/output versus the shell.
 * Native file references and virtual spools follow their separate paths below.
 */
#include "serial-stream.inc"
#include "virtual-stream.h"
static int sys_input(const char *, short *);
static long sys_read(int, void *, unsigned long);
static int sys_close(int);

/* Three standard descriptors. -1/-3 are terminal output/error; -2 is explicitly closed.
   Duplications share a Mac file reference and therefore its current offset. */
static int port_errno(int e);
static int pending_write_error;

/* A nested command may redirect output, duplicate a descriptor or reset
 * output_error. Remember failed writes on the owning pipeline until its
 * producer returns, even when a different pipeline is currently active. */
struct pipeline_writer {
    struct pipeline_writer *outer;
    short ref;
    short failed;
};
static struct pipeline_writer *pipeline_writers;

static long stream_write(short ref, const void *data, unsigned long count) {
    int code = vstream_code(ref);
    if (code) {
        long n = code >= SYS_FIRST             ? -1
                 : code >= SERIAL_STREAM_FIRST ? serial_stream_write(code, data, count)
                                               : vstream_write(ref, count);
        if (n < 0)
            output_error = 1;
        return n;
    }
    if (ref == -2) {
        output_error = 1;
        return -1;
    }
    if (ref < 0) {
        if (session_io) {
            long n = session_io->write(session_io->context, ref == -3 ? 2 : 1, data, count);
            if (n < 0 || (unsigned long)n != count)
                output_error = 1;
            return n;
        }
        if (app_screen_active())
            return app_screen_write(data, count);
        term_write(data, count);
        return count;
    }
    unsigned long done = 0;
    while (done < count) {
        long n = count - done;
        int e = FSWrite(ref, &n, (const char *)data + done);
        done += n;
        if (e || !n) {
            for (struct pipeline_writer *w = pipeline_writers; w; w = w->outer) {
                if (w->ref == ref) {
                    w->failed = 1;
                    break;
                }
            }
            /* Keep the native cause until the command has had a chance to
             * report it. Standard streams share errno with ported tools. */
            if (!output_error && ref == output_ref)
                pending_write_error = e ? e : ioErr;
            output_error = 1;
            return port_errno(e);
        }
    }
    return done;
}

static long cli_write(int fd, const void *data, unsigned long count) {
#ifdef CLARICE_AWK_WORKER
    extern long awk_worker_io(int, void *, unsigned long);
    return awk_worker_io(fd, (void *)data, count);
#endif
    if (fd != 1 && fd != 2)
        return -1;
    if (fd == 2 && count)
        pending_write_error = 0;
    return stream_write(fd == 1 ? output_ref : error_ref, data, count);
}

static void emit(const char *s, long n) {
    if (n > 0)
        cli_write(1, s, n);
}

static void errsay(const char *s) {
    cli_write(2, s, strlen(s));
}
#include "mac-error.h"
static void error(const char *s, int e) {
    char b[64];
    const char *description = mac_error_description(e);
    errsay(s);
    snprintf(b, sizeof b, ": Mac OS error %d", e);
    errsay(b);
    if (description) {
        errsay(": ");
        errsay(description);
    }
    errsay("\n");
}

static long stream_read(short ref, void *data, unsigned long count) {
    if (ref == -2)
        return -1;
    if (!count)
        return 0;
    int code = vstream_code(ref);
    if (code >= SYS_FIRST)
        return sys_read(code, data, count);
    if (code >= SERIAL_STREAM_FIRST)
        return serial_stream_read(code, data, count);
    if (code)
        return vstream_read(ref, data, count);
    if (ref < 0) {
        if (session_io)
            return session_io->read(session_io->context, data, count);
        return app_screen_active() ? app_screen_read(data, count) : app_terminal_read(data, count);
    }
    long n = count;
    int e = FSRead(ref, &n, data);
    return e && e != eofErr ? -1 : n;
}

static long cli_read(int fd, void *data, unsigned long count) {
#ifdef CLARICE_AWK_WORKER
    extern long awk_worker_io(int, void *, unsigned long);
    return awk_worker_io(fd, data, count);
#endif
    return fd == 0 ? stream_read(input_ref, data, count) : -1;
}

/* Snapshot the descriptor at open, before later redirections can change it.
   Only the originating shell owns the reference and its current file mark. */
static int stream_alias(int slot, int writing, short *ref) {
    if (slot == SLOT_TTY) {
        if (session_io ? shell_session_cancelled()
                       : shell_session_active() || !app_terminal_available()) {
            errsay("/dev/tty: no controlling terminal\n");
            return permErr;
        }
        *ref = -1;
        return 0;
    }
    if (writing ? slot != SLOT_OUT && slot != SLOT_ERR : slot != SLOT_IN)
        return permErr;
    *ref = slot == SLOT_IN ? input_ref : slot == SLOT_OUT ? output_ref : error_ref;
    return *ref == -2 ? rfNumErr : 0;
}
