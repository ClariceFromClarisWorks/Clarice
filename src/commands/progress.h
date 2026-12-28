#include <stdint.h>
/* Invocation-local progress, no allocation. Callers supply clock() in 60 Hz
 * ticks, tty(), columns() and row(text,finish). Positive done means success,
 * negative means failure, zero ongoing. No protocol/output-stream bytes here. */
static unsigned long progress_started, progress_last;
static int progress_enabled, progress_shown;
#ifdef PROGRESS_ETA
/* Only callers with observable idle checkpoints opt into live estimates. */
static uint32_t progress_bytes, progress_moved;
static int progress_estimates, progress_eta_shown;
#endif
static void progress_begin(void) {
    progress_started = (uint32_t)progress_clock();
    progress_last = (uint32_t)(progress_started - 60);
    progress_enabled = progress_tty();
    progress_shown = 0;
#ifdef PROGRESS_ETA
    progress_bytes = 0;
    progress_moved = progress_started;
    progress_estimates = 1;
    progress_eta_shown = 0;
#endif
}

static unsigned progress_percent(unsigned long n, unsigned long total) {
    if (!total || n >= total)
        return 100;
    unsigned lo = 0, hi = 100;
    while (lo + 1 < hi) {
        unsigned m = (lo + hi) / 2;
        unsigned long threshold = (total / 100) * m + ((total % 100) * m + 99) / 100;
        if (n >= threshold)
            lo = m;
        else
            hi = m;
    }
    return lo;
}
/* 32-bit counters suffice for native HFS transfers. Exact integer formatting
 * avoids floating point and 64-bit division on the 68000. */
static void progress_size(char out[24], unsigned long n) {
    unsigned shift = n >= 1073741824UL ? 30 : n >= 1048576UL ? 20 : n >= 1024 ? 10 : 0;
    if (!shift) {
        snprintf(out, 24, "%lu B", n);
        return;
    }
    uint32_t base = 1UL << shift, rem = (uint32_t)n & (base - 1), q = base >> 6;
    /* Split before multiplying: even for GiB the largest intermediate is
    <195*(1<<24), within uint32_t. Explicit width keeps host tests honest. */
    unsigned high = (rem / q) * 100;
    unsigned fraction = high / 64 + (((high % 64) * q + (rem % q) * 100 + base / 2) >> shift);
    unsigned whole = n >> shift;
    if (fraction == 100) {
        whole++;
        fraction = 0;
    }
    if (whole == 1024 && shift < 30) {
        whole = 1;
        shift += 10;
    }
    snprintf(out, 24, "%u.%02u %s", whole, fraction,
             shift == 10   ? "KiB"
             : shift == 20 ? "MiB"
                           : "GiB");
}

/* Keep the bar stationary when rates and ETA appear or disappear. */
static int progress_details(int width) {
    return width >= 60 ? width - 37 : width >= 40 ? width - 26 : 0;
}

static void progress_paint(const char *info, unsigned pc, int known, int done,
                           unsigned long seconds, int width) {
    char line[132];
    int details = progress_details(width);
    /* Reserve the error marker before sizing even the narrowest bar. */
    int error = done < 0 && !details;
    int available = width - details - error;
    const char *label = available >= 20 ? "Progress: " : "";
    if (known)
        snprintf(line, sizeof line, "%s[%3u%%]", label, pc);
    else
        snprintf(line, sizeof line, "%s[ -- ]", label);

    int at = strlen(line);
    if (available < at) {
        if (known)
            snprintf(line, sizeof line, "%u%%", pc);
        else
            strcpy(line, "...");
        at = strlen(line);
        if (at > available) {
            line[0] = done < 0 ? '!' : '.';
            at = 1;
        }
    }
    int bar = available - at - 3;
    if (bar > 0) {
        line[at++] = ' ';
        line[at++] = '[';
        int filled = (pc * (unsigned)bar) / 100;
        int marker = known ? -1 : (int)(seconds % bar);
        for (int i = 0; i < bar; i++)
            line[at++] = i < filled || i == marker ? '#' : '.';
        line[at++] = ']';
    }
    /* Keep errors visible even when there's no room for transfer details. */
    if (error) {
        if (at < width)
            line[at++] = '!';
        else
            line[at - 1] = '!';
    }
    if (details && *info) {
        line[at++] = ' ';
        int n = strlen(info);
        if (n > width - at)
            n = width - at;
        memcpy(line + at, info, n);
        at += n;
    }
    line[at] = 0;
    progress_row(line, done != 0);
    progress_shown = 1;
}
#ifdef PROGRESS_ETA
static int progress_append(char *info, unsigned capacity, const char *field, int width) {
    unsigned used = strlen(info), length = strlen(field);
    if (used + length >= capacity || used + length > (unsigned)width)
        return 0;
    memcpy(info + used, field, length + 1);
    return 1;
}
#endif

