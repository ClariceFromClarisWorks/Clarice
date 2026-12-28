/* Native Macintosh Telnet client using genuine upstream libtelnet.
 * Transport and rendering remain Clarice services; protocol state is upstream. */
#include "../sys6.h"
#include "network/native.h"
#include <Errors.h>
#include <stdio.h>
#include <string.h>
extern int cli_isatty(int), app_serial_tty(int), app_serial_key(void);
extern long cli_write(int, const void *, unsigned long);
extern unsigned long cli_ticks(void);
#define IAC 255
#define WILL 251
#define WONT 252
#define DO 253
#define DONT 254
#define SB 250
#define SE 240
#define ECHO 1
#define SGA 3
#define TTYPE 24
#define NAWS 31
#include "terminal/vt100.h"
#include "network/telnet-engine.h"
#include "../help-output.h"
#include "../remote-settings.h"
extern void *cli_alloc(unsigned long);
extern void cli_free(void *);
extern long cli_read(int, void *, unsigned long);
extern int app_screen_open(void), app_screen_rows(void), app_screen_pending(void),
    app_columns(void);
extern void app_screen_close(void);
static Vt100 *vt;
static int dumb, lastrow, lastcol, lastcursor, key_state;
static unsigned long key_tick, paint_tick;
static unsigned paint_bytes;
static NetConn conn;
static unsigned char rx[512], tx[256], display[512];
static unsigned dn, tn;
static telnet_t *engine;
static int protocol_failed;
static int cr, escaped, mac_error;
#define LOCAL_LINE_CAPACITY 512
static unsigned char *local_line;
static unsigned local_used;
static int local_overflow;
static unsigned long protocol_tick;
static const char *reason;
static int raw_flush(void) {
    if (dn && cli_write(1, display, dn) != (long)dn) {
        reason = "terminal output failed";
        return 0;
    }
    dn = 0;
    return 1;
}

static int raw_show(unsigned char c) {
    if (dn == sizeof display && !raw_flush())
        return 0;
    display[dn++] = c;
    return 1;
}

static int show(unsigned char c) {
    if (vt) {
        if (!vt_byte(vt, c)) {
            reason = "oversized or invalid terminal control";
            return 0;
        }
        return 1;
    }
    return raw_show(c);
}

static int paint_text(const char *s) {
    while (*s)
        if (!raw_show(*s++))
            return 0;
    return 1;
}

static int flush_display(void) {
    /* Keep processing the wire while local controls cover the remote screen. */
    if (vt && escaped)
        return raw_flush();
    if (vt) {
        CliScreen *s = &vt->s;
        int changed = lastrow != s->row || lastcol != s->col || lastcursor != s->cursor;
        for (int r = 0; r < s->rows; r++)
            if (s->dirty[r]) {
                char pos[32];
                int attr = -1;
                changed = 1;
                snprintf(pos, sizeof pos, "\033[%d;1H", r + 1);
                if (!paint_text(pos))
                    return 0;
                for (int c = 0; c < s->cols; c++) {
                    int a = s->attrs[r][c] ^ vt->global_reverse;
                    if (a != attr) {
                        if (!paint_text(a ? "\033[7m" : "\033[0m"))
                            return 0;
                        attr = a;
                    }
                    if (!raw_show(s->cells[r][c] ? s->cells[r][c] : ' '))
                        return 0;
                }
                s->dirty[r] = 0;
            }
        if (changed) {
            char pos[48];
            snprintf(pos, sizeof pos, "\033[0m\033[%d;%dH\033[?25%c", s->row + 1, s->col + 1,
                     s->cursor ? 'h' : 'l');
            if (!paint_text(pos))
                return 0;
        }
        lastrow = s->row;
        lastcol = s->col;
        lastcursor = s->cursor;
    }
    paint_tick = cli_ticks();
    paint_bytes = 0;
    return raw_flush();
}

