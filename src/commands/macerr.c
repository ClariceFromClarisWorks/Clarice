/* Read-only OSErr lookup. Share wording without extending the resident table. */
#include "../help-output.h"
#define CLARICE_ERROR_NAMES
#include "../mac-error.h"
#include <stdio.h>

static int result_code(const char *s, int *code) {
    int negative = *s == '-';
    if (negative || *s == '+')
        s++;
    if (!*s)
        return 0;
    long n = 0;
    while (*s) {
        if (*s < '0' || *s > '9')
            return 0;
        n = n * 10 + (*s++ - '0');
        if (n > 32767 + negative)
            return 0;
    }
    *code = negative ? -n : n;
    return 1;
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1,
            "Usage: macerr NUMBER ...\n"
            "Look up signed decimal Mac OS errors (-32768 to 32767).\n"
            "Example: macerr -43 -108 -23016\n"
            "Covers common File Manager, memory and MacTCP codes. Check the calling service for context.\n"
            "Exit 1 for unknown codes or output failure, 2 for invalid input.\n");
    if (argc < 2) {
        help_output(2, "Usage: macerr NUMBER ...\n");
        return 2;
    }
    int status = 0;
    for (int i = 1; i < argc; i++) {
        int code;
        char line[132];
        int fd = 2;
        if (!result_code(argv[i], &code)) {
            snprintf(line, sizeof line, "macerr: invalid number: %.32s\n", argv[i]);
            status = 2;
        } else {
            const char *message = mac_error_description(code);
            if (message) {
                snprintf(line, sizeof line, "%d %s\n", code, message);
                fd = 1;
            } else {
                snprintf(line, sizeof line, "macerr: %d: unknown result code\n", code);
                if (!status)
                    status = 1;
            }
        }
        int e = help_output(fd, line);
        if (e)
            return e;
    }
    return status;
}
