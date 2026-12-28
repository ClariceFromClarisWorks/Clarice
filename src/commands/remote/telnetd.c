/* Optional native MacTCP service. Protocol: unchanged upstream libtelnet.
 * No notify callbacks: the event loop polls stable async parameter blocks. */
#include <Multiverse.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../session.h"
#include "../../help-output.h"
#include "../../service.h"
#include "../../remote-settings.h"
#ifdef REMOTE_SERIAL
#include "../serial-baud.h"
#include <Devices.h>
#define SERVICE_SLOT SERIAL_SLOT
#define SERVICE_NAME "seriald"
#define SERVICE_DEFAULT_PORT CLARICE_SERIAL_DEFAULT_BAUD
#define AUTH_PATH "/etc/clarice/serial.conf"
#define AUTH_MAGIC "CLARICE-SERIAL-1"
typedef void telnet_t;
static unsigned long NetParseIP(const char *);
static int NetInit(void);
static const char *NetErrStr(int);
static void queue_bytes(const char *, unsigned long);
static void serial_text(const char *, unsigned long);
#define telnet_send(t, p, n) queue_bytes(p,n)
#define telnet_send_text(t, p, n) serial_text(p,n)
#define clarice_telnet_enabled(t, o, d) 1
#define telnet_free(t) ((void)0)
#define TELNET_TELOPT_ECHO 1
#else
#define SERVICE_SLOT TELNET_SLOT
#define SERVICE_NAME "telnetd"
#define SERVICE_DEFAULT_PORT 2323
#include "../network/telnet-engine.h"
#include "../../peer-rule.h"
#include "../vendor/mactcp/nettcp.c"
#endif
extern long cli_write(int, const void *, unsigned long);
extern int app_yield(void);
extern int cli_pause_ticks(unsigned long);
#define LINE 1024
#define QUEUE 4096
/* All memory referenced by MacTCP survives application teardown until release. */
typedef struct {
#ifdef REMOTE_SERIAL
    ParamBlockRec sending;
    short in, out;
    int buffer_set;
#else
    TCPiopb opening, sending;
    struct {
        unsigned short length;
        Ptr ptr;
        unsigned short end;
    } wds;
#endif
#ifdef REMOTE_SERIAL
    unsigned char ring[4096], send[QUEUE];
#else
    unsigned char ring[16384], send[QUEUE];
#endif
} DriverStorage;
static DriverStorage *driver;
static Ptr stream;
#ifndef REMOTE_SERIAL
/* While an approved peer is connected, retain one passive open for reconnect.
 * Both system buffers remain owned until their respective streams release. */
static DriverStorage *next_driver;
static Ptr next_stream;
static int next_error, close_finished;
static unsigned long close_tick;
static int completion_pending, redraw_line;
static unsigned history_used, history_offset;
static unsigned long next_retry_tick, next_seen_tick;
#endif
static telnet_t *engine;
static void *session;
static unsigned long peer;
static unsigned short port;
static int connected, running, failed, interrupted, send_pending, opening_pending, closing;
static unsigned long send_tick, last_pump, retry_tick;
static int listener_error;
static char output[QUEUE], line[LINE], ready[QUEUE], previous[LINE];
static unsigned used, line_used, line_cursor, ready_used, ready_at;
static unsigned input_mode;
/* Retain a bounded native receive batch while amplified echo drains. Native
 * TCP receive-window backpressure owns the rest; no recursive event pumping. */
static char received[256];
static unsigned received_at, received_count;
static int bad_line, after_cr, escape, eof_pending, prompt_pending;
extern void *cli_alloc(unsigned long);
extern void cli_free(void *);
static unsigned char *binary_input;
static unsigned binary_count, binary_at;
static long session_wire(int, void *, unsigned long);
static void pump(void);
#include "auth.inc"
/* BINARY negotiates an eight-bit wire, not a change to shell newline display.
   Keep terminal text CRLF; raw transfer output uses telnet_send separately. */
static void terminal_text(const char *p, unsigned long n) {
#ifndef REMOTE_SERIAL
    if (clarice_telnet_enabled(engine, TELNET_TELOPT_BINARY, 1)) {
        const char *start = p;
        unsigned long span = 0;
        while (n--) {
            if (*p == '\n') {
                if (span)
                    telnet_send(engine, start, span);
                telnet_send(engine, "\r\n", 2);
                start = p + 1;
                span = 0;
            } else
                span++;
            p++;
        }
        if (span)
            telnet_send(engine, start, span);
        return;
    }
#endif
    telnet_send_text(engine, p, n);
}
static void prompt(void) {
    prompt_pending = 1;
}
#ifndef REMOTE_SERIAL
static void line_echo(const char *, unsigned);
static void line_left(unsigned);
#endif
static void send_prompt(void) {
    if (prompt_pending && !used && engine && session && !failed) {
        char p[132];
        cli_session_prompt(session, p, sizeof p);
        terminal_text(p, strlen(p));
        prompt_pending = 0;
#ifndef REMOTE_SERIAL
        if (redraw_line) {
            redraw_line = 0;
            line_echo(line, line_used);
            line_left(line_used - line_cursor);
        }
#endif
    }
}
static void text(const char *s) {
    if (engine)
        terminal_text(s, strlen(s));
}
static void echo_text(const char *s) {
    if (!(input_mode & CLARICE_NO_ECHO) && engine &&
        clarice_telnet_enabled(engine, TELNET_TELOPT_ECHO, 1))
        text(s);
}
/* NVT backspace redraw works without claiming a full-screen terminal. */
static void line_echo(const char *s, unsigned n) {
    if ((input_mode & CLARICE_NO_ECHO) || !engine ||
        !clarice_telnet_enabled(engine, TELNET_TELOPT_ECHO, 1))
        return;
    while (n) {
        const char *tab = memchr(s, '\t', n);
        unsigned count = tab ? (unsigned)(tab - s) : n;
        if (count)
            telnet_send(engine, s, count);
        if (!tab)
            break;
        telnet_send(engine, " ", 1);
        s += count + 1;
        n -= count + 1;
    }
}
static void line_left(unsigned n) {
    while (n--)
        echo_text("\b");
}
static void line_tail(void) {
    line_echo(line + line_cursor, line_used - line_cursor);
    line_left(line_used - line_cursor);
}
static void line_clear(void) {
    line_left(line_cursor);
    for (unsigned i = 0; i < line_used; i++)
        echo_text(" ");
    line_left(line_used);
    line_used = line_cursor = 0;
}
#ifndef REMOTE_SERIAL
/* Pack recent commands newest first in the original one-line budget. Evict
 * whole commands and keep history private to this authenticated session. */
