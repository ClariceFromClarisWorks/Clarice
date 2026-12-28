#ifndef CLARICE_DRIVE_QUEUE_H
#define CLARICE_DRIVE_QUEUE_H
#include <Multiverse.h>

/* The disk-in-place byte precedes the public queue element. Read it
 * while the entry is current. A present disk need not be ejectable. */
static inline unsigned char drive_media_state(const DrvQEl *entry) {
    return ((const unsigned char *)entry)[-3];
}
static inline int drive_media_present(unsigned char state) {
    return state && state < 0xfc;
}

/* Inside Macintosh, Files, "The Drive Queue". Never carry a native
   pointer across an event yield. The Retro68 SDK lacks GetDrvQHdr glue. */
static inline DrvQEl *first_drive(void) {
#ifdef __m68k__
    DrvQEl *first;
    __asm__ volatile("move.l (%1),%0" : "=a"(first) : "a"(&LMGetDrvQHdr().qHead) : "cc", "memory");
    return first;
#else
    return (DrvQEl *)LMGetDrvQHdr().qHead;
#endif
}

static inline DrvQEl *find_drive(int id) {
    DrvQEl *found = NULL;
    for (DrvQEl *d = first_drive(); d; d = (DrvQEl *)d->qLink) {
        if (d->dQDrive != id)
            continue;
        if (found)
            return NULL;
        found = d;
    }
    return found;
}

static inline int drive_number(const char *name) {
    if (strncasecmp(name, "drive.", 6) || name[6] < '1' || name[6] > '9')
        return 0;
    int id = 0;
    for (name += 6; *name; ++name) {
        if (*name < '0' || *name > '9')
            return 0;
        id = id * 10 + *name - '0';
        if (id > 32767)
            return 0;
    }
    return id;
}

static inline int storage_present(const char *name) {
    int id = drive_number(name);
    return id && find_drive(id);
}

/* Re-read by index after returning to the Macintosh. The queue can change
   between calls. Never retain a driver pointer in a completion record. */
static inline int storage_slots(void) {
    int count = 0;
    for (DrvQEl *d = first_drive(); d; d = (DrvQEl *)d->qLink)
        count++;
    return count;
}

static inline const char *storage_name(int index, char *buf) {
    DrvQEl *d = first_drive();
    for (; d && index > 0; index--)
        d = (DrvQEl *)d->qLink;
    if (!d || d->dQDrive <= 0 || !find_drive(d->dQDrive))
        return NULL;
    snprintf(buf, 12, "drive.%u", (unsigned short)d->dQDrive);
    return buf;
}
#endif
