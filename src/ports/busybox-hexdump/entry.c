/* SPDX-License-Identifier: GPL-2.0-only
 * Standalone CLX adaptation, 16 December 2026.
 * Argument protection and help follow Clarice's BusyBox strings adapter.
 */
#include "libbb.h"
#include "help-output.h"

extern int hexdump_main(int, char **);

static const char usage[] = "Usage: hexdump [-bcdoxCv] [-s OFFSET] [-n LENGTH] [--] [FILE...]\n"
                            "Read data forks consecutively. Use - or omit files for stdin.\n"
                            "  -C\tHex bytes and ASCII, 16 bytes per line (78 columns).\n"
                            "  -b, -c\tOctal bytes or escaped characters.\n"
                            "  -d, -o, -x\tDecimal, octal or hex 16-bit words, high byte first.\n"
                            "  -v\tPrint repeated lines instead of a single star.\n"
                            "  -s OFFSET\tSkip bytes (decimal, leading 0 octal or 0x hex).\n"
                            "  -n LENGTH\tRead at most this many bytes after skipping (decimal).\n"
                            "Use the default compact hex words on narrow screens.\n"
                            "Numeric arguments and total offset "
                            "are limited to 2147483647. No -e, -f or suffixes.\n"
                            "Example: hexdump -n 16 /bin/strings\n"
                            "Exit 0 on success, 130 on cancellation, other nonzero on error.\n"
                            "BusyBox 1.37.0 / hexdump for Clarice.\n";

int upstream_main(int argc, char **argv) {
    applet_name = "hexdump";
    GETOPT_RESET();
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, usage);
    if (argc == 2 && !strcmp(argv[1], "--version"))
        return puts("BusyBox 1.37.0 / hexdump for Clarice") == EOF;
    if (argc < 1 || (size_t)argc >= SIZE_MAX / sizeof(char *))
        bb_show_usage();
    char **copy = xmalloc(((size_t)argc + 1) * sizeof(*copy));
    for (int i = 0; i < argc; i++)
        copy[i] = xstrdup(argv[i]);
    copy[argc] = NULL;
    return hexdump_main(argc, copy);
}