static int flush_tx(void) {
    if (tn) {
        mac_error = NetSend(&conn, tx, tn);
        if (mac_error) {
            reason = "send failed";
            return 0;
        }
    }
    tn = 0;
    return 1;
}

static int wire(unsigned char c) {
    if (tn == sizeof tx && !flush_tx())
        return 0;
    tx[tn++] = c;
    return 1;
}

static int reply(void *context, const char *s, unsigned n) {
    (void)context;
    telnet_send(engine, s, n);
    return !protocol_failed;
}

static int erase_local_byte(void) {
    return show(8) && show(' ') && show(8);
}

static int clear_local_line(void) {
    while (local_used) {
        local_line[--local_used] = 0;
        if (!erase_local_byte())
            return 0;
    }
    local_overflow = 0;
    return 1;
}

static int size_reply(void) {
    unsigned char bytes[4];
    int cols = vt ? vt->s.cols : app_columns(), rows = vt ? vt->s.rows : app_screen_rows();
    bytes[0] = cols >> 8;
    bytes[1] = cols;
    bytes[2] = rows >> 8;
    bytes[3] = rows;
    telnet_subnegotiation(engine, NAWS, (const char *)bytes, sizeof bytes);
    return !protocol_failed;
}

static void protocol_event(telnet_t *t, telnet_event_t *e, void *context) {
    (void)context;
    if (protocol_failed)
        return;
    switch (e->type) {
        case TELNET_EV_SEND:
            for (size_t i = 0; i < e->data.size; i++)
                if (!wire((unsigned char)e->data.buffer[i])) {
                    protocol_failed = 1;
                    break;
                }
            break;
        case TELNET_EV_DATA:
            for (size_t i = 0; i < e->data.size; i++) {
                unsigned char c = e->data.buffer[i];
                /* Keep CR LF for the native screen; only remove NVT CR padding. */
                if (cr && !clarice_telnet_enabled(t, TELNET_TELOPT_BINARY, 0)) {
                    cr = 0;
                    if (!c)
                        continue;
                }
                cr = c == '\r';
                if (!show(c)) {
                    protocol_failed = 1;
                    break;
                }
            }
            break;
        case TELNET_EV_WILL:
            /* A peer taking over echo also takes over character input. Never send a
     buffered fragment into a potentially different prompt. */
            if (e->neg.telopt == ECHO && local_line && (local_used || local_overflow)) {
                if (!clear_local_line() || !show('\a'))
                    protocol_failed = 1;
            }
            break;
        case TELNET_EV_DO:
            if (e->neg.telopt == NAWS && !size_reply())
                protocol_failed = 1;
            break;
        case TELNET_EV_TTYPE:
            if (e->ttype.cmd == TELNET_TTYPE_SEND && clarice_telnet_enabled(t, TTYPE, 1))
                telnet_ttype_is(t, dumb ? "DUMB" : "VT100");
            break;
        case TELNET_EV_IAC:
            if (e->iac.cmd == TELNET_EC && !show(8))
                protocol_failed = 1;
            break;
        case TELNET_EV_ERROR:
        case TELNET_EV_WARNING:
            /* Upstream messages are callback-local: never retain their pointers. */
            reason = e->error.errcode == TELNET_ENOMEM ? "insufficient memory for Telnet protocol"
                                                       : "invalid or oversized Telnet control";
            protocol_failed = 1;
            break;
        default:
            break;
    }
}

static int protocol_open(void) {
    static const telnet_telopt_t options[] = {{TELNET_TELOPT_BINARY, TELNET_WILL, TELNET_DO},
                                              {ECHO, TELNET_WONT, TELNET_DO},
                                              {SGA, TELNET_WILL, TELNET_DO},
                                              {TTYPE, TELNET_WILL, TELNET_DONT},
                                              {NAWS, TELNET_WILL, TELNET_DONT},
                                              {-1, 0, 0}};
    /* Only the VT100 path owns a screen and can drive a raw editor. */
    engine = telnet_init(dumb ? options + 1 : options, protocol_event, 0, 0);
    if (!engine) {
        reason = "insufficient memory for Telnet protocol";
        return 0;
    }
    return 1;
}