static void remember_command(const char *command) {
    history_offset = 0;
    if (!*command || *command == ' ' || (history_used && !strcmp(previous, command)))
        return;
    unsigned n = strlen(command) + 1, keep = 0;
    while (keep < history_used) {
        unsigned end = keep + strlen(previous + keep) + 1;
        if (end > sizeof previous - n)
            break;
        keep = end;
    }
    memmove(previous + n, previous, keep);
    memcpy(previous, command, n);
    history_used = n + keep;
}
#endif

/* A recall replaces the entire line. Even IAC-escaped bytes fit the 4 KiB queue. */
static void line_history(int recall) {
    const char *item = "";
#ifdef REMOTE_SERIAL
    if (recall)
        item = previous;
#else
    if (recall) {
        if (history_offset >= history_used)
            return;
        item = previous + history_offset;
        history_offset += strlen(item) + 1;
    } else {
        if (!history_offset)
            return;
        --history_offset;
        while (history_offset && previous[history_offset - 1])
            --history_offset;
        if (history_offset) {
            unsigned at = history_offset - 1;
            while (at && previous[at - 1])
                --at;
            item = previous + at;
        }
    }
#endif
    unsigned old = line_used;
    line_left(line_cursor);
    strcpy(line, item);
    line_used = line_cursor = strlen(line);
    line_echo(line, line_used);
    if (old > line_used) {
        for (unsigned i = line_used; i < old; i++)
            echo_text(" ");
        line_left(old - line_used);
    }
}
static void line_insert(const char *p, unsigned n) {
    unsigned room = LINE - 1 - line_used;
    if (n > room) {
        n = room;
        bad_line = 1;
    }
    memmove(line + line_cursor + n, line + line_cursor, line_used - line_cursor);
    memcpy(line + line_cursor, p, n);
    line_cursor += n;
    line_used += n;
    line_echo(p, n);
    line_tail();
}
static void interrupt(void) {
    if (binary_input) {
        interrupted = 1;
        return;
    }
    if (protected_login && !session) {
        wipe(password, sizeof password);
        failed = 1;
        return;
    }
    interrupted = 1;
    line_used = line_cursor = ready_used = ready_at = bad_line = escape = 0;
#ifndef REMOTE_SERIAL
    history_offset = 0;
#endif
    text("^C\n");
    if (!running) {
        interrupted = 0;
        prompt();
    }
}
static void character(unsigned char c) {
    if (closing)
        return;
    if (binary_input) {
        if (c == 3) {
            interrupted = 1;
            return;
        }
        if (binary_count == QUEUE) {
            failed = 1;
            return;
        }
        binary_input[(binary_at + binary_count) % QUEUE] = c;
        binary_count++;
        return;
    }
    if (protected_login && !session) {
        if (!auth_pending && after_cr) {
            after_cr = 0;
            if (c == '\n' || c == 0)
                return;
        }
        if (auth_pending)
            return;
        if (c == 3 || c == 4) {
            wipe(password, sizeof password);
            failed = 1;
            return;
        }
        if (c == '\r' || c == '\n') {
            password[auth_length] = 0;
            auth_pending = 1;
            after_cr = c == '\r';
            return;
        }
        if (c == 8 || c == 127) {
            if (auth_length)
                password[--auth_length] = 0;
            return;
        }
        if (c == 21) {
            wipe(password, sizeof password);
            auth_length = 0;
            return;
        }
        if (c < 32 || c > 126)
            return;
        if (auth_length >= sizeof password - 1) {
            auth_overflow = 1;
            return;
        }
        password[auth_length++] = c;
        return;
    }
    if (c == 3) {
        interrupt();
        return;
    }
    if (after_cr) {
        after_cr = 0;
        if (c == '\n' || c == 0)
            return;
    }
    if (input_mode & CLARICE_BYTE_INPUT) {
        if (c == 4) {
            eof_pending = 1;
            return;
        }
        if (ready_used == QUEUE && ready_at) {
            memmove(ready, ready + ready_at, ready_used - ready_at);
            ready_used -= ready_at;
            ready_at = 0;
        }
        if (ready_used == QUEUE) {
            failed = 1;
            return;
        }
        after_cr = c == '\r';
        ready[ready_used++] = after_cr ? '\n' : c;
        if (c == '\r' || c == '\n')
            echo_text("\n");
        else if (c >= 32)
            line_echo((const char *)&c, 1);
        return;
    }
    if (c == '\r' || c == '\n') {
        after_cr = c == '\r';
        echo_text("\n");
        if (ready_at) {
            memmove(ready, ready + ready_at, ready_used - ready_at);
            ready_used -= ready_at;
            ready_at = 0;
        }
        if (bad_line || line_used + 1 > QUEUE - ready_used) {
            text("Input rejected: pending command capacity exceeded.\n");
            bad_line = 0;
            line_used = line_cursor = 0;
            if (!running)
                prompt();
            return;
        }
        memcpy(ready + ready_used, line, line_used);
        ready_used += line_used;
        ready[ready_used++] = '\n';
        line_used = line_cursor = escape = 0;
        return;
    }
    if (bad_line)
        return;
    if (escape) {
        if (escape == 1 && (c == '[' || c == 'O')) {
            escape = 2;
            return;
        }
        if (escape == 2) {
            if (c == 'D') {
                if (line_cursor) {
                    line_cursor--;
                    line_left(1);
                }
            } else if (c == 'C') {
                if (line_cursor < line_used) {
                    line_echo(line + line_cursor, 1);
                    line_cursor++;
                }
            } else if (c == 'H') {
                line_left(line_cursor);
                line_cursor = 0;
            } else if (c == 'F') {
                line_echo(line + line_cursor, line_used - line_cursor);
                line_cursor = line_used;
            } else if (c == 'A' || c == 'B')
                line_history(c == 'A');
            else if (c >= 0x20 && c < 0x40)
                return; /* consume bounded CSI parameters */
        }
        escape = 0;
        return;
    }
    if (c == 27) {
        escape = 1;
        return;
    }
    if (c == 4 && !line_used) {
        if (running)
            eof_pending = 1;
#ifdef REMOTE_SERIAL
        else
            failed = 1;
#else
        else
            closing = 1;
#endif
        return;
    }
    if (c == 8 || c == 127) {
        if (line_cursor) {
            line_cursor--;
            line_used--;
            memmove(line + line_cursor, line + line_cursor + 1, line_used - line_cursor);
            line_left(1);
            line_echo(line + line_cursor, line_used - line_cursor);
            echo_text(" ");
            line_left(line_used - line_cursor + 1);
        }
        return;
    }
    if (c == 21) {
#ifndef REMOTE_SERIAL
        history_offset = 0;
#endif
        line_clear();
        return;
    }
#ifndef REMOTE_SERIAL
    /* Never walk the catalog from a protocol callback. Keep later input
     * buffered until the idle dispatch has completed this line. */
    if (c == '\t' && session && !running && clarice_telnet_enabled(engine, TELNET_TELOPT_ECHO, 1)) {
        completion_pending = 1;
        return;
    }
#endif
    if (c < 32 && c != '\t')
        return;
    if (line_used >= LINE - 1) {
        bad_line = 1;
        return;
    }
    line_insert((char *)&c, 1);
}
/* Coalesce printable paste runs: redraw the tail once, not once per byte. */
static int printable(unsigned char c) {
    return c >= 32 && c != 127 && c != 255;
}
static void characters(const char *p, unsigned n) {
    while (n) {
        unsigned k = 0;
        if (!(input_mode & CLARICE_BYTE_INPUT) && !binary_input && (!protected_login || session) &&
            !closing && !bad_line && !escape)
            while (k < n && printable((unsigned char)p[k]))
                k++;
        if (k) {
            after_cr = 0;
            line_insert(p, k);
            p += k;
            n -= k;
        } else {
            character((unsigned char)*p++);
            n--;
        }
    }
}
/* One action needs at most 4092 echo bytes (including doubled IAC). Drain
 * existing output first. Escape/protocol bytes stay with the upstream parser. */
