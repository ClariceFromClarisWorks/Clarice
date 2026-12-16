#ifndef CLARICE_ADB_DEVICES_H
#define CLARICE_ADB_DEVICES_H

#include "adb-manager.h"
#include "sound-device.h"
#include "drive-queue.h"
#include "slot-device.h"

static unsigned adb_devices(ADBIdentity *by_address) {
    return adb_inventory(by_address, NULL);
}

/* Bit zero marks the device directory, even on a Mac without ADB. */
static int adb_address(const char *name) {
    /* ASCII device prefix. Keep the list command free of an extra import. */
    if ((name[0] | 32) != 'a' || (name[1] | 32) != 'd' || (name[2] | 32) != 'b' || name[3] != '.')
        return 0;
    const char *s = name + 4;
    if (*s < '1' || *s > '9')
        return 0;
    if (!s[1])
        return *s - '0';
    return *s == '1' && s[1] >= '0' && s[1] <= '5' && !s[2] ? 10 + s[1] - '0' : 0;
}
/* The slot also identifies the stream when opening a resolved /dev path.
   Keep serial and informational slots distinct from the standard names. */
enum { SLOT_INFO = 2, SLOT_NULL, SLOT_ZERO, SLOT_TTY, SLOT_IN, SLOT_OUT, SLOT_ERR };
static const char standard_names[][7] = {"null", "zero", "tty", "stdin", "stdout", "stderr"};

static int device_index(const char *name) {
    for (int i = 0; i <= SLOT_ERR - SLOT_NULL; ++i)
        if (same_name(name, standard_names[i]))
            return SLOT_NULL + i;
    return serial_node_index(name);
}

static int device_present(const char *name, unsigned devices) {
    if (storage_present(name))
        return 1;
    if ((devices & (SOUND_ATTRIBUTES | SOUND_DRIVER)) && same_name(name, "sound"))
        return 1;
    int slot = slot_number(name);
    if (slot)
        return (devices & (1U << (slot + SLOT_SHIFT))) != 0;
    int address = adb_address(name);
    return address ? (devices & (1U << address)) != 0 : device_index(name) >= 0;
}

enum { DEVICE_SOUND = 2 + ADB_LAST + SLOT_ERR - SLOT_NULL + 2, DEVICE_SLOTS = DEVICE_SOUND + 6 };
/* Stable slots keep completion's native catalog index independent of
   changes in device count. Caller supplies 12 bytes for drive.32767. */
static const char *device_name(int slot, unsigned devices, char name[12]) {
    if (slot > DEVICE_SLOTS)
        return storage_name(slot - DEVICE_SLOTS - 1, name);
    if (slot > DEVICE_SOUND) {
        int id = slot - DEVICE_SOUND + 8;
        if (!(devices & (1U << (id + SLOT_SHIFT))))
            return NULL;
        snprintf(name, 12, "slot.%d", id);
        return name;
    }
    if (slot == DEVICE_SOUND)
        return devices & (SOUND_DRIVER | SOUND_ATTRIBUTES) ? "sound" : NULL;
    if (slot <= 2)
        return serial_node_names[slot - 1];
    int address = slot - 2;
    if (address > ADB_LAST)
        return standard_names[address - ADB_LAST - 1];
    if (!(devices & (1U << address)))
        return NULL;
    strcpy(name, "adb.");
    char *p = name + 4;
    if (address >= 10) {
        *p++ = '1';
        address -= 10;
    }
    *p++ = '0' + address;
    *p = 0;
    return name;
}
#endif