static int receive(unsigned char c) {
    int pending = clarice_telnet_pending(engine);
    telnet_recv(engine, (const char *)&c, 1);
    if (!pending && clarice_telnet_pending(engine))
        protocol_tick = cli_ticks();
    return !protocol_failed;
}
/* ETX maps to Telnet IP, without TCP urgent/SYNCH. Send just CR on an eight-bit connection. */
static int send_key(unsigned c) {
    if (c == 3) {
        telnet_iac(engine, TELNET_IP);
        return !protocol_failed;
    }
    if (c == 8)
        c = 127;
    {
        char ch = c;
        telnet_send(engine, &ch, 1);
        if (c == '\r' && !clarice_telnet_enabled(engine, TELNET_TELOPT_BINARY, 1))
            telnet_send(engine, "\n", 1);
        if (protocol_failed)
            return 0;
    }
    if (!clarice_telnet_enabled(engine, ECHO, 0)) {
        if (c == 127)
            return show(8) && show(' ') && show(8);
        if (c == '\r')
            return show('\r') && show('\n');
        if (c >= 32 || c == '\t')
            return show(c);
    }
    return 1;
}

static int local_line_key(unsigned char key) {
    if (key == 3 || key == 21) {
        if (!clear_local_line())
            return 0;
        return key == 21 || send_key(key);
    }
    if (key == 8 || key == 127) {
        if (!local_used || local_overflow)
            return 1;
        local_line[--local_used] = 0;
        return erase_local_byte();
    }
    if (key == '\r' || key == '\n') {
        if (local_overflow) {
            if (!clear_local_line())
                return 0;
            return show('\a');
        }
        telnet_send(engine, (const char *)local_line, local_used);
        memset(local_line, 0, local_used);
        local_used = 0;
        return !protocol_failed && send_key('\r');
    }
    if (key == 4 && local_used)
        return 1;
    if (key < 32 && key != '\t')
        return send_key(key);
    if (local_used == LOCAL_LINE_CAPACITY) {
        if (local_overflow)
            return 1;
        local_overflow = 1;
        return show('\a');
    }
    local_line[local_used++] = key;
    /* Match the server line editor's one-column representation of a tab. */
    return show(key == '\t' ? ' ' : key);
}

/* Core screen keys are normal CSI arrows; honour remote DECCKM without
 * confusing a physical arrow with the explicit Ctrl+] local escape. */
static int terminal_key(unsigned c) {
    if (local_line && !clarice_telnet_enabled(engine, ECHO, 0))
        return local_line_key((unsigned char)c);
    if (!vt)
        return send_key(c);
    if (key_state == 1) {
        if (c == '[') {
            key_state = 2;
            return 1;
        }
        key_state = 0;
        if (!send_key(27))
            return 0;
    } else if (key_state == 2) {
        key_state = 0;
        if (c >= 'A' && c <= 'D') {
            return wire(27) && wire(vt->appcursor ? 'O' : '[') && wire(c);
        }
        if (!send_key(27) || !send_key('['))
            return 0;
    }
    if (c == 27) {
        key_state = 1;
        key_tick = cli_ticks();
        return 1;
    }
    return send_key(c);
}

static int flush_pending_key(void) {
    int pending = key_state;
    key_state = 0;
    return !pending || (send_key(27) && (pending != 2 || send_key('[')));
}

static void message(const char *s) {
    cli_write(2, s, strlen(s));
}

/* Draw directly on the local terminal. The peer's VT buffer, including any
 * vi cursor or unsaved edits, survives until the user resumes. */