static void receive_pending(void) {
    while (received_at < received_count && !used && !failed) {
#ifndef REMOTE_SERIAL
        if (completion_pending)
            return;
#endif
        unsigned n = 1;
        if (!escape && printable((unsigned char)received[received_at]))
            while (received_at + n < received_count &&
                   printable((unsigned char)received[received_at + n]))
                n++;
#ifdef REMOTE_SERIAL
        characters(received + received_at, n);
#else
        telnet_recv(engine, received + received_at, n);
#endif
        received_at += n;
    }
    if (received_at == received_count)
        received_at = received_count = 0;
}
#ifndef REMOTE_SERIAL
/* Width is advisory and belongs to this approved connection only. */
static unsigned short peer_columns, peer_rows;
static void event(telnet_t *t, telnet_event_t *e, void *ctx) {
    (void)ctx;
    switch (e->type) {
        case TELNET_EV_SEND:
            if (e->data.size > QUEUE - used) {
                failed = 1;
                break;
            }
            memcpy(output + used, e->data.buffer, e->data.size);
            used += e->data.size;
            break;
        case TELNET_EV_DATA:
            characters(e->data.buffer, e->data.size);
            break;
        case TELNET_EV_WONT:
            if (e->neg.telopt == TELNET_TELOPT_NAWS)
                peer_columns = peer_rows = 0;
            break;
        case TELNET_EV_SUBNEGOTIATION:
            if (e->sub.telopt == TELNET_TELOPT_NAWS && e->sub.size == 4 &&
                clarice_telnet_enabled(t, TELNET_TELOPT_NAWS, 0)) {
                const unsigned char *size = (const unsigned char *)e->sub.buffer;
                peer_columns = ((unsigned)size[0] << 8) | size[1];
                peer_rows = ((unsigned)size[2] << 8) | size[3];
            }
            break;
        case TELNET_EV_IAC:
            if (e->iac.cmd == TELNET_IP || e->iac.cmd == TELNET_BREAK)
                interrupt();
            else if (e->iac.cmd == TELNET_AYT && session && !binary_input && !closing) {
                text("\n[Yes]\n");
                if (!running) {
                    redraw_line = 1;
                    prompt();
                }
            } else if (e->iac.cmd == TELNET_EC)
                character(8);
            else if (e->iac.cmd == TELNET_EL)
                character(21);
            break;
        case TELNET_EV_ERROR:
        case TELNET_EV_WARNING:
            failed = 1;
            break;
        default:
            break;
    }
}
#endif
static long read_session(void *ctx, void *p, unsigned long n) {
    (void)ctx;
    while (!ready_used && !eof_pending && !failed && !interrupted) {
        pump();
        if (app_yield())
            interrupted = 1;
    }
    if (failed || interrupted)
        return -1;
    if (eof_pending && !ready_used) {
        eof_pending = 0;
        return 0;
    }
    unsigned count = ready_used - ready_at;
    if (n < count)
        count = n;
    memcpy(p, ready + ready_at, count);
    ready_at += count;
    if (ready_at == ready_used)
        ready_at = ready_used = 0;
    return count;
}
static long write_session(void *ctx, int fd, const void *p, unsigned long n) {
    (void)ctx;
    (void)fd;
#ifndef REMOTE_SERIAL
    if (completion_pending && n)
        redraw_line = 1;
#endif
    unsigned long done = 0;
    while (done < n && !failed && !interrupted) {
        while (used > QUEUE - 512 && !failed && !interrupted) {
            pump();
            if (app_yield())
                interrupted = 1;
        }
        if (failed || interrupted)
            return -1;
        unsigned count = n - done;
        if (count > 128)
            count = 128;
        terminal_text((const char *)p + done, count);
        done += count;
        pump();
        if (app_yield())
            interrupted = 1;
    }
    return !failed && !interrupted ? (long)done : -1;
}
static int cancel_session(void *ctx) {
    (void)ctx;
    pump();
    return failed || interrupted;
}
#ifdef REMOTE_SERIAL
#include "serial-backend.inc"
#else
static void pb_init(TCPiopb *p, short code) {
    memset(p, 0, sizeof *p);
    p->ioCRefNum = gIPPRefNum;
    p->csCode = code;
    p->tcpStream = stream;
}
/* A failed release leaves the stream and both parameter blocks owned by
 * the driver. The spare listener never shares the active stream's close. */
