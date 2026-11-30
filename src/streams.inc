/* Included by shell.c after its standard-descriptor state is declared.
 * Route through session_io first when a remote shell owns the invocation;
 * otherwise local screen ownership selects editor input/output versus the shell.
 * Native file references and virtual spools follow their separate paths below.
 */
#include "virtual-stream.h"
/* Three standard descriptors. -1/-3 are terminal output/error; -2 is explicitly closed.
   Duplications share a Mac file reference and therefore its current offset. */
static long stream_write(short ref, const void *data, unsigned long count) {
#ifdef CLARICE_COMMAND_PROFILE
    if (cp_active && count && !cp_first)
        cp_first = TickCount() - cp_start + 1;
#endif
    if (vstream_code(ref)) {
        long n = vstream_write(ref, count);
        if (n < 0)
            output_error = 1;
        return n;
    }
    if (ref == -2) {
        output_error = 1;
        return -1;
    }
    if (ref < 0) {
#if !defined(SH_HOST_TEST) || defined(SH_SESSION_HOST_TEST)
        if (session_io) {
            long n = session_io->write(session_io->context, ref == -3 ? 2 : 1, data, count);
            if (n < 0 || (unsigned long)n != count)
                output_error = 1;
            return n;
        }
#endif
#ifdef SH_HOST_TEST
        fwrite(data, 1, count, ref == -3 ? stderr : stdout);
#else
        if (app_screen_active())
            return app_screen_write(data, count);
#ifdef CLARICE_COMMAND_PROFILE
        int cp_out_old = cp_switch(CP_OUTPUT);
#endif
        term_write(data, count);
#ifdef CLARICE_COMMAND_PROFILE
        cp_switch(cp_out_old);
#endif
#endif
        return count;
    }
    unsigned long done = 0;
    while (done < count) {
        long n = count - done;
        int e = FSWrite(ref, &n, (const char *)data + done);
        done += n;
        if (e || !n) {
            output_error = 1;
            return -1;
        }
    }
    return done;
}

static long cli_write(int fd, const void *data, unsigned long count) {
    if (fd != 1 && fd != 2)
        return -1;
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

static long cli_read(int fd, void *data, unsigned long count) {
    if (fd != 0 || input_ref == -2)
        return -1;
    if (!count)
        return 0;
    if (vstream_code(input_ref))
        return vstream_read(input_ref, data, count);
    if (input_ref < 0) {
#if !defined(SH_HOST_TEST) || defined(SH_SESSION_HOST_TEST)
        if (session_io)
            return session_io->read(session_io->context, data, count);
#endif
#ifdef SH_HOST_TEST
        return fread(data, 1, count, stdin);
#else
        return app_screen_active() ? app_screen_read(data, count) : app_terminal_read(data, count);
#endif
    }
    long n = count;
    int e = FSRead(input_ref, &n, data);
    return e && e != eofErr ? -1 : n;
}
