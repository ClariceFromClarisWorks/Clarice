/* Default listing uses legacy SCSI registrations without selecting targets. */
#include "../sys6.h"
#include "../help-output.h"
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "../drive-queue.h"
#include "driver-name.h"

extern void *cli_alloc(unsigned long);
extern void cli_free(void *);
extern int output_error;
extern void say(const char *), errsay(const char *);

enum { FIRST_UNIT = 32, IDS = 7 };

typedef struct {
    short number, ref;
    int ambiguous;
    char volume[32];
} Drive;

/* Query the unit table afresh after yielding. A noncanonical handle may
   be an alias. Do not follow it to manufacture a second registration. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
static int registration(int id, char name[32]) {
    int unit = FIRST_UNIT + id;
    DCtlHandlePtr table = LMGetUTableBase();
    if (!table || LMGetUnitNtryCnt() <= unit)
        return -2;
    DCtlHandle h = table[unit];
    if (!h)
        return 0;
    if (((uintptr_t)h & 1) || !*h || ((uintptr_t)*h & 1) ||
        GetHandleSize((Handle)h) < (long)(offsetof(DCtlEntry, dCtlRefNum) + sizeof(short)) ||
        (**h).dCtlRefNum != -1 - unit || !((**h).dCtlFlags & 0x20))
        return -1;
    if (!driver_name(h, name))
        strcpy(name, "?");
    return 1;
}
#pragma GCC diagnostic pop

static int legacy_ref(int ref) {
    return ref <= -1 - FIRST_UNIT && ref >= -FIRST_UNIT - IDS;
}

/* Save only scalar identities. Refresh the drive queue before using a
   mapping, since it can change while the command yields to the desktop. */
static int current(const Drive *row) {
    DrvQEl *d = find_drive(row->number);
    if (!d || d->dQRefNum != row->ref || d->dQFSID)
        return 0;
    unsigned state = ((const unsigned char *)d)[-3];
    return state && state < 0xfc;
}

static int volumes(Drive *rows, int count) {
    int partial = 0;
    for (int index = 1; index <= 32767; index++) {
        if (app_yield())
            return 130;
        HParamBlockRec pb;
        unsigned char label[256];
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioVolIndex = index;
        pb.volumeParam.ioNamePtr = label;
        int err = PBHGetVInfoSync(&pb);
        if (err == nsvErr)
            return partial;
        if (err)
            return 1;
        int ref = pb.volumeParam.ioVDRefNum;
        int matched = 0;
        for (int i = 0; i < count; i++) {
            Drive *r = &rows[i];
            if (r->number != pb.volumeParam.ioVDrvInfo)
                continue;
            matched = 1;
            if (r->volume[0] || r->ref != ref || pb.volumeParam.ioVFSID || !label[0] ||
                label[0] > 31 || !current(r)) {
                r->ambiguous = 1;
                continue;
            }
            for (unsigned j = 0; j < label[0]; j++) {
                unsigned char c = label[j + 1];
                r->volume[j] = c < 32 || c == 127 ? '?' : c;
            }
            r->volume[label[0]] = 0;
        }
        if (!matched && legacy_ref(ref))
            partial = 1;
    }
    return 1;
}

/* Volume labels are display text, not paths. Split long driver names
   onto a separate line rather than truncating the distinguishing suffix. */
static void show(int id, const char *driver, const Drive *d) {
    char line[96];
    if (strlen(driver) > 14) {
        snprintf(line, sizeof line, "%2d  %s\n", id, driver);
        say(line);
        driver = "";
    }
    if (d)
        snprintf(line, sizeof line, "%2d  %-14s  drive.%-5d  %s\n", id, driver, d->number,
                 d->volume);
    else
        snprintf(line, sizeof line, "%2d  %-14s  ?            ?\n", id, driver);
    say(line);
}

