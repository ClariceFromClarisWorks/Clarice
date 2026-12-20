/* System 6 Roman text interchange. The high half of the byte table follows ICU
 * 75.1 macos-0_2-10.2 round-trip entries, with pre-8.5 currency sign at DB.
 * See src/vendor/macroman-LICENSE.txt. ASCII and control bytes map directly. */
#include "../help-output.h"
#include "utf.h"
#include <stdio.h>
#include <string.h>

static const unsigned short high[] = {
    0xc4,   0xc5,   0xc7,   0xc9,   0xd1,   0xd6,  0xdc,   0xe1,   0xe0,   0xe2,   0xe4,   0xe3,
    0xe5,   0xe7,   0xe9,   0xe8,   0xea,   0xeb,  0xed,   0xec,   0xee,   0xef,   0xf1,   0xf3,
    0xf2,   0xf4,   0xf6,   0xf5,   0xfa,   0xf9,  0xfb,   0xfc,   0x2020, 0xb0,   0xa2,   0xa3,
    0xa7,   0x2022, 0xb6,   0xdf,   0xae,   0xa9,  0x2122, 0xb4,   0xa8,   0x2260, 0xc6,   0xd8,
    0x221e, 0xb1,   0x2264, 0x2265, 0xa5,   0xb5,  0x2202, 0x2211, 0x220f, 0x3c0,  0x222b, 0xaa,
    0xba,   0x3a9,  0xe6,   0xf8,   0xbf,   0xa1,  0xac,   0x221a, 0x192,  0x2248, 0x2206, 0xab,
    0xbb,   0x2026, 0xa0,   0xc0,   0xc3,   0xd5,  0x152,  0x153,  0x2013, 0x2014, 0x201c, 0x201d,
    0x2018, 0x2019, 0xf7,   0x25ca, 0xff,   0x178, 0x2044, 0xa4,   0x2039, 0x203a, 0xfb01, 0xfb02,
    0x2021, 0xb7,   0x201a, 0x201e, 0x2030, 0xc2,  0xca,   0xc1,   0xcb,   0xc8,   0xcd,   0xce,
    0xcf,   0xcc,   0xd3,   0xd4,   0xf8ff, 0xd2,  0xda,   0xdb,   0xd9,   0x131,  0x2c6,  0x2dc,
    0xaf,   0x2d8,  0x2d9,  0x2da,  0xb8,   0x2dd, 0x2db,  0x2c7};

/* Indices in Unicode order keep reverse lookup bounded to eight comparisons
 * plus the final equality check, without a second Unicode table. */
static const unsigned char ordered[] = {
    74,  65,  34, 35,  91,  52,  36,  44,  41, 59,  71,  66,  40,  120, 33,  49,  43,  53,  38,
    97,  124, 60, 72,  64,  75,  103, 101, 76, 0,   1,   46,  2,   105, 3,   102, 104, 109, 106,
    107, 108, 4,  113, 110, 111, 77,  5,   47, 116, 114, 115, 6,   39,  8,   7,   9,   11,  10,
    12,  62,  13, 15,  14,  16,  17,  19,  18, 20,  21,  22,  24,  23,  25,  27,  26,  86,  63,
    29,  28,  30, 31,  88,  117, 78,  79,  89, 68,  118, 127, 121, 122, 123, 126, 119, 125, 61,
    57,  80,  81, 84,  85,  98,  82,  83,  99, 32,  96,  37,  73,  100, 92,  93,  90,  42,  54,
    70,  56,  55, 67,  48,  58,  69,  45,  50, 51,  87,  112, 94,  95};
static int roman_byte(Rune value) {
    if (value < 128)
        return value;
    int lo = 0, hi = 128;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (high[ordered[mid]] < value)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < 128 && high[ordered[lo]] == value)
        return ordered[lo] + 128;
    return -1;
}
/* Read one Unicode scalar even across stream-buffer boundaries. Restrict the
 * second byte for E0/ED/F0/F4 before decoding so malformed input is distinct
 * from valid, unmappable scalars (including Unicode noncharacters). */
