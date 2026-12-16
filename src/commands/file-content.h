/* Bounded data-fork observations, not complete format validation.
 * The MacBinary checks follow the existing macarchive header/framing reader.
 * PNG/GIF fields follow their published specifications; no payload is decoded.
 */
#ifndef CLARICE_FILE_CONTENT_H
#define CLARICE_FILE_CONTENT_H
#include <stdint.h>
#include <string.h>

/* Same bytewise endian and CRC16 operations as update/package.h, without
 * importing its updater-specific package policy into the inspection command. */
static uint32_t file_be32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint16_t file_crc16(const unsigned char *p, unsigned n) {
    uint16_t c = 0;
    while (n--) {
        c ^= (uint16_t)*p++ << 8;
        for (int i = 0; i < 8; i++)
            c = (c << 1) ^ ((c & 0x8000) ? 0x1021 : 0);
    }
    return c;
}

typedef struct FileContent {
    const char *description;
    const char *suggest_type;
} FileContent;

static unsigned file_word(const unsigned char *bytes) {
    return ((unsigned)bytes[0] << 8) | bytes[1];
}

static int file_macbinary(const unsigned char *bytes, unsigned count, uint32_t total) {
    if (count < 128 || total < 128 || bytes[0] || !bytes[1] || bytes[1] > 31 || bytes[74] ||
        bytes[82] || (bytes[122] != 129 && bytes[122] != 130) || bytes[123] != 129 ||
        (bytes[122] == 130 && memcmp(bytes + 102, "mBIN", 4)))
        return 0;
    for (unsigned i = 0; i < bytes[1]; i++)
        if (!bytes[2 + i] || bytes[2 + i] == ':')
            return 0;
    if (file_word(bytes + 124) != file_crc16(bytes, 124))
        return 0;
    uint32_t remaining = total - 128;
    uint32_t lengths[] = {file_word(bytes + 120), file_be32(bytes + 83), file_be32(bytes + 87),
                          file_word(bytes + 99)};
    for (unsigned i = 0; i < 4; i++) {
        if (lengths[i] > remaining)
            return 0;
        remaining -= lengths[i];
        /* macarchive also accepts omitted padding after the final section. */
        unsigned padding = remaining ? (-lengths[i]) & 127 : 0;
        if (padding > remaining)
            return 0;
        remaining -= padding;
    }
    return remaining == 0 ? bytes[122] : 0;
}

static int file_png(const unsigned char *bytes, unsigned count) {
    if (count < 33 || memcmp(bytes, "\211PNG\r\n\032\n", 8) || file_be32(bytes + 8) != 13 ||
        memcmp(bytes + 12, "IHDR", 4))
        return 0;
    uint32_t width = file_be32(bytes + 16), height = file_be32(bytes + 20);
    if (!width || !height || width > 0x7fffffffUL || height > 0x7fffffffUL || bytes[26] ||
        bytes[27] || bytes[28] > 1)
        return 0;
    unsigned depth = bytes[24], colour = bytes[25];
    if (colour == 0)
        return depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16;
    if (colour == 3)
        return depth == 1 || depth == 2 || depth == 4 || depth == 8;
    return (colour == 2 || colour == 4 || colour == 6) && (depth == 8 || depth == 16);
}

