#ifndef CLARICE_ADB_MANAGER_H
#define CLARICE_ADB_MANAGER_H

/* Inside Macintosh: Devices, ADB Manager. Query the registered device
   table only. No ADB transactions, driver callbacks or retained pointers. */
#include <Multiverse.h>
typedef struct {
    unsigned char original, handler;
} ADBIdentity;

enum { ADB_LAST = 15 };
enum { ADB_OK, ADB_UNAVAILABLE, ADB_PARTIAL };
static inline unsigned adb_inventory(ADBIdentity *by_address, int *status) {
    if (status)
        *status = ADB_UNAVAILABLE;
    ProcPtr missing = GetToolTrapAddress(0xA89F);
    if (GetOSTrapAddress(_CountADBs) == missing || GetOSTrapAddress(_GetIndADB) == missing)
        return 0;

    unsigned present = 0;
    int count = CountADBs();
    if (status)
        *status = count < 0 || count > ADB_LAST ? ADB_PARTIAL : ADB_OK;
    for (int i = 1; i <= count && i <= ADB_LAST; i++) {
        ADBDataBlock info;
        int current = GetIndADB(&info, i);
        if (current < 1 || current > ADB_LAST || (present & (1U << current))) {
            if (status)
                *status = ADB_PARTIAL;
            continue;
        }
        present |= 1U << current;
        if (by_address) {
            by_address[current].original = (unsigned char)info.origADBAddr;
            by_address[current].handler = (unsigned char)info.devType;
        }
    }
    return present;
}

#endif
