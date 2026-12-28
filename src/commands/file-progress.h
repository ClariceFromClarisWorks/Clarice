/* Invocation-owned counters; native file mutations retain their original order. */
extern short input_ref, output_ref;
extern int cli_isatty(int);
extern int script_depth;
static int file_progress_moving, file_progress_known;
static unsigned long file_progress_bytes, file_progress_total, file_progress_count;
static char file_progress_name[40];
static const char *file_progress_command;
/* The command above identifies the operation. Append the current leaf only
   when it fits, so changing names cannot move the percentage or the bar. */
static void file_progress_row(const char *row, int finish) {
    char line[132];
    unsigned used = strlen(row), length = strlen(file_progress_name);
    int columns = app_columns();
    if (!finish && length && columns > 0 && used + length + 2 < (unsigned)columns &&
        used + length + 2 < sizeof line) {
        memcpy(line, row, used);
        line[used++] = ' ';
        line[used++] = ' ';
        memcpy(line + used, file_progress_name, length + 1);
        row = line;
    }
    app_progress(row, finish);
}
#define progress_clock cli_ticks
#define progress_tty() (!script_depth&&input_ref==-1&&output_ref==-1&&cli_isatty(2))
#define progress_row file_progress_row
#define progress_columns app_columns
#define PROGRESS_PENDING_COMMIT 1
/* Per-file bytes with an invocation-wide clock would give misleading rates. */
#define PROGRESS_NO_RATE 1
#include "progress.h"
static void file_progress_current(const char *path) {
    if (!progress_enabled)
        return;
    const char *leaf = strrchr(path, ':');
    if (!leaf)
        leaf = strrchr(path, '/');
    leaf = leaf ? leaf + 1 : path;
    unsigned i = 0;
    while (i < 31 && leaf[i]) {
        unsigned char c = leaf[i];
        file_progress_name[i++] = c >= 32 && c < 127 ? c : '?';
    }
    file_progress_name[i] = 0;
    file_progress_known = 0;
    file_progress_bytes = file_progress_total = 0;
}
static void file_progress_show(int finish) {
    if (!progress_enabled)
        return;
    unsigned long now = cli_ticks();
    /* No flash for quick operations; do not format every chunk or item. */
    if (!progress_shown && now - progress_started < 30)
        return;
    if (!finish && now - progress_last < 60)
        return;
    if (file_progress_known)
        progress_update(file_progress_bytes, file_progress_total, 1, finish);
    else {
        char info[64];
        snprintf(info, sizeof info, "%lu item%s%s", file_progress_count,
                 file_progress_count == 1 ? "" : "s",
                 finish > 0   ? " done"
                 : finish < 0 ? " stopped"
                              : " completed");
        progress_message(info, finish);
    }
}
static void file_progress_complete(void) {
    if (progress_enabled) {
        file_progress_count++;
        file_progress_show(0);
    }
}