static int release_driver(DriverStorage *d, Ptr *s) {
    TCPiopb p;
    OSErr e;
    if (*s) {
        if (d != driver || !close_finished) {
            memset(&p, 0, sizeof p);
            p.ioCRefNum = gIPPRefNum;
            p.tcpStream = *s;
            p.csCode = TCPAbort;
            PBControlSync((ParmBlkPtr)&p);
        }
        if ((*(volatile short *)&d->opening.ioResult) == 1 ||
            (*(volatile short *)&d->sending.ioResult) == 1)
            return -1;
        memset(&p, 0, sizeof p);
        p.ioCRefNum = gIPPRefNum;
        p.tcpStream = *s;
        p.csCode = TCPRelease;
        e = PBControlSync((ParmBlkPtr)&p);
        if (e)
            return e;
        *s = 0;
    }
    return 0;
}
static int release_stream(void) {
    int e = release_driver(driver, &stream);
    if (e)
        return e;
    close_finished = opening_pending = send_pending = connected = 0;
    app_remote_indicator(SERVICE_SLOT, 0);
    return 0;
}
#define se_network_diag(phase, error) ((void)0)
static int listen_on(DriverStorage *d, Ptr *s) {
    TCPiopb p;
    memset(&p, 0, sizeof p);
    p.ioCRefNum = gIPPRefNum;
    p.csCode = TCPCreate;
    p.csParam.create.rcvBuff = (Ptr)d->ring;
    p.csParam.create.rcvBuffLen = sizeof d->ring;
    OSErr e = PBControlSync((ParmBlkPtr)&p);
    if (e)
        return e;
    *s = p.tcpStream;
    memset(&d->opening, 0, sizeof d->opening);
    d->opening.ioCRefNum = gIPPRefNum;
    d->opening.csCode = TCPPassiveOpen;
    d->opening.tcpStream = *s;
    d->opening.csParam.open.localPort = port;
    /* Native partial wildcard (fixed host, port zero) refuses ordinary clients
    on the physical SE. Listen with both remote fields zero, then check the
    returned peer before any Telnet/authentication work. No extra allocation. */
    d->opening.csParam.open.remoteHost = 0; /* remotePort already zero via pb_init */
    e = PBControlAsync((ParmBlkPtr)&d->opening);
    se_network_diag("passive-submit", e);
    se_network_diag("passive-result", d->opening.ioResult);
    return e;
}
static int listen_again(void) {
    int e = listen_on(driver, &stream);
    if (!e)
        opening_pending = 1;
    return e;
}
static void prepare_reconnect(void) {
    if (next_driver)
        return;
    unsigned long now = TickCount();
    if (next_retry_tick && (long)(now - next_retry_tick) < 0)
        return;
    next_retry_tick = now + 60;
    next_driver = (DriverStorage *)NewPtrSysClear(sizeof *next_driver);
    if (!next_driver)
        return; /* Low memory retains the existing close/rearm path. */
    next_error = listen_on(next_driver, &next_stream);
    if (!next_stream) {
        DisposePtr((Ptr)next_driver);
        next_driver = 0;
    }
    if (!next_error)
        next_retry_tick = 0;
}
/* Called only after TCPStatus confirms the current connection is established.
 * There is one shell, not two: reject an extra handshake without any Telnet or
 * authentication bytes. Give an approved reconnect two ticks for an earlier
 * peer FIN to reach TCPStatus before classifying it as a simultaneous client. */