static int report(Drive *rows, int count) {
    int partial = volumes(rows, count);
    if (partial == 130)
        return 130;
    say("Legacy SCSI registrations only\nID  Driver          Device       Volume\n");
    for (int id = 0; id < IDS; id++) {
        if (app_yield())
            return 130;
        char name[32] = "?";
        int state = registration(id, name);
        int found = 0;
        for (int i = 0; i < count; i++) {
            Drive *d = &rows[i];
            if (d->ref != -1 - FIRST_UNIT - id)
                continue;
            found = 1;
            int valid = state == 1 && !d->ambiguous && d->volume[0] && current(d);
            show(id, name, valid ? d : NULL);
            if (!valid)
                partial = 1;
        }
        if (state == -2)
            partial = 1;
        if (!found && state && state != -2) {
            show(id, name, NULL);
            partial = 1;
        }
        if (state == 1 && !strcmp(name, "?"))
            partial = 1;
        if (output_error)
            return 1;
    }
    if (partial)
        errsay("lsscsi: incomplete registration or volume information\n");
    return partial;
}

/* Legacy SCSI Manager selectors and TIB
 * layout per Universal Interfaces SCSI.h and Inside Macintosh: Devices 3.
 * No bus walk, target reset, retry, request sense or disconnect handling. */

enum { REPLY_SIZE = 36, COMPLETE_LIMIT = 120 };
typedef struct {
    uint16_t opcode;
    uint32_t address, length;
} __attribute__((packed, aligned(2))) Transfer;

typedef struct {
    unsigned char command[6], data[REPLY_SIZE];
    Transfer tib[2];
    short status, message;
    short get, select, send, read, complete;
    uint32_t advance;
} Probe;

/* The Pascal trap pops its arguments and selector. Keep a two-byte result
 * slot and use registers for all inputs so pushing cannot move operands. */
#define TRAP_CLOBBERS "d0", "d1", "a0", "a1", "cc", "memory"
static short acquire(void) {
    short result;
    __asm__ volatile("subq.l #2,%%sp\n\tmove.w #1,-(%%sp)\n\t.word 0xA815\n\tmove.w (%%sp)+,%0"
                     : "=d"(result)
                     :
                     : TRAP_CLOBBERS);
    return result;
}
static short select_id(short id) {
    short result;
    __asm__ volatile(
        "subq.l #2,%%sp\n\tmove.w %1,-(%%sp)\n\tmove.w #2,-(%%sp)\n\t.word 0xA815\n\tmove.w (%%sp)+,%0"
        : "=d"(result)
        : "d"(id)
        : TRAP_CLOBBERS);
    return result;
}
static short send_command(unsigned char *command) {
    short result;
    __asm__ volatile(
        "subq.l #2,%%sp\n\tmove.l %1,-(%%sp)\n\tmove.w #6,-(%%sp)\n\tmove.w #3,-(%%sp)\n\t.word 0xA815\n\tmove.w (%%sp)+,%0"
        : "=d"(result)
        : "a"(command)
        : TRAP_CLOBBERS);
    return result;
}
static short read_reply(Transfer *tib) {
    short result;
    __asm__ volatile(
        "subq.l #2,%%sp\n\tmove.l %1,-(%%sp)\n\tmove.w #5,-(%%sp)\n\t.word 0xA815\n\tmove.w (%%sp)+,%0"
        : "=d"(result)
        : "a"(tib)
        : TRAP_CLOBBERS);
    return result;
}
static short complete_bus(short *status, short *message) {
    short result;
    __asm__ volatile(
        "subq.l #2,%%sp\n\tmove.l %1,-(%%sp)\n\tmove.l %2,-(%%sp)\n\tmove.l %3,-(%%sp)\n\tmove.w #4,-(%%sp)\n\t.word 0xA815\n\tmove.w (%%sp)+,%0"
        : "=d"(result)
        : "a"(status), "a"(message), "d"((unsigned long)COMPLETE_LIMIT)
        : TRAP_CLOBBERS);
    return result;
}

/* After successful selection, the only exit is through SCSIComplete.
 * Do not yield or touch movable storage while the bus is owned. */
static void transaction(Probe *p, int id) {
    p->get = acquire();
    if (p->get)
        return;
    p->select = select_id(id);
    if (p->select)
        return;
    p->send = send_command(p->command);
    if (!p->send)
        p->read = read_reply(p->tib);
    p->complete = complete_bus(&p->status, &p->message);
}

static int text_field(const unsigned char *s, unsigned n, char *out) {
    while (n && (!s[n - 1] || s[n - 1] == ' '))
        --n;
    if (!n)
        return 0;
    for (unsigned i = 0; i < n; ++i) {
        if (s[i] < 32 || s[i] > 126)
            return 0;
    }
    memcpy(out, s, n);
    out[n] = 0;
    return 1;
}

