#ifndef SYS6_H
#define SYS6_H
#include <stddef.h>
#include "hardware.h"
#define LINE_CAP 1024
#define MAX_ARGS 32
#define PATH_CAP 512
#ifdef CLARICE_OFFLINE_INSTALLER
typedef struct {
    uint32_t installed;
    unsigned long available_kib, minimum_kib;
    unsigned tools;
    int previous, repair, scratch_full;
} InstallDetails;
int shell_install_details(const char *, const char *, InstallDetails *);
void app_install_progress(const char *, unsigned, unsigned);
void app_install_tool(const char *, unsigned, unsigned);
int app_install_commit(void);
#endif
void term_write(const char *s, long n);
void term_puts(const char *s);
enum { SCRIPT_CONFIRM, SCRIPT_PROMPT, SCRIPT_CHOOSE };
/* Local foreground command only. On success return text or a borrowed
 * Standard File working directory and Pascal name. Cancel returns 1. */
int app_script_dialog(int kind, const char *message, char text[256], short *directory,
                      unsigned char name[32]);
void app_hardware_summary(void (*write_line)(const char *));
void term_present(void);
void app_progress(const char *, int);
int app_terminal_available(void);
void app_terminal_mode(unsigned);
int app_terminal_position(int, int);
long app_terminal_read(void *, unsigned long);
void app_page_begin(void);
int app_page(void);
int app_yield(void);
int app_trap_interrupt(int handling);
/* 0 release; 1 legacy local Ctrl+C; 2 remote tty CR/BS and Ctrl+C. */
int app_serial_input(int enabled);
int app_serial_tty(int enabled);
/* Serial ownership: byte 0..255, -1 empty, -2 overflow (stop session). */
int app_serial_key(void);
void app_clear(void);
void app_quit(void);
/* Finder retains ownership of the launch directory and Pascal name. */
void shell_view_document(short, const unsigned char *);
void shell_finish_registration(void);
int shell_save_transcript(short, const unsigned char *, const char *, long);
int app_open_application(const char *, short, long, unsigned long, const char *);
int app_update_handoff(const char *);
void app_metrics(int human);
int app_columns(void);
void app_output_batch(int bulk);
void app_profile(unsigned long *, unsigned long *);
/* out must provide at least 32 bytes. */
void format_size(char *out, unsigned long long bytes, int human);
int app_scroll_bench(int quick);
int app_preferences(int argc, char **argv);
int shell_init(void);
/* Absolute startup pathname only. Optional canonical output is unchanged on
   error; apply=0 validates without changing cwd, status, history or HOME. */
int shell_startup_directory(const char *path, char *canonical, size_t capacity, int apply);
void shell_profile(void);
#define PROMPT_FORMAT_CAP 64
#define PROMPT_DEFAULT "%m %1~ >"
extern char prompt_format[PROMPT_FORMAT_CAP];
extern int prompt_dirty;
void shell_prompt(char *out, size_t cap);
int shell_run(const char *s);
int shell_run_unrecorded(const char *s);
int shell_complete(char *s, int *cursor);
void shell_completion_reset(void);
int app_completion_poll(void);
int app_completion_more(void);
int history_available(int back);
int history_get(int back, char *out);
int history_search(const char *needle, int start, char *out);
void history_shutdown(void);
extern char shell_cwd[PATH_CAP];
extern int shell_status;
extern unsigned long shell_commands;
unsigned long asm_length(const char *s);
int asm_contains(const char *s, const char *needle);
void asm_glyph(unsigned char *dest, const unsigned char *src, unsigned long stride,
               unsigned long height);
#endif

/* Interactive screen owners suppress the passive busy overlay. */
void app_activity_interactive(int);

int shell_state_path(char *out, const char *file, const char *legacy);

int shell_rename(const unsigned char *source, const unsigned char *newname);
int shell_flush_native(const char *path);
void shell_temp_path(char *out, const char *file);

int cli_pause_ticks(unsigned long ticks);

int app_pager_begin(void), app_pager_end(int);

int app_screen_active(void);
int app_screen_open(void);
void app_screen_close(void);
int app_screen_rows(void);
int app_screen_pending(void);
void app_screen_flush_input(void);
long app_screen_read(void *, unsigned long);
long app_screen_write(const void *, unsigned long);
