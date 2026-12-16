#ifndef CLARICE_DRIVER_NAME_H
#define CLARICE_DRIVER_NAME_H

/* The native DRVR header contains a Pascal string after nine words.
   The SDK's compatibility driver structure has a different layout.
   Copy before printing or yielding because RAM resources can move. */
static int driver_name(DCtlHandle h, char name[32]) {
    const unsigned char *p = (const unsigned char *)(**h).dCtlDriver;
    if (!p || ((uintptr_t)p & 1))
        return 0;
    long bytes = 50;
    if ((**h).dCtlFlags & 0x40) {
        Handle driver = (Handle)p;
        if (!*driver)
            return 0;
        bytes = GetHandleSize(driver);
        p = (const unsigned char *)*driver;
        if (!p || bytes < 19)
            return 0;
    }
    unsigned n = p[18];
    if (!n || n > 31 || bytes < 19 + (long)n)
        return 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned char c = p[19 + i];
        name[i] = c < 32 || c == 127 ? '?' : c;
    }
    name[n] = 0;
    return 1;
}

#endif
