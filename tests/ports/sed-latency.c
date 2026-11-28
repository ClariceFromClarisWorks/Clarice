/* Test-only session caller. Arm the deadline after first output, so loading
 * and parser startup cannot be mistaken for cancellation of a running sed. */
#include <Multiverse.h>
#include <stdio.h>
#include "../../src/session.h"
extern void say(const char *);
static unsigned long deadline, noticed, delay;
static long read_io(void *ctx, void *p, unsigned long n) { return 0; }
static long write_io(void *ctx, int fd, const void *p, unsigned long n)
{
    if (fd == 1 && n && !deadline) deadline = TickCount() + delay;
    return n;
}
static int cancel_io(void *ctx)
{
    unsigned long now = TickCount();
    if (!deadline || (long)(now - deadline) < 0) return 0;
    if (!noticed) noticed = now;
    return 1;
}
int clarice_main(int argc, char **argv)
{
    ClariceSessionIO io = {0, read_io, write_io, cancel_io};
    char message[100];
    if (argc != 3) return 2;
    delay = argv[2][0] - '0';
    void *session = cli_session_open(&io);
    if (!session) return 3;
    int rc = cli_session_run(session, argv[1]);
    unsigned long returned = TickCount();
    cli_session_close(session);
    snprintf(message, sizeof message, "rc=%d armed=%d observed=%lu returned=%lu\n",
             rc, deadline != 0, noticed-deadline, returned-deadline);
    say(message);
    return rc == 130 && noticed != 0 ? 0 : 1;
}
