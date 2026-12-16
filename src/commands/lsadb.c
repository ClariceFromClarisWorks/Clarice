/* Read-only Apple Desktop Bus inventory. */
#include "../sys6.h"
#include "../help-output.h"
#include "../adb-manager.h"
#include <stdio.h>
#include <string.h>
extern void say(const char *), errsay(const char *);
extern int output_error;

/* Inside Macintosh: Devices, ADB Manager, Table 5-3. A remapped
   address or a handler number alone does not identify a model. */
static const char *adb_class(unsigned original) {
    switch (original) {
        case 1:
            return "Protection";
        case 2:
            return "Encoded";
        case 3:
            return "Relative";
        case 4:
            return "Absolute";
        case 5:
            return "Transfer";
        case 7:
            return "Other";
        default:
            return "Unknown";
    }
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: lsadb\n"
               "\n"
               "List current ADB addresses, device paths, original classes and handler IDs. "
               "Encoded includes keyboards, relative includes mice.\n"
               "\n"
               "Exit status: 0 complete, 1 unavailable or partial, 2 usage, 130 cancelled.\n");
    if (argc != 1) {
        errsay("usage: lsadb\n");
        return 2;
    }
    ADBIdentity entries[ADB_LAST + 1];
    int status;
    unsigned present = adb_inventory(entries, &status);
    if (app_yield())
        return 130;
    if (status == ADB_UNAVAILABLE) {
        errsay("lsadb: ADB Manager unavailable\n");
        return 1;
    }
    if (present)
        say("ADR DEVICE      CLASS       ID\n");
    else if (status == ADB_OK)
        say("No ADB devices\n");
    for (int id = 1; id <= ADB_LAST; id++) {
        if (!(present & (1U << id)))
            continue;
        char row[40];
        snprintf(row, sizeof row, "%3d /dev/adb.%-2d %-10s %3u\n", id, id,
                 adb_class(entries[id].original), (unsigned)entries[id].handler);
        say(row);
        if (app_yield())
            return 130;
        if (output_error)
            return 1;
    }
    if (status != ADB_OK)
        errsay("lsadb: incomplete ADB table\n");
    return status != ADB_OK || output_error ? 1 : 0;
}