static void poll_reconnect(unsigned long now) {
    prepare_reconnect();
    if (!next_driver || (*(volatile short *)&next_driver->opening.ioResult) == 1)
        return;
    if (!next_error && !next_driver->opening.ioResult &&
        peer_matches(peer, peer_prefix, next_driver->opening.csParam.open.remoteHost)) {
        if (!next_seen_tick)
            next_seen_tick = now;
        if (now - next_seen_tick < 2)
            return;
    }
    if (next_retry_tick && (long)(now - next_retry_tick) < 0)
        return;
    int e = release_driver(next_driver, &next_stream);
    if (e) {
        next_retry_tick = now + 60;
        return;
    }
    next_error = listen_on(next_driver, &next_stream);
    next_seen_tick = 0;
    next_retry_tick = next_error ? now + 60 : 0;
}
/* TCPClose completes on acknowledgment of our FIN. Releasing the stream
 * during FIN-WAIT still resets a peer that has yet to read the last output.
 * Poll once per service tick, leaving the spare listener available. */
static void poll_close(unsigned long now) {
    int pending = (*(volatile short *)&driver->opening.ioResult) == 1;
    if (!pending) {
        opening_pending = 0;
        if (!driver->opening.ioResult) {
            TCPiopb p;
            pb_init(&p, TCPStatus);
            OSErr e = PBControlSync((ParmBlkPtr)&p);
            int state = p.csParam.status.connectionState;
            if (!e && (state == 10 || state == 12) && now - close_tick < 300)
                return;
            close_finished = e == connectionDoesntExist || (!e && (state == 0 || state == 20));
        }
    } else if (now - close_tick < 300)
        return;
    /* Timed-out operations still go through the abort and ownership checks. */
    failed = 1;
}

static void pump(void) {
    if (!driver || failed)
        return;
    unsigned long now = TickCount();
    if (now == last_pump)
        return;
    last_pump = now;
    if (closing == 2) {
        poll_close(now);
        return;
    }
    if (opening_pending) {
        if ((*(volatile short *)&driver->opening.ioResult) == 1)
            return;
        opening_pending = 0;
        se_network_diag("passive-completion", driver->opening.ioResult);
        if (driver->opening.ioResult) {
            failed = 1;
            return;
        }
        if (!peer_matches(peer, peer_prefix, driver->opening.csParam.open.remoteHost)) {
            failed = 1;
            return;
        }
        peer_columns = peer_rows = 0;
        connected = 1;
        app_remote_indicator(SERVICE_SLOT, 1);
        next_retry_tick = 0;
        prepare_reconnect();
        static const telnet_telopt_t options[] = {{TELNET_TELOPT_BINARY, TELNET_WILL, TELNET_DO},
                                                  {TELNET_TELOPT_ECHO, TELNET_WILL, TELNET_DONT},
                                                  {TELNET_TELOPT_SGA, TELNET_WILL, TELNET_DO},
                                                  {TELNET_TELOPT_NAWS, TELNET_WONT, TELNET_DO},
                                                  {-1, 0, 0}};
        engine = telnet_init(options, event, 0, 0);
        if (!engine) {
            failed = 1;
            return;
        }
        if (!protected_login) {
            ClariceSessionIO io = {0, read_session, write_session, cancel_session};
            session = cli_session_open(&io);
            if (session)
                cli_session_set_wire(session, session_wire);
            if (!session) {
                failed = 1;
                return;
            }
        }
        telnet_negotiate(engine, TELNET_WILL, TELNET_TELOPT_BINARY);
        telnet_negotiate(engine, TELNET_DO, TELNET_TELOPT_BINARY);
        telnet_negotiate(engine, TELNET_WILL, TELNET_TELOPT_ECHO);
        telnet_negotiate(engine, TELNET_WILL, TELNET_TELOPT_SGA);
        telnet_negotiate(engine, TELNET_DO, TELNET_TELOPT_NAWS);
        text("Clarice Telnet (unencrypted, one session)\n"
             "Tab completes commands and paths. Up/Down recall recent lines.\n"
             "Arrows, Home, End and Backspace edit. Ctrl-U clears the line.\n");
        if (protected_login) {
            auth_started = now;
            if (auth_retry && (long)(now - auth_retry) < 0) {
                failed = 1;
                return;
            }
            text("Password: ");
        } else
            prompt();
    }
    if (!connected)
        return;
    if (protected_login && !session && now - auth_started > 3600) {
        wipe(password, sizeof password);
        failed = 1;
        return;
    }
    send_prompt();
    if (send_pending) {
        if ((*(volatile short *)&driver->sending.ioResult) == 1) {
            if (TickCount() - send_tick > 600)
                failed = 1;
        } else {
            send_pending = 0;
            if (driver->sending.ioResult)
                failed = 1;
        }
    }
    if (!send_pending && used && !failed) {
        memcpy(driver->send, output, used);
        driver->wds.length = used;
        driver->wds.ptr = (Ptr)driver->send;
        driver->wds.end = 0;
        used = 0;
        pb_init(&driver->sending, TCPSend);
        driver->sending.csParam.send.wdsPtr = (Ptr)&driver->wds;
        driver->sending.csParam.send.pushFlag = 1;
        driver->sending.csParam.send.ulpTimeoutValue = 5;
        driver->sending.csParam.send.ulpTimeoutAction = 1;
        driver->sending.csParam.send.validityFlags = 0xc0;
        if (PBControlAsync((ParmBlkPtr)&driver->sending))
            failed = 1;
        else {
            send_pending = 1;
            send_tick = TickCount();
        }
    }
    if (closing && !used && !send_pending) {
        /* A single MacTCP stream cannot accept while its close handshake finishes.
     Keep the waiting listener through close, without dropping final output. */
        prepare_reconnect();
        pb_init(&driver->opening, TCPClose);
        driver->opening.csParam.close.ulpTimeoutValue = 5;
        driver->opening.csParam.close.ulpTimeoutAction = 1;
        driver->opening.csParam.close.validityFlags = 0xc0;
        if (PBControlAsync((ParmBlkPtr)&driver->opening))
            failed = 1;
        else {
            close_tick = now;
            closing = 2;
            opening_pending = 1;
        }
        return;
    }
    receive_pending();
    if (received_count || used)
        return;
    TCPiopb p;
    pb_init(&p, TCPStatus);
    if (PBControlSync((ParmBlkPtr)&p)) {
        failed = 1;
        return;
    }
    unsigned long available = p.csParam.status.amtUnreadData;
    if (p.csParam.status.connectionState == 8)
        poll_reconnect(now);
    if (!available) {
        if (p.csParam.status.connectionState != 8)
            failed = 1;
        return;
    }
    if (available > sizeof received)
        available = sizeof received;
    pb_init(&p, TCPRcv);
    p.csParam.receive.rcvBuff = received;
    p.csParam.receive.rcvBuffLen = available;
    p.csParam.receive.commandTimeoutValue = 1;
    if (PBControlSync((ParmBlkPtr)&p)) {
        failed = 1;
        return;
    }
    received_count = p.csParam.receive.rcvBuffLen;
    receive_pending();
}
#endif
/* Raw bytes are owned only for a foreground transfer. LibTelnet still handles
   IAC framing; line editing/echo and ordinary text output must not touch payload. */
