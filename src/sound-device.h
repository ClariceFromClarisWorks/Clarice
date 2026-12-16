#ifndef CLARICE_SOUND_DEVICE_H
#define CLARICE_SOUND_DEVICE_H

#include <Multiverse.h>
#include <stddef.h>
#include <stdint.h>

/* Inside Macintosh, Sound Driver and Sound Manager. The fixed .Sound
   reference and Gestalt describe different things. Never open the driver
   or ask the mixer for its state just to list devices. */
enum {
    SOUND_DRIVER = 1U << 16,
    SOUND_ATTRIBUTES = 1U << 17,
    SOUND_STEREO = 1U << 18,
    SOUND_INPUT = 1U << 19
};
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
static unsigned sound_device(void) {
    unsigned bits = 0;
    DCtlHandlePtr table = LMGetUTableBase();
    if (table && LMGetUnitNtryCnt() > 3) {
        DCtlHandle h = table[3];
        if (h && !((uintptr_t)h & 1) && *h && !((uintptr_t)*h & 1) &&
            GetHandleSize((Handle)h) >= (long)(offsetof(DCtlEntry, dCtlRefNum) + sizeof(short)) &&
            (**h).dCtlRefNum == -4)
            bits |= SOUND_DRIVER;
    }
    int32_t value;
    if (GetOSTrapAddress(0xA1AD) != GetToolTrapAddress(0xA89F) && !Gestalt('snd ', &value)) {
        bits |= SOUND_ATTRIBUTES;
        if (value & 1)
            bits |= SOUND_STEREO;
        if (value & 16)
            bits |= SOUND_INPUT;
    }
    return bits;
}
#pragma GCC diagnostic pop
#endif
