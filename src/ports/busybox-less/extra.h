#pragma once
#include "libbb.h"
#include <time.h>
#include <termios.h>
#undef ENABLE_FEATURE_LESS_ASK_TERMINAL
#define ENABLE_FEATURE_LESS_ASK_TERMINAL 0
#undef IF_FEATURE_LESS_ASK_TERMINAL
#define IF_FEATURE_LESS_ASK_TERMINAL(...)
#undef ENABLE_FEATURE_LESS_BRACKETS
#define ENABLE_FEATURE_LESS_BRACKETS 1
#undef IF_FEATURE_LESS_BRACKETS
#define IF_FEATURE_LESS_BRACKETS(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_DASHCMD
#define ENABLE_FEATURE_LESS_DASHCMD 1
#undef IF_FEATURE_LESS_DASHCMD
#define IF_FEATURE_LESS_DASHCMD(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_ENV
#define ENABLE_FEATURE_LESS_ENV 1
#undef IF_FEATURE_LESS_ENV
#define IF_FEATURE_LESS_ENV(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_FLAGS
#define ENABLE_FEATURE_LESS_FLAGS 0
#undef IF_FEATURE_LESS_FLAGS
#define IF_FEATURE_LESS_FLAGS(...)
#undef ENABLE_FEATURE_LESS_LINENUMS
#define ENABLE_FEATURE_LESS_LINENUMS 1
#undef IF_FEATURE_LESS_LINENUMS
#define IF_FEATURE_LESS_LINENUMS(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_MARKS
#define ENABLE_FEATURE_LESS_MARKS 1
#undef IF_FEATURE_LESS_MARKS
#define IF_FEATURE_LESS_MARKS(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_RAW
#define ENABLE_FEATURE_LESS_RAW 1
#undef IF_FEATURE_LESS_RAW
#define IF_FEATURE_LESS_RAW(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_REGEXP
#define ENABLE_FEATURE_LESS_REGEXP 1
#undef IF_FEATURE_LESS_REGEXP
#define IF_FEATURE_LESS_REGEXP(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_TRUNCATE
#define ENABLE_FEATURE_LESS_TRUNCATE 1
#undef IF_FEATURE_LESS_TRUNCATE
#define IF_FEATURE_LESS_TRUNCATE(...) __VA_ARGS__
#undef ENABLE_FEATURE_LESS_WINCH
#define ENABLE_FEATURE_LESS_WINCH 0
#undef IF_FEATURE_LESS_WINCH
#define IF_FEATURE_LESS_WINCH(...)
#undef CONFIG_FEATURE_LESS_MAXLINES
#define CONFIG_FEATURE_LESS_MAXLINES 9999999
#define COMMON_BUFSIZE 4096
#define KEYCODE_BUFFER_SIZE 16
#define KEYCODE_UP (-2)
#define KEYCODE_DOWN (-3)
#define KEYCODE_HOME (-6)
#define KEYCODE_END (-7)
#define KEYCODE_PAGEUP (-10)
#define KEYCODE_PAGEDOWN (-11)
#define TRUE 1
#define FALSE 0
#undef exit_SUCCESS
#define exit_SUCCESS() port_exit(0)
#define fflush_all() fflush(NULL)
extern int app_screen_open(void), app_screen_rows(void), app_columns(void),
    app_screen_pending(void), cli_pause_ticks(unsigned long);
extern void app_screen_close(void);
int study_less_key(void), study_less_begin(void);
extern int study_less_fd;
#ifdef __m68k__
extern unsigned long cli_unix_time(void);
static time_t study_less_time(time_t *p) {
    time_t t = cli_unix_time();
    if (p)
        *p = t;
    return t;
}
#define time study_less_time
#endif

int study_less_isatty(int);
#undef isatty
#define isatty study_less_isatty

int xopen(const char *, int);
unsigned bb_strtou(const char *, char **, int);

int cli_isatty(int), app_yield(void);
#if UINT_MAX == ULONG_MAX
#define bb_strtou bb_strtoul
unsigned long bb_strtoul(const char *, char **, int);
#endif

#ifdef __m68k__
char *port_curses_getenv(const char *);
#define getenv port_curses_getenv
#endif

#define KEYCODE_RIGHT (-4)
#define KEYCODE_LEFT (-5)
#define KEYCODE_INSERT (-8)
#define KEYCODE_DELETE (-9)
#define KEYCODE_ALT_BACKSPACE (-12 & ~0x20)
#define KEYCODE_ALT_D (-13 & ~0x20)
#define KEYCODE_ALT_RIGHT (-4 & ~0x20)
#define KEYCODE_ALT_LEFT (-5 & ~0x20)
#define KEYCODE_CTRL_RIGHT (-4 & ~0x40)
#define KEYCODE_CTRL_LEFT (-5 & ~0x40)
#define KEYCODE_CURSOR_POS (-0x100)
extern long app_screen_read(void *, unsigned long);
struct study_pollfd {
    int fd, events;
};
int study_key_poll(struct study_pollfd *, int, int);
long study_key_read(int, void *, unsigned long);
int64_t read_key(int, char *, int);