static void progress_update_at(unsigned long bytes, unsigned long total, int known, int done,
                               uint32_t now) {
    if (!progress_enabled)
        return;
#ifdef PROGRESS_ETA
    /* Observe movement before paint throttling. A counter reset invalidates the
    invocation-wide rate; wait for a fresh begin rather than inventing an ETA. */
    if (bytes < progress_bytes)
        progress_estimates = 0;
    if (bytes != progress_bytes) {
        progress_bytes = bytes;
        progress_moved = now;
    }
#endif
    if (!done && (uint32_t)(now - progress_last) < 60)
        return;
    progress_last = now;
    unsigned long seconds = (uint32_t)(now - progress_started) / 60;
    int width = progress_columns() - 1;
    if (width < 1)
        width = 1;
    if (width > 130)
        width = 130;
    char amount[24], size[24], info[96];
    unsigned pc = known ? progress_percent(bytes, total) : 0;

#ifdef PROGRESS_PENDING_COMMIT
    if (done <= 0 && pc == 100)
        pc = 99;
#endif
    progress_size(amount, bytes);
    progress_size(size, total);
    int detail_width = progress_details(width);
    if (detail_width)
        detail_width--;
    if (known)
        snprintf(info, sizeof info, "%s / %s", amount, size);
    else
        snprintf(info, sizeof info, "%s / ?", amount);
    if ((int)strlen(info) > detail_width)
        strcpy(info, amount);
#ifndef PROGRESS_NO_RATE
    unsigned long rate = seconds ? bytes / seconds : 0;
#ifdef PROGRESS_ETA
    progress_eta_shown = 0;
    if (progress_estimates && !done && known && bytes < total && seconds >= 2 && rate &&
        (uint32_t)(now - progress_moved) < 180) {
        /* Round remaining time up without multiplying counters or using 64-bit
     division. The estimate uses the same average rate as the speed field. */
        unsigned long remaining = total - bytes;
        unsigned long eta = remaining / rate + (remaining % rate != 0);
        char estimate[32];
        if (eta < 3600)
            snprintf(estimate, sizeof estimate, " ETA ~%lu:%02lu", eta / 60, eta % 60);
        else
            snprintf(estimate, sizeof estimate, " ETA ~%lu:%02lu:%02lu", eta / 3600,
                     (eta / 60) % 60, eta % 60);
        progress_eta_shown = progress_append(info, sizeof info, estimate, detail_width);
    }
#endif
    if (seconds) {
        char speed[24];
        progress_size(speed, rate);
        if (strlen(info) + strlen(speed) + 4 <= (unsigned)detail_width) {
            strcat(info, " ");
            strcat(info, speed);
            strcat(info, "/s");
        }
    }
#endif
    if (done < 0 && strlen(info) + 2 <= (unsigned)detail_width)
        strcat(info, " !");
    progress_paint(info, pc, known, done, seconds, width);
}

static void progress_update(unsigned long bytes, unsigned long total, int known, int done) {
    progress_update_at(bytes, total, known, done, (uint32_t)progress_clock());
}
#ifdef PROGRESS_ETA
static void progress_settling(unsigned long bytes, unsigned long total, int known) {
    /* Remove the last estimate before opaque close/commit waits, without
    declaring success or finishing the row before the operation commits. */
    progress_estimates = 0;
    if (!progress_eta_shown)
        return;
    uint32_t now = (uint32_t)progress_clock();
    progress_last = now - 60;
    progress_update_at(bytes, total, known, 0, now);
}
#endif
/* Unknown totals: use the same moving bar and width bounds for item counts. */
static inline void progress_message(const char *info, int done) {
    unsigned long now = progress_clock();
    if (!progress_enabled || (!done && now - progress_last < 60))
        return;
    progress_last = now;
    int width = progress_columns() - 1;
    if (width < 1)
        width = 1;
    if (width > 130)
        width = 130;
    progress_paint(info, done > 0 ? 100 : 0, done > 0, done, (now - progress_started) / 60, width);
}
