#ifndef CLARICE_REMOTE_SETTINGS_H
#define CLARICE_REMOTE_SETTINGS_H
/* Native dialog boundary: transient password never enters shell argv/history. */
typedef struct {
    char peer[16];
    unsigned short port;
    short enabled;
    char password[128];
} ClariceRemoteSettings;
/* Only the local Preferences dialog supplies this temporary password. */
typedef struct {
    ClariceRemoteSettings login;
    char folder[256];
    unsigned short data_port;
    short write_enabled, replace_enabled;
} ClariceFTPSettings;
/* Keep 1.14 settings layouts and calls intact for older service modules.
   1.15 passes the prefix separately. Only Telnet can reuse a saved password. */
int app_ftp_settings_network(ClariceFTPSettings *, unsigned short *);
int app_remote_settings_network(ClariceRemoteSettings *, unsigned short *, int);
int app_ftp_settings(ClariceFTPSettings *);
int app_serial_remote_settings(ClariceRemoteSettings *);
enum { CLARICE_TELNET_CLIENT = 2 };
void app_remote_indicator(int, int);
int app_remote_settings(ClariceRemoteSettings *);
int cli_service_stop(void);
int cli_service_enabled(void);
#endif
