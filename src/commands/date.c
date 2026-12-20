/* The Macintosh clock already contains local civil time. */
#include "../help-output.h"
#include <Multiverse.h>
#include <stdio.h>

extern unsigned long cli_mac_time(void);
extern long cli_write(int, const void *, unsigned long);
extern int app_yield(void);

int clarice_main(int argc, char **argv) {
    const char *format = "%Y-%m-%d %H:%M:%S";
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, "Usage: date [+FORMAT]\n"
                              "Print local time as YYYY-MM-DD HH:MM:SS. Read only.\n"
                              "  %Y %m %d\tYear, month, day.\n"
                              "  %H %M %S\tHour (00-23), minute, second.\n"
                              "  %%\tA literal percent sign.\n"
                              "Example: echo OK >log-$(date +%Y%m%d).txt\n");
    if (argc == 2 && argv[1][0] == '+')
        format = argv[1] + 1;
    else if (argc != 1)
        goto usage;

    /* Validate the whole format before writing any partial timestamp. */
    for (const char *p = format; *p; p++)
        if (*p == '%' && (!*++p || !strchr("YmdHMS%", *p)))
            goto usage;
    if (app_yield())
        return 130;
    DateTimeRec now;
    SecondsToDate(cli_mac_time(), &now);
    const int values[] = {now.year, now.month, now.day, now.hour, now.minute, now.second};
    const char *codes = "YmdHMS";
    char out[128];
    unsigned used = 0;
    for (const char *p = format; *p; p++) {
        if (*p != '%' || *++p == '%')
            out[used++] = *p;
        else {
            int index = strchr(codes, *p) - codes;
            used += snprintf(out + used, sizeof out - used, index ? "%02d" : "%04d", values[index]);
        }
        if (used >= sizeof out - 8) {
            if (cli_write(1, out, used) != (long)used)
                return 1;
            used = 0;
            if (app_yield())
                return 130;
        }
    }
    out[used++] = '\n';
    return cli_write(1, out, used) != (long)used;
usage:
    help_output(2, "Usage: date [+FORMAT] (supports %Y %m %d %H %M %S %%)\n");
    return 2;
}
