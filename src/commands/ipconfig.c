#include "network/command.h"
#include "../help-output.h"
#include <stdint.h>

#include <stddef.h>
#include "driver-name.h"
#include "../stack-info.h"

extern int same_name(const char *, const char *);

/* Apple's NW41 defines otvr as a NumVersion. Do not silently convert
   a development or beta build to the corresponding final version. */
static void ot_version(uint32_t v, char out[24]) {
    unsigned major = v >> 24, minor = (v >> 20) & 15, patch = (v >> 16) & 15;
    unsigned stage = (v >> 8) & 255, build = v & 255;
    const char *suffix = stage == 0x20   ? "d"
                         : stage == 0x40 ? "a"
                         : stage == 0x60 ? "b"
                         : stage == 0x80 ? "f"
                                         : NULL;
    if (!major || major > 0x99 || (major & 15) > 9 || minor > 9 || patch > 9 || !suffix) {
        strcpy(out, "unknown");
        return;
    }
    major = (major >> 4) * 10 + (major & 15);
    snprintf(out, 24, "%u.%u.%u", major, minor, patch);
    if (stage != 0x80 || build) {
        size_t n = strlen(out);
        snprintf(out + n, 24 - n, "%s%u", suffix, build);
    }
}

typedef struct {
    int count, open, kind;
    char name[8];
} Driver;

enum { GENERIC, APPLE_IP, MOOF };

/* MoofTCP's mt_units.h identifies its resident driver by the open
   entry. Check all five offsets as well. The INIT installs a direct
   pointer, whereas the Ethernet driver can be a RAM resource handle.
   Only inspect the entry stub on a live open driver. */