static long session_wire(int op, void *data, unsigned long size) {
#ifndef REMOTE_SERIAL
    if (op == CLARICE_SESSION_WIRE_TELNET)
        return 1;
    if (op == CLARICE_SESSION_WIRE_ROWS)
        return peer_rows;
    if (op == CLARICE_SESSION_WIRE_COLUMNS)
        return peer_columns;
#endif
    if (op == CLARICE_SESSION_WIRE_INPUT_MODE) {
        if (!running || binary_input || size > (CLARICE_NO_ECHO | CLARICE_BYTE_INPUT))
            return -1;
        if (input_mode == size)
            return 0;
        if (size && (line_used || ready_used || eof_pending))
            return -1;
        /* Unconsumed private or byte-oriented input cannot become commands. */
        if (input_mode) {
            wipe(line, sizeof line);
            wipe(ready, sizeof ready);
            line_used = line_cursor = ready_used = ready_at = bad_line = escape = eof_pending = 0;
        }
        input_mode = size;
        return 0;
    }
    if (op == 0)
        return 1;
    if (op == 1) {
        if (binary_input || !running || failed || ready_used || line_used)
            return -1;
#ifndef REMOTE_SERIAL
        if (!clarice_telnet_enabled(engine, TELNET_TELOPT_BINARY, 0) ||
            !clarice_telnet_enabled(engine, TELNET_TELOPT_BINARY, 1))
            return -1;
#endif
        binary_input = cli_alloc(QUEUE);
        if (!binary_input)
            return -1;
        binary_at = binary_count = 0;
        if (size != CLARICE_SESSION_EDITOR)
            text("Kermit ready; start the peer transfer now.\n");
        return 0;
    }
    if (op == 4) {
        if (binary_input)
            cli_free(binary_input);
        binary_input = 0;
        binary_at = binary_count = 0;
        if (size)
            closing = 1;
        return 0;
    }
    if (!binary_input || failed || interrupted)
        return -1;
    if (op == 2) {
        pump();
        if (failed || interrupted)
            return -1;
        unsigned n = binary_count;
        if (size < n)
            n = size;
        for (unsigned i = 0; i < n; i++)
            ((unsigned char *)data)[i] = binary_input[(binary_at + i) % QUEUE];
        binary_at = (binary_at + n) % QUEUE;
        binary_count -= n;
        return n;
    }
    if (op == 3) {
        unsigned long n = 0;
        while (n < size && !failed && !interrupted) {
            while (used > QUEUE - 512 && !failed && !interrupted) {
                pump();
                if (app_yield())
                    interrupted = 1;
            }
            if (failed || interrupted)
                return -1;
            unsigned k = size - n;
            if (k > 128)
                k = 128;
            telnet_send(engine, (char *)data + n, k);
            n += k;
            pump();
            if (app_yield())
                interrupted = 1;
        }
        return !failed && !interrupted ? (long)n : -1;
    }
    return -1;
}
static int stop(void) {
    if (running)
        return -1;
#ifndef REMOTE_SERIAL
    if (next_driver) {
        if (release_driver(next_driver, &next_stream))
            return -1;
        DisposePtr((Ptr)next_driver);
        next_driver = 0;
    }
    next_retry_tick = next_seen_tick = 0;
#endif
    /* Retire the spare first, so a failed release cannot strand the main
    session without a stream. Either failure keeps the registered owner. */
    if (release_stream())
        return -1;
    if (session) {
        cli_session_close(session);
        session = 0;
    }
    if (engine) {
        telnet_free(engine);
        engine = 0;
    }
    session_wire(4, 0, 0);
    received_at = received_count = prompt_pending = 0;
    if (driver) {
        DisposePtr((Ptr)driver);
        driver = 0;
    }
    wipe(password, sizeof password);
    wipe(verifier, sizeof verifier);
    return 0;
}
static int listener_status(void) {
#ifndef REMOTE_SERIAL
    if (opening_pending && !connected && driver->opening.ioResult < 0)
        return driver->opening.ioResult;
#endif
    if (failed)
        return listener_error ? listener_error : SERVICE_RETRYING;
    return connected ? SERVICE_CONNECTED : SERVICE_LISTENING;
}
#ifndef REMOTE_SERIAL
static void complete_input(void) {
    char edited[LINE];
    int cursor = line_cursor;
    memcpy(edited, line, line_used);
    edited[line_used] = 0;
    redraw_line = 0;
    running = 1;
    int count = cli_session_complete(session, edited, sizeof edited, &cursor);
    running = 0;
    completion_pending = 0;
    if (failed || closing)
        return;
    if (redraw_line) {
        /* A listing may span writes. send_prompt redraws the editable line
         * after the last queued row, with its cursor in the right place. */
        strcpy(line, edited);
        line_used = strlen(line);
        line_cursor = cursor;
        prompt();
        return;
    }
    if (count <= 0) {
        echo_text("\a");
        return;
    }
    unsigned common = 0;
    while (common < line_cursor && common < (unsigned)cursor && line[common] == edited[common])
        ++common;
    unsigned old = line_used;
    line_left(line_cursor - common);
    strcpy(line, edited);
    line_used = strlen(line);
    line_cursor = cursor;
    line_echo(line + common, line_used - common);
    for (unsigned i = line_used; i < old; ++i)
        echo_text(" ");
    line_left((old > line_used ? old : line_used) - line_cursor);
}
#endif

