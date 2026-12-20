#ifndef CLARICE_STACK_INFO_H
#define CLARICE_STACK_INFO_H

/* Query registration only. This must not open a driver or initiate a connection. */
enum { OT_PRESENT = 1, OT_LOADED = 2, TCP_PRESENT = 16, TCP_LOADED = 32 };

typedef struct {
    int mac, ot;
    uint32_t version;
} Stack;

static Stack stack_info(void) {
    Stack s = {-1, -1, 0};
    if (GetOSTrapAddress(0xA1AD) == GetToolTrapAddress(0xA89F))
        return s;
    int32_t v;
    if (!Gestalt('mtcp', &v))
        s.mac = v;
    if (!Gestalt('otan', &v)) {
        s.ot = v & (OT_PRESENT | OT_LOADED | TCP_PRESENT | TCP_LOADED);
        if ((s.ot & OT_PRESENT) && !Gestalt('otvr', &v))
            s.version = v;
    }
    return s;
}

#endif