static int from_utf8(FILE *in, int first) {
    if (first < 128)
        return first;
    int length = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    if (first < 0xc2 || first > 0xf4)
        return -2;
    char seq[4] = {(char)first};
    for (int i = 1; i < length; i++) {
        int c = getc(in);
        if (c < 0x80 || c > 0xbf ||
            (i == 1 && ((first == 0xe0 && c < 0xa0) || (first == 0xed && c > 0x9f) ||
                        (first == 0xf0 && c < 0x90) || (first == 0xf4 && c > 0x8f))))
            return -2;
        seq[i] = c;
    }
    Rune scalar;
    charntorune(&scalar, seq, length);
    return roman_byte(scalar);
}

int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: macroman [encoding] [endings] [--] [file|-]\n"
               "\n"
               "Choose an encoding, line endings or both. Read a data fork or stdin and write "
               "stdout. Omitted conversions preserve the original bytes.\n"
               "\n"
               "  --to-utf8\tSystem 6 MacRoman to UTF-8. DB maps to U+00A4.\n"
               "  --from-utf8\tUTF-8 to System 6 MacRoman.\n"
               "  --mac\tClassic Macintosh CR.\n"
               "  --unix\tUnix LF.\n"
               "  --dos\tDOS or Windows CRLF.\n"
               "\n"
               "Each CR, LF or CRLF counts as one line break. No final break is added. "
               "Invalid or unmappable text stops conversion and may leave partial output. "
               "Redirect to a new file.\n"
               "\n"
               "  macroman --to-utf8 --unix notes > notes.utf8\n"
               "  macroman --mac < report > Report.mac\n"
               "\n"
               "Status 0 success, 1 failure, 2 usage, 130 cancelled.\n");

    enum { RAW, TO_UTF8, FROM_UTF8 } encoding = RAW;
    enum { KEEP, MAC_CR, UNIX_LF, DOS_CRLF } endings = KEEP;
    int i = 1;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        const char *option = argv[i];
        if (!strcmp(option, "--")) {
            i++;
            break;
        }
        if (encoding == RAW && !strcmp(option, "--to-utf8"))
            encoding = TO_UTF8;
        else if (encoding == RAW && !strcmp(option, "--from-utf8"))
            encoding = FROM_UTF8;
        else if (endings == KEEP && !strcmp(option, "--mac"))
            endings = MAC_CR;
        else if (endings == KEEP && !strcmp(option, "--unix"))
            endings = UNIX_LF;
        else if (endings == KEEP && !strcmp(option, "--dos"))
            endings = DOS_CRLF;
        else {
            fputs("macroman: invalid or conflicting option\n", stderr);
            return 2;
        }
    }
    if ((encoding == RAW && endings == KEEP) || argc - i > 1) {
        fputs("macroman: use --help for usage\n", stderr);
        return 2;
    }
    FILE *in = stdin;
    if (i < argc && strcmp(argv[i], "-") && !(in = fopen(argv[i], "r"))) {
        fprintf(stderr, "macroman: cannot open %s\n", argv[i]);
        return 1;
    }
    const char *failure = NULL;
    char output[256];
    size_t used = 0;
    int c, after_cr = 0;
    while ((c = getc(in)) != EOF) {
        /* Emit CR immediately. Only its following LF belongs to the same break,
           even across input refills or output flushes. */
        if (endings != KEEP && (c == '\r' || c == '\n')) {
            int paired = after_cr && c == '\n';
            after_cr = c == '\r';
            if (paired)
                continue;
            if (endings != UNIX_LF)
                output[used++] = '\r';
            if (endings != MAC_CR)
                output[used++] = '\n';
        } else if (encoding == TO_UTF8 && c >= 128) {
            after_cr = 0;
            Rune scalar = high[c - 128];
            used += runetochar(output + used, &scalar);
        } else {
            after_cr = 0;
            int b = encoding == FROM_UTF8 ? from_utf8(in, c) : c;
            if (b < 0) {
                failure = b == -2 ? "invalid UTF-8" : "unmappable character";
                break;
            }
            output[used++] = b;
        }
        /* Leave room for a complete UTF-8 scalar on the next iteration. */
        if (used > sizeof output - 4) {
            if (fwrite(output, 1, used, stdout) != used) {
                used = 0;
                failure = "write error";
                break;
            }
            used = 0;
        }
    }
    if (used && fwrite(output, 1, used, stdout) != used)
        failure = "write error";
    if (ferror(in))
        failure = "read error";
    if (in != stdin && fclose(in))
        failure = "input close error";
    if (fflush(stdout) || ferror(stdout))
        failure = "write error";
    if (failure)
        fprintf(stderr, "macroman: %s\n", failure);
    return failure != NULL;
}