static void poll_service(int execute) {
    pump();
    if (failed && !running) {
        unsigned long now = TickCount();
        if (retry_tick && (long)(now - retry_tick) < 0)
            return;
        retry_tick = now + 60;
        int e = release_stream();
        if (e) {
            listener_error = e;
            return;
        }
        if (session) {
            cli_session_close(session);
            session = 0;
        }
        if (engine) {
            telnet_free(engine);
            engine = 0;
        }
        received_at = received_count = prompt_pending = used = line_used = line_cursor =
            ready_used = ready_at = bad_line = after_cr = escape = interrupted = eof_pending =
                closing = 0;
#ifndef REMOTE_SERIAL
        completion_pending = redraw_line = 0;
        history_offset = history_used = 0;
        wipe(previous, sizeof previous);
#endif
        previous[0] = 0;
        wipe(password, sizeof password);
        auth_pending = auth_length = auth_overflow = 0;
        failed = 0;
#ifndef REMOTE_SERIAL
        if (next_driver) {
            DisposePtr((Ptr)driver);
            driver = next_driver;
            stream = next_stream;
            next_driver = 0;
            next_stream = 0;
            next_retry_tick = next_seen_tick = 0;
            opening_pending = !next_error;
            listener_error = next_error;
            next_error = 0;
        } else
#endif
            listener_error = listen_again();
        if (listener_error)
            failed = 1;
        else
            retry_tick = 0;
        return;
    }
    if (execute && auth_pending && !session && !failed) {
        unsigned char result[32];
        int e = derive(password, result);
        unsigned difference = 0;
        for (int i = 0; i < 32; i++)
            difference |= result[i] ^ verifier[i];
        wipe(result, sizeof result);
        wipe(password, sizeof password);
        auth_pending = 0;
        if (e || difference || auth_overflow || !auth_length) {
            text("\nAuthentication failed.\n");
            auth_retry = TickCount() + 300;
            closing = 1;
            return;
        }
        auth_length = 0;
        ClariceSessionIO io = {0, read_session, write_session, cancel_session};
        session = cli_session_open(&io);
        if (session)
            cli_session_set_wire(session, session_wire);
        if (!session) {
            failed = 1;
            return;
        }
        cli_session_set_wire(session, session_wire);
        text("\n");
        prompt();
    }
#ifndef REMOTE_SERIAL
    if (execute && completion_pending && !ready_used && !used && !prompt_pending && session &&
        !running && !failed && !closing)
        complete_input();
#endif
    if (execute && session && ready_used && !running && !failed && !closing) {
        if (ready_at) {
            memmove(ready, ready + ready_at, ready_used - ready_at);
            ready_used -= ready_at;
            ready_at = 0;
        }
        char command[LINE];
        unsigned n = 0;
        while (n < ready_used && ready[n] != '\n')
            n++;
        if (n >= LINE) {
            failed = 1;
            return;
        }
        memcpy(command, ready, n);
        command[n] = 0;
#ifdef REMOTE_SERIAL
        strcpy(previous, command);
#else
        remember_command(command);
#endif
        unsigned consumed = n < ready_used ? n + 1 : n;
        memmove(ready, ready + consumed, ready_used - consumed);
        ready_used -= consumed;
        ready_at = 0;
        running = 1;
        interrupted = 0;
        int rc = cli_session_run(session, command);
        if (input_mode)
            session_wire(CLARICE_SESSION_WIRE_INPUT_MODE, NULL, 0);
        running = 0;
        if (rc & 256)
            closing = 1;
        else if (!failed && !closing) {
            interrupted = 0;
            prompt();
        }
        pump();
    }
}
int clarice_main(int argc, char **argv) {
    int explicit_no_password = 0;
    port = SERVICE_DEFAULT_PORT;
#ifdef REMOTE_SERIAL
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        return help_output(1,
                           "Usage: seriald [--preferences]\n\n"
                           "Start the password-protected serial shell. Press Return to log in.\n"
                           "Use --preferences to select modem or printer and set the speed.\n"
                           "Rates: " CLARICE_SERIAL_BAUD_LIST " baud (default 57600).\n"
                           "Use 8N1 without flow control. Disable AppleTalk on the chosen port.\n\n"
                           "Use exit to log out. A three-wire cable cannot signal removal.\n"
                           "Use remote off to stop all services.\n\n"
                           "Example:\n  seriald --preferences\n");
    }
    if (argc != 1 && (argc != 2 || strcmp(argv[1], "--preferences"))) {
        const char *usage = "Usage: seriald [--preferences]\n";
        cli_write(2, usage, strlen(usage));
        return 2;
    }