static int identify(const Probe *p, int id) {
    char vendor[9], product[17], revision[5] = "?", line[100];
    const unsigned char *d = p->data;
    if (p->get || p->select || p->send || p->read || p->complete || p->status || p->message ||
        p->advance != REPLY_SIZE || d[0] >= 31 || d[4] < 31 || d[REPLY_SIZE - 1] == 0xff ||
        !text_field(d + 8, 8, vendor) || !text_field(d + 16, 16, product))
        return 1;
    /* A short processor reply can be padded with GOOD status (zero)
     * under Snow. Require a complete printable revision through byte 35.
     * The emulated disk instead returns a NUL-padded revision. */
    if ((d[0] == 3 && !d[REPLY_SIZE - 1]) || !text_field(d + 32, 4, revision))
        return 1;
    const char *label = d[0] == 3 && !strcmp(vendor, "Dayna") && !strcmp(product, "SCSI/Link")
                            ? " DaynaPORT-compatible"
                            : "";
    snprintf(line, sizeof line, "ID %d type %d %s %s %s%s\n", id, d[0], vendor, product, revision,
             label);
    say(line);
    return output_error ? 1 : 0;
}

static int inquiry(const char *arg) {
    if (!arg || *arg < '0' || *arg > '6' || arg[1]) {
        errsay("lsscsi: expected one target ID from 0 to 6\n");
        return 2;
    }
    int id = *arg - '0';
    Probe p = {.command = {0x12, 0, 0, 0, REPLY_SIZE, 0},
               .status = -1,
               .message = -1,
               .select = -1,
               .send = -1,
               .read = -1,
               .complete = -1};
    _Static_assert(sizeof(Transfer) == 10, "SCSIInstr size");
    /* Plus ROM under Snow advances scInc by the whole request even on a
     * short data phase. Require the last revision byte to be replaced. */
    p.data[REPLY_SIZE - 1] = 0xff;
    uint32_t base = (uint32_t)(uintptr_t)p.data;
    p.tib[0] = (Transfer){1, base, REPLY_SIZE};
    p.tib[1].opcode = 7;
    if (app_yield())
        return 130;
    transaction(&p, id);
    p.advance = p.tib[0].address - base;
    int cancelled = app_yield();
    if (!p.get && !p.select && p.complete) {
        errsay("lsscsi: SCSI completion failed. Bus release unconfirmed. Do not retry.\n");
        return cancelled ? 130 : 1;
    }
    if (cancelled)
        return 130;
    int result = identify(&p, id);
    if (result)
        errsay("lsscsi: INQUIRY incomplete or target unavailable\n");
    return result;
}

int clarice_main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--inquiry"))
        return inquiry(argv[2]);
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: lsscsi [--inquiry ID]\n"
               "\n"
               "List legacy SCSI registrations (IDs 0 to 6), logical drives and volume labels. No "
               "bus scan. Missing IDs do not prove absence. Shared drivers do not identify "
               "physical media.\n"
               "\n"
               "--inquiry ID  Ask one known SCSI target (0 to 6) to identify itself.\n"
               "Warning: An unresponsive device can freeze the Mac and block disk\n"
               "access. Save your work first. Cancellation cannot interrupt a driver.\n"
               "\n"
               "Exit status: 0 complete, 1 partial (?) or error, 2 usage, 130 cancelled.\n");
    if (argc != 1) {
        errsay("usage: lsscsi [--inquiry ID]\n");
        return 2;
    }
    int count = storage_slots();
    Drive *rows = count ? cli_alloc(count * sizeof *rows) : NULL;
    if (count && !rows) {
        errsay("lsscsi: insufficient memory\n");
        return 1;
    }
    int used = 0;
    for (DrvQEl *d = first_drive(); d && used < count; d = (DrvQEl *)d->qLink) {
        if (legacy_ref(d->dQRefNum))
            rows[used++] =
                (Drive){.number = d->dQDrive, .ref = d->dQRefNum, .ambiguous = d->dQDrive <= 0};
    }
    int status = report(rows, used);
    if (rows)
        cli_free(rows);
    return status;
}