static int controls(unsigned long ip, unsigned long port) {
    char status[240];
    snprintf(status, sizeof status,
             "Telnet to %lu.%lu.%lu.%lu port %lu (plaintext)\r\n"
             "%s %dx%d, %s echo, BINARY in %s / out %s\r\n\r\n"
             "q close   i interrupt   b break   a are you there\r\n"
             "s status  Return resume   Repeat escape to send it\r\n",
             ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255, port, dumb ? "Text" : "VT100",
             vt ? vt->s.cols : app_columns(), vt ? vt->s.rows : app_screen_rows(),
             clarice_telnet_enabled(engine, ECHO, 0) ? "peer" : "local",
             clarice_telnet_enabled(engine, TELNET_TELOPT_BINARY, 0) ? "on" : "off",
             clarice_telnet_enabled(engine, TELNET_TELOPT_BINARY, 1) ? "on" : "off");
    return paint_text(vt ? "\033[0m\033[2J\033[H\033[?25h" : "\r\n") && paint_text(status) &&
           raw_flush();
}
static void resume_terminal(void) {
    escaped = 0;
    if (vt)
        memset(vt->s.dirty, 1, sizeof vt->s.dirty);
}

static int escape_code(const char *s) {
    if (*s && !s[1])
        return (unsigned char)*s;
    if (*s == '^' && s[1] && !s[2]) {
        if (s[1] == '?')
            return 127;
        if (s[1] >= '@' && s[1] <= '_')
            return s[1] - '@';
        if (s[1] >= 'a' && s[1] <= 'z')
            return s[1] - 'a' + 1;
    }
    return -1;
}

#define TELNET_FORMS "telnet [-8] [-e KEY|-E] HOST [PORT]\n" \
                     "       telnet --dumb [-e KEY|-E] HOST [PORT]\n" \
                     "       telnet --line [-e KEY|-E] HOST [PORT]\n"
