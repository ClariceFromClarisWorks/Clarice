/* Two remote shell transports and an independent file service. */
static ClariceService service, serial_service, ftp_service;
/* Every live slot owns its image. Large images additionally carry
   the locked handle that must release the storage after stop succeeds. */
static Ptr service_images[SERVICE_SLOTS];
static Handle service_handles[SERVICE_SLOTS];
static int (*service_status[SERVICE_SLOTS])(void);
static int service_loading, service_registered, service_polling, ftp_stopping;
/* Some MacTCP stacks accept two passive opens on the same port. Reject
 * collisions here even before a passive FTP data stream exists. */
static unsigned short telnet_port, ftp_port, ftp_data_port;
int cli_service_ports(int slot, unsigned short control, unsigned short passive) {
    if (slot == FTP_SLOT) {
        if (service_images[FTP_SLOT] ||
            (service_images[TELNET_SLOT] &&
             (!telnet_port || telnet_port == control || telnet_port == passive)))
            return -1;
        ftp_port = control;
        ftp_data_port = passive;
    } else if (slot == TELNET_SLOT) {
        if (service_images[FTP_SLOT] && (ftp_port == control || ftp_data_port == control))
            return -1;
        if (!service_images[TELNET_SLOT])
            telnet_port = control;
    } else
        return -1;
    return 0;
}
int cli_service_register_slot(int slot, const ClariceService *s) {
    if (slot < 0 || slot >= SERVICE_SLOTS || !service_loading || cli_service_enabled_slot(slot) ||
        service_registered || !s || !s->poll || !s->stop || shell_session_active())
        return -1;
    if (slot == FTP_SLOT)
        ftp_service = *s;
    else if (slot == SERIAL_SLOT)
        serial_service = *s;
    else
        service = *s;
    /* Zero means no handoff. The loader transfers the image to this slot
     * when the entry point returns, after the service has registered. */
    service_registered = slot + 1;
    return 0;
}
/* Keep the original two-pointer registration ABI valid for older services. */
int cli_service_register_status_slot(int slot, const ClariceService *s, int (*status)(void)) {
    int e = cli_service_register_slot(slot, s);
    if (!e)
        service_status[slot] = status;
    return e;
}

int shell_ftp_status(void) {
    return service_images[FTP_SLOT] && service_status[FTP_SLOT] ? service_status[FTP_SLOT]() : 0;
}

static void shell_service_status(int slot) {
    say(slot == FTP_SLOT      ? "FTP service "
        : slot == SERIAL_SLOT ? "Serial service "
                              : "Telnet service ");
    if (!cli_service_enabled_slot(slot)) {
        say("disabled\n");
        return;
    }
    if (!service_status[slot]) {
        say("enabled (listener status unavailable)\n");
        return;
    }
    int state = service_status[slot]();
    if (state < 0) {
        char message[64];
        snprintf(message, sizeof message, "retrying (Mac OS %d)\n", state);
        say(message);
    } else if (slot == FTP_SLOT && state == SERVICE_TRANSFERRING)
        say("transferring\n");
    else
        say(state == SERVICE_LISTENING   ? "listening\n"
            : state == SERVICE_CONNECTED ? "connected\n"
                                         : "retrying\n");
}

int cli_service_register(const ClariceService *s) {
    return cli_service_register_slot(TELNET_SLOT, s);
}

void shell_service_poll(int execute) {
    if (service_polling)
        return;
    service_polling = 1;
    if (service_images[TELNET_SLOT])
        service.poll(execute);
    if (service_images[SERIAL_SLOT])
        serial_service.poll(execute);
    /* Only touch the export between commands. A local command must
     * never re-enter a file operation through app_yield. */
    if (service_images[FTP_SLOT] && execute && !ftp_stopping)
        ftp_service.poll(0);
    service_polling = 0;
    if (ftp_stopping && execute)
        cli_service_stop_slot(FTP_SLOT);
}

int cli_service_stop_slot(int slot) {
    if (slot < 0 || slot >= SERVICE_SLOTS)
        return -1;
    Ptr *image = &service_images[slot];
    ClariceService *s = slot == FTP_SLOT      ? &ftp_service
                        : slot == SERIAL_SLOT ? &serial_service
                                              : &service;
    if (!*image)
        return 0;
    if (service_polling || shell_session_active())
        return -1;
    /* A failed stop may leave native callbacks referring to this image. Keep
     * both its code and registration alive until teardown succeeds. */
    int pending = s->stop();
    if (slot == FTP_SLOT)
        ftp_stopping = pending;
    if (pending)
        return -1;
    if (slot == TELNET_SLOT)
        telnet_port = 0;
    else if (slot == FTP_SLOT)
        ftp_port = ftp_data_port = 0;
    if (service_handles[slot]) {
        DisposeHandle(service_handles[slot]);
        service_handles[slot] = NULL;
    } else
        DisposePtr(*image);
    *image = 0;
    memset(s, 0, sizeof *s);
    service_status[slot] = 0;
    return 0;
}

int shell_service_stop(void) {
    int a = cli_service_stop_slot(TELNET_SLOT), b = cli_service_stop_slot(SERIAL_SLOT);
    int c = cli_service_stop_slot(FTP_SLOT);
    return a || b || c ? -1 : 0;
}

int cli_service_stop(void) {
    return cli_service_stop_slot(TELNET_SLOT);
}

int cli_service_enabled_slot(int slot) {
    return slot >= 0 && slot < SERVICE_SLOTS && service_images[slot] != NULL;
}

int cli_service_enabled(void) {
    return cli_service_enabled_slot(TELNET_SLOT);
}
