/* Local foreground Serial Driver leases. A shell or portable file token owns
 * each lease until its normal descriptor cleanup. No receive buffer is held
 * when the port is idle or used only for output. */
enum { SERIAL_STREAM_FIRST = 12, SERIAL_STREAM_LAST = 15, SERIAL_RX_BYTES = 4096 };

typedef struct {
    short input, output;
    char *ring;
    int attached, token;
} SerialStream;

static SerialStream serial_streams[2];
static const unsigned char *const serial_names[2][2] = {
    {(const unsigned char *)"\004.AIn", (const unsigned char *)"\005.AOut"},
    {(const unsigned char *)"\004.BIn", (const unsigned char *)"\005.BOut"}};
static const short serial_refs[2][2] = {{-6, -7}, {-8, -9}};
static void *cli_alloc(unsigned long);
static void cli_free(void *);
static pascal OSErr module_kill_io(short);

/* Cleanup can run with stderr redirected to the port being closed. Use the
 * local terminal directly so a failed drain cannot recursively write to itself. */
#define SERIAL_CLEANUP_REPORT(s, n) term_write(s, n)
#define KillIO module_kill_io
#include "commands/serial-cleanup.h"
#undef KillIO
#undef SERIAL_CLEANUP_REPORT

/* Check the resolved HFS spelling as well as ordinary shell path spelling.
 * The native comparison covers case, percent decoding and mounted-volume paths. */
static int same_name(const char *, const char *);
#include "serial-names.h"
#include "adb-devices.h"

/* A virtual directory has no stream. Reserve its HFS identity even
 * through a volume alias, escaped spelling or case-insensitive lookup. */
enum { SLOT_BUILTIN = -2 };
static int device_slot(const char *native) {
    size_t root = strlen(root_path);
    if (strncasecmp(native, root_path, root))
        return -1;
    native += root;
    if ((*native == 'b' || *native == 'B') && same_name(native, "builtin"))
        return SLOT_BUILTIN;
    if (strncasecmp(native, "dev:", 4))
        return -1;
    const char *name = native + 4;
    int address = adb_address(name);
    if (slot_present(name) || storage_present(name) ||
        (address && (adb_devices(NULL) & (1U << address))) ||
        (same_name(name, "sound") && sound_device()))
        return SLOT_INFO;
    return device_index(name);
}

static int serial_driver_open(short ref) {
    /* The pinned SDK declares GetDCtlEntry without its 68K glue. Use
     * the documented, read-only unit table lookup for the fixed ROM refs. */
    unsigned unit = (unsigned)(-ref - 1);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
    DCtlHandlePtr table = LMGetUTableBase();
    unsigned entries = (unsigned short)LMGetUnitNtryCnt();
#pragma GCC diagnostic pop
    if (!table || unit >= entries)
        return 1;
    DCtlHandle entry = table[unit];
    /* dOpened is bit 5 of dCtlFlags. Inspect the DCE without opening the driver. */
    return entry && *entry && ((**entry).dCtlFlags & (1u << 5));
}

/* CLX modules import OpenDriver with its existing Pascal calling convention.
 * Refuse their attempts to open either half of a currently leased port. */
static pascal OSErr cli_open_driver(ConstStringPtr name, short *ref) {
    for (unsigned port = 0; port < 2; ++port)
        if (serial_streams[port].token && (EqualString(name, serial_names[port][0], 0, 1) ||
                                           EqualString(name, serial_names[port][1], 0, 1)))
            return fBsyErr;
    return OpenDriver(name, ref);
}

static int serial_stream_release(SerialStream *stream) {
    int result = serial_detach(stream->input, &stream->attached);
    int e = serial_close_driver(&stream->input);
    if (!result)
        result = e;
    e = serial_close_driver(&stream->output);
    if (!result)
        result = e;
    cli_free(stream->ring);
    *stream = (SerialStream){0};
    return result;
}

