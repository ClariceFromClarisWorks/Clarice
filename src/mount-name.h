#ifndef CLARICE_MOUNT_NAME_H
#define CLARICE_MOUNT_NAME_H
#include "mount-spelling.h"

/* A literal backslash at the end of a volume must not quote the next
 * directory separator. Individual HFS children keep their existing spelling. */
static inline int volume_key(const char *raw, char out[100]) {
    int e = encode_name(raw, out, 100);
    if (e)
        return e;
    for (char *p = out; *p; ++p) {
        if (*p == '\\') {
            if (strlen(out) + 2 >= 100)
                return bdNamErr;
            memmove(p + 3, p + 1, strlen(p + 1) + 1);
            memcpy(p, "%5C", 3);
            p += 2;
        }
    }
    return 0;
}

static inline int volume_label(const char *raw, char out[100]) {
    int e = volume_key(raw, out);
    if (!e)
        mount_display(out);
    return e;
}
#endif
