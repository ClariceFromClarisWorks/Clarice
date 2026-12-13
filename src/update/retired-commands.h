/* Stock CLX identities from the 1986 and 1991 release manifests.
 * Build 1997 still shipped the 1991 images. Unknown versions stay in place. */
#ifndef CLARICE_RETIRED_COMMANDS_H
#define CLARICE_RETIRED_COMMANDS_H
#include <stdint.h>
#include <string.h>
#define COMMAND_RETIREMENT_BUILD 2026111998UL
static const char *const retired_commands[] = {"wc-sbase", "tr-sbase", "sort-sbase", "benchls",
                                               "benchscan"};
#define RETIRED_COUNT (sizeof retired_commands / sizeof retired_commands[0])
static unsigned retired_index(const char *name) {
    for (unsigned i = 0; i < RETIRED_COUNT; ++i)
        if (!strcmp(retired_commands[i], name))
            return i;
    return RETIRED_COUNT;
}
/* Finder can initialise an icon when displaying a folder. Custom flags,
 * folder assignment and extended ownership fields make the copy ambiguous. */
static int retired_stock_finder(const unsigned char finder[16], const unsigned char extra[16]) {
    static const unsigned char zero[16] = {0};
    return !memcmp(finder, "CLX1CLRC", 8) && !(finder[8] & 0xfe) && !finder[9] && !finder[14] &&
           !finder[15] && !memcmp(extra + 2, zero, 14);
}
static int retired_stock(unsigned i, uint32_t size, uint32_t crc) {
    switch (i) {
        case 0:
            return size == 16188 && crc == 0x75bd12e7UL;
        case 1:
            return size == 33084 && crc == 0xbaa3c01aUL;
        case 2:
            return size == 40736 && crc == 0xaa61bc25UL;
        case 3:
        case 4:
            return (size == 15060 && crc == 0xa80fa845UL) || (size == 16432 && crc == 0xf3af95b0UL);
        default:
            return 0;
    }
}

#include "vendor/sha256.h"
/* Confirm the sealed SHA-256 against the live data fork. When deleting,
 * compare each block with the already verified rollback copy as well. */
static int retired_data_matches(const char *path, const char *backup, unsigned index, uint32_t size,
                                int *matches) {
    static const unsigned char digests[][32] = {
        {0xad, 0x3d, 0xd6, 0x73, 0x86, 0x2b, 0x53, 0xee, 0x14, 0x55, 0x74,
         0xd3, 0xa5, 0x23, 0xb2, 0x65, 0xda, 0xe9, 0x7c, 0xf5, 0x12, 0x4e,
         0x73, 0x6b, 0x81, 0xc1, 0xcb, 0x16, 0x5d, 0x6c, 0x26, 0x38},
        {0xb6, 0xc0, 0x49, 0x90, 0x59, 0x68, 0xc9, 0xcb, 0x0f, 0x29, 0xb5,
         0x40, 0x33, 0x8e, 0xa4, 0xa3, 0xb6, 0x41, 0x40, 0x6a, 0x6c, 0xd0,
         0xc0, 0xdf, 0x70, 0x58, 0xc5, 0xe8, 0xda, 0x3a, 0xe1, 0x65},
        {0x4f, 0x4f, 0x32, 0x13, 0x14, 0xdf, 0xeb, 0x83, 0x02, 0x06, 0x36,
         0xcb, 0xf1, 0xe4, 0x7c, 0x48, 0xcb, 0x45, 0xa8, 0xc0, 0x70, 0xc9,
         0x5b, 0xd4, 0xd2, 0xf4, 0x01, 0x65, 0x6f, 0xe0, 0x3c, 0xa8},
        {0x6e, 0xbb, 0x2e, 0x29, 0xd5, 0x08, 0x4a, 0x79, 0xbb, 0x4b, 0xcb,
         0xbc, 0x5d, 0xad, 0x01, 0xf5, 0x47, 0xd1, 0x82, 0x41, 0xd6, 0x74,
         0x93, 0x7a, 0x5d, 0xf0, 0x5e, 0x12, 0x36, 0x2c, 0x0b, 0x6a},
        {0xec, 0x0d, 0x2f, 0x40, 0xc0, 0x21, 0x33, 0x59, 0xa2, 0x88, 0xa9,
         0x98, 0x9b, 0xa2, 0xf9, 0x04, 0x9f, 0xa4, 0xe5, 0x35, 0x97, 0x70,
         0x28, 0x1f, 0x28, 0x37, 0x5d, 0x95, 0x86, 0xaa, 0x9a, 0x96},
    };
    unsigned identity = index < 3 ? index : (size == 15060 ? 3 : 4);
    unsigned char data[512], saved[512], digest[32];
    struct sha256 hash;
    short file = -1, copy = -1;
    int e = update_open(path, 0, 0, &file);
    *matches = 0;
    if (!e && backup)
        e = update_open(backup, 0, 0, &copy);
    sha256_init(&hash);
    while (!e && size) {
        long n = size < sizeof data ? size : sizeof data;
        e = recovery_read(file, data, n);
        if (!e && backup)
            e = recovery_read(copy, saved, n);
        if (e || (backup && memcmp(data, saved, n)))
            break;
        sha256_update(&hash, data, n);
        size -= n;
        e = RECOVERY_POLL();
    }
    if (!e && !size) {
        sha256_sum(&hash, digest);
        *matches = !memcmp(digests[identity], digest, sizeof digest);
    }
    if (copy >= 0) {
        int x = FSClose(copy);
        if (!e)
            e = x;
    }
    if (file >= 0) {
        int x = FSClose(file);
        if (!e)
            e = x;
    }
    return e;
}
#endif