static int serial_stream_open(int port, int writing, short *ref) {
    SerialStream *stream = &serial_streams[port];
    if (session_io)
        return permErr;
    if (stream->token || cli_service_enabled_slot(SERIAL_SLOT) ||
        serial_driver_open(serial_refs[port][0]) || serial_driver_open(serial_refs[port][1]))
        return fBsyErr;
    if (!writing) {
        stream->ring = cli_alloc(SERIAL_RX_BYTES);
        if (!stream->ring)
            return memFullErr;
    }

    /* Apple documents opening output before input and closing in reverse.
     * No event dispatch between the busy check and either driver open. */
    short opened = 0;
    int e = OpenDriver(serial_names[port][1], &opened);
    if (!e && opened != serial_refs[port][1])
        e = paramErr;
    if (!e) {
        stream->output = opened;
        e = OpenDriver(serial_names[port][0], &opened);
        if (!e && opened != serial_refs[port][0])
            e = paramErr;
    }
    if (!e) {
        stream->input = opened;
        e = SerReset(stream->output, baud9600 | data8 | noParity | stop10);
    }
    if (!e) {
        CntrlParam handshake;
        SerShk settings;
        memset(&handshake, 0, sizeof handshake);
        memset(&settings, 0, sizeof settings);
        settings.xOn = 17;
        settings.xOff = 19;
        handshake.ioCRefNum = stream->output;
        handshake.csCode = 14; /* Native extended handshake, including DTR flow control. */
        memcpy(handshake.csParam, &settings, sizeof settings);
        e = PBControlSync((ParmBlkPtr)&handshake);
    }
    if (!e && stream->ring) {
        e = SerSetBuf(stream->input, stream->ring, SERIAL_RX_BYTES);
        stream->attached = !e;
    }
    if (e) {
        (void)serial_stream_release(stream);
        return e;
    }

    stream->token = SERIAL_STREAM_FIRST + 2 * port + writing;
    *ref = -stream->token;
    return 0;
}

static SerialStream *serial_stream_for(int code, int writing) {
    SerialStream *stream = &serial_streams[(code - SERIAL_STREAM_FIRST) / 2];
    if (stream->token == code && (code & 1) == writing)
        return stream;
    errno = EBADF;
    return NULL;
}

static int serial_stream_close(int code) {
    SerialStream *stream = serial_stream_for(code, code & 1);
    return stream ? serial_stream_release(stream) : paramErr;
}

static long serial_stream_read(int code, void *data, unsigned long count) {
    SerialStream *stream = serial_stream_for(code, 0);
    if (!stream)
        return -1;
    if (!count)
        return 0;
    do {
        long ready = 0;
        SerStaRec status;
        if (SerStatus(stream->input, &status) || status.cumErrs ||
            SerGetBuf(stream->input, &ready) || ready < 0) {
            errno = EIO;
            return -1;
        }
        if (ready > 0) {
            if ((unsigned long)ready > count)
                ready = count;
            if (FSRead(stream->input, &ready, data) || ready <= 0) {
                errno = EIO;
                return -1;
            }
            return ready;
        }
    } while (!cli_pause_ticks(1));
    errno = EINTR;
    return -1;
}

static long serial_stream_write(int code, const void *data, unsigned long count) {
    SerialStream *stream = serial_stream_for(code, 1);
    if (!stream)
        return -1;
    if (count > 0x7fffffffUL) {
        errno = EINVAL;
        return -1;
    }
    for (unsigned long done = 0; done < count;) {
        if (app_yield()) {
            errno = EINTR;
            return -1;
        }
        ParamBlockRec pb;
        memset(&pb, 0, sizeof pb);
        long length = count - done > 256 ? 256 : (long)(count - done);
        pb.ioParam.ioRefNum = stream->output;
        pb.ioParam.ioBuffer = (Ptr)((const char *)data + done);
        pb.ioParam.ioReqCount = length;
        if (PBWriteAsync(&pb) < 0) {
            errno = EIO;
            return -1;
        }
        unsigned long started = TickCount();
        while (((volatile ParamBlockRec *)&pb)->ioParam.ioResult > 0) {
            int interrupted = cli_pause_ticks(1);
            if (interrupted || TickCount() - started >= 300) {
                /* Do not return the caller's buffer or stack to its owner
                 * until the native request, including a failed abort, ends. */
                (void)serial_drain(stream->output, &pb);
                errno = interrupted ? EINTR : ETIMEDOUT;
                return -1;
            }
        }
        if (pb.ioParam.ioResult || pb.ioParam.ioActCount != length) {
            errno = EIO;
            return -1;
        }
        done += length;
    }
    return count;
}
