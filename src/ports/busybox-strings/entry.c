#include "libbb.h"
#include "../../help-output.h"

extern int strings_main(int argc, char **argv);

static const char strings_help[] =
    "Usage: strings [-afo] [-n LEN] [-t o|d|x] [FILE...]\n"
    "\n"
    "Print runs of ASCII printable bytes (space through ~) and tabs, one run per line.\n"
    "\n"
    "Options:\n"
    "  -a\tScan the whole input (already the default).\n"
    "  -n LEN\tMinimum run length, default 4; decimal 1 through 2147483647.\n"
    "  -f\tPrefix each run with its input name.\n"
    "  -o\tPrefix each run with its octal byte offset.\n"
    "  -t o|d|x\tSelect octal, decimal or hexadecimal byte offsets.\n"
    "  --\tEnd options; use - or no files for standard input.\n"
    "Data forks and byte streams only; no object-section or Unicode decoding.\n"
    "LEN + 1 bytes of working storage must fit available application memory; long runs "
    "are streamed.\n"
    "Each input is limited by signed 32-bit offsets to 2147483647 bytes. A later "
    "failure may leave partial output.\n"
    "\n"
    "Example:\n"
    "  strings -n 8 sample\n"
    "\n"
    "Exit status: 0 success, nonzero failure, 130 cancellation.\n"
    "BusyBox 1.37.0 / Clarice strings.\n";

int upstream_main(int argc, char **argv) {
    applet_name = "strings";
    GETOPT_RESET();
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        puts("BusyBox 1.37.0 / Clarice strings");
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, strings_help);

    /* getopt and the stdin fallback mutate argv; never lend shell storage. */
    if (argc < 1 || (size_t)argc >= SIZE_MAX / sizeof(char *))
        bb_show_usage();
    char **copy = xmalloc(((size_t)argc + 1) * sizeof(*copy));
    for (int i = 0; i < argc; i++)
        copy[i] = xstrdup(argv[i]);
    copy[argc] = NULL;
    return strings_main(argc, copy);
}
