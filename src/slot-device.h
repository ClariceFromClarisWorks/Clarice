#ifndef CLARICE_SLOT_DEVICE_H
#define CLARICE_SLOT_DEVICE_H

/* Inside Macintosh: Devices, Slot Manager, listing 2-3. Multiversal
   has no SpBlock or selector glue. Use the documented register call,
   never card addresses, driver entry points or initialisation selectors. */
typedef struct {
    int32_t result;
    Ptr resource;
    int32_t reserved[7];
    short ioReserved, ref, category, type, software, hardware;
    unsigned char mask, slot, id, external, device, lanes, flags, key;
} SlotQuery;

_Static_assert(sizeof(SlotQuery) == 56 && offsetof(SlotQuery, slot) == 49, "68K SpBlock");
enum { SLOT_TRAP = 0xA06E, SLOT_NAME = 3, SLOT_NEXT = 0x14, SLOT_BOARD = 0x15 };
static short slot_call(int selector, SlotQuery *query) {
    register long d0 __asm__("d0") = selector;
    register SlotQuery *a0 __asm__("a0") = query;
    __asm__ volatile(".word 0xa06e" : "+d"(d0), "+a"(a0)::"d1", "a1", "cc", "memory");
    return (short)d0;
}

/* Only advertise boards where the machine confirms a physical
   connector. The Slot Manager also describes built-in devices. */
static unsigned slot_connectors(void) {
    int32_t mask;
    ProcPtr missing = GetToolTrapAddress(0xA89F);
    if (GetOSTrapAddress(0xA1AD) == missing || Gestalt('sltc', &mask) || !(mask & 0x7e00) ||
        GetOSTrapAddress(SLOT_TRAP) == missing)
        return 0;
    return mask & 0x7e00;
}

static int slot_board(int slot, SlotQuery *q) {
    memset(q, 0, sizeof *q);
    q->slot = slot;
    q->category = 1;
    /* The board is first, but its ID need not be one. The search can
       advance to a higher slot when this connector is empty. */
    return !slot_call(SLOT_BOARD, q) && q->slot == slot && q->category == 1 && !q->type && q->id &&
           q->id != 255;
}

enum { SLOT_SHIFT = 11 }; /* Connector bits 9..14 occupy inventory bits 20..25. */
static unsigned slot_devices(void) {
    unsigned mask = slot_connectors();
    if (mask) {
        SlotQuery q;
        for (int n = 9; n <= 14; n++)
            if ((mask & (1U << n)) && !slot_board(n, &q))
                mask &= ~(1U << n);
    }
    return mask << SLOT_SHIFT;
}

static int slot_number(const char *name) {
    if ((name[0] | 32) != 's' || (name[1] | 32) != 'l' || (name[2] | 32) != 'o' ||
        (name[3] | 32) != 't' || name[4] != '.')
        return 0;
    if (name[5] == '9' && !name[6])
        return 9;
    if (name[5] == '1' && name[6] >= '0' && name[6] <= '4' && !name[7])
        return name[6] - '0' + 10;
    return 0;
}
static inline int slot_present(const char *name) {
    int n = slot_number(name);
    SlotQuery q;
    return n && (slot_connectors() & (1U << n)) && slot_board(n, &q);
}
#endif
