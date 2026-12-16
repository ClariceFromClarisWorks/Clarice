/* Native passive opens share the foreground MacTCP stream lifecycle. */
#ifndef CLARICE_NETTCP_PASSIVE_H
#define CLARICE_NETTCP_PASSIVE_H
#include <Multiverse.h>
#include "nettcp.h"

typedef struct {
    NetConn conn;
    TCPiopb opening;
    short submitted;
    short background; /* A registered service can retry cleanup on its next poll. */
} NetPassive;

/* The caller keeps this zero-initialized record at a stable address until close. */
OSErr NetPassiveBegin(NetPassive *, unsigned short port, unsigned short ring_size);
/* Returns 1 while pending, 0 on an accepted connection, or a native error.
 * MacTCP must wildcard the accept. The application validates the returned peer. */
OSErr NetPassivePoll(NetPassive *, unsigned long *peer);
/* Close the send side of an accepted stream once. The caller must still
 * call NetPassiveClose to release the stream and ring, including on error. */
OSErr NetPassiveFinishSend(NetPassive *);
OSErr NetPassiveClose(NetPassive *, int abort_connection);
/* A pending background write owns the caller's bytes until Poll returns a
 * terminal result. Submission of a zero length closes just the send side. */
typedef struct {
    TCPiopb pb;
    struct {
        unsigned short size;
        Ptr bytes;
        unsigned short end;
    } wds;
    unsigned long start;
    short pending;
} NetOutput;
OSErr NetOutputBegin(NetPassive *, NetOutput *, char *, unsigned);
OSErr NetOutputPoll(NetPassive *, NetOutput *);
long NetReceiveReady(NetPassive *, char *, unsigned);
OSErr NetPassiveDetach(NetPassive *, NetOutput *, int);
int NetPassivePeerClosed(NetPassive *);
#endif
