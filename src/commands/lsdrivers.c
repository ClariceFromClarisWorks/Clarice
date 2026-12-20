/* Read-only Device Manager inventory. No driver entry points are called. */
#include "../sys6.h"
#include "../help-output.h"
#include <Multiverse.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
extern int output_error, cli_isatty(int);
extern void say(const char *), errsay(const char *);

#include "driver-name.h"
#include "../drive-queue.h"
extern int same_name(const char *, const char *);
#include "../serial-names.h"

enum Listing { SUMMARY, VERBOSE, RAW };

/* Keep only the drive number across output and event handling. Two
   logical drives can share one reference, and driver names can repeat. */
static int next_drive(int ref, int previous) {
    int id = 0;
    for (DrvQEl *d = first_drive(); d; d = (DrvQEl *)d->qLink)
        if (d->dQRefNum == ref && d->dQDrive > previous && (!id || d->dQDrive < id))
            id = d->dQDrive;
    return id;
}

static int media_state(int id, int ref) {
    DrvQEl *d = find_drive(id);
    if (!d || d->dQRefNum != ref || d->dQFSID)
        return -1;
    unsigned state = ((const unsigned char *)d)[-3];
    return state && state < 0xfc;
}

/* Require agreement with a unique live volume. A missing mount is normal
   for removable media. Display the HFS label, never a guessed path. */
static int volume_label(int id, int ref, char label[32]) {
    int media = media_state(id, ref);
    label[0] = 0;
    if (media <= 0) {
        if (!media)
            strcpy(label, "no media");
        return media < 0;
    }
    for (int index = 1; index <= 32767; index++) {
        if (!(index & 15) && app_yield())
            return 130;
        HParamBlockRec pb;
        unsigned char name[256];
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioVolIndex = index;
        pb.volumeParam.ioNamePtr = name;
        int err = PBHGetVInfoSync(&pb);
        if (err == nsvErr)
            return media_state(id, ref) != 1;
        if (err)
            return 1;
        if (pb.volumeParam.ioVDrvInfo != id)
            continue;
        if (*label || pb.volumeParam.ioVDRefNum != ref || pb.volumeParam.ioVFSID || !name[0] ||
            name[0] > 31)
            return 1;
        for (unsigned j = 0; j < name[0]; j++) {
            unsigned char ch = name[j + 1];
            label[j] = ch < 32 || ch == 127 ? '?' : ch;
        }
        label[name[0]] = 0;
    }
    return 1;
}

static void show_mapping(enum Listing mode, int ref, const char *name, const char *state,
                         const char *function, const char *device, const char *volume) {
    char line[128], unit[20];
    if (mode == VERBOSE)
        snprintf(unit, sizeof unit, "%4d %6d", -1 - ref, ref);
    else
        snprintf(unit, sizeof unit, "%4d", -1 - ref);
    if (strlen(name) > 10) {
        snprintf(line, sizeof line, "%s %s\n", unit, name);
        say(line);
        if (output_error)
            return;
        name = "";
    }
    snprintf(line, sizeof line, "%s %-10s %-6s %-10s %s", unit, name, state, function, device);
    say(line);
    if (*volume && !output_error) {
        /* Keep redirected reports independent of the local window. */
        size_t width = cli_isatty(1) ? app_columns() : 66;
        say(strlen(line) + 2 + strlen(volume) > width ? "\n    " : "  ");
        if (!output_error)
            say(volume);
    }
    if (!output_error)
        say("\n");
}

