#include "extra.h"
#include "../../help-output.h"
int study_less_fd;
static int opened;
#ifdef CLARICE_LESS_TEST
static const char *keys;
#endif
int study_less_isatty(int fd) {
#ifdef CLARICE_LESS_TEST
    if (getenv("STUDY_PAGER_KEYS"))
        return fd == 1;
#endif
    return cli_isatty(fd);
}

int study_less_begin(void) {
#ifdef CLARICE_LESS_TEST
    keys = getenv("STUDY_PAGER_KEYS");
#endif
    if (app_screen_open()) {
        /* A remote shell must never borrow the local keyboard or display. */
        fputs("less: no local screen available. Try head FILE or redirect output.\n", stderr);
        return 1;
    }
    opened = 1;
    return 0;
}

static char key_buffer[KEYCODE_BUFFER_SIZE];
int study_key_poll(struct study_pollfd *p, int count, int timeout) {
    (void)p;
    (void)count;
#ifdef CLARICE_LESS_TEST
    if (keys)
        return 1;
#endif
    int ticks = timeout < 0 ? -1 : (timeout * 60 + 999) / 1000;
    for (;;) {
        if (app_screen_pending())
            return 1;
        if (!ticks)
            return 0;
        if (cli_pause_ticks(1))
            port_exit(130);
        if (ticks > 0)
            --ticks;
    }
}
long study_key_read(int fd, void *buf, unsigned long n) {
    (void)fd;
    if (!n)
        return 0;
#ifdef CLARICE_LESS_TEST
    if (keys) {
        port_poll();
        unsigned char c = 'q';
        if (*keys) {
            if (keys[0] == '\\' && keys[1] == 'r') {
                keys += 2;
                c = '\r';
            } else
                c = (unsigned char)*keys++;
        }
        *(unsigned char *)buf = c;
        if (c == 3)
            port_exit(130);
        return 1;
    }
#endif
    long got = app_screen_read(buf, 1);
    if (got < 0) {
        port_poll();
        port_exit(1);
    }
    if (got == 1 && *(unsigned char *)buf == 3)
        port_exit(130);
    return got;
}

int study_less_key(void) {
    fflush(NULL);
    return (int)read_key(0, key_buffer, -1);
}

extern int less_runtime_main(int, char **);
int clarice_main(int argc, char **argv) {
    int rc = less_runtime_main(argc, argv);
    if (opened) {
        app_screen_close();
        opened = 0;
    }
    return rc;
}
#ifndef __m68k__
int app_screen_open(void) {
    return 0;
}

void app_screen_close(void) {
}

int app_columns(void) {
    return 80;
}

int app_screen_rows(void) {
    return 24;
}

int app_screen_pending(void) {
    return 0;
}
long app_screen_read(void *p, unsigned long n) {
    return port_read(0, p, n);
}
#endif

int xopen(const char *p, int flags) {
    int f = port_open(p, flags);
    if (f < 0)
        bb_simple_perror_msg_and_die(p);
    return f;
}

int access(const char *p, int mode) {
    if (mode != R_OK && mode != F_OK) {
        errno = EINVAL;
        return -1;
    }
    int f = port_open(p, O_RDONLY);
    if (f < 0)
        return -1;
    return port_close(f);
}

extern int less_main(int, char **);
int upstream_main(int argc, char **argv) {
    applet_name = "less";
    GETOPT_RESET();
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        puts("BusyBox less 1.37.0 / Clarice");
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1,
            "Usage: less [-EMmN~ISFR] [FILE ...]\n"
            "\n"
            "View text data forks; without FILE read stdin or a completed shell pipeline.\n"
            "With redirected output, copy input without terminal control sequences.\n"
            "\n"
            "Keys:\n"
            "  Space/f, b\tPage forward/back.\n"
            "  j/Down, k/Up\tMove one line.\n"
            "  g/Home, G/End\tBeginning/end.\n"
            "  /pattern, ?pattern\tForward/backward search.\n"
            "  n, N\tRepeat search forward/backward.\n"
            "  q\tQuit and restore prompt.\n"
            "\n"
            "Options:\n"
            "  -N\tLine numbers.\n"
            "  -S\tTruncate long lines instead of wrapping.\n"
            "  -I\tCase-insensitive search.\n"
            "  -E\tExit after reaching EOF.\n"
            "  -F\tExit if one screen is enough.\n"
            "  -M, -m\tVerbose/percentage prompt.\n"
            "  -~\tOmit end-of-file tildes.\n"
            "  -R\tPass selected ANSI colour sequences.\n"
            "Keyboard stays on Clarice's local terminal when stdin is redirected.\n"
            "Resize before starting less. For remote sessions use head FILE or redirect output.\n"
            "Lines are retained for backward navigation and can exhaust available memory.\n"
            "\n"
            "Example:\n"
            "  less notes\n"
            "\n"
            "Exit status: 0 normal quit, nonzero error, 130 cancellation.\n");
    char **v = xmalloc((argc + 1) * sizeof *v);
    for (int i = 0; i < argc; i++)
        v[i] = xstrdup(argv[i]);
    v[argc] = 0;
    return less_main(argc, v);
}
