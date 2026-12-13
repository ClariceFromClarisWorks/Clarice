#ifndef CLARICE_SERIAL_BAUD_H
#define CLARICE_SERIAL_BAUD_H

#include <Serial.h>
#include <stdlib.h>

#define CLARICE_SERIAL_DEFAULT_BAUD 57600
#define CLARICE_SERIAL_BAUD_LIST "4800, 9600, 19200, 38400 or 57600"

/* Convert the numeric preference to the Macintosh Serial Driver divisor. */
static int serial_baud_setting(unsigned long rate) {
    switch (rate) {
        case 4800:
            return baud4800;
        case 9600:
            return baud9600;
        case 19200:
            return baud19200;
        case 38400:
            return baud38400;
        case 57600:
            return baud57600;
        default:
            return -1;
    }
}

static unsigned long serial_parse_baud(const char *text) {
    char *end;
    if (*text < '1' || *text > '9')
        return 0;
    unsigned long rate = strtoul(text, &end, 10);
    return !*end && serial_baud_setting(rate) >= 0 ? rate : 0;
}

#endif
