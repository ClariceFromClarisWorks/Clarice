#include "network/command.h"
#include "../help-output.h"
#include <stdint.h>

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
    if (prefix < 32) {
        NetFormatIP(address | hosts, last);
        snprintf(line, sizeof line, "%s: %s\n", prefix == 31 ? "Upper endpoint" : "Broadcast",
                 last);
        say(line);
    }
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: ipconfig\n"
               "\n"
               "Show the IPv4 address and mask reported by the .IPP driver.\n"
               "A contiguous mask gives the network prefix. A /31 has two endpoints and a /32 "
               "identifies one host. Neither has a broadcast address.\n"
               "For gateway, DNS and link settings use the TCP/IP control panel.\n"
               "\n"
               "Exit status: 0 success, 1 stack error, 2 usage.\n");
    if (argc != 1) {
        errsay("usage: ipconfig [--help]\n");
        return 2;
    }
    unsigned long a, m;
    int e = NetAddress(&a, &m);
    if (e) {
        error("ipconfig: .IPP", e);
        return 1;
    }
    char ip[16], mask[16], line[160];
    NetFormatIP(a, ip);
    NetFormatIP(m, mask);
    snprintf(line, sizeof line,
             "Interface: .IPP (installed Macintosh TCP/IP)\nIPv4: %s\nSubnet mask: %s\n", ip, mask);
    say(line);
    show_subnet(a, m);
    say("Gateway/DNS/link settings: consult the installed TCP/IP control panel.\n");
    return output_error ? 1 : 0;
}