static int describe(enum Listing mode, int ref, const char *name, const char *state) {
    int id = next_drive(ref, 0);
    if (id) {
        int partial = 0;
        do {
            char device[24] = "unknown", label[32];
            int invalid = volume_label(id, ref, label);
            if (invalid == 130)
                return invalid;
            if (invalid)
                partial = 1;
            if (media_state(id, ref) >= 0)
                snprintf(device, sizeof device, "%sdrive.%d", mode == VERBOSE ? "/dev/" : "", id);
            show_mapping(mode, ref, name, state, ref == -5 ? "floppy" : "storage", device,
                         invalid || !*label ? "unknown" : label);
            if (output_error)
                return 1;
            id = next_drive(ref, id);
            if (id && app_yield())
                return 130;
        } while (id);
        return partial;
    }
    const char *function = "unknown", *device = "unknown";
    char serial[24];
    if (ref == -4 && same_name(name, ".Sound")) {
        function = "sound";
        device = "/dev/sound";
    } else if (ref == -5 && same_name(name, ".Sony")) {
        function = "floppy";
    } else if (same_name(name, ".IPP")) {
        function = "TCP/IP";
        device = "interface (ipconfig -v)";
    } else if (same_name(name, ".AIn") || same_name(name, ".AOut") || same_name(name, ".BIn") ||
               same_name(name, ".BOut")) {
        function = (name[2] == 'I' || name[2] == 'i') ? "serial in" : "serial out";
        int port = name[1] == 'B' || name[1] == 'b';
        snprintf(serial, sizeof serial, "/dev/%s", serial_node_names[port]);
        device = serial;
    }
    show_mapping(mode, ref, name, state, function, device, "");
    return output_error ? 1 : 0;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
static int driver_list(enum Listing mode) {
    int count = LMGetUnitNtryCnt();
    if (count <= 0 || !LMGetUTableBase()) {
        errsay("lsdrivers: unit table unavailable\n");
        return 1;
    }
    int partial = 0;
    if (mode == RAW)
        say("Unit  Ref State  Name\n");
    else if (mode == VERBOSE)
        say("Unit    Ref Driver     State  Function   Device / volume\n");
    else
        say("Unit Driver     State  Function   Device / volume\n");
    if (output_error)
        return 1;
    for (int unit = 0; unit < count; unit++) {
        if (!(unit & 15) && app_yield())
            return 130;
        /* Apple reserves 12..31 for desk accessories. Reacquire the
           table after a yield, without following entries in those slots. */
        if (unit >= 12 && unit <= 31)
            continue;
        DCtlHandlePtr table = LMGetUTableBase();
        if (!table || LMGetUnitNtryCnt() != count) {
            partial = 1;
            break;
        }
        DCtlHandle h = table[unit];
        if (!h)
            continue;
        if (((uintptr_t)h & 1) || !*h || ((uintptr_t)*h & 1) ||
            GetHandleSize((Handle)h) < (long)(offsetof(DCtlEntry, dCtlRefNum) + sizeof(short))) {
            partial = 1;
            continue;
        }
        int ref = (**h).dCtlRefNum;
        if (ref != -1 - unit) {
            /* Some ROMs alias the same floppy DCE in more than one
               slot. Only its canonical unit has the correct refnum. */
            int actual = -1 - ref;
            if (actual < 0 || actual >= count || table[actual] != h)
                partial = 1;
            continue;
        }
        int open = (**h).dCtlFlags & 0x20;
        char name[32], line[64];
        if (!driver_name(h, name)) {
            strcpy(name, "-");
            partial = 1;
        }
        if (mode == RAW) {
            snprintf(line, sizeof line, "%4d %4d %-6s %s\n", unit, ref, open ? "open" : "closed",
                     name);
            say(line);
        } else {
            int result = describe(mode, ref, name, open ? "open" : "closed");
            if (result == 130)
                return result;
            if (result)
                partial = 1;
        }
        if (output_error)
            return 1;
        if (app_yield())
            return 130;
    }
    if (partial)
        errsay(mode == RAW ? "lsdrivers: incomplete unit table\n"
                           : "lsdrivers: incomplete driver or volume information\n");
    return partial || output_error ? 1 : 0;
}
#pragma GCC diagnostic pop

#include "../slot-device.h"

/* SGetCString returns an owned pointer. Copy before yielding and free it
   even if the terminal output fails. Keep each label within one short line. */
static int list_slot(int slot) {
    SlotQuery q;
    if (!(slot_connectors() & (1U << slot)) || !slot_board(slot, &q))
        return 1;
    for (;;) {
        SlotQuery query = q;
        query.id = 2;
        query.result = 0;
        char label[64] = "";
        if (!slot_call(SLOT_NAME, &query) && query.result) {
            Ptr text = (Ptr)query.result;
            long bytes = GetPtrSize(text);
            int i = 0;
            while (i < bytes && i < 63 && text[i]) {
                unsigned char ch = text[i];
                label[i++] = ch < 32 || ch == 127 ? '?' : ch;
            }
            label[i] = 0;
            DisposePtr(text);
        }
        char row[112];
        snprintf(row, sizeof row, "%s %u/%u: %s\n", q.category == 1 ? "Board" : "Function",
                 (unsigned short)q.category, (unsigned short)q.type, *label ? label : "unknown");
        say(row);
        if (output_error)
            return 1;
        if (app_yield())
            return 130;
        unsigned id = q.id;
        short err = slot_call(SLOT_NEXT, &q);
        if (err == -344 || (!err && q.slot > slot))
            return 0;
        if (err || q.slot != slot || q.id <= id || q.id == 255)
            return 1;
    }
}

int clarice_main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--slot")) {
        int slot = slot_number(argv[2]);
        if (!slot) {
            errsay("usage: lsdrivers --slot slot.N (9 through 14)\n");
            return 2;
        }
        int status = list_slot(slot);
        if (status == 1 && !output_error)
            errsay("lsdrivers: slot unavailable or incomplete\n");
        return status;
    }
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: lsdrivers [-v | --raw | --slot slot.N]\n"
               "\n"
               "List drivers, functions, logical drives and volume labels.\n"
               "\n"
               "Options:\n"
               "  -v\tInclude signed references and device paths.\n"
               "  --raw\tUse the original Unit, Ref, State, Name columns.\n"
               "  --slot slot.N\tShow a NuBus board and its functions.\n"
               " A driver may serve several drives. This does not detect attached hardware. Desk "
               "accessories are omitted.\n"
               "\n"
               "Exit status: 0 complete, 1 unavailable or partial, 2 usage, 130 cancelled.\n");
    if (argc == 2 && !strcmp(argv[1], "--raw"))
        return driver_list(RAW);
    if (argc == 2 && !strcmp(argv[1], "-v"))
        return driver_list(VERBOSE);
    if (argc != 1) {
        errsay("usage: lsdrivers [-v | --raw | --slot slot.N]\n");
        return 2;
    }
    return driver_list(SUMMARY);
}