static const char usage[] = "usage: " TELNET_FORMS;
int clarice_main(int argc, char **argv) {
    unsigned long ip = 0, port = 23;
    int result = 1, tty = 0;
    memset(&conn, 0, sizeof conn);
    engine = 0;
    protocol_failed = 0;
    int line_mode = 0, escape_key = 29, offer_binary = 0;
    local_line = NULL;
    local_used = 0;
    local_overflow = 0;
    dn = tn = 0;
    cr = escaped = mac_error = 0;
    vt = 0;
    dumb = key_state = 0;
    lastrow = lastcol = lastcursor = -1;
    paint_tick = 0;
    paint_bytes = 0;
    reason = "connection failed";
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: " TELNET_FORMS "\n"
               "Between Clarice Macs on a trusted network:\n"
               "  Server: telnetd --preferences (allow the client and set a password)\n"
               "  Client: telnet server 2323 (use the configured port)\n\n"
               "Open a monochrome VT100 terminal (default port 23). Use a trusted host. "
               "No encryption. Set the window size before connecting.\n"
               "Press Ctrl+] then q to disconnect. Command-period cancels locally. DNS "
               "or TCP can delay cancellation.\n"
               "\n"
               "Options:\n"
               "  -8\tRequest BINARY both ways. Cannot combine with --dumb or --line.\n"
               "  -e KEY\tChoose a local escape, e.g. '^T'.\n"
               "  -E\tDisable the local escape. Command-period still cancels.\n"
               "  --dumb\tPlain text. Send keys immediately.\n"
               "  --line\tEdit locally until the peer takes over echo.\n"
               "\n"
               "Keys:\n"
               "  Ctrl+]\tShow connection status and local controls.\n"
               "  q, Return\tDisconnect or resume from the controls.\n"
               "  i, b, a\tSend interrupt, break or are-you-there.\n"
               "  Ctrl+] twice\tSend the escape character to the peer.\n"
               "  Ctrl+C\tSend a Telnet interrupt to the peer.\n"
               "  Return\tSend CR LF, or CR in BINARY mode. Backspace sends DEL.\n"
               "\n"
               "VT100 accepts BINARY for remote vi. Tab goes to the peer.\n"
               "In line mode Ctrl+U clears input. Lines over 512 bytes are discarded.\n"
               "Both streams need terminals. No colour, UTF-8, transfers or autologin.\n"
               "Incomplete controls time out after 30 seconds. Overflow ends the session.\n"
               "\n"
               "Exit status: 0 closed, 1 error, 2 usage, 130 cancelled.\n");
    while (argc > 1 && argv[1][0] == '-') {
        if (!strcmp(argv[1], "-E"))
            escape_key = -1;
        else if (!strcmp(argv[1], "-e")) {
            if (argc < 3 || (escape_key = escape_code(argv[2])) < 0)
                goto usage;
            argc--;
            argv++;
        } else if (!strcmp(argv[1], "-8"))
            offer_binary = 1;
        else if (!dumb && (!strcmp(argv[1], "--dumb") || !strcmp(argv[1], "--line"))) {
            dumb = 1;
            line_mode = !strcmp(argv[1], "--line");
        } else
            goto usage;
        argc--;
        argv++;
    }
    if (offer_binary && dumb)
        goto usage;
    if (argc < 2 || argc > 3 || argv[1][0] == '-')
        goto usage;
    if (argc == 3) {
        port = 0;
        if (!*argv[2])
            goto usage;
        for (const char *p = argv[2]; *p; p++) {
            if (*p < '0' || *p > '9' || port > 6553)
                goto usage;
            port = port * 10 + *p - '0';
        }
        if (!port || port > 65535)
            goto usage;
    }
    if (!cli_isatty(0) || !cli_isatty(1)) {
        message("telnet: interactive terminal input/output required\n");
        return 2;
    }
    if (line_mode) {
        local_line = cli_alloc(LOCAL_LINE_CAPACITY);
        if (!local_line) {
            reason = "insufficient memory for local Telnet line";
            goto end;
        }
    }
    if (!protocol_open())
        goto end;
    reason = "system hostname resolution";
    mac_error = NetResolve(argv[1], &ip, app_yield, 1800);
    if (mac_error)
        goto end;
    reason = "opening connection";
    mac_error = NetConnect(&conn, ip, port);
    if (mac_error)
        goto end;
    if (dumb) {
        app_serial_tty(1);
        tty = 1;
        app_activity_interactive(1);
    } else {
        vt = cli_alloc(sizeof *vt);
        if (!vt) {
            reason = "insufficient memory for VT100 screen";
            goto end;
        }
        memset(vt, 0, sizeof *vt);
        vt->reply = reply;
        if (app_screen_open()) {
            reason = "cannot acquire terminal screen";
            goto end;
        }
        tty = 2;
        vt_reset(vt, app_screen_rows(), app_columns());
    }
    app_remote_indicator(CLARICE_TELNET_CLIENT, 1);
    if (offer_binary) {
        telnet_negotiate(engine, TELNET_WILL, TELNET_TELOPT_BINARY);
        telnet_negotiate(engine, TELNET_DO, TELNET_TELOPT_BINARY);
        if (protocol_failed || !flush_tx())
            goto end;
    }
    message(escape_key == 29 ? "Telnet connected. Ctrl+] for controls. Cmd-period cancels.\n"
                             : "Telnet connected. Cmd-period cancels.\n");
    for (;;) {
        if (app_yield()) {
            result = 130;
            break;
        }
        long n = NetAvailable(&conn);
        if (n < 0 && n != connectionClosing) {
            mac_error = n;
            reason = "connection status failed";
            goto end;
        }
        if (n == connectionClosing) {
            if (clarice_telnet_pending(engine)) {
                reason = "connection ended inside Telnet control";
                goto end;
            }
            if (vt && vt->parser) {
                reason = "connection ended inside terminal control";
                goto end;
            }
            result = 0;
            break;
        }
        int active = n != 0;
        if (n) {
            if (n > (long)sizeof rx)
                n = sizeof rx;
            n = NetRecv(&conn, rx, n, 1);
            if (n <= 0) {
                if (n < 0)
                    mac_error = n;
                reason = "receive failed";
                goto end;
            }
            for (long i = 0; i < n; i++)
                if (!receive(rx[i]))
                    goto end;
            paint_bytes += (unsigned)n;
        }
        if (clarice_telnet_pending(engine) && cli_ticks() - protocol_tick >= 1800) {
            reason = "incomplete Telnet control timeout";
            goto end;
        }
        for (unsigned i = 0; i < 64; i++) {
            int c;
            if (vt) {
                unsigned char key;
                if (!app_screen_pending())
                    break;
                c = cli_read(0, &key, 1) == 1 ? key : -2;
            } else
                c = app_serial_key();
            if (c == -1)
                break;
            if (c < 0) {
                reason = "keyboard queue overflow; session stopped";
                goto end;
            }
            active = 1;
            if (escaped) {
                if (c == escape_key) {
                    resume_terminal();
                    char literal = c;
                    telnet_send(engine, &literal, 1);
                } else if (c == 'q' || c == 'c') {
                    if (flush_tx())
                        result = 0;
                    goto end;
                } else if (c == 's' || c == '?') {
                    if (!controls(ip, port))
                        goto end;
                } else if (c == 'a' || c == 'b' || c == 'i') {
                    resume_terminal();
                    telnet_iac(engine, c == 'a' ? TELNET_AYT : c == 'b' ? TELNET_BREAK : TELNET_IP);
                } else if (c == '\r' || c == '\n' || c == 27)
                    resume_terminal();
                if (protocol_failed)
                    goto end;
                continue;
            }
            if (c == escape_key) {
                if (!flush_pending_key() || !flush_tx() || !controls(ip, port))
                    goto end;
                escaped = 1;
                continue;
            }
            if (!terminal_key(c))
                goto end;
        }
        if (key_state && cli_ticks() - key_tick >= 3 && !flush_pending_key())
            goto end;
        if (!flush_tx())
            goto end;
        /* Consume burst output before painting; keep a bounded 4 KiB frame budget
     and service keys/cancellation on every 512-byte receive iteration. */
        if (!vt || n < (long)sizeof rx || paint_bytes >= 4096)
            if (!flush_display())
                goto end;
        /* Do not delay received text or keys. Idle connections sleep one tick
     through the existing event/service wait instead of spinning TCPStatus. */
        if (!active && cli_pause_ticks(1)) {
            result = 130;
            break;
        }
    }