static FileContent file_content(const unsigned char *bytes, unsigned count, uint32_t total,
                                uint32_t resource_size) {
    FileContent unknown = {"unknown or ambiguous", 0};
    if (!total)
        return (FileContent){"empty data fork; resource content not inspected", 0};
    int macbinary = file_macbinary(bytes, count, total);
    if (macbinary)
        return (FileContent){macbinary == 129
                                 ? "MacBinary II header/framing; payloads not checked"
                                 : "MacBinary III header/framing; payloads not checked",
                             0};
    /* Match the framing used by macarchive. Compact Pro has its index
     * at the end, so a prefix alone can only suggest a candidate. */
    if (count >= 4 && !memcmp(bytes, "SIT!", 4)) {
        if (count < 22 || memcmp(bytes + 10, "rLau", 4) || file_be32(bytes + 6) != total)
            return unknown;
        if (bytes[14] == 1 || (bytes[14] == 2 && file_be32(bytes + 16) == 22))
            return (FileContent){bytes[14] == 1 ? "StuffIt v1 header" : "StuffIt v2 header",
                                 resource_size ? NULL : "SIT!"};
        return unknown;
    }
    if (count >= 100 && !memcmp(bytes, "StuffIt (c)1997-", 16) &&
        !memcmp(bytes + 69, "/StuffIt/\r\n\032", 12) && !bytes[81] && bytes[82] == 5 &&
        !(bytes[83] & ~0x10) && file_be32(bytes + 84) == total) {
        uint32_t first = file_be32(bytes + 88);
        if (first >= 100 && first <= total && first == file_be32(bytes + 94))
            return (FileContent){"StuffIt 5 header", resource_size ? NULL : "SIT!"};
    }
    if (count >= 8 && bytes[0] == 1 && bytes[1] == 1 && total >= 15) {
        uint32_t index = file_be32(bytes + 4);
        if (index >= 8 && index <= total - 7)
            return (FileContent){"Possible Compact Pro archive; index not checked", NULL};
    }
    static const char banner[] = "(This file must be converted with BinHex 4.0)";
    if (count >= sizeof banner && !memcmp(bytes, banner, sizeof banner - 1)) {
        unsigned i = sizeof banner - 1;
        while (i < count && (bytes[i] == '\r' || bytes[i] == '\n'))
            ++i;
        if (i + 1 < count && bytes[i] == ':')
            return (FileContent){"BinHex 4 banner", NULL};
        return unknown;
    }
    if (count >= 12 && bytes[0] == 0xff && bytes[1] == 0xd8 && bytes[2] == 0xff &&
        file_word(bytes + 4) <= total - 4 &&
        ((bytes[3] == 0xe0 && file_word(bytes + 4) >= 16 && !memcmp(bytes + 6, "JFIF\0", 5)) ||
         (bytes[3] == 0xe1 && file_word(bytes + 4) >= 8 && !memcmp(bytes + 6, "Exif\0\0", 6))))
        return (FileContent){"JPEG header", resource_size ? NULL : "JPEG"};
    if (file_png(bytes, count))
        return (FileContent){"PNG header; file not fully validated", 0};
    if (count >= 3 && !memcmp(bytes, "GIF", 3)) {
        if (count < 13 || (memcmp(bytes, "GIF87a", 6) && memcmp(bytes, "GIF89a", 6)) ||
            !(bytes[6] | bytes[7]) || !(bytes[8] | bytes[9]))
            return unknown;
        unsigned table_size = bytes[10] & 128 ? 3U << ((bytes[10] & 7) + 1) : 0;
        if (total < 13U + table_size)
            return unknown;
        return (FileContent){"GIF header; file not fully validated", resource_size ? NULL : "GIFf"};
    }
    if (count >= 4 && !memcmp(bytes, "%PDF", 4)) {
        if (count >= 9 && bytes[4] == '-' && bytes[6] == '.' &&
            ((bytes[5] == '1' && bytes[7] >= '0' && bytes[7] <= '7') ||
             (bytes[5] == '2' && bytes[7] == '0')) &&
            (bytes[8] == '\r' || bytes[8] == '\n'))
            return (FileContent){"PDF header; file not fully validated", 0};
        return unknown;
    }
    if (!count)
        return unknown;
    for (unsigned i = 0; i < count; i++) {
        unsigned char c = bytes[i];
        if ((c < 32 || c > 126) && c != '\t' && c != '\r' && c != '\n' && c != '\f')
            return unknown;
    }
    if (count < total)
        return (FileContent){"ASCII text-like prefix only; remaining content unknown", 0};
    return (FileContent){"ASCII text candidate", resource_size ? NULL : "TEXT"};
}
#endif
