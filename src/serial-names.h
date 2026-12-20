#ifndef CLARICE_SERIAL_NAMES_H
#define CLARICE_SERIAL_NAMES_H
static const char *const serial_node_names[] = {"tty.modem", "tty.printer"};
static inline int serial_node_index(const char *name) {
    for (int port = 0; port < 2; ++port)
        if (same_name(name, serial_node_names[port]))
            return port;
    return -1;
}
#endif