#endif
    if (argc == 2 && !strcmp(argv[1], "--preferences")) {
        int rc = configure();
        if (rc != 3)
            return rc;
        goto start;
    }
    if (argc == 1) {
        ClariceRemoteSettings settings;
        memset(&settings, 0, sizeof settings);
        if (config_load(&settings)) {
#ifdef REMOTE_SERIAL
            const char *m =
                "seriald: missing or invalid settings. Use Preferences > Serial server.\n";
#else
            const char *m = "telnetd: check the password settings in Preferences > Telnet.\n";
#endif
            cli_write(2, m, strlen(m));
            return 1;
        }
        peer = NetParseIP(settings.peer);
        port = settings.port;
        protected_login = 1;
        goto start;
    }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--no-password"))
            explicit_no_password = 1;
        else if (!strcmp(argv[i], "--peer") && i + 1 < argc)
            peer = NetParseIP(argv[++i]);
        else if (!strcmp(argv[i], "--port") && i + 1 < argc) {
            char *end;
            unsigned long n = strtoul(argv[++i], &end, 10);
            if (*end || !n || n > 65535)
                return 2;
            port = n;
        } else {
            int requested = !strcmp(argv[i], "--help");
            int result = help_output(
                requested ? 1 : 2,
                "Usage: telnetd [--preferences]\n"
                "       telnetd --no-password --peer IPv4 [--port N]\n\n"
                "On the server: telnetd --preferences\n"
                "On the client: telnet server 2323 (use the configured port)\n"
                "Client default is 23. Press Ctrl+] then q to disconnect.\n\n"
                "Start one remote shell on a trusted network. Telnet is plaintext.\n"
                "Without options, use the saved password settings and port. The "
                "initial port is 2323. Telnet and Serial share one remote shell.\n"
                "Use Preferences > Telnet for one address or a trusted network such as "
                "192.168.1.0/24. Networks require a password.\n\n"
                "Options:\n"
                "  --preferences\tOpen the Telnet settings.\n"
                "  --no-password\tAllow passwordless login from the selected peer.\n"
                "  --peer IPv4\tLimit this session to a single peer address.\n"
                "  --port N\tSet the listening port.\n\n"
                "Check with remote status. The remote off command stops Telnet, "
                "Serial and FTP. An active session can prevent shutdown. Login times out in "
                "60 seconds.\n"
                "Tab completes commands and paths. Up/Down recall recent lines.\n"
                "Lines hold 1023 bytes. History is private to this connection.\n"
                "The prompt shows [HOSTNAME] or [Telnet] when unnamed.\n"
                "NAWS selects up to 130 columns (default 80).\n");
            return requested ? result : 2;
        }
    }
#ifndef REMOTE_SERIAL
    peer_prefix = 32;
#endif
    if (!peer || !explicit_no_password) {
        const char *m =
            "telnetd: require --no-password and --peer IPv4 (trusted local network only)\n";
        cli_write(2, m, strlen(m));
        return 2;
    }
start:;
#ifndef REMOTE_SERIAL
    if (!peer || !peer_prefix || peer_prefix > 32 || (!protected_login && peer_prefix != 32))
        return 2;
    if (cli_service_ports(SERVICE_SLOT, port, 0)) {
        const char *m = "telnetd: requested port in use by FTP.\n";
        cli_write(2, m, strlen(m));
        return 1;
    }
#endif
    OSErr start_error = NetInit();
    if (start_error) {
        char message[128];
        snprintf(message, sizeof message, "telnetd: %s (Mac OS %d)\n", NetErrStr(start_error),
                 start_error);
        cli_write(2, message, strlen(message));
        return 1;
    }
    driver = (DriverStorage *)NewPtrSysClear(sizeof *driver);
    if (!driver)
        return 1;
    if (listen_again())
        goto startup_failed;
    ClariceService service = {poll_service, stop};
    if (cli_service_register_status_slot(SERVICE_SLOT, &service, listener_status))
        goto startup_failed;
    const char *m =
        SERVICE_NAME " enabled for the configured endpoint. Unencrypted; use remote off to stop.\n";
    cli_write(1, m, strlen(m));
    return 0;
startup_failed:
    /* Before registration no resident service owns this image. Do not return
  * through the loader while a native driver still owns resources/storage.
  * Cancellation cannot abandon ownership; even failed cleanup must yield. */
    while (stop()) {
#ifdef REMOTE_SERIAL
        (void)cli_pause_ticks(1);
#else
        net_cleanup_pause();
#endif
    }
    return 1;
}
