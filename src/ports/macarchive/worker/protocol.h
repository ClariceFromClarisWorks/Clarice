/* Private, versioned 68000 exchange. No pointers, executable data, destination
 * paths or shell commands cross partitions. Only one packet is outstanding.
 * Each fork has exactly one writer during a job. */
#include <stdint.h>
#include <stddef.h>
#include "../../../update/native-files.h"
#define MX_JOB "Clarice Archive Job"
#define MX_REPLY "Clarice Archive Reply"
#define MX_MAGIC 0x434d5803UL
#define MX_LIMIT 8192
enum { MX_LIST = 1, MX_TEST, MX_EXTRACT };
enum { MX_READY = 1, MX_BEGIN, MX_DATA, MX_RESOURCE, MX_INFO, MX_END, MX_DONE };
typedef struct {
    uint32_t magic, ticket, id, size, modified, reply_id;
    int16_t volume, action;
    char input[256];
} Request;
typedef struct {
    uint32_t ticket, ack, heartbeat;
    int16_t stop;
} MxControl;
typedef struct {
    uint32_t ticket, seq, consumed, heartbeat, tested;
    int16_t kind, error;
    uint16_t length;
} Frame;
typedef struct {
    uint32_t type, creator, created, modified, sizes[2];
    uint16_t flags, length;
    unsigned char folder, utf8, name[256];
} Member;
enum { CONTROL_AT = sizeof(Request), FRAME_AT = 0, DATA_AT = FRAME_AT + sizeof(Frame) };

static int exchange_io(short ref, long offset, void *p, long size, int writing) {
    long n = size;
    int e = SetFPos(ref, fsFromStart, offset);
    if (!e)
        e = writing ? FSWrite(ref, &n, p) : FSRead(ref, &n, p);
    return e ? e : n == size ? 0 : ioErr;
}
static int job_name(const char *app, char path[256], const char *leaf) {
    const char *last = strrchr(app, ':');
    if (!last || last - app + 1 + strlen(leaf) + 1 > 256)
        return bdNamErr;
    memcpy(path, app, last - app + 1);
    strcpy(path + (last - app + 1), leaf);
    return 0;
}

static int check_exchange(short ref, uint32_t id, short vol, long bytes) {
    FCBPBRec f = {0};
    f.ioRefNum = ref;
    int e = PBGetFCBInfoSync(&f);
    return e ? e
           : !id || id != (uint32_t)f.ioFCBFlNm || f.ioFCBVRefNum != vol || f.ioFCBEOF != bytes
               ? fBsyErr
               : 0;
}
