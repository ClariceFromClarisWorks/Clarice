/* Native passive opens share the foreground MacTCP stream lifecycle. */
#ifndef CLARICE_NETTCP_PASSIVE_H
#define CLARICE_NETTCP_PASSIVE_H
#include <Multiverse.h>
#include "nettcp.h"

typedef struct {
    NetConn conn;
    TCPiopb opening;
    short submitted;
} NetPassive;

/* The caller keeps this zero-initialized record at a stable address until close. */
OSErr NetPassiveBegin(NetPassive *, unsigned short port, unsigned short ring_size);
/* Returns 1 while pending, 0 on an accepted connection, or a native error.
 * MacTCP must wildcard the accept. The application validates the returned peer. */
OSErr NetPassivePoll(NetPassive *, unsigned long *peer);
OSErr NetPassiveClose(NetPassive *, int abort_connection);
#endif
