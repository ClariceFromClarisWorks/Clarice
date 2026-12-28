#ifndef CLARICE_SERVICE_H
#define CLARICE_SERVICE_H
/* Preserve these numeric CLX slot and callback values. */
enum { TELNET_SLOT = 0, SERIAL_SLOT = 1, FTP_SLOT = 2, SERVICE_SLOTS = 3 };
enum {
    SERVICE_LISTENING = 0,
    SERVICE_CONNECTED = 1,
    SERVICE_RETRYING = 2,
    SERVICE_TRANSFERRING = 3
};
int shell_ftp_status(void);
/* Check the other listener before configuration. While starting a service,
 * remember the requested ports only for the lifetime of its registered image. */
int cli_service_ports(int, unsigned short, unsigned short);
/* Optional CLX services; callbacks remain valid until stop succeeds. */
typedef struct {
    void (*poll)(int);
    int (*stop)(void);
} ClariceService;
int cli_service_register_slot(int, const ClariceService *);
/* Return a service state above or a negative native error. Only FTP reports transfers. */
int cli_service_register_status_slot(int, const ClariceService *, int (*)(void));
int cli_service_stop_slot(int);
int cli_service_enabled_slot(int);
int cli_service_register(const ClariceService *);
void shell_service_poll(int);
int shell_service_stop(void);
#endif