end:
    if (tty) {
        app_remote_indicator(CLARICE_TELNET_CLIENT, 0);
        if (!flush_display() && !result)
            result = 1;
        if (tty == 2)
            app_screen_close();
        else
            app_serial_tty(0);
        app_activity_interactive(0);
    }
    if (vt) {
        cli_free(vt);
        vt = 0;
    }
    if (local_line) {
        memset(local_line, 0, local_used);
        cli_free(local_line);
        local_line = NULL;
    }
    if (engine) {
        telnet_free(engine);
        engine = 0;
    }
    /* NetClose retains native ownership until release. The already requested
    cancellation is not a second cleanup failure; real driver errors still are. */
    {
        int e = NetClose(&conn);
        if (e) {
            if (e != userCanceledErr)
                message("telnet: network cleanup reported an error (resources released)\n");
            if (e == userCanceledErr || !mac_error)
                mac_error = e;
            if (!result) {
                reason = "closing connection";
                result = 1;
            }
        }
    }
    if (mac_error == userCanceledErr)
        result = 130;
    if (result == 1) {
        char b[160];
        snprintf(b, sizeof b, "\ntelnet: %s (Mac error %d)\n", reason, mac_error);
        message(b);
    } else
        message(result == 130 ? "\nTelnet cancelled.\n" : "\nTelnet connection closed.\n");
    return result;
usage:
    message(usage);
    return 2;
}