static int driver_kind(DCtlHandle h, int ip) {
    const unsigned char *p = (const unsigned char *)(**h).dCtlDriver;
    long size = 50; /* Direct DRVR header and short entry table only. */
    if ((**h).dCtlFlags & 0x40) {
        Handle code = (Handle)p;
        size = GetHandleSize(code);
        p = (const unsigned char *)*code;
        if (!p || size < 19)
            return GENERIC;
    }
    int entry = p[9];
    if (entry != (ip ? 24 : 26) && !(ip && entry == 50))
        return GENERIC;
    for (int i = 0; i < 5; i++)
        if (p[8 + 2 * i] || p[9 + 2 * i] != entry + 4 * i)
            return GENERIC;
    if (entry == 50)
        return size > 66 ? APPLE_IP : GENERIC;
    if (size < entry + 24 || p[entry] != 0x70 || p[entry + 1] || p[entry + 2] != 0x60 ||
        p[entry + 3] != 0x14)
        return GENERIC;
    return MOOF;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
static void drivers(Driver *ip, Driver *link) {
    DCtlHandlePtr table = LMGetUTableBase();
    if (!table)
        return;
    for (int i = 0; i < LMGetUnitNtryCnt(); i++) {
        if (i >= 12 && i <= 31)
            continue;
        DCtlHandle h = table[i];
        char name[32];
        if (!h || ((uintptr_t)h & 1) || !*h || ((uintptr_t)*h & 1) ||
            GetHandleSize((Handle)h) < (long)(offsetof(DCtlEntry, dCtlRefNum) + sizeof(short)) ||
            (**h).dCtlRefNum != -1 - i || !driver_name(h, name))
            continue;
        Driver *d;
        if (same_name(name, ".IPP"))
            d = ip;
        else if (same_name(name, ".ENET0") || same_name(name, ".ENET"))
            d = link;
        else
            continue;
        d->count++;
        d->open = ((**h).dCtlFlags & 0x20) != 0;
        d->kind =
            d->open && (d == ip || same_name(name, ".ENET0")) ? driver_kind(h, d == ip) : GENERIC;
        strcpy(d->name, name);
    }
}
#pragma GCC diagnostic pop

/* An open .IPP proves which API was used. An OT load bit proves only
   component state, even when it changes during the GetAddr call. */
static void report(Stack before, int success) {
    Stack after = stack_info();
    Driver ip = {0}, link = {0};
    drivers(&ip, &link);
    char line[96], version[24];
    const char *provider = "unknown";
    int tcp = after.ot >= 0 && (after.ot & TCP_LOADED);
    int active = success && ip.count == 1 && ip.open;
    const char *api = after.mac == 1   ? "1.1"
                      : after.mac == 2 ? "1.1.1"
                      : after.mac == 3 ? "2.0"
                                       : NULL;
    if (active && ip.kind == MOOF && after.mac <= 0 && !tcp)
        provider = "MoofTCP";
    else if (active && ip.kind == APPLE_IP && api && !tcp)
        provider = "Apple MacTCP";
    snprintf(line, sizeof line, "Interface: .IPP (MacTCP compatible, %s)\nProvider: %s\n",
             success ? "active" : "unavailable", provider);
    say(line);
    if (output_error)
        return;
    if (api) {
        snprintf(line, sizeof line, "MacTCP API: %s (Gestalt)\n", api);
        say(line);
    } else if (after.mac == 0 && !success)
        say("MacTCP API: registered, unopened\n");
    if (output_error)
        return;

    const char *ot = "unknown";
    if (after.ot >= 0 && (after.ot & OT_PRESENT)) {
        if (tcp && (after.ot & (TCP_PRESENT | OT_LOADED)) == (TCP_PRESENT | OT_LOADED))
            ot = before.ot >= 0 && !(before.ot & TCP_LOADED) ? "loaded during query" : "loaded";
        else if (!tcp)
            ot = (after.ot & TCP_PRESENT) ? "installed, not loaded" : "not reported";
    }
    ot_version(after.version, version);
    if (after.ot < 0)
        strcpy(line, "Open Transport TCP: unknown\n");
    else
        snprintf(line, sizeof line, "Open Transport: %s, TCP: %s\n", version, ot);
    say(line);
    if (tcp && !output_error)
        say("Open Transport compatibility: unconfirmed\n");
    if (output_error)
        return;
    if (link.count == 1) {
        snprintf(line, sizeof line, "Link driver: %s%s (%s)\n", link.name,
                 link.kind == MOOF ? " / MoofPort" : "", link.open ? "open" : "closed");
        say(line);
    } else
        say("Link driver: unknown\n");
}

/* GetAddr supplies no route or interface type. Describe only the IPv4
 * block that follows from a contiguous mask. A /31 has two endpoints
 * and a /32 is a host address, neither has a broadcast address. */
static void show_subnet(uint32_t address, uint32_t mask) {
    uint32_t hosts = ~mask;
    if (!address || !mask) {
        say("Network: unavailable (missing address or mask)\n");
        return;
    }
    if (hosts & (hosts + 1)) {
        say("Network: non-contiguous subnet mask\n");
        return;
    }

    unsigned prefix = 32;
    for (uint32_t bits = hosts; bits; bits >>= 1)
        --prefix;

    char network[16], last[16], line[88];
    NetFormatIP(address & mask, network);
    snprintf(line, sizeof line, "Network: %s/%u\n", network, prefix);
    say(line);
    if (!output_error && prefix < 32) {
        NetFormatIP(address | hosts, last);
        snprintf(line, sizeof line, "%s: %s\n", prefix == 31 ? "Upper endpoint" : "Broadcast",
                 last);
        say(line);
    }
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: ipconfig [-v]\n"
               "\n"
               "Show the IPv4 address and mask reported by the .IPP driver.\n"
               "A contiguous mask gives the network prefix. A /31 has two endpoints and a /32 "
               "identifies one host. Neither has a broadcast address.\n"
               "\n"
               "  -v\tShow confirmed stack, interface and link driver details. A loaded component "
               "does not prove which driver handled the query.\n"
               "\n"
               "For gateway, DNS and link settings use the TCP/IP control panel.\n"
               "\n"
               "Exit status: 0 success, 1 stack or output error, 2 usage, 130 cancelled.\n");
    int verbose = argc == 2 && !strcmp(argv[1], "-v");
    if (argc != 1 && !verbose) {
        errsay("usage: ipconfig [-v]\n");
        return 2;
    }
    Stack before;
    if (verbose) {
        if (app_yield())
            return 130;
        before = stack_info();
    }
    unsigned long a, m;
    int e = NetAddress(&a, &m);
    if (verbose) {
        if (app_yield())
            return 130;
        report(before, !e);
        if (output_error)
            return 1;
        if (app_yield())
            return 130;
    }
    if (e) {
        error("ipconfig: .IPP", e);
        return 1;
    }
    char ip[16], mask[16], line[160];
    NetFormatIP(a, ip);
    NetFormatIP(m, mask);
    if (verbose)
        snprintf(line, sizeof line, "IPv4: %s\nSubnet mask: %s\n", ip, mask);
    else
        snprintf(line, sizeof line,
                 "Interface: .IPP (installed Macintosh TCP/IP)\nIPv4: %s\nSubnet mask: %s\n", ip,
                 mask);
    say(line);
    if (output_error)
        return 1;
    show_subnet(a, m);
    if (output_error)
        return 1;
    if (verbose)
        say("Gateway and DNS: see the TCP/IP control panel.\n");
    else
        say("Gateway/DNS/link settings: consult the installed TCP/IP control panel.\n");
    return output_error ? 1 : 0;
}
