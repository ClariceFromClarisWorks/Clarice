/* Read-only Device Manager inventory. No driver entry points are called. */
#include "../sys6.h"
#include "../help-output.h"
#include <Multiverse.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
extern int output_error;
extern void say(const char *), errsay(const char *);

#include "driver-name.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
static int driver_list(void) {
    int count = LMGetUnitNtryCnt();
    if (count <= 0 || !LMGetUTableBase()) {
        errsay("lsdrivers: unit table unavailable\n");
        return 1;
    }
    int partial = 0;
    say("Unit  Ref State  Name\n");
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
        snprintf(line, sizeof line, "%4d %4d %-6s %s\n", unit, ref, open ? "open" : "closed", name);
        say(line);
        if (output_error)
            return 1;
        if (app_yield())
            return 130;
    }
    if (partial)
        errsay("lsdrivers: incomplete unit table\n");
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
            1, "Usage: lsdrivers [--slot slot.N]\n"
               "\n"
               "List installed drivers by unit, reference, state and name.\n"
               "\n"
               "Options:\n"
               "  --slot slot.N\tShow a NuBus board and its functions.\n"
               " A driver may serve several drives. This does not detect attached hardware. Desk "
               "accessories are omitted.\n"
               "\n"
               "Exit status: 0 complete, 1 unavailable or partial, 2 usage, 130 cancelled.\n");
    if (argc != 1) {
        errsay("usage: lsdrivers [--slot slot.N]\n");
        return 2;
    }
    return driver_list();
}
