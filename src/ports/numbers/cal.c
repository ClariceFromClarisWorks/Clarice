/* sbase cal.c at c546c3a5. See ../../vendor/sbase/LICENSE.
 * Absolute day calculation follows BusyBox 1.37.0 util-linux/cal.c.
 * Copyright (c) 1989, 1993, 1994 The Regents of the University of California.
 * See licenses/bsd-cal.txt and licenses/busybox/LICENSE.
 * Adapted 2026-12-23 for the local Macintosh clock and CLX streams. */
#define COMMAND "cal"
#define HELP "Usage: cal [-13ymsj] [[MONTH] YEAR]\n" \
"Show this month or a year (1 to 9999). Supply a month number before a year to see one month. The calendar skips 3 to 13 September 1752.\n" \
"  -1, -3\tOne month or the previous, selected and next months.\n  -y\tFull year.\n  -m, -s\tStart on Monday or Sunday (default).\n  -j\tShow day numbers within the year.\n" \
"Examples\n  cal 2 2000\n  cal -m 1987\nExit 0 on success, 1 on write failure, 2 on usage, 130 if interrupted.\n"
#ifdef __m68k__
#include <Multiverse.h>
extern unsigned long cli_mac_time(void);
#else
#include <time.h>
#endif
#include "numeric.h"
static const char *months[] = {"January",   "February", "March",    "April",
                               "May",       "June",     "July",     "August",
                               "September", "October",  "November", "December"};
static const char *days[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
static int first, julian;
static int length(int y, int m) {
    static const int sizes[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return sizes[m - 1] + (m == 2 && y % 4 == 0 && (y <= 1752 || y % 100 != 0 || y % 400 == 0));
}
static int ordinal(int y, int m) {
    int d = 0;
    for (int j = 1; j < m; ++j)
        d += length(y, j);
    return d;
}
static int weekday(int year, int month) {
    /* Account for the British calendar change after September 1752. */
    long prior = year - 1;
    long day = prior * 365 + prior / 4 + ordinal(year, month);
    if (year > 1752 || (year == 1752 && month > 9))
        day += -11 - (prior / 100 - 17) + (prior / 400 - 4);
    return (day + 6) % 7;
}
static void grid(int year, int month, char rows[8][28]) {
    int colwidth = julian ? 4 : 3, width = colwidth * 7 - 1;
    char title[24];
    snprintf(title, sizeof(title), "%s %d", months[month - 1], year);
    memcpy(rows[0] + (width - strlen(title)) / 2, title, strlen(title));
    for (int i = 0; i < 7; ++i)
        memcpy(rows[1] + i * colwidth + julian, days[(first + i) % 7], 2);
    int start = (weekday(year, month) + 7 - first) % 7, base = julian ? ordinal(year, month) : 0;
    for (int d = 1; d <= length(year, month); ++d) {
        if (year == 1752 && month == 9 && d == 3)
            d = 14;
        int n = d + base, pos = start++;
        char *end = rows[2 + pos / 7] + (pos % 7 + 1) * colwidth - 1;
        do {
            *--end = '0' + n % 10;
            n /= 10;
        } while (n);
    }
}
static int argument(const char *s, int max) {
    char *end;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || *end || n < 1 || n > max)
        usage();
    return n;
}
static int run(int argc, char **argv) {
    int year, month, span = 0;
#ifdef __m68k__
    DateTimeRec now;
    SecondsToDate(cli_mac_time(), &now);
    year = now.year;
    month = now.month;
#else
    time_t now = time(NULL);
    struct tm *today = localtime(&now);
    if (!today)
        fatal(1, "clock unavailable");
    year = today->tm_year + 1900;
    month = today->tm_mon + 1;
#endif
    --argc;
    ++argv;
    while (argc && argv[0][0] == '-') {
        const char *s = *argv++;
        --argc;
        if (!strcmp(s, "--"))
            break;
        if (!s[1])
            usage();
        while (*++s)
            switch (*s) {
                case '1':
                    span = 1;
                    break;
                case '3':
                    span = 3;
                    break;
                case 'y':
                    span = 12;
                    break;
                case 'm':
                    first = 1;
                    break;
                case 's':
                    first = 0;
                    break;
                case 'j':
                    julian = 1;
                    break;
                default:
                    usage();
            }
    }
    if (argc > 2)
        usage();
    if (argc)
        year = argument(argv[argc - 1], 9999);
    if (argc == 2)
        month = argument(argv[0], 12);
    if (!span)
        span = argc == 1 ? 12 : 1;
    if (span == 12)
        month = 1;
    int start = (year - 1) * 12 + month - 1 - (span == 3);
    if (start < 0) {
        start = 0;
        --span;
    }
    if (start + span > 9999 * 12)
        --span;
    int columns = julian ? 2 : 3;
    for (int i = 0; i < span; i += columns) {
        char cells[3][8][28];
        memset(cells, ' ', sizeof cells);
        int count = span - i < columns ? span - i : columns;
        for (int j = 0; j < count; j++) {
            int n = start + i + j;
            grid(n / 12 + 1, n % 12 + 1, cells[j]);
        }
        if (i)
            emit("\n", 1);
        for (int row = 0; row < 8; row++) {
            int last = count - 1;
            int span_width = julian ? 27 : 20;
            while (last > 0) {
                int k = 0;
                while (k < span_width && cells[last][row][k] == ' ')
                    ++k;
                if (k != span_width)
                    break;
                --last;
            }
            for (int j = 0; j <= last; j++) {
                if (j)
                    emit("  ", 2);
                int width = julian ? 27 : 20;
                if (j == last)
                    while (width && cells[j][row][width - 1] == ' ')
                        --width;
                emit(cells[j][row], width);
            }
            emit("\n", 1);
            port_poll();
        }
    }
    return 0;
}
