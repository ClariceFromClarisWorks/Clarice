/* Passive host identification using the same hardware snapshot as Clarice info. */
#include "../hardware.h"
#include "../help-output.h"
#include <Multiverse.h>
#include <stdio.h>
#include <string.h>

extern long cli_write(int, const void *, unsigned long);

static int line(int fd, const char *text) {
    unsigned long n = strlen(text);
    return cli_write(fd, text, n) != (long)n;
}

static int query(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: gestalt selector\n"
               "Read a single Gestalt value in decimal.\n"
               "  mach\tMachine ID.\n"
               "  proc\tProcessor code.\n"
               "  fpu\tFPU code, zero if absent.\n"
               "  ram\tInstalled RAM in bytes.\n"
               "  sysv\tRaw packed System version. For the installed release use uname -r.\n"
               "Only these selectors are accepted. Exit 1 if unavailable, 2 for usage.\n");
    uint32_t code = 0;
    if (argc == 2) {
        const char *name = argv[1];
        if (!strcmp(name, "mach"))
            code = 'mach';
        else if (!strcmp(name, "proc"))
            code = 'proc';
        else if (!strcmp(name, "fpu") || !strcmp(name, "fpu "))
            code = 'fpu ';
        else if (!strcmp(name, "ram") || !strcmp(name, "ram "))
            code = 'ram ';
        else if (!strcmp(name, "sysv"))
            code = 'sysv';
    }
    if (!code) {
        line(2, "Usage: gestalt mach|proc|fpu|ram|sysv\n");
        return 2;
    }

    /* A successful 'mach' proves the trap is present. SysEnvirons model
       codes and the System resource version are not raw Gestalt values. */
    ClariceHardware hw;
    int32_t value;
    if (cli_hardware(&hw, sizeof hw) || hw.model_namespace != 2 || Gestalt(code, &value)) {
        line(2, "gestalt: selector unavailable on this system\n");
        return 1;
    }
    char result[16];
    snprintf(result, sizeof result, "%ld\n", (long)value);
    return line(1, result);
}

enum { SYSTEM = 1, RELEASE = 2, MODEL = 4, CPU = 8, ALL = 15 };

static int identify(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: uname [-asrmp]\n"
               "Identify the Macintosh running Clarice.\n"
               "  -s\tOperating system (default).\n"
               "  -r\tInstalled System release.\n"
               "  -m\tMacintosh model.\n"
               "  -p\tProcessor.\n"
               "  -a\tAll four fields in this order.\n"
               "Missing fields print unknown and return 1. Invalid options return 2.\n");
    unsigned fields = 0;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--") && i + 1 == argc)
            break;
        if (*arg++ != '-' || !*arg)
            goto usage;
        for (; *arg; arg++) {
            switch (*arg) {
                case 'a':
                    fields = ALL;
                    break;
                case 's':
                    fields |= SYSTEM;
                    break;
                case 'r':
                    fields |= RELEASE;
                    break;
                case 'm':
                    fields |= MODEL;
                    break;
                case 'p':
                    fields |= CPU;
                    break;
                default:
                    goto usage;
            }
        }
    }
    if (!fields || fields == SYSTEM)
        return line(1, "Mac OS\n");
    ClariceHardware hw;
    if (cli_hardware(&hw, sizeof hw))
        memset(&hw, 0, sizeof hw);
    static const char *const processors[] = {NULL, "68000", "68010", "68020", "68030", "68040"};
    char version[16], result[104] = "";
    snprintf(version, sizeof version, "%x.%x.%x", hw.system >> 8, (hw.system >> 4) & 15,
             hw.system & 15);
    const char *values[] = {
        "Mac OS", hw.system ? version : NULL, hw.model_name[0] ? hw.model_name : NULL,
        hw.cpu < sizeof processors / sizeof *processors ? processors[hw.cpu] : NULL};
    int missing = 0;
    for (unsigned i = 0; i < 4; i++) {
        if (!(fields & (1u << i)))
            continue;
        if (*result)
            strcat(result, " ");
        if (!values[i])
            missing = 1;
        strcat(result, values[i] ? values[i] : "unknown");
    }
    strcat(result, "\n");
    return line(1, result) || missing;
usage:
    line(2, "Usage: uname [-asrmp]\n");
    return 2;
}

int clarice_main(int argc, char **argv) {
    return !strcmp(CLARICE_TOOL, "gestalt") ? query(argc, argv) : identify(argc, argv);
}
