/* Native application/UI owner. The shell and loaded utilities call the public
 * app_* interface in sys6.h; they do not own this window or its event loop.
 * Local helpers below share one terminal history, committed display model and
 * drawing state. See "Where to start in the source" in the root README.
 */
#include "sys6.h"
#include "session.h"
#include "service.h"
#include "remote-settings.h"
#include "peer-rule.h"
#include <Quickdraw.h>
#include <Fonts.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Dialogs.h>
#include <StandardFile.h>
#include <OSUtils.h>
#include <ToolUtils.h>
#include <MacMemory.h>
#include <Processes.h>
#include <Multiverse.h>
#include <Files.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "reflow.h"
#include "display-size.h"
#include "hardware.h"
#include "update/version.h"
#define UPDATE_LAUNCH_TRACE(s) ((void)0)
#include "update/native-launch.h"

#ifdef CLARICE_OFFLINE_INSTALLER
static int installer_main(unsigned long);
static int installer_poll(void);
static void installer_text(const char *, long);
#endif

/* Multiversal's fixed low-memory pointer triggers GCC array-bounds warnings
   after inlining. Read the same documented word explicitly on the 68000. */
static short menu_bar_height(void) {
    short h;
    __asm__ volatile("move.w 0x0baa,%0" : "=d"(h)::"memory");
    return h;
}
#define ROWS 128
#define COLS 132
#define STRIDE 64
#define HEIGHT 336
#define TEXT_TOP 0
#define TEXT_LEFT 4
#define DEFAULT_COLUMNS 70
extern unsigned long sys6_memtop(void);
static WindowPtr win;
static WindowRecord win_record;
/* Logical history is separate from the pixels/model of the last presentation. */
static char (*text)[COLS];
static unsigned history_mask = ROWS - 1;
extern long asm_copy_printable(char *, const char *, long);
extern void asm_clear_terminal_row(char *);
_Static_assert(COLS == 132, "assembly terminal-row clear must match COLS");
static unsigned char *wrapped;
static char last_screen[40][COLS] __attribute__((aligned(2)));
extern long asm_terminal_row_changed(const char *, const char *);

static unsigned char *frame_pixels, *glyph_cache;
static int retained = ROWS;
static GrafPort frame_port, prompt_port;
static unsigned char prompt_pixels[STRIDE * 64] __attribute__((aligned(2)));
/* Matched real listings favour native for everyday commands without a resident
   framebuffer. Cached backends remain available to diagnostic comparisons only. */
static int frame_ready, glyph_ready, render_mode = 0;
static RgnHandle transfer_region, visible_region;
static ControlHandle history_bar;
static void sync_history_bar(int force, long live_first);
static unsigned char bar_pixels[4 * 342];
static Ptr tall_bar_pixels;
static int tall_bar_rows;
static int bar_testing, bar_failures, bar_checks;
static int bar_snapshot(unsigned short *, int);
static int scroll_limit_from(long newest);
static int scroll_limit(void);
static void build_font_cache(void);
static void draw_native(int first_row, int end_row, long *live_first);
static int region_contains(RgnHandle, const Rect *);
extern void asm_copy_rows(unsigned char *, const unsigned char *, long, long, long, long);
static long current_line, oldest_line;
static int last_cr;
static int out_col, columns = 55, visible = 15, scrollback;
static int drag_live = 1;
static int tty_reading, tty_ready, tty_count, tty_offset;
static char tty_buffer[LINE_CAP];
static unsigned tty_mode;
/* These flags describe UI/invocation ownership, not independent OS processes.
 * dirty may be painted incrementally; force_draw requires complete restoration.
 * Cancellation is cooperative and must remain observable by loaded utilities.
 */
static int done, busy, cancelled, interrupted, background, dirty = 1, force_draw = 1;
static int completing, completion_wait;
/* The exit path owns this copy until a single-Finder or updater transfer. */
static char *update_handoff;
static int application_handoff;
static char input[LINE_CAP], killbuf[LINE_CAP], saved_input[LINE_CAP];
static char continued[LINE_CAP];
static int continuing, input_blocked;
static int cursor, history_back, searching, search_back;
static char search[128];
static unsigned long start_tick, last_yield, last_paint;
static unsigned long output_paint_ticks = 3;
#define listing_paint_interval 96
void app_output_batch(int bulk) {
    if (shell_session_remote_io())
        return;
    output_paint_ticks = bulk ? listing_paint_interval : 3;
}

static int select_start = -1, select_end = -1;
static long initial_free;
static SysEnvRec system_info;
static short font_id = 4, font_size = 9, cell_w = 6, line_h = 12, font_ascent = 9;
static int mono = 1, inverse, page_mode, paging, page_action;
static int control_mode = 1; /* Option substitution preserves existing Plus behaviour. */
#include "control-keys.h"
static int native_glyph_valid;
static long page_start;
static char prefs_path[PATH_CAP];
static Rect normal_bounds;
static int filled;
static short layout_width, layout_height;
static void save_preferences(void);
static int font_layout(void);
static int font_native_selection(short *, int, unsigned long *);
static void scroll_action(ControlHandle control, short part);
static RgnHandle scroll_region, saved_clip;
static long drawn_first = -1;
static int drawn_prompt = -1;
/* Upper bound on nonblank presented model rows. Other compositors keep the
   conservative full height; native edits can avoid the known-empty tail. */
static int drawn_rows = 40;
/* Set only when an edit starts from a clean frame. Output cancels this hint;
   every paint consumes it. It never replaces the full damage/viewport guards. */
static int input_only;
static void draw(void);
static void paint_window(const Rect *damage, int defer_bar);
static void selection_clear(void);
static void handle(EventRecord *ev);
static void execute(void);
static void input_fail(const char *reason);
#include "activity.inc"
static int claim_pending_screen(void);
#include "nano-perf.inc"
static int native_glyph_row(const char *, int, int);
static void glyph_planes_end(void);
#include "editor-screen.inc"
/* Prompt is made only from cached shell state, with room left for input. */
static int prompt_prefix(char *out) {
    if (tty_reading) {
        out[0] = 0;
        return 0;
    }
    if (continuing) {
        strcpy(out, "> ");
        return 2;
    }
    static char full[132];
    if (prompt_dirty) {
        shell_prompt(full, sizeof full);
        prompt_dirty = 0;
    }
    int n = strlen(full), limit = columns / 2;
    if (limit < 2)
        limit = 2;
    if (n > limit) {
        memcpy(out, full + n - limit, limit);
        out[0] = '~';
        out[limit] = 0;
        return limit;
    }
    strcpy(out, full);
    return n;
}
/* Cursor is composed into the offscreen row, then copied with its text. */
static void hide_caret(void) {
    dirty = 1;
}
/* The pixel-move rectangle excludes the last row; that row is composed below. */
static int scroll_area_has_caret(void) {
    int limit = visible;
    for (int r = 0; r < limit; r++)
        if (last_screen[r][COLS - 1])
            return 1;
    return 0;
}

static void input_position(int lead, int end, int *row, int *col) {
    int r = lead / columns, c = lead % columns;
    for (int i = 0; i < end; i++) {
        if (input[i] == '\n') {
            r++;
            c = 0;
        } else if (++c == columns) {
            r++;
            c = 0;
        }
    }
    *row = r;
    *col = c;
}
/* The editable line extends the current output row. Its wrapped rows belong
   to the same view coordinates as history, rather than a fixed bottom slot. */
static long input_viewport_first(int lead, int length, int *extent) {
    int r, c;
    input_position(lead, length, &r, &c);
    int rows = r + 1;
    if (extent)
        *extent = rows;
    if (rows > visible + 1) {
        input_position(lead, cursor, &r, &c);
        rows = r + 1;
        if (rows < visible + 1)
            rows = visible + 1;
    }
    long first = current_line + rows - 1 - visible;
    return first < oldest_line ? oldest_line : first;
}

static long viewport_live_first(void) {
    long first = current_line - visible;
    /* At four or more columns the capped prompt fits on an empty row. History
    scrolling and control maintenance need no prompt formatting in this case. */
    if ((!busy || tty_reading || (completing && !completion_wait)) && !searching &&
        (columns < 4 || input[0] || text[current_line & history_mask][0])) {
        char prefix[132];
        int lead = (int)strlen(text[current_line & history_mask]) + prompt_prefix(prefix);
        first = input_viewport_first(lead, (int)strlen(input), 0);
    }
    return first < oldest_line ? oldest_line : first;
}

/* Negative offsets expose empty viewport space, never transcript rows. Keep
   the current output/prompt row visible; native input owners keep their view. */
static int trailing_view_allowed(void) {
    return !busy && !editor_screen && !paging && !tty_reading;
}

static int scroll_minimum_from(long live_first) {
    if (!trailing_view_allowed() || live_first >= current_line)
        return 0;
    return (int)(live_first - current_line);
}

static int scroll_minimum(void) {
    return scroll_minimum_from(viewport_live_first());
}

static void clamp_scroll_from(long live_first) {
    int minimum = scroll_minimum_from(live_first);
    int maximum = scroll_limit_from(live_first);
    if (scrollback < minimum)
        scrollback = minimum;
    if (scrollback > maximum)
        scrollback = maximum;
}

static int compose_input_rows(char screen[40][COLS], long *first, int *prompt, long previous_first,
                              int previous_rows, int previous_prompt, int *begin, int *extent,
                              long *live_first) {
    char prefix[132];
    int base = 0, lead = 0, length = 0, input_rows = 1;
    int linear = 0;
    int editing = (!busy || tty_reading || (completing && !completion_wait)) && !searching;
    /* Layout and overlay share one formatted prompt and input length. Busy
    output has no editable prompt to prepare. Keep the same cursor-led wrap. */
    *first = current_line - visible;
    if (editing) {
        base = (int)strlen(text[current_line & history_mask]);
        lead = prompt_prefix(prefix);
        length = (int)strlen(input);
        /* A normal command wraps at fixed boundaries. Preserve the full
           layout for multiline prompts, partial output and explicit breaks. */
        linear =
            !base && lead < columns && !memchr(prefix, '\n', lead) && !memchr(input, '\n', length);
        if (linear) {
            input_rows = (lead + length) / columns + 1;
            int top = input_rows - 1;
            if (top > visible) {
                top = (lead + cursor) / columns;
                if (top < visible)
                    top = visible;
            }
            *first = current_line + top - visible;
        } else
            *first = input_viewport_first(base + lead, length, &input_rows);
    }
    if (*first < oldest_line)
        *first = oldest_line;
    /* Return the unscrolled viewport from this same layout pass. Scrollbar
    maintenance must not infer it from the clamped, scrolled first row. */
    if (live_first)
        *live_first = *first;
    if (scrollback)
        clamp_scroll_from(*first);
    *first -= scrollback;
    if (*first < oldest_line)
        *first = oldest_line;
    *prompt = (int)(current_line - *first);
    /* Keep both old and new occupied rows: deleting a wrapped suffix must
    erase it. A moved viewport, full paint or explicit more stays unbounded.
    A newline in a shell prompt retains the original full composition. */
    *extent = *prompt + input_rows;
    if (*extent < 0)
        *extent = 0;
    if (*extent > visible + 1)
        *extent = visible + 1;
    if (paging || (editing && !linear && memchr(prefix, '\n', lead)))
        *extent = visible + 1;
    int rows = visible + 1;
    if (previous_rows >= 0 && *first == previous_first) {
        rows = *extent > previous_rows ? *extent : previous_rows;
        if (rows > visible + 1)
            rows = visible + 1;
    }
    *begin = 0;
    /* A clean input-only edit cannot change completed output. Reuse its rows
    only while both viewport and current output row stay in place. */
    if (previous_rows >= 0 && *first == previous_first && *prompt == previous_prompt &&
        previous_prompt > 0 && previous_prompt < rows && !paging)
        *begin = previous_prompt;
    /* Only visible rows are consumed by any compositor. */
    memset(screen + *begin, 0, (rows - *begin) * COLS);
    /* COLS-2 is outside the maximum text width; COLS-1 already holds the
    caret. Keep logical endings beside the characters in the presented model. */
    for (int row = *begin; row < rows; row++) {
        long line = *first + row;
        if (line >= oldest_line && line <= current_line) {
            memcpy(screen[row], text[line & history_mask], columns);
            screen[row][COLS - 2] = line < current_line && !wrapped[line & history_mask];
        }
    }

    if (searching) {
        if (*prompt >= 0 && *prompt <= visible)
            snprintf(screen[*prompt], COLS, "search: %.100s", search);
    } else if (editing) {
        if (linear) {
            int row = *prompt, col = lead;
            if (row >= 0 && row <= visible)
                memcpy(screen[row], prefix, lead);
            for (int i = 0; i < length && row <= visible; row++, col = 0) {
                int n = columns - col;
                if (n > length - i)
                    n = length - i;
                if (row >= 0)
                    memcpy(screen[row] + col, input + i, n);
                i += n;
            }
        } else {
            int total = base + lead + length, r = 0, c = 0;
            for (int i = 0; i < total; i++) {
                unsigned char ch = i < base          ? text[current_line & history_mask][i]
                                   : i < base + lead ? prefix[i - base]
                                                     : input[i - base - lead];
                int row = *prompt + r;
                if (ch == '\n') {
                    if (row >= 0 && row <= visible)
                        screen[row][COLS - 2] = 1;
                    r++;
                    c = 0;
                    continue;
                }
                if (row >= 0 && row <= visible)
                    screen[row][c] = ch;
                if (++c == columns) {
                    r++;
                    c = 0;
                }
            }
        }
        if (!scrollback && !background && FrontWindow() == win) {
            int cr, cc;
            if (linear) {
                cr = (lead + cursor) / columns;
                cc = (lead + cursor) % columns;
            } else
                input_position(base + lead, cursor, &cr, &cc);
            int row = *prompt + cr;
            if (row >= 0 && row <= visible)
                screen[row][COLS - 1] = cc + 1;
        }
    }
    /* Explicit more owns its status row; ordinary output never enters this mode. */
    if (paging) {
        snprintf(screen[visible], COLS, "-- More -- Space: next; Return: line; Q: stop");
        screen[visible][COLS - 2] = 0;
    }
    return rows;
}

static void compose_input(char screen[40][COLS], long *first, int *prompt) {
    int begin, extent;
    compose_input_rows(screen, first, prompt, -1, -1, -1, &begin, &extent, 0);
}

static void pstr(unsigned char *p, const char *s) {
    size_t n = strlen(s);
    if (n > 255)
        n = 255;
    p[0] = (unsigned char)n;
    memcpy(p + 1, s, n);
}

/* Each ring owns its rows and wrap flags in one block. Prepare a replacement
   before reflow and keep the existing history until the change succeeds. */
static const int history_sizes[] = {32, 64, 128, 256, 512};

static Ptr prepare_history(int limit) {
    /* Preserve the original minimum capacity for reflow and scroll tests. */
    if (limit < ROWS)
        limit = ROWS;
    if (text && (unsigned)limit == history_mask + 1)
        return (Ptr)text;
    return NewPtrClear((long)limit * (COLS + 1));
}

static void accept_history(Ptr storage, int limit) {
    unsigned mask = (limit < ROWS ? ROWS : limit) - 1;
    if (current_line - limit + 1 > oldest_line)
        oldest_line = current_line - limit + 1;
    if (storage != (Ptr)text) {
        char (*next)[COLS] = (char (*)[COLS])storage;
        unsigned char *flags = (unsigned char *)(next + mask + 1);
        for (long i = oldest_line; i <= current_line; ++i) {
            memcpy(next[i & mask], text[i & history_mask], COLS);
            flags[i & mask] = wrapped[i & history_mask];
        }
        DisposePtr((Ptr)text);
        text = next;
        wrapped = flags;
        history_mask = mask;
    }
    retained = limit;
}

static void clear_terminal_row(char *row) {
    asm_clear_terminal_row(row);
}

static void newline(void) {
    long trailing_first = scrollback < 0 ? viewport_live_first() - scrollback : 0;
    current_line++;
    if (current_line - retained + 1 > oldest_line)
        oldest_line = current_line - retained + 1;
    out_col = 0;
    clear_terminal_row(text[current_line & history_mask]);
    wrapped[current_line & history_mask] = 0;
    if (scrollback > 0) {
        scrollback++;
        if (scrollback > scroll_limit())
            scrollback = scroll_limit();
    } else if (scrollback < 0) {
        /* A short transcript's live origin may not move on a newline. Anchor
           its existing view rather than assuming that the origin advanced. */
        long live_first = viewport_live_first();
        scrollback = (int)(live_first - trailing_first);
        clamp_scroll_from(live_first);
    }
}

static void soft_newline(void) {
    wrapped[current_line & history_mask] = 1;
    newline();
}

static int serial_input; /* mode 2: remote tty byte/control semantics */

static inline void note_separator(char *row) {
    if (row[TERM_LAYOUT] == TERM_FIXED && busy && !serial_input && !tty_reading && !tty_mode &&
        !editor_screen)
        row[TERM_LAYOUT] = TERM_PROSE;
}

/* Copy printable runs with one bounded operation per terminal row. */
void term_write(const char *s, long n) {
    input_only = 0;
#ifdef CLARICE_OFFLINE_INSTALLER
    installer_text(s, n);
    return;
#endif
    if (shell_session_output(s, n))
        return;
    if (n > 0) {
        activity_hide();
        activity_output_tick = TickCount();
    }
    long i = 0;
    while (i < n) {
        unsigned char c = s[i++];
        if (serial_input == 2 && c == '\r') {
            out_col = 0;
            last_cr = 0;
        } else if (serial_input == 2 && c == 8) {
            last_cr = 0;
            if (out_col)
                out_col--;
        } else if (c == '\n') {
            if (!last_cr)
                newline();
            last_cr = 0;
        } else if (c == '\r') {
            newline();
            last_cr = 1;
        } else if (c == '\t') {
            last_cr = 0;
            int k = 4 - (out_col % 4);
            while (k--) {
                if (out_col >= columns)
                    soft_newline();
                char *row = text[current_line & history_mask];
                note_separator(row);
                row[out_col++] = ' ';
            }
        } else if (c >= 32) {
            last_cr = 0;
            if (out_col >= columns) {
                char *full = text[current_line & history_mask];
                soft_newline();
                char *next = text[current_line & history_mask];
                if (full[TERM_LAYOUT] == TERM_POSITIONED)
                    next[TERM_LAYOUT] = TERM_POSITIONED;
                else if (full[TERM_LAYOUT] == TERM_PROSE)
                    out_col = terminal_carry(full, next, columns, c);
            }
            char *row = text[current_line & history_mask];
            i--;
            long room = columns - out_col;
            if (room > n - i)
                room = n - i;
            long k = asm_copy_printable(row + out_col, s + i, room);
            /* No separator in this span means no new break opportunity.
               A previous span may still contain one, even across writes. */
            if (k < 0)
                k = -k;
            else
                note_separator(row);
            out_col += k;
            i += k;
        } else {
            /* Only an adjacent LF pairs with CR, even across write calls. */
            last_cr = 0;
        }
    }
    dirty = 1;
}

void term_puts(const char *s) {
    term_write(s, (long)asm_length(s));
}
/* Style the transient row only. Neither the history buffer nor file data
   needs terminal escape codes. Clip the badge to the repainted span. */
static long progress_line = -1;
static int progress_left;
static void progress_badge(long line, const Rect *area, int left, int right) {
    if (progress_line < 0 || line != progress_line)
        return;
    int start = progress_left > left ? progress_left : left;
    int end = progress_left + 16 < right ? progress_left + 16 : right;
    if (start < end) {
        Rect span = *area;
        span.left = area->left + (start - left) * cell_w;
        span.right = area->left + (end - left) * cell_w;
        InvertRect(&span);
    }
}

/* One bounded local progress row. No input ownership, allocation or ANSI mode. */
void app_progress(const char *s, int finish) {
    const char *badge = s ? strstr(s, "Progress: [") : NULL;
    if (badge && (strlen(badge) < 16 || badge[15] != ']'))
        badge = NULL;
    if (shell_session_remote_io()) {
        shell_session_output("\r", 1);
        if (badge) {
            shell_session_output(s, badge - s);
            shell_session_output("\033[7m", 4);
            shell_session_output(badge, 16);
            shell_session_output("\033[27m", 5);
            shell_session_output(badge + 16, strlen(badge + 16));
        } else if (s)
            shell_session_output(s, strlen(s));
        shell_session_output("\033[K", 3);
        if (finish)
            shell_session_output("\n", 1);
        return;
    }
    if (editor_screen)
        return;
    int offset = badge ? (int)(badge - s) : 0;
    long line = badge && !finish ? current_line : -1;
    if (progress_line != line || (line >= 0 && offset != progress_left))
        force_draw = 1;
    progress_left = offset;
    progress_line = line;
    input_only = 0;
    out_col = 0;
    last_cr = 0;
    memset(text[current_line & history_mask], 0, COLS);
    wrapped[current_line & history_mask] = 0;
    for (int i = 0; s && s[i] && i < columns - 1; i++) {
        unsigned char c = s[i];
        text[current_line & history_mask][out_col++] = c >= 32 && c < 127 ? c : '?';
    }
    activity_hide();
    activity_output_tick = TickCount();
    if (finish)
        newline();
    dirty = 1;
    /* Fold the completed row into the next normal paint. Leave the
       row dirty, and keep every intermediate update and error immediate. */
    if (busy && finish > 0 && !scrollback)
        return;
    /* A transient progress row should not redraw the scroll control
       twice. The next normal paint or click will synchronise the bar. */
    int ui = shell_session_ui_begin();
    paint_window(0, busy && !scrollback);
    shell_session_ui_end(ui);
}

static long found_row = -1;
void app_clear(void) {
    found_row = -1;
    /* The full redraw below replaces the highlight along with its text. */
    select_start = select_end = -1;
    memset(text, 0, (history_mask + 1) * COLS);
    memset(wrapped, 0, history_mask + 1);
    current_line = oldest_line = 0;
    out_col = scrollback = 0;
    last_cr = 0;
    dirty = force_draw = 1;
}

void app_quit(void) {
    if (shell_session_active() || shell_service_stop()) {
        SysBeep(1);
        return;
    }
    done = 1;
    cancelled = 1;
}

int app_update_handoff(const char *native) {
    if (shell_session_active() || shell_service_stop() || update_handoff || !native ||
        strlen(native) > 255 || !strchr(native, ':') || native[0] == ':')
        return paramErr;
    char *copy = (char *)NewPtr(strlen(native) + 1);
    if (!copy)
        return memFullErr;
    strcpy(copy, native);
    update_handoff = copy;
    app_quit();
    return 0;
}

/* System 6 Launch uses the Finder's AppFile list. The document WD and
   parameters must survive a single-Finder transfer. */
static Handle launch_files;
static short launch_wd;
static int launch_local(const char *native, unsigned long flags) {
    if (!launch_files)
        return native_launch(native, flags);
    /* AppParmHandle is the classic launch list, not an application-owned
       handle that can be resized. Pass a fresh system handle to the target.
       The register constraint keeps GCC from treating low memory as null. */
    Handle volatile *parameters = (Handle volatile *)0xAEC;
    asm volatile("" : "+a"(parameters));
    Handle saved = *parameters;
    /* MultiFinder copies the list at sublaunch. Restore our own on return. */
    *parameters = launch_files;
    int e = native_launch(native, flags);
    *parameters = saved;
    return e;
}

static void release_document(void) {
    if (launch_files) {
        WDPBRec wd = {0};
        wd.ioVRefNum = launch_wd;
        PBCloseWDSync(&wd);
        DisposeHandle(launch_files);
        launch_files = 0;
    }
}

/* MultiFinder sublaunches return. Finder transfers after shell cleanup. */
static int open_local(const char *native) {
    int32_t attributes = 0;
    int has_gestalt = NGetTrapAddress(0xA1AD, 0) != NGetTrapAddress(0xA89F, 1);
    if (has_gestalt && !Gestalt('os  ', &attributes) && (attributes & (1L << 1)))
        return launch_local(native, 0xC0000000UL);
    /* Early System 6 lacks Gestalt. MultiFinder installs _OSDispatch. */
    if (!has_gestalt && NGetTrapAddress(0xA88F, 1) != NGetTrapAddress(0xA89F, 1))
        return launch_local(native, 0xC0000000UL);
    int e = app_update_handoff(native);
    if (!e)
        application_handoff = 1;
    return e;
}

int app_open_application(const char *native, short volume, long parent, unsigned long type,
                         const char *leaf) {
    if (launch_files || update_handoff)
        return fBsyErr;
    if (leaf) {
        struct __attribute__((packed, aligned(2))) {
            short message, count, ref;
            unsigned long type;
            short version;
            unsigned char name[32];
        } file = {0};
        size_t length = strlen(leaf);
        if (!length || length > 31)
            return bdNamErr;
        WDPBRec wd = {0};
        wd.ioVRefNum = volume;
        wd.ioWDDirID = parent;
        wd.ioWDProcID = 'CLDO';
        int e = PBOpenWDSync(&wd);
        if (e)
            return e;
        launch_wd = wd.ioVRefNum;
        file.ref = launch_wd;
        file.type = type;
        file.count = 1;
        file.name[0] = length;
        memcpy(file.name + 1, leaf, length);
        launch_files = NewHandleSysClear(sizeof file);
        if (!launch_files) {
            PBCloseWDSync(&wd);
            return memFullErr;
        }
        memcpy(*launch_files, &file, sizeof file);
    }
    int e = open_local(native);
    if (!update_handoff)
        release_document();
    return e;
}

int app_columns(void) {
    if (!shell_session_remote_io())
        return columns;
    long reported = cli_remote_wire(CLARICE_SESSION_WIRE_COLUMNS, NULL, 0);
    if (reported <= 0)
        return 80;
    return reported > COLS - 2 ? COLS - 2 : (int)reported;
}

void app_metrics(int human) {
    char b[256], free_size[32], launch_size[32];
    (void)human;
    display_size(free_size, (unsigned long)FreeMem());
    display_size(launch_size, (unsigned long)initial_free);
    snprintf(
        b, sizeof b,
        "CPU code %d; System API %04x\nFree app heap: %s; launch: %s\nLaunch-to-ready %lu ticks; commands %lu\nHistory: disk ring 128 entries; 1 KB retrieval\nKB = 1024 bytes\n",
        system_info.processor, (unsigned short)system_info.systemVersion, free_size, launch_size,
        start_tick, shell_commands);
    term_puts(b);
}
/* Native structure/content bounds, including the current WDEF's borders.
   Keep the existing compositor's finite row/bitmap capacity explicit. */
static void geometry_limits(int *width, int *height) {
    SetPort(win);
    Point o = {0, 0};
    LocalToGlobal(&o);
    Rect f = (*((WindowPeek)win)->strucRgn)->rgnBBox;
    int borders = f.right - f.left - win->portRect.right,
        head = f.bottom - f.top - win->portRect.bottom;
    *width = qd.screenBits.bounds.right - qd.screenBits.bounds.left - 4 - borders;
    *height = qd.screenBits.bounds.bottom - qd.screenBits.bounds.top - menu_bar_height() - 4 - head;
    if (*width > 512)
        *width = 512;
    if (*height > HEIGHT)
        *height = HEIGHT;
}

static void fit_window(int width, int height) {
    int maxw, maxh;
    geometry_limits(&maxw, &maxh);
    if (width < 180)
        width = 180;
    if (height < 100)
        height = 100;
    if (width > maxw)
        width = maxw;
    if (height > maxh)
        height = maxh;
    if (width != win->portRect.right || height != win->portRect.bottom)
        SizeWindow(win, width, height, 1);
    Point o = {0, 0};
    SetPort(win);
    LocalToGlobal(&o);
    Rect f = (*((WindowPeek)win)->strucRgn)->rgnBBox;
    int dx = 0, dy = 0;
    Rect screen = qd.screenBits.bounds;
    if (f.right > screen.right - 2)
        dx = screen.right - 2 - f.right;
    if (f.left + dx < screen.left + 2)
        dx = screen.left + 2 - f.left;
    if (f.bottom > screen.bottom - 2)
        dy = screen.bottom - 2 - f.bottom;
    if (f.top + dy < screen.top + menu_bar_height() + 2)
        dy = screen.top + menu_bar_height() + 2 - f.top;
    if (dx || dy)
        MoveWindow(win, o.h + dx, o.v + dy, 1);
}
/* Compute the same screen/minimum clamp before changing native geometry. */
static void grid_dimensions(int cols, int rows, int cw, int lh, int *width, int *height) {
    int maxw, maxh;
    geometry_limits(&maxw, &maxh);
    if (cols > COLS - 2)
        cols = COLS - 2;
    if (rows > 38)
        rows = 38;
    long w = (long)cols * cw + TEXT_LEFT + 16, h = (long)rows * lh + TEXT_TOP;
    if (w < 180)
        w = 180;
    if (h < 100)
        h = 100;
    *width = w > maxw ? maxw : (int)w;
    *height = h > maxh ? maxh : (int)h;
}

static int same_grid(int cols, int rows, int cw, int lh) {
    int w, h;
    grid_dimensions(cols, rows, cw, lh, &w, &h);
    int c = (w - TEXT_LEFT - 16) / cw, r = (h - TEXT_TOP) / lh;
    if (c < 1)
        c = 1;
    if (c > COLS - 2)
        c = COLS - 2;
    if (r < 1)
        r = 1;
    if (r > 38)
        r = 38;
    return c == columns && r == visible + 1;
}

static void grid_window(int cols, int rows, int cw, int lh) {
    int w, h;
    grid_dimensions(cols, rows, cw, lh, &w, &h);
    fit_window(w, h);
}

static int layout(void) {
    activity_hide();
    Rect r = win->portRect;
    int previous_columns = columns, previous_visible = visible, was_scrolled = scrollback != 0;
    long anchor = viewport_live_first() - scrollback;
    if (anchor < oldest_line)
        anchor = oldest_line;
    /* Continuation rows of the editable command are virtual: reflow only owns
    committed history. Anchor these by input byte position, not a history index. */
    int input_anchor = -1;
    if (was_scrolled && anchor > current_line &&
        (!busy || tty_reading || (completing && !completion_wait)) && !searching) {
        char prefix[132];
        int lead = (int)strlen(text[current_line & history_mask]) + prompt_prefix(prefix),
            row = lead / columns, col = lead % columns;
        input_anchor = 0;
        while (input[input_anchor] && row < anchor - current_line) {
            if (input[input_anchor++] == '\n') {
                row++;
                col = 0;
            } else if (++col == columns) {
                row++;
                col = 0;
            }
        }
    }
    columns = (r.right - TEXT_LEFT - 16) / cell_w;
    if (columns > COLS - 2)
        columns = COLS - 2;
    if (columns < 1)
        columns = 1;
    /* Use every complete row, from the content top through the bottom prompt. */
    visible = (r.bottom - TEXT_TOP) / line_h - 1;
    if (visible < 0)
        visible = 0;
    if (visible > 37)
        visible = 37;
    if (previous_columns != columns) {
        long capacity = history_mask + 1;
        Ptr scratch = NewPtr(capacity * (COLS + 1));
        if (scratch) {
            TerminalReflow next = {.lines = (char (*)[COLS])scratch,
                                   .wraps = (unsigned char *)scratch + capacity * COLS,
                                   .mask = history_mask};
            terminal_reflow(&next, text, wrapped, oldest_line, current_line, anchor, columns,
                            retained);
            long count = next.end < capacity ? next.end + 1 : capacity;
            memcpy(text, next.lines, count * COLS);
            memcpy(wrapped, next.wraps, count);
            found_row = -1;
            current_line = next.end;
            oldest_line = next.oldest;
            out_col = next.column;
            anchor = next.anchor;
            DisposePtr(scratch);
            page_start = current_line;
            if (input_anchor >= 0) {
                char prefix[132];
                int row, col;
                input_position((int)strlen(text[current_line & history_mask]) +
                                   prompt_prefix(prefix),
                               input_anchor, &row, &col);
                anchor = current_line + row;
            }
        } else {
            columns = previous_columns;
            visible = previous_visible;
            if (layout_width && layout_height)
                SizeWindow(win, layout_width, layout_height, 1);
            SysBeep(1);
            return 0;
        }
    }
    if (was_scrolled) {
        scrollback = viewport_live_first() - anchor;
    }
    if (previous_columns != columns || previous_visible != visible)
        select_start = select_end = -1;
    force_draw = dirty = 1;
    clamp_scroll_from(viewport_live_first());
    if (history_bar) {
        MoveControl(history_bar, r.right - 15, 0);
        SizeControl(history_bar, 16, r.bottom - 14);
    }
    layout_width = r.right;
    layout_height = r.bottom;
    return 1;
}

static int font_layout(void) {
    short oldid = win->txFont, oldsize = win->txSize, oldw = cell_w, oldh = line_h,
          olda = font_ascent;
    int oldmono = mono;
    short selected = font_id;
    int size = font_native_selection(&selected, font_size, 0);
    if (!size) {
        font_id = oldid;
        font_size = oldsize;
        return 0;
    }
    font_id = selected;
    font_size = size;
    native_glyph_valid = 0;
    FontInfo f;
    int c;
    SetPort(win);
    TextFont(font_id);
    TextSize(font_size);
    TextFace(0);
    GetFontInfo(&f);
    font_ascent = f.ascent;
    line_h = f.ascent + f.descent + f.leading;
    if (line_h < 1)
        line_h = 12;
    cell_w = CharWidth('M');
    mono = 1;
    for (c = 32; c < 127; c++) {
        int w = CharWidth(c);
        if (w != cell_w)
            mono = 0;
    }
    if (!mono)
        cell_w = f.widMax;
    if (cell_w < 1)
        cell_w = 6;
    int accepted = layout();
    if (!accepted) {
        font_id = oldid;
        font_size = oldsize;
        cell_w = oldw;
        line_h = oldh;
        font_ascent = olda;
        mono = oldmono;
        TextFont(oldid);
        TextSize(oldsize);
    }
    build_font_cache();
    return accepted;
}

static void sync_window_geometry(void) {
    if (win->portRect.right == layout_width && win->portRect.bottom == layout_height)
        return;
    if (editor_screen) {
        SizeWindow(win, layout_width, layout_height, 1);
        return;
    }
    fit_window(win->portRect.right, win->portRect.bottom);
    if (!layout())
        return;
    filled = 0;
    InvalRect(&win->portRect);
    save_preferences();
}
#include "direct-gate.h"
/* Equal spans often cover most of a directory row. Compare only whole
   even-aligned groups. Finish at the exact byte for the changed cells. */
static int row_span(const char *old, const char *now, int *begin) {
    int l = 0, r = columns;
    while (l + 4 <= r && *(const DirectGateWord *)(old + l) == *(const DirectGateWord *)(now + l))
        l += 4;
    while (l < r && old[l] == now[l])
        l++;
    *begin = l;
    if ((r & 1) && r > l) {
        if (old[r - 1] != now[r - 1])
            return r;
        r--;
    }
    while (r - l >= 4 &&
           *(const DirectGateWord *)(old + r - 4) == *(const DirectGateWord *)(now + r - 4))
        r -= 4;
    while (r > l && old[r - 1] == now[r - 1])
        r--;
    return r;
}
/* Repeated metadata rows can be cheaper to patch in place than to scroll and
   repaint exposed lines. Estimate changed spans, including per-row overhead. */
static int prefer_pixel_scroll(char screen[40][COLS], int shift) {
    /* Native per-row Toolbox work costs more than the cached glyph loop.
    Measured 4-row listing scroll: 57 vs 82 ticks over six frames. Keep the
    cheaper patch path for larger, nearly-identical metadata views. */
    int row, x, z, cost = 0, row_cost = render_mode ? 8 : 24;
    int budget = (shift < 0 ? -shift : shift) * (columns + row_cost) + 32;
    if (shift == 1 || shift == -1)
        return 1;
    for (row = 0; row < visible; row++) {
        z = row_span(last_screen[row], screen[row], &x);
        if (z > x)
            cost += z - x + row_cost;
        if (cost > budget)
            return 1;
    }
    return 0;
}

static void erase_margins(void) {
    Rect content = win->portRect;
    if (history_bar)
        content.right = (*history_bar)->contrlRect.left;
    Rect margin = content;
    int bottom = TEXT_TOP + (visible + 1) * line_h;
    margin.bottom = TEXT_TOP;
    EraseRect(&margin);
    margin = content;
    margin.top = TEXT_TOP;
    margin.right = TEXT_LEFT;
    EraseRect(&margin);
    margin = content;
    margin.top = TEXT_TOP;
    margin.left = TEXT_LEFT + columns * cell_w;
    EraseRect(&margin);
    margin = content;
    margin.top = bottom;
    EraseRect(&margin);
}
/* The grow box changes with the active window. Redraw only its corner and
   retain any tighter caller clip, including nonrectangular update regions. */
static void draw_grow_icon(void) {
    if (!saved_clip)
        return;
    SetPort(win);
    Rect grow = win->portRect;
    grow.left = grow.right - 15;
    grow.top = grow.bottom - 15;
    long fg = win->fgColor, bg = win->bkColor;
    GetClip(saved_clip);
    ClipRect(&grow);
    SectRgn(win->clipRgn, saved_clip, win->clipRgn);
    ForeColor(blackColor);
    BackColor(whiteColor);
    DrawGrowIcon(win);
    SetClip(saved_clip);
    ForeColor(fg);
    BackColor(bg);
}
/* The same reference-tested 68000 row copier used by the optional cache.
   Keep the clipped QuickDraw fallback for covered/misaligned windows. */
#include "native-align.inc"
#define ALIGN_LEGACY 0
static void present_native_row(const Rect *original, const Rect *dest) {
    Rect adjusted = *original;
    const Rect *source = &adjusted;
    int stride = win->portBits.rowBytes & 0x3fff, px = dest->left - win->portBits.bounds.left,
        py = dest->top - win->portBits.bounds.top, width = dest->right - dest->left,
        height = dest->bottom - dest->top;
    /* Short changed spans already copy cheaply; shifting them regressed the
    matched directory workload. Reserve alignment for substantial row spans. */
    if (!ALIGN_LEGACY && width >= 128 && !(win->portBits.rowBytes & 0xc000) && stride == 64 &&
        width == source->right - source->left && height == source->bottom - source->top) {
        align_native_row(&adjusted, px & 15);
    }
    if (FrontWindow() == win && !(win->portBits.rowBytes & 0xc000) && stride == 64 && !(px & 15) &&
        !(source->left & 15) && !(width & 7) && px >= 0 && py >= 0 && px + width <= 512 &&
        py + height <= 342 && region_contains(win->visRgn, dest) &&
        region_contains(win->clipRgn, dest)) {
        unsigned char *to = (unsigned char *)win->portBits.baseAddr + py * stride + px / 8;
        HideCursor();
        asm_copy_rows(to, prompt_pixels + source->top * STRIDE + source->left / 8, width / 8,
                      height, stride, STRIDE);
        ShowCursor();
    } else
        CopyBits(&prompt_port.portBits, &win->portBits, source, dest, srcCopy, 0);
}

static unsigned long direct_copies, qd_copies, profile[4];
#define DRAW_LEGACY 0
#define FRAME_LEGACY 0
#define DRAW_STAMP(name) ((void)0)
#define DRAW_ADD(index, name) ((void)0)
/* Reuse the already displayed pixels when the entire moved area is visible.
   CopyBits handles overlapping vertical copies without blanking exposed rows. */
static int scroll_window_rows(int shift) {
    Rect area, source, dest;
    SetRect(&area, TEXT_LEFT, TEXT_TOP, TEXT_LEFT + columns * cell_w, TEXT_TOP + visible * line_h);
    if (!region_contains(win->visRgn, &area) || !region_contains(win->clipRgn, &area))
        return 0;
    source = dest = area;
    if (shift > 0) {
        source.top += shift * line_h;
        dest.bottom -= shift * line_h;
    } else {
        source.bottom += shift * line_h;
        dest.top -= shift * line_h;
    }
    SetPort(win);
    ForeColor(blackColor);
    BackColor(whiteColor);
    DRAW_STAMP(move_start);
    CopyBits(&win->portBits, &win->portBits, &source, &dest, srcCopy, 0);
    return 1;
}
#include "glyph-planes.inc"
static int planes_enabled = 1;
#include "native-glyphs.inc"
static unsigned long scroll_exposed_ticks, scroll_exposed_worst;
/* Reuse pixels on a one-row edit wrap or unwrap. Both carets stay
   in the excluded bottom row; copied rows retain their pixel/model pairing.
   The normal diff then paints exposed input and any newly completed character.
   Selection, caret-in-source and visibility guards still apply at the caller. */
static int input_wrap_scroll(char screen[40][COLS], long first, int prompt) {
    int rows = drawn_prompt - prompt;
    return !scrollback && (rows == 1 || rows == -1) && first - drawn_first == rows &&
           last_screen[visible][COLS - 1] && screen[visible][COLS - 1];
}

static int direct_stage_supported(void);

/* Directory and log pages often change in just a few columns. Reuse the
   composed model's stack space for a narrow bitmap, then publish once. */
static int draw_changed_columns(char screen[40][COLS]) {
    if (!native_glyph_valid || !mono || font_id != 4 || font_size != 9 || cell_w != 6 ||
        line_h != 11 || font_ascent != 9 || !direct_stage_supported())
        return 0;
    int left = columns, right = 0, changed = 0;
    for (int row = 0; row <= visible; row++) {
        if (last_screen[row][COLS - 1] || screen[row][COLS - 1])
            return 0;
        int lo;
        int hi = row_span(last_screen[row], screen[row], &lo);
        if (hi <= lo)
            continue;
        if (lo < left)
            left = lo;
        if (hi > right)
            right = hi;
        if (right - left > 16)
            return 0;
        changed++;
    }
    if (changed < 8)
        return 0;
    int n = right - left, height = (visible + 1) * 11;
    int stride = ((n + 3) / 4 * 3 + 1) & ~1;
    if (height > 342 || height * stride > 40 * COLS)
        return 0;
    for (int row = 0; row <= visible; row++)
        for (int x = left; x < right; x++) {
            unsigned char ch = screen[row][x];
            if (ch && (ch < 32 || ch > 126))
                return 0;
        }

    /* No allocation or further rejection. The model is now committed.
       Four six-pixel native cells occupy three consecutive bytes. */
    memcpy(last_screen, screen, (visible + 1) * COLS);
    unsigned char *base = (unsigned char *)screen;
    for (int row = 0; row <= visible; row++) {
        unsigned char *out = base + row * stride * 11;
        for (int x = left; x < right; x += 4, out += 3) {
            const unsigned char *g[4];
            for (int k = 0; k < 4; k++) {
                int ch = x + k < right ? last_screen[row][x + k] : 0;
                g[k] = prompt_pixels + STRIDE * 11 + (ch ? ch - 32 : 0) * 32;
            }
            unsigned char *d = out;
            for (int y = 0; y < 11; y++, d += stride) {
                d[0] = g[0][y] | (g[1][y] >> 6);
                d[1] = (g[1][y] << 2) | (g[2][y] >> 4);
                d[2] = (g[2][y] << 4) | (g[3][y] >> 2);
            }
        }
    }
    BitMap bitmap;
    bitmap.baseAddr = (Ptr)base;
    bitmap.rowBytes = stride;
    SetRect(&bitmap.bounds, 0, 0, n * 6, height);
    Rect dest = bitmap.bounds;
    OffsetRect(&dest, TEXT_LEFT + left * 6, TEXT_TOP);
    CopyBits(&bitmap, &win->portBits, &bitmap.bounds, &dest, srcCopy, 0);
    return 1;
}
static int prepared_scroll_draw(const char (*view)[COLS], long first);
static void draw_native(int first_row, int end_row, long *live_first) {
    unsigned long exposed_start = 0;
    int row, x, extent;
    char screen[40][COLS] __attribute__((aligned(2)));
    long first = current_line - visible + 1 - scrollback;
    int prompt_row = visible;
    if (first < 0) {
        first = 0;
        prompt_row = (int)current_line;
    }
    int selection_a = select_start < select_end ? select_start : select_end,
        selection_b = select_start > select_end ? select_start : select_end;
    if (!win)
        return;
    SetPort(win);
    ForeColor(inverse ? whiteColor : blackColor);
    BackColor(inverse ? blackColor : whiteColor);
    DRAW_STAMP(native_stage);
    int begin,
        rows = compose_input_rows(screen, &first, &prompt_row, drawn_first,
                                  force_draw || select_start >= 0 ? -1 : drawn_rows,
                                  input_only ? drawn_prompt : -1, &begin, &extent, live_first);
    if (first_row < begin)
        first_row = begin;
    if (end_row > rows)
        end_row = rows;
    DRAW_ADD(0, native_stage);
    /* A step below the prompt needs its composed input and blank rows.
       The regular diff below still owns the caret when crossing live view. */
    if (first != drawn_first && (scrollback < 0 || (!scrollback && drawn_prompt < visible)) &&
        !searching && trailing_view_allowed() && labs(first - drawn_first) == 1) {
        if (prepared_scroll_draw(screen, first) && scrollback < 0 && !scroll_area_has_caret())
            return;
    }
    if (!force_draw && select_start < 0 && scrollback > 0 && prompt_row > visible &&
        first_row == 0 && end_row == visible + 1 && labs(first - drawn_first) >= 4 &&
        draw_changed_columns(screen)) {
        drawn_first = first;
        drawn_prompt = prompt_row;
        drawn_rows = visible + 1;
        dirty = 0;
        last_paint = TickCount();
        return;
    }
    /* Copy overlapping pixels without ScrollRect's exposed-area erase. Rows are
    composed offscreen below, so a scroll never blanks text before replacing it.
    Obscured/partially clipped views redraw from the bounded text model. */
    if (!force_draw && first != drawn_first && select_start < 0 && !scroll_area_has_caret() &&
        ((prompt_row >= visible && drawn_prompt >= visible) ||
         input_wrap_scroll(screen, first, prompt_row)) &&
        labs(first - drawn_first) < visible &&
        prefer_pixel_scroll(screen, (int)(first - drawn_first))) {
        int shift = (int)(first - drawn_first);
        if (scroll_window_rows(shift)) {
            exposed_start = TickCount();
            ForeColor(inverse ? whiteColor : blackColor);
            BackColor(inverse ? blackColor : whiteColor);
            /* System 6 BlockMove handles overlap and uses word/long transfers at
      either even alignment; libc memmove falls back to bytes at 2 mod 4. */
            DRAW_STAMP(model_start);
            if (shift > 0) {
                if (FRAME_LEGACY)
                    memmove(last_screen, last_screen + shift, (visible - shift) * COLS);
                else
                    BlockMove(last_screen + shift, last_screen, (visible - shift) * COLS);
                memset(last_screen + visible - shift, 255, shift * COLS);
            } else {
                shift = -shift;
                if (FRAME_LEGACY)
                    memmove(last_screen + shift, last_screen, (visible - shift) * COLS);
                else
                    BlockMove(last_screen, last_screen + shift, (visible - shift) * COLS);
                memset(last_screen, 255, shift * COLS);
            }
        }
    }
    DRAW_ADD(1, native_stage);
    if (force_draw)
        erase_margins();
    /* Unoccupied rows have no text, selection or caret. Erase once in the
       clipped window and clear the same span of the presented model. */
    if (force_draw && select_start < 0 && extent < end_row) {
        int start = extent > first_row ? extent : first_row;
        if (start < end_row) {
            Rect blank;
            SetRect(&blank, TEXT_LEFT, TEXT_TOP + start * line_h, TEXT_LEFT + columns * cell_w,
                    TEXT_TOP + end_row * line_h);
            EraseRect(&blank);
            memset(last_screen + start, 0, (end_row - start) * COLS);
            end_row = start;
        }
    }
    /* Configure the reusable row port once per paint, not once per row. */
    if (line_h <= 64) {
        SetPort(&prompt_port);
        TextFont(font_id);
        TextSize(font_size);
        TextFace(0);
        TextMode(srcCopy);
        ForeColor(inverse ? whiteColor : blackColor);
        BackColor(inverse ? blackColor : whiteColor);
        SetPort(win);
    }
    for (row = first_row; row < end_row; row++) {
        last_screen[row][COLS - 2] = screen[row][COLS - 2];
        DRAW_STAMP(plan_start);
        int selected = selection_a >= 0 && selection_b > selection_a && row < visible + 1;
        if (force_draw ||
            (FRAME_LEGACY ? memcmp(last_screen[row], screen[row], COLS)
                          : asm_terminal_row_changed(last_screen[row], screen[row])) ||
            selected) {
            Rect area, destination;
            char rendered[COLS];
            int left = 0, right = columns, buffered = line_h <= 64;
            if (!force_draw && !selected) {
                right = row_span(last_screen[row], screen[row], &left);
                /* Include both composed cursor cells without repainting the whole prompt. */
                int old = (unsigned char)last_screen[row][COLS - 1] - 1,
                    now = (unsigned char)screen[row][COLS - 1] - 1;
                /* A clean cursor move changes only the two inversion cells.
                   Use the window's own clip, including at wrapped row seams. */
                if (input_only && left == right && select_start < 0 && old != now &&
                    old < columns && now < columns) {
                    Rect cell;
                    int top = TEXT_TOP + row * line_h;
                    int pos[2] = {old, now};
                    for (int j = 0; j < 2; j++) {
                        if (pos[j] < 0)
                            continue;
                        int px = TEXT_LEFT + pos[j] * cell_w;
                        SetRect(&cell, px, top, px + cell_w, top + line_h);
                        InvertRect(&cell);
                    }
                    last_screen[row][COLS - 1] = screen[row][COLS - 1];
                    continue;
                }
                if (old >= 0 && old < columns) {
                    if (old < left)
                        left = old;
                    if (old >= right)
                        right = old + 1;
                }
                if (now >= 0 && now < columns) {
                    if (now < left)
                        left = now;
                    if (now >= right)
                        right = now + 1;
                }
            }
            if (buffered && !((TEXT_LEFT - win->portBits.bounds.left) & 15)) {
                int group = 1;
                while ((group * cell_w) & 15)
                    group++;
                left = left / group * group;
                right = (right + group - 1) / group * group;
                if (right > columns)
                    right = columns;
            }

            DRAW_STAMP(prepare_start);
            SetRect(&area, TEXT_LEFT + left * cell_w, TEXT_TOP + row * line_h,
                    TEXT_LEFT + right * cell_w, TEXT_TOP + (row + 1) * line_h);
            destination = area;
            if (buffered) {
                OffsetRect(&area, -TEXT_LEFT, -area.top);
                SetPort(&prompt_port);
            }
            for (x = left; x < right; x++)
                rendered[x] = screen[row][x] ? screen[row][x] : ' ';

            DRAW_STAMP(text_start);
            int glyph_phase = 0;
            if (!DIRECT_LEGACY && !ALIGN_LEGACY && buffered && (right - left) * cell_w >= 128 &&
                !(win->portBits.rowBytes & 0xc000) && (win->portBits.rowBytes & 0x3fff) == 64) {
                glyph_phase = (destination.left - win->portBits.bounds.left) & 15;
                if (glyph_phase + (right - left) * cell_w > 512)
                    glyph_phase = 0;
            }
            history_raster_line = first + row;
            /* A forced row is complete even when its previous cursor bit is
               stale. Never acquire optional planes just to repair an exposure. */
            if (force_draw && (!glyph_planes_handle || !*glyph_planes_handle))
                glyph_phase = 0;
            int warm_input = input_only && native_glyph_valid && row >= prompt_row && !selected &&
                             !force_draw && !scrollback;
            if (buffered &&
                (warm_input ||
                 (row < prompt_row && !screen[row][COLS - 1] &&
                  (force_draw ||
                   (!selected && (!last_screen[row][COLS - 1] ||
                                  (unsigned char)last_screen[row][COLS - 1] == 255))))) &&
                native_glyph_row(rendered + left, right - left, glyph_phase)) {
                OffsetRect(&area, glyph_phase - area.left, 0);
            } else {
                EraseRect(&area);
                if (mono) {
                    int len = right;
                    while (len > left && rendered[len - 1] == ' ')
                        len--;
                    MoveTo(area.left, area.top + font_ascent);
                    if (len > left)
                        DrawText(rendered, left, len - left);
                } else
                    for (x = left; x < right; x++) {
                        MoveTo((buffered ? 0 : TEXT_LEFT) + x * cell_w, area.top + font_ascent);
                        DrawChar(rendered[x]);
                    }
            }

            progress_badge(first + row, &area, left, right);
            /* A linear selection intersects a text row in at most one span.
               Selected rows are painted at full width, before the caret. */
            if (selected) {
                int lo = selection_a - row * columns, hi = selection_b - row * columns;
                if (lo < 0)
                    lo = 0;
                if (hi > columns)
                    hi = columns;
                if (lo < hi) {
                    Rect span;
                    SetRect(&span, area.left + lo * cell_w, area.top, area.left + hi * cell_w,
                            area.bottom);
                    InvertRect(&span);
                }
            }
            if (screen[row][COLS - 1]) {
                int cx = (unsigned char)screen[row][COLS - 1] - 1;
                Rect caret;
                int caret_x = buffered ? area.left + (cx - left) * cell_w : TEXT_LEFT + cx * cell_w;
                SetRect(&caret, caret_x, area.top, caret_x + cell_w, area.bottom);
                InvertRect(&caret);
            }
            if (buffered) {
                SetPort(win);
                ForeColor(blackColor);
                BackColor(whiteColor);
                DRAW_STAMP(copy_start);
                present_native_row(&area, &destination);
                DRAW_ADD(3, copy_start);
                ForeColor(inverse ? whiteColor : blackColor);
                BackColor(inverse ? blackColor : whiteColor);
            }
            memcpy(last_screen[row], screen[row], COLS);
        }
    }
    DRAW_ADD(2, native_stage);
    if (exposed_start) {
        unsigned long dt = TickCount() - exposed_start;
        scroll_exposed_ticks += dt;
        if (dt > scroll_exposed_worst)
            scroll_exposed_worst = dt;
    }
    if (force_draw)
        draw_grow_icon();
    history_cache_end();
    glyph_planes_end();
    drawn_first = first;
    drawn_prompt = prompt_row;
    drawn_rows = select_start >= 0 ? visible + 1 : extent;
    dirty = force_draw = 0;
    last_paint = TickCount();
}
/* Cached system-font cells; all addresses remain inside the bounded bitmap. */
extern void asm_cells(unsigned char *, const unsigned char *, const unsigned char *, long, long,
                      long);
extern void asm_copy_rows(unsigned char *, const unsigned char *, long, long, long, long);
static void cells_c(unsigned char *dst, const unsigned char *s, const unsigned char *glyph, long n,
                    long h, long w) {
    long c, y;
    for (c = 0; c < n; c++) {
        unsigned int bit = c * w, shift = bit & 7;
        unsigned char *d = dst + (bit >> 3);
        const unsigned char *g = glyph + ((unsigned long)s[c] << 5);
        for (y = 0; y < h; y++) {
            d[y * STRIDE] |= g[y] >> shift;
            if (shift)
                d[y * STRIDE + 1] |= g[y] << (8 - shift);
        }
    }
}

static int scroll_limit_from(long newest) {
    long oldest = oldest_line;
    if (newest < 0)
        newest = 0;
    if (oldest < 0)
        oldest = 0;
    return newest > oldest ? (int)(newest - oldest) : 0;
}

static int scroll_limit(void) {
    return scroll_limit_from(viewport_live_first());
}
/* Test-only readback: verify that composing text/control updates never
   changes the live bar before the single completed-control copy. */
static int bar_snapshot(unsigned short *saved, int compare) {
    Rect r = (*history_bar)->contrlRect;
    BitMap *b = &win->portBits;
    int stride = b->rowBytes & 0x3fff, fail = 0;
    if (r.right > b->bounds.right)
        r.right = b->bounds.right;
    if (r.bottom > b->bounds.bottom)
        r.bottom = b->bounds.bottom;
    int px = r.left - b->bounds.left, shift = px & 7, width = r.right - r.left;
    for (int y = r.top; y < r.bottom && y - r.top < 342; y++) {
        unsigned char *p = (unsigned char *)b->baseAddr + (y - b->bounds.top) * stride + (px >> 3);
        unsigned long bits = ((unsigned long)p[0] << 16) | ((unsigned long)p[1] << 8);
        if (shift)
            bits |= p[2];
        unsigned short value = (bits >> (8 - shift)) & (0xffffUL << (16 - width));
        int i = y - r.top;
        if (compare) {
            if (saved[i] != value)
                fail++;
        } else
            saved[i] = value;
    }
    return fail;
}
/* Control Manager setters erase before redrawing. Compose the complete
   16-pixel control offscreen, then copy it once; never hide the live control. */
static void sync_history_bar(int force, long live_first) {
    if (!history_bar || !transfer_region)
        return;
    if (live_first < 0)
        live_first = viewport_live_first();
    clamp_scroll_from(live_first);
    int maximum = scroll_limit_from(live_first);
    int limit = maximum - scroll_minimum_from(live_first);
    int value = maximum - scrollback;
    if (!force && GetControlMaximum(history_bar) == limit && GetControlValue(history_bar) == value)
        return;
    SetPort(win);
    ForeColor(blackColor);
    BackColor(whiteColor);
    Rect r = (*history_bar)->contrlRect;
    int height = r.bottom - r.top;
    Ptr pixels = (Ptr)bar_pixels;
    long bytes = sizeof bar_pixels;
    if (height > 342) {
        if (height != tall_bar_rows) {
            if (tall_bar_pixels)
                DisposePtr(tall_bar_pixels);
            tall_bar_pixels = 0;
            tall_bar_rows = 0;
            if (height > 0 && height <= qd.screenBits.bounds.bottom - qd.screenBits.bounds.top) {
                tall_bar_pixels = NewPtr((long)height * 4);
                if (tall_bar_pixels) {
                    tall_bar_rows = height;
                    force = 1;
                }
            }
        }
        if (!tall_bar_pixels) {
            SetControlMaximum(history_bar, limit);
            SetControlValue(history_bar, value);
            Draw1Control(history_bar);
            return;
        }
        pixels = tall_bar_pixels;
        bytes = (long)height * 4;
    } else if (tall_bar_pixels) {
        DisposePtr(tall_bar_pixels);
        tall_bar_pixels = 0;
        tall_bar_rows = 0;
        force = 1;
    }
    BitMap screen = win->portBits, buffer;
    buffer.baseAddr = pixels;
    buffer.rowBytes = 4;
    buffer.bounds = r;
    buffer.bounds.left &= ~15;
    buffer.bounds.right = buffer.bounds.left + 32;
    if (r.right - r.left != 16 || height <= 0)
        return;
    /* The staging image must be complete even during a clipped window update.
    Restore the window regions before copying to the real display. */
    RgnHandle clip = win->clipRgn, vis = win->visRgn;
    RectRgn(transfer_region, &r);
    unsigned short before[342];
    if (bar_testing)
        bar_snapshot(before, 0);
    if (force || DRAW_LEGACY)
        memset(pixels, 0, bytes);
    SetPortBits(&buffer);
    win->clipRgn = win->visRgn = transfer_region;
    if (GetControlMaximum(history_bar) != limit)
        SetControlMaximum(history_bar, limit);
    if (GetControlValue(history_bar) != value)
        SetControlValue(history_bar, value);
    /* SetControlValue/Maximum redraw changed parts. Preserve the staged pixels
    between updates instead of clearing and redrawing the control twice. */
    if (force || DRAW_LEGACY)
        Draw1Control(history_bar);
    if (bar_testing) {
        unsigned short candidate[342];
        bar_snapshot(candidate, 0);
        Draw1Control(history_bar);
        if (bar_snapshot(candidate, 1))
            bar_failures++;
    }
    win->clipRgn = clip;
    win->visRgn = vis;
    SetPortBits(&screen);
    if (bar_testing) {
        bar_checks++;
        if (bar_snapshot(before, 1))
            bar_failures++;
    }
    CopyBits(&buffer, &screen, &r, &r, srcCopy, 0);
}

static void scroll_action(ControlHandle control, short part) {
    selection_clear();
    (void)control;
    int delta = part == inUpButton     ? 1
                : part == inDownButton ? -1
                : part == inPageUp     ? visible - 1
                : part == inPageDown   ? 1 - visible
                                       : 0;
    scrollback += delta;
    clamp_scroll_from(viewport_live_first());
    select_start = select_end = -1;
    dirty = 1;
    draw();
}
/* Leave tracking on any queued key. Normal event dispatch then preserves
   shortcuts, control-key substitution and input ownership, without opening
   menus or changing geometry inside a tracking loop. Never consume the key. */
static int tracking_key_pending(void) {
    EventRecord ev;
    return EventAvail(keyDownMask | autoKeyMask, &ev);
}
/* Both modes keep queued keys owned by the normal event loop. Release mode
   previews only the staged control; the transcript redraw waits for exit. */
static void drag_history(Point start) {
    Rect bar = (*history_bar)->contrlRect;
    long live_first = viewport_live_first();
    int maximum = scroll_limit_from(live_first);
    int limit = maximum - scroll_minimum_from(live_first);
    int initial = GetControlValue(history_bar), travel = bar.bottom - bar.top - 48;
    Point p = start;
    int value = initial, preview_pending = 0;
    unsigned long painted = TickCount();
    if (travel < 1 || limit < 1)
        return;
    selection_clear();
    do {
        if (tracking_key_pending())
            break;
        GetMouse(&p);
        long next = initial + (long)(p.v - start.v) * limit / travel;
        if (next < 0)
            next = 0;
        if (next > limit)
            next = limit;
        if (next != value) {
            value = (int)next;
            scrollback = maximum - value;
            dirty = 1;
            preview_pending = 1;
        }
        if ((drag_live ? dirty : preview_pending) && TickCount() - painted >= 2) {
            if (drag_live)
                draw();
            else
                sync_history_bar(0, live_first);
            preview_pending = 0;
            painted = TickCount();
        }
        SystemTask();
    } while (StillDown());
    if (dirty)
        draw();
}

static void build_font_cache(void) {
    glyph_ready = 0;
    if (!render_mode) {
        if (frame_pixels)
            DisposePtr((Ptr)frame_pixels);
        frame_pixels = 0;
        glyph_cache = 0;
        frame_port.portBits.baseAddr = 0;
        return;
    }
    if (!frame_pixels) {
        frame_pixels = (unsigned char *)NewPtr(STRIDE * HEIGHT + 256 * 32);
        if (!frame_pixels) {
            render_mode = 0;
            return;
        }
        glyph_cache = frame_pixels + STRIDE * HEIGHT;
        frame_port.portBits.baseAddr = (Ptr)frame_pixels;
    }
    if (cell_w > 8 || line_h > 32)
        return;
    GrafPort port;
    unsigned char bits[64];
    int c, y;
    OpenPort(&port);
    port.portBits.baseAddr = (Ptr)bits;
    port.portBits.rowBytes = 2;
    SetRect(&port.portBits.bounds, 0, 0, 16, 32);
    SetRect(&port.portRect, 0, 0, cell_w, line_h);
    ClipRect(&port.portRect);
    TextFont(font_id);
    TextSize(font_size);
    TextFace(0);
    TextMode(srcCopy);
    ForeColor(blackColor);
    BackColor(whiteColor);
    memset(glyph_cache, 0, 256 * 32);
    for (c = 32; c < 256; c++) {
        memset(bits, 0, sizeof bits);
        MoveTo(0, font_ascent);
        DrawChar(c);
        for (y = 0; y < line_h; y++)
            glyph_cache[c * 32 + y] = bits[y * 2] & (255 << (8 - cell_w));
    }
    ClosePort(&port);
    SetPort(win);
    glyph_ready = 1;
}

static int region_contains(RgnHandle region, const Rect *r) {
    if (!region)
        return 0;
    Rect b = (*region)->rgnBBox;
    if (b.left > r->left || b.top > r->top || b.right < r->right || b.bottom < r->bottom)
        return 0;
    if ((*region)->rgnSize == 10)
        return 1;
    if (!transfer_region || !visible_region)
        return 0;
    RectRgn(transfer_region, r);
    SectRgn(transfer_region, region, visible_region);
    return EqualRgn(transfer_region, visible_region);
}

static void present_rows(int top, int bottom, int left, int right) {
    Rect src, dst;
    int width = (right - left) * cell_w;
    SetRect(&src, left * cell_w, top * line_h, right * cell_w, bottom * line_h);
    dst = src;
    OffsetRect(&dst, TEXT_LEFT, TEXT_TOP);
    SetPort(win);
    int stride = win->portBits.rowBytes & 0x3fff, px = dst.left - win->portBits.bounds.left,
        py = dst.top - win->portBits.bounds.top;

    unsigned char *to = (unsigned char *)win->portBits.baseAddr + py * stride + px / 8;
    if (FrontWindow() == win && !(win->portBits.rowBytes & 0xc000) && stride == 64 && !(px & 15) &&
        !((left * cell_w) & 15) && !(width & 7) && px >= 0 && py >= 0 && px + width <= 512 &&
        py + dst.bottom - dst.top <= 342 && region_contains(win->visRgn, &dst) &&
        region_contains(win->clipRgn, &dst)) {
        HideCursor();
        if (render_mode == 2)
            asm_copy_rows(to, frame_pixels + src.top * STRIDE + src.left / 8, width / 8,
                          src.bottom - src.top, stride, STRIDE);
        else {
            int y;
            for (y = 0; y < src.bottom - src.top; y++)
                memcpy(to + y * stride, frame_pixels + (src.top + y) * STRIDE + src.left / 8,
                       width / 8);
        }
        ShowCursor();
        direct_copies++;
    } else {
        CopyBits(&frame_port.portBits, &win->portBits, &src, &dst, srcCopy, 0);
        qd_copies++;
    }
}
/* Move displayed history and cached pixels using the shared logical viewport. */
static void draw_cached(void) {
    unsigned long stamp = TickCount();
    char screen[40][COLS] __attribute__((aligned(2)));
    int row, x, lo = 40, hi = 0, xmin = columns, xmax = 0, prompt = visible;
    long first = current_line - visible + 1 - scrollback;
    if (first < 0) {
        first = 0;
        prompt = (int)current_line;
    }
    compose_input(screen, &first, &prompt);
    profile[0] += TickCount() - stamp;
    stamp = TickCount();
    if (!force_draw && select_start < 0 && !scroll_area_has_caret() &&
        !((render_mode == 1 || DRAW_LEGACY) && last_screen[visible][COLS - 1]) &&
        prompt >= visible && drawn_prompt >= visible && first != drawn_first &&
        prefer_pixel_scroll(screen, (int)(first - drawn_first))) {
        long d = first - drawn_first;
        int moved = !DRAW_LEGACY && d && labs(d) < visible ? scroll_window_rows((int)d) : 0;
        if (d > 0 && d < visible) {
            if (render_mode == 2) {
                asm_copy_rows(frame_pixels, frame_pixels + d * line_h * STRIDE, STRIDE,
                              (visible - d) * line_h, STRIDE, STRIDE);
                asm_copy_rows((unsigned char *)last_screen, (unsigned char *)(last_screen + d),
                              COLS, visible - d, COLS, COLS);
            } else {
                memmove(frame_pixels, frame_pixels + d * line_h * STRIDE,
                        (visible - d) * line_h * STRIDE);
                memmove(last_screen, last_screen + d, (visible - d) * COLS);
            }
            memset(last_screen + visible - d, 255, d * COLS);
            if (!moved) {
                lo = 0;
                hi = visible;
                xmin = 0;
                xmax = columns;
            }
        } else if (d < 0 && -d < visible) {
            d = -d;
            if (render_mode == 2) {
                asm_copy_rows(frame_pixels + (visible * line_h - 1) * STRIDE,
                              frame_pixels + ((visible - d) * line_h - 1) * STRIDE, STRIDE,
                              (visible - d) * line_h, -STRIDE, -STRIDE);
                asm_copy_rows((unsigned char *)last_screen[visible - 1],
                              (unsigned char *)last_screen[visible - d - 1], COLS, visible - d,
                              -COLS, -COLS);
            } else {
                memmove(frame_pixels + d * line_h * STRIDE, frame_pixels,
                        (visible - d) * line_h * STRIDE);
                memmove(last_screen + d, last_screen, (visible - d) * COLS);
            }
            memset(last_screen, 255, d * COLS);
            if (!moved) {
                lo = 0;
                hi = visible;
                xmin = 0;
                xmax = columns;
            }
        }
    }
    profile[1] += TickCount() - stamp;
    stamp = TickCount();
    SetPort(&frame_port);
    TextFont(font_id);
    TextSize(font_size);
    TextFace(0);
    TextMode(srcCopy);
    ForeColor(blackColor);
    BackColor(whiteColor);
    for (row = 0; row < visible + 1; row++) {
        last_screen[row][COLS - 2] = screen[row][COLS - 2];
        if (force_draw || memcmp(screen[row], last_screen[row], COLS) || select_start >= 0) {
            int left = 0, right = columns;
            unsigned char *pixels = frame_pixels + row * line_h * STRIDE;
            Rect r;
            if (glyph_ready && !force_draw && select_start < 0 && row != prompt &&
                !screen[row][COLS - 1] && !last_screen[row][COLS - 1]) {
                int group = 1;
                while ((group * cell_w) & 7)
                    group++;
                while (left < right && screen[row][left] == last_screen[row][left])
                    left++;
                while (right > left && screen[row][right - 1] == last_screen[row][right - 1])
                    right--;
                left = left / group * group;
                right = (right + group - 1) / group * group;
                if (right > columns)
                    right = columns;
            }
            SetRect(&r, left * cell_w, row * line_h, right * cell_w, (row + 1) * line_h);
            if (glyph_ready) {
                int y, n = right - left;
                unsigned char *dst = pixels + left * cell_w / 8;
                for (y = 0; y < line_h; y++)
                    memset(dst + y * STRIDE, 0, ((right - left) * cell_w + 7) / 8);
                while (n && (!screen[row][left + n - 1] || screen[row][left + n - 1] == ' '))
                    n--;
                if (render_mode == 2)
                    asm_cells(dst, (unsigned char *)screen[row] + left, glyph_cache, n, line_h,
                              cell_w);
                else
                    cells_c(dst, (unsigned char *)screen[row] + left, glyph_cache, n, line_h,
                            cell_w);
            } else {
                memset(pixels, 0, line_h * STRIDE);
                char rendered[COLS];
                for (x = 0; x < columns; x++)
                    rendered[x] = screen[row][x] ? screen[row][x] : ' ';
                if (mono) {
                    MoveTo(0, r.top + font_ascent);
                    DrawText(rendered, 0, columns);
                } else
                    for (x = 0; x < columns; x++) {
                        MoveTo(x * cell_w, r.top + font_ascent);
                        DrawChar(rendered[x]);
                    }
            }
            if (inverse)
                InvertRect(&r);
            progress_badge(first + row, &r, left, right);
            int a = select_start < select_end ? select_start : select_end,
                z = select_start > select_end ? select_start : select_end;
            if (a >= 0 && row < visible + 1)
                for (x = 0; x < columns; x++)
                    if (row * columns + x >= a && row * columns + x < z) {
                        Rect q;
                        SetRect(&q, x * cell_w, r.top, (x + 1) * cell_w, r.bottom);
                        InvertRect(&q);
                    }
            if (screen[row][COLS - 1]) {
                int cx = (unsigned char)screen[row][COLS - 1] - 1;
                Rect caret;
                SetRect(&caret, cx * cell_w, r.top, (cx + 1) * cell_w, r.bottom);
                InvertRect(&caret);
            }
            if (left < xmin)
                xmin = left;
            if (right > xmax)
                xmax = right;
            if (row < lo)
                lo = row;
            if (row + 1 > hi)
                hi = row + 1;
            memcpy(last_screen[row], screen[row], COLS);
        }
    }
    profile[2] += TickCount() - stamp;
    stamp = TickCount();
    SetPort(win);
    if (force_draw) {
        ForeColor(inverse ? whiteColor : blackColor);
        BackColor(inverse ? blackColor : whiteColor);
        erase_margins();
    }
    /* CopyBits uses the destination port's colours even for a monochrome bitmap. */
    ForeColor(blackColor);
    BackColor(whiteColor);
    if (hi > lo)
        present_rows(lo, hi, xmin, xmax);
    if (force_draw)
        draw_grow_icon();
    profile[3] += TickCount() - stamp;
    drawn_first = first;
    drawn_prompt = prompt;
    drawn_rows = visible + 1;
    dirty = force_draw = 0;
    last_paint = TickCount();
}

static unsigned long paint_ticks, event_ticks;
void app_profile(unsigned long *paint, unsigned long *events) {
    *paint = paint_ticks;
    *events = event_ticks;
}
#include "direct-view.inc"
static void paint_window(const Rect *damage, int defer_bar) {
    if (!win)
        return;
    if (scrollback < 0 && !trailing_view_allowed())
        scrollback = 0;
    if (editor_screen) {
        draw_editor();
        return;
    }
    long live_first = -1;
    activity_hide();
    unsigned long start = TickCount();
    int full = force_draw;
    hide_caret();
    unsigned short before[342];
    if (bar_testing)
        bar_snapshot(before, 0);
    if (render_mode && frame_pixels)
        draw_cached();
    else {
        int first = 0, end = visible + 1;
        int partial =
            damage && (damage->top > TEXT_TOP || damage->bottom < TEXT_TOP + end * line_h);
        if (partial) {
            /* BeginUpdate supplies a local bounding box. The visible region still
      clips individual blits, including holes inside a multi-part exposure. */
            while (first < end && TEXT_TOP + (first + 1) * line_h <= damage->top)
                first++;
            while (end > first && TEXT_TOP + (end - 1) * line_h >= damage->bottom)
                end--;
        }
        /* For exposed rows, avoid moving pixels outside the damaged region.
         * Otherwise try a scroll first. Both paths can stage whole rows and
         * fall back to native drawing without a second compositor stack. */
        if ((partial || !prepared_scroll_draw(0, 0)) && !direct_stage_draw_rows(first, end))
            draw_native(first, end, &live_first);
    }
    input_only = 0;
    if (bar_testing) {
        bar_checks++;
        if (bar_snapshot(before, 1))
            bar_failures++;
    }
    DRAW_STAMP(bar_start);
    if ((!defer_bar || full) &&
        (!damage || (history_bar && RectInRgn(&(*history_bar)->contrlRect, win->visRgn))))
        sync_history_bar(full, live_first);
    paint_ticks += TickCount() - start;
}

static void draw(void) {
    paint_window(0, 0);
}

static void native_test_line(char *line, int n) {
    snprintf(line, 100, "----- 0000         35          0 TEXT TEST file%04d.txt\n", n);
}

/* The terminal always receives the result. Only save a copy if we created
   the file ourselves. An existing report may belong to another session. */
static int scroll_report(const char *name, const char *report) {
    char full[PATH_CAP];
    unsigned char path[256];
    short ref;
    long size = strlen(report), written = size;
    term_puts(report);
    shell_temp_path(full, name);
    pstr(path, full);
    OSErr error = HCreate(0, 0, path, 'CLRC', 'TEXT');
    if (error == dupFNErr) {
        term_puts("Existing report left unchanged.\n");
        return 0;
    }
    if (!error)
        error = HOpen(0, 0, path, fsWrPerm, &ref);
    if (!error) {
        error = FSWrite(ref, &written, report);
        if (FSClose(ref) || written != size)
            error = ioErr;
        if (!error)
            error = FlushVol(0, 0);
    }
    if (error)
        term_puts("Could not save the full report.\n");
    return error != noErr;
}

static int native_scroll_check(int cached) {
    Rect r;
    SetRect(&r, TEXT_LEFT, TEXT_TOP, TEXT_LEFT + columns * cell_w, TEXT_TOP + visible * line_h);
    int stride = win->portBits.rowBytes & 0x3fff, px = r.left - win->portBits.bounds.left,
        py = r.top - win->portBits.bounds.top, width = ((px & 7) + r.right - r.left + 7) / 8,
        height = r.bottom - r.top;
    if (FrontWindow() != win || columns != 80 || cell_w != 6 || stride != 64 || px < 0 || py < 0 ||
        px + 480 > 512 || py + height > 342 || !region_contains(win->visRgn, &r)) {
        term_puts("Use an uncovered Monaco 9, 80-column window for this test.\n");
        return 2;
    }
    unsigned char *reference = (unsigned char *)NewPtr(STRIDE * HEIGHT),
                  *pixels = (unsigned char *)win->portBits.baseAddr + py * stride + (px >> 3);
    if (!reference)
        return 1;
    int saved = render_mode, failed = 0, i, j, n = 0;
    char line[100], report[260];
    render_mode = cached ? 2 : 0;
    build_font_cache();
    /* Normal painting can fall back to native drawing. A cached test must
       have its own renderer ready before it replaces the transcript. */
    if (cached && (render_mode != 2 || !frame_pixels || !glyph_ready)) {
        DisposePtr((Ptr)reference);
        render_mode = saved;
        build_font_cache();
        term_puts("scrollbench: cached renderer unavailable. Test skipped.\n");
        return 1;
    }
    bar_testing = 1;
    bar_failures = bar_checks = 0;
    app_clear();
    for (i = 0; i < 128; i++) {
        native_test_line(line, n++);
        term_puts(line);
    }
    draw();
    for (i = 2; i < visible && !cancelled && !done; i++) {
        for (j = 0; j < i; j++) {
            native_test_line(line, n++);
            term_puts(line);
        }
        draw();
        HideCursor();
        for (j = 0; j < height; j++)
            memcpy(reference + j * STRIDE, pixels + j * stride, width);
        ShowCursor();
        force_draw = dirty = 1;
        draw();
        HideCursor();
        for (j = 0; j < height; j++)
            if (memcmp(reference + j * STRIDE, pixels + j * stride, width)) {
                failed++;
                break;
            }
        ShowCursor();
        if (app_yield())
            break;
    }
    /* Compare reverse/page/jump views with a full redraw, including retained
    boundaries. This catches overlap-direction and stale-row mistakes. */
    for (i = 0; i < 20 && !cancelled && !done; i++) {
        scrollback = (i * 17) % (scroll_limit() + 1);
        dirty = 1;
        draw();
        HideCursor();
        for (j = 0; j < height; j++)
            memcpy(reference + j * STRIDE, pixels + j * stride, width);
        ShowCursor();
        force_draw = dirty = 1;
        draw();
        HideCursor();
        for (j = 0; j < height; j++)
            if (memcmp(reference + j * STRIDE, pixels + j * stride, width)) {
                failed++;
                break;
            }
        ShowCursor();
        if (app_yield())
            break;
    }
    scrollback = 0;
    bar_testing = 0;
    failed += bar_failures;
    DisposePtr((Ptr)reference);
    render_mode = saved;
    build_font_cache();
    dirty = force_draw = 1;
    if (cancelled || done)
        return 130;
    snprintf(report, sizeof report,
             "%s_SCROLL_TEST %s; %d bursts + 20 views; %d pixel mismatches\n",
             cached ? "CACHED" : "NATIVE", failed ? "FAIL" : "PASS", visible - 2, failed);
    int used = strlen(report);
    snprintf(report + used, sizeof report - used,
             "Scrollbar staging: %d checks, %d staging/reference mismatches\n", bar_checks,
             bar_failures);
    if (scroll_report(cached ? "cached-scroll-report.txt" : "native-scroll-report.txt", report))
        return 1;
    return failed ? 1 : 0;
}

/* Executed inside the 68000 guest, not host timing or inferred performance. */
int app_scroll_bench(int quick) {

    if (quick >= 2)
        return native_scroll_check(quick == 3);
    int saved = render_mode, saved_retained = retained, failed = 0, w, h, i, mode, run;
    unsigned char *a = (unsigned char *)NewPtr(4096), *b = (unsigned char *)NewPtr(4096);
    unsigned char chars[80];
    char report[2048], line[160];
    int len = 0;
    unsigned long ticks[3][3] = {{0}}, worst[3][3] = {{0}}, timed_profile[4];
    int frames = quick ? 30 : 90, runs = quick ? 1 : 3;
    if (!a || !b) {
        if (a)
            DisposePtr((Ptr)a);
        if (b)
            DisposePtr((Ptr)b);
        return 1;
    }
    render_mode = 2;
    build_font_cache();
    if (!glyph_ready) {
        DisposePtr((Ptr)a);
        DisposePtr((Ptr)b);
        render_mode = saved;
        build_font_cache();
        term_puts("Use Monaco 9 for scrollbench.\n");
        return 2;
    }
    /* All cell widths/heights, high-bit character indices, offsets and guard bytes. */
    for (i = 0; i < 80; i++)
        chars[i] = (unsigned char)(i * 71 + 17);
    for (w = quick ? 6 : 1; w <= (quick ? 6 : 8); w++)
        for (h = quick ? 11 : 1; h <= (quick ? 11 : 32); h++) {
            memset(a, 0, 4096);
            memset(b, 0, 4096);
            cells_c(a + 16, chars, glyph_cache, 60, h, w);
            asm_cells(b + 16, chars, glyph_cache, 60, h, w);
            if (memcmp(a, b, 4096))
                failed++;
        }
    for (w = 1; w <= 64; w++) {
        for (i = 0; i < 4096; i++)
            a[i] = (unsigned char)(i * 13 + 7);
        memset(b, 0, 4096);
        asm_copy_rows(b + 16, a + 16, w, 5, 64, 64);
        for (i = 0; i < 4096; i++) {
            int row = (i - 16) / 64, col = (i - 16) % 64;
            unsigned char want = i >= 16 && row < 5 && col < w ? a[i] : 0;
            if (b[i] != want) {
                failed++;
                break;
            }
        }
    }
    DisposePtr((Ptr)a);
    DisposePtr((Ptr)b);
    /* Retention/wrap and anchored-view checks use the production ring operations. */
    for (w = 32; w <= 128; w *= 2) {
        retained = w;
        app_clear();
        for (i = 0; i < 300; i++)
            term_puts("ring test\n");
        if (oldest_line != current_line - w + 1 || scroll_limit() != w - visible - 1)
            failed++;
        scrollback = 5;
        long first = current_line - visible + 1 - scrollback;
        newline();
        if (current_line - visible + 1 - scrollback != first)
            failed++;
        scrollback = scroll_limit();
        long oldest = oldest_line;
        newline();
        if (oldest_line != oldest + 1 || scrollback != scroll_limit())
            failed++;
        retained = 128;
        if (oldest_line != oldest + 1)
            failed++;
    }
    render_mode = 0;
    build_font_cache();
    long heap_off = FreeMem(), heap_on = 0;
    for (i = 0; i < 4; i++) {
        render_mode = 2;
        build_font_cache();
        if (!frame_pixels)
            failed++;
        heap_on = FreeMem();
        render_mode = 0;
        build_font_cache();
        if (FreeMem() != heap_off)
            failed++;
    }
    render_mode = 2;
    build_font_cache();
    retained = 128;
    scrollback = 0;
    select_start = select_end = -1;
    for (mode = 0; mode < 3 && !cancelled && !done; mode++) {
        render_mode = mode;
        force_draw = dirty = 1;
        draw();
        if (mode == 2)
            memset(profile, 0, sizeof profile);
        for (run = 0; run < runs && !cancelled && !done; run++) {
            unsigned long start = TickCount();
            worst[mode][run] = 0;
            for (i = 0; i < frames && !cancelled && !done; i++) {
                int x;
                for (x = 0; x < columns; x++)
                    line[x] = (char)('!' + (i * 7 + x * 11) % 90);
                line[columns] = '\n';
                line[columns + 1] = 0;
                unsigned long t = TickCount();
                term_puts(line);
                term_present();
                unsigned long delta = TickCount() - t;
                if (delta > worst[mode][run])
                    worst[mode][run] = delta;
                app_yield();
            }
            ticks[mode][run] = TickCount() - start;
        }
    }
    if (cancelled || done) {
        render_mode = saved;
        retained = saved_retained;
        build_font_cache();
        dirty = force_draw = 1;
        return 130;
    }
    memcpy(timed_profile, profile, sizeof profile);
    /* Incremental forward/backward views must equal a fresh full rendering. */
    render_mode = 2;
    /* The cached painter renders visible history plus the prompt. Do not
       compare unused rows or cross from the bitmap into the glyph cache. */
    size_t pixel_rows = (size_t)(visible + 1) * line_h;
    if (pixel_rows > HEIGHT)
        pixel_rows = HEIGHT;
    size_t reference_bytes = pixel_rows * STRIDE;
    unsigned char *reference = frame_pixels ? (unsigned char *)NewPtr(reference_bytes) : NULL;
    if (reference) {
        for (i = 0; i < 20; i++) {
            scrollback = (i * 17) % (scroll_limit() + 1);
            dirty = 1;
            draw();
            memcpy(reference, frame_pixels, reference_bytes);
            force_draw = dirty = 1;
            draw();
            if (memcmp(reference, frame_pixels, reference_bytes))
                failed++;
        }
        DisposePtr((Ptr)reference);
    } else
        failed++;
    len += snprintf(
        report + len, sizeof report - len,
        "SCROLL_TEST %s (%d failures)\n%d frames per run; 60 ticks/sec; %d columns, %d rows\n",
        failed ? "FAIL" : "PASS", failed, frames, columns, visible);
    for (mode = 0; mode < 3; mode++)
        len += snprintf(report + len, sizeof report - len,
                        "%s ticks: %lu %lu %lu; max frame ticks: %lu %lu %lu\n",
                        mode == 0   ? "native"
                        : mode == 1 ? "cached C"
                                    : "cached ASM",
                        ticks[mode][0], ticks[mode][1], ticks[mode][2], worst[mode][0],
                        worst[mode][1], worst[mode][2]);
    len += snprintf(report + len, sizeof report - len,
                    "ASM phase ticks screen/shift/paint/present: %lu %lu %lu %lu\n",
                    timed_profile[0], timed_profile[1], timed_profile[2], timed_profile[3]);
    len += snprintf(report + len, sizeof report - len,
                    "Cache allocation heap delta %ld; four release cycles stable\n",
                    heap_off - heap_on);
    len += snprintf(
        report + len, sizeof report - len,
        "Presentation totals: direct %lu, clipped QuickDraw %lu\nSystem %04x; processor %d; free heap %ld\n",
        direct_copies, qd_copies, (unsigned short)system_info.systemVersion, system_info.processor,
        FreeMem());
    render_mode = saved;
    retained = saved_retained;
    if (current_line - retained + 1 > oldest_line)
        oldest_line = current_line - retained + 1;
    scrollback = 0;
    build_font_cache();
    dirty = force_draw = 1;
    if (scroll_report("scroll-report.txt", report))
        return 1;
    return failed ? 1 : 0;
}

/* Small versioned preference file; never write into the application resource fork. */
/* GetFNum also returns zero for Chicago: distinguish it from a missing font. */
static int installed_font(const unsigned char *name, short *id) {
    unsigned char found[256];
    int i;
    GetFNum(name, id);
    if (*id)
        return 1;
    GetFontName(0, found);
    if (name[0] != found[0] || !name[0])
        return 0;
    for (i = 1; i <= name[0]; i++) {
        unsigned char a = name[i], b = found[i];
        if (a >= 'A' && a <= 'Z')
            a += 32;
        if (b >= 'A' && b <= 'Z')
            b += 32;
        if (a != b)
            return 0;
    }
    return 1;
}

static int preference_number(const char *s) {
    int n = 0;
    if (!*s)
        return -1;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || n > 1000)
            return -1;
        n = n * 10 + *s - '0';
    }
    return n;
}
#include "preferences-format.h"
static int startup_mode = PREFS_STARTUP_HOME;
static char startup_path[PREFS_STARTUP_PATH_CAP];
static int fill_window(void);
static void save_preferences(void);
/* A failed/missing save must remain retryable even when the next request
   equals the live settings. No resident preference copy or filesystem probe. */
static unsigned char preferences_unsaved = 1;
static void prefs_snapshot(struct ClaricePrefs *p) {
    unsigned char font[256];
    Point origin = {0, 0};
    GetFontName(font_id, font);
    memcpy(p->font, font + 1, font[0]);
    p->font[font[0]] = 0;
    SetPort(win);
    LocalToGlobal(&origin);
    p->size = font_size;
    p->inverse = inverse;
    p->retained = retained;
    p->fill = filled;
    p->control = control_mode;
    p->drag_live = drag_live;
    p->startup_mode = startup_mode;
    strcpy(p->startup_path, startup_path);
    strcpy(p->prompt, prompt_format);
    p->width = filled ? normal_bounds.right - normal_bounds.left : win->portRect.right;
    p->height = filled ? normal_bounds.bottom - normal_bounds.top : win->portRect.bottom;
    p->x = filled ? normal_bounds.left : origin.h;
    p->y = filled ? normal_bounds.top : origin.v;
    if (p->x < 0)
        p->x = 0;
    if (p->y < 0)
        p->y = 0;
}

static void prefs_sibling(char *out, const char *suffix) {
    strcpy(out, prefs_path);
    char *end = strrchr(out, ':');
    strcpy(end ? end + 1 : out, suffix);
}

static void load_preferences(void) {
    unsigned char name[256];
    char data[PREFS_TEXT_MAX + 1];
    short ref;
    long n = PREFS_TEXT_MAX + 1;
    struct ClaricePrefs p;
    int legacy = 0, recovered = 0;
    pstr(name, prefs_path);
    if (HOpen(0, 0, name, fsRdPerm, &ref)) {
        char backup[PATH_CAP];
        prefs_sibling(backup, "clarice.conf.bak");
        pstr(name, backup);
        if (HOpen(0, 0, name, fsRdPerm, &ref))
            return;
        recovered = 1;
    }
    OSErr e = FSRead(ref, &n, data);
    FSClose(ref);
    if ((e && e != eofErr) || n > PREFS_TEXT_MAX)
        return;
    prefs_snapshot(&p);
    unsigned char *d = (unsigned char *)data;
    if ((n == 44 && !memcmp(d, "S6P2", 4)) || (n == 48 && !memcmp(d, "S6P3", 4)) ||
        (n == 52 && !memcmp(d, "S6P4", 4))) {
        if (d[4] < 6 || d[4] > 24 || d[5] > 1 || d[8] > 31)
            return;
        if (n >= 48 && ((d[7] != 32 && d[7] != 64 && d[7] != 128) || d[44] > 2))
            return;
        memcpy(p.font, d + 9, d[8]);
        p.font[d[8]] = 0;
        p.size = d[4];
        p.inverse = d[5];
        if (n >= 48) {
            p.retained = d[7];
        }
        p.width = d[40] * 256 + d[41];
        p.height = d[42] * 256 + d[43];
        if (n == 52) {
            p.x = (short)((d[48] << 8) | d[49]);
            p.y = (short)((d[50] << 8) | d[51]);
        }
        legacy = 1;
    } else if (!prefs_parse(&p, data, n))
        return;
    short id;
    pstr(name, p.font);
    int found_font = installed_font(name, &id);
    if (found_font)
        font_id = id;
    int selected = font_native_selection(&font_id, found_font ? p.size : 9, 0);
    font_size = selected ? selected : font_size;
    int adjusted = !found_font || font_size != p.size || font_id != id;
    inverse = p.inverse;
    Ptr storage = prepare_history(p.retained);
    if (storage)
        accept_history(storage, p.retained);
    else
        SysBeep(1);
    control_mode = p.control;
    drag_live = p.drag_live;
    startup_mode = p.startup_mode;
    strcpy(startup_path, p.startup_path);
    strcpy(prompt_format, p.prompt);
    prompt_dirty = 1;
    {
        Point origin = {0, 0};
        SetPort(win);
        LocalToGlobal(&origin);
        if (origin.h != p.x || origin.v != p.y)
            MoveWindow(win, p.x, p.y, 1);
    }
    fit_window(p.width, p.height);
    if (p.fill)
        fill_window();
    preferences_unsaved = legacy || recovered || adjusted;
    if (legacy)
        save_preferences();
}
/* Write/flush a new file before replacing the old one. Keep the previous
   committed file as .bak, also used to recover an interrupted rename. */
static void save_preferences(void) {
#ifdef CLARICE_OFFLINE_INSTALLER
    return; /* Installer geometry/theme must not rewrite user preferences. */
#endif
    preferences_unsaved = 1;
    struct ClaricePrefs p;
    char data[PREFS_TEXT_MAX + 1], tmp[PATH_CAP], backup[PATH_CAP];
    unsigned char name[256], tn[256], bn[256], base[256];
    short ref;
    int e;
    long n;
    prefs_snapshot(&p);
    n = prefs_format(data, sizeof data, &p);
    if (n < 0 || n >= (long)sizeof data)
        return;
    long want = n;
    prefs_sibling(tmp, "clarice.conf.new");
    prefs_sibling(backup, "clarice.conf.bak");
    pstr(name, prefs_path);
    pstr(tn, tmp);
    pstr(bn, backup);
    HDelete(0, 0, tn);
    e = HCreate(0, 0, tn, 'CLRC', 'TEXT');
    if (!e)
        e = HOpen(0, 0, tn, fsWrPerm, &ref);
    if (!e) {
        e = FSWrite(ref, &n, data);
        if (!e && n != want)
            e = ioErr;
        int close = FSClose(ref);
        if (!e)
            e = close;
    }
    if (!e)
        e = shell_flush_native(prefs_path);
    if (!e) { /* Only remove backup when the primary still exists. */
        short old;
        int exists = HOpen(0, 0, name, fsRdPerm, &old);
        if (!exists) {
            FSClose(old);
            e = HDelete(0, 0, bn);
            if (e == fnfErr)
                e = 0;
            pstr(base, "clarice.conf.bak");
            if (!e)
                e = shell_rename(name, base);
        } else if (exists != fnfErr)
            e = exists;
        if (!e) {
            const char *tail = strrchr(prefs_path, ':');
            pstr(base, tail ? tail + 1 : prefs_path);
            e = shell_rename(tn, base);
            if (e)
                shell_rename(bn, base);
        }
    }
    if (e) {
        HDelete(0, 0, tn);
        {
            char msg[110];
            snprintf(msg, sizeof msg, "Preferences save failed (%d); previous file retained.\n", e);
            term_puts(msg);
        }
    }
    int flushed = shell_flush_native(prefs_path);
    preferences_unsaved = e || flushed;
    if (!e && flushed) {
        char msg[100];
        snprintf(msg, sizeof msg, "Preferences flush failed (%d); retry saving.\n", flushed);
        term_puts(msg);
    }
}

static int unchanged_preferences(void) {
    if (preferences_unsaved)
        save_preferences();
    return preferences_unsaved ? 1 : 0;
}

static void select_startup_directory(void) {
    const char *path = startup_mode == PREFS_STARTUP_CUSTOM ? startup_path : "/home";
    int error = shell_startup_directory(path, 0, 0, 1);
    if (!error)
        return;
    char message[160];
    if (startup_mode == PREFS_STARTUP_CUSTOM && !shell_startup_directory("/home", 0, 0, 1))
        snprintf(message, sizeof message, "Startup folder unavailable (Mac OS %d); using /home.\n",
                 error);
    else
        snprintf(message, sizeof message,
                 "Cannot open startup folder (Mac OS %d); keeping current folder.\n", error);
    term_puts(message);
}

int app_pager_begin(void) {
    if (shell_session_remote_io())
        return 0;
    int old = page_mode;
    page_mode = 1;
    page_start = current_line;
    app_activity_interactive(1);
    return old;
}

int app_pager_end(int old) {
    if (shell_session_remote_io())
        return 0;
    int quit = cancelled && !interrupted && !done;
    if (quit)
        cancelled = 0;
    page_mode = old;
    app_activity_interactive(0);
    return quit;
}

void app_page_begin(void) {
    if (shell_session_remote_io())
        return;
    page_start = current_line;
}

int app_page(void) {
    if (shell_session_active())
        return app_yield();
    EventRecord ev;
    long limit = visible - 1;
    if (!page_mode)
        return app_yield();
    if (limit < 1)
        limit = 1;
    if (current_line - page_start < limit)
        return app_yield();
    paging = 1;
    page_action = 0;
    dirty = 1;
    draw();
    while (!page_action && !cancelled && !done) {
        if (WaitNextEvent(everyEvent, &ev, 6, 0))
            handle(&ev);
        if (dirty)
            draw();
    }
    paging = 0;
    if (page_action == 2)
        page_start = current_line - limit + 1;
    else
        page_start = current_line;
    dirty = 1;
    return cancelled || done;
}

static void set_fill_window(void) {
    if (!filled) {
        Point origin = {0, 0};
        SetPort(win);
        LocalToGlobal(&origin);
        normal_bounds = win->portRect;
        OffsetRect(&normal_bounds, origin.h, origin.v);
        MoveWindow(win, 4, 40, 1);
        fit_window(32767, 32767);
        filled = 1;
    } else {
        MoveWindow(win, normal_bounds.left, normal_bounds.top, 1);
        fit_window(normal_bounds.right - normal_bounds.left,
                   normal_bounds.bottom - normal_bounds.top);
        filled = 0;
    }
}

static int fill_window(void) {
    Point previous = {0, 0};
    SetPort(win);
    LocalToGlobal(&previous);
    int was_filled = filled;
    Rect saved = normal_bounds;
    set_fill_window();
    if (!layout()) {
        filled = was_filled;
        normal_bounds = saved;
        MoveWindow(win, previous.h, previous.v, 1);
        return 0;
    }
    return 1;
}

static void dialog_text(DialogPtr d, short item, const char *s) {
    short type;
    Handle h;
    Rect r;
    unsigned char p[256];
    GetDialogItem(d, item, &type, &h, &r);
    pstr(p, s);
    SetDialogItemText(h, p);
}

static void dialog_read(DialogPtr d, short item, char *s) {
    short type;
    Handle h;
    Rect r;
    unsigned char p[256];
    GetDialogItem(d, item, &type, &h, &r);
    GetDialogItemText(h, p);
    memcpy(s, p + 1, p[0]);
    s[p[0]] = 0;
}

static pascal Boolean script_dialog_key(DialogPtr dialog, EventRecord *event, short *item) {
    (void)dialog;
    if (event->what != keyDown)
        return 0;
    unsigned char key = event->message & 255;
    if (key == 27 || (key == '.' && (event->modifiers & cmdKey)))
        *item = 2;
    else if (key == 13 || key == 3)
        *item = 1;
    else
        return 0;
    return 1;
}

static pascal Boolean prompt_dialog_key(DialogPtr dialog, EventRecord *event, short *item) {
    /* The script prompt has no Edit menu. TextEdit would insert the letter
       from an unavailable Command shortcut. Item zero keeps the prompt open. */
    if ((event->what == keyDown || event->what == autoKey) && (event->modifiers & cmdKey)) {
        *item = event->what == keyDown && (event->message & 255) == '.' ? 2 : 0;
        return 1;
    }
    return script_dialog_key(dialog, event, item);
}

int app_script_dialog(int kind, const char *message, char text[256], short *directory,
                      unsigned char name[32]) {
    /* Only the local Return-key path sets activity_command. A startup script,
       background window or remote session must never stop for a local click. */
    if (!activity_command || shell_session_active() || background || FrontWindow() != win ||
        cancelled || done)
        return 2;
    activity_hide();
    InitCursor();
    int status = 1;
    if (kind == SCRIPT_CHOOSE) {
        SFReply reply = {0};
        Point where = {58, 68};
        Str255 title, label;
        /* SFGetFile ignores its prompt argument. Keep the request visible
           in our own title bar without contaminating redirected output. */
        GetWTitle(win, title);
        pstr(label, message);
        SetWTitle(win, label);
        SFGetFile(where, (const unsigned char *)"\p", NULL, -1, NULL, NULL, &reply);
        SetWTitle(win, title);
        if (reply.good) {
            if (reply.fName[0] <= 31) {
                *directory = reply.vRefNum;
                memcpy(name, reply.fName, reply.fName[0] + 1);
                status = 0;
            } else
                status = 2;
        }
    } else {
        DialogPtr d = GetNewDialog(kind == SCRIPT_PROMPT ? 150 : 149, NULL, (WindowPtr)-1L);
        if (!d) {
            SetPort(win);
            return 2;
        }
        dialog_text(d, 3, message);
        if (kind == SCRIPT_PROMPT)
            SelectDialogItemText(d, 4, 0, 32767);
        short item;
        do {
            ModalDialog(kind == SCRIPT_PROMPT ? prompt_dialog_key : script_dialog_key, &item);
            if (item == 1 && kind == SCRIPT_PROMPT) {
                TEHandle field = ((DialogPeek)d)->textH;
                if (!field || (unsigned)(*field)->teLength > 255) {
                    SysBeep(1);
                    item = 0;
                } else {
                    unsigned length = (*field)->teLength;
                    dialog_read(d, 4, text);
                    if (strlen(text) != length || strpbrk(text, "\r\n")) {
                        SysBeep(1);
                        item = 0;
                    }
                }
            }
        } while (item != 1 && item != 2);
        status = item == 1 ? 0 : 1;
        DisposeDialog(d);
    }
    SetPort(win);
    dirty = force_draw = 1;
    return status;
}

static ControlHandle dialog_control(DialogPtr d, short item) {
    short type;
    Handle h;
    Rect r;
    GetDialogItem(d, item, &type, &h, &r);
    return (ControlHandle)h;
}
/* Password bytes never enter TextEdit, Scrap, shell history or argv. */
/* Borrowed only during the synchronous service command. The parent cannot
 * process update events while the module saves a password on a slow Mac. */
static DialogPtr service_parent;
static void service_dialog_closed(int applying) {
    if (service_parent) {
        SetPort(service_parent);
        DrawDialog(service_parent);
        if (applying) {
            CursHandle watch = GetCursor(watchCursor);
            if (watch && *watch)
                SetCursor(*watch);
        }
    }
    SetPort(win);
    dirty = force_draw = 1;
}

static char *remote_password;
static pascal Boolean remote_password_filter(DialogPtr d, EventRecord *ev, short *item) {
    if (ev->what != keyDown && ev->what != autoKey)
        return 0;
    unsigned char c = ev->message & 255;
    /* Both dialogs use item 2 for Cancel, regardless of the focused field. */
    if (c == 27 || ((ev->modifiers & cmdKey) && c == '.')) {
        *item = 2;
        return 1;
    }
    if (((DialogPeek)d)->editField == 6) {
        size_t n = strlen(remote_password);
        if (c == 9 || c == 13)
            return 0;
        if (ev->modifiers & cmdKey) {
            SysBeep(1);
            return 1;
        }
        if (c == 8 || c == 127) {
            if (n)
                remote_password[--n] = 0;
        } else if (c >= 32 && c < 127 && n < 127) {
            remote_password[n++] = c;
            remote_password[n] = 0;
        } else {
            SysBeep(1);
            return 1;
        }
        char stars[128];
        memset(stars, '*', n);
        stars[n] = 0;
        dialog_text(d, 7, stars);
        SelectDialogItemText(d, 7, n, n);
        *item = 0;
        return 1;
    }
    return 0;
}

static void peer_help(DialogPtr parent) {
    DialogPtr d = GetNewDialog(148, 0, (WindowPtr)-1);
    if (!d) {
        SysBeep(1);
        return;
    }
    short hit;
    SetPort(d);
    DrawDialog(d);
    do {
        ModalDialog(0, &hit);
    } while (hit != 1);
    DisposeDialog(d);
    SetPort(parent);
    DrawDialog(parent);
}

static void peer_legacy_dialog(DialogPtr d, short help) {
    HideDialogItem(d, help);
    dialog_text(d, 3, "Allowed IP address");
}

static void peer_error(DialogPtr d, short item, const char *message) {
    dialog_text(d, item, message);
    SysBeep(1);
    SelectDialogItemText(d, 4, 0, 32767);
}

/* Old modules can accept only an exact address. A new module receives
   both fields only after the entire dialog has passed validation. */
static int dialog_peer(DialogPtr d, const char *value, char address[16], unsigned short *prefix,
                       short message) {
    unsigned short bits;
    if (!peer_parse(value, address, &bits) || (!prefix && strchr(value, '/'))) {
        peer_error(
            d, message,
            prefix ? "Enter one IP or the network address and /1 to /32. Example: 192.0.2.0/24."
                   : "Enter one IPv4 address, such as 192.0.2.42.");
        return 0;
    }
    if (prefix)
        *prefix = bits;
    return 1;
}

static int remote_settings_dialog(ClariceRemoteSettings *settings, int resource,
                                  unsigned short *prefix, int existing) {
    if (shell_session_active())
        return -1;
    DialogPtr d = GetNewDialog(resource, 0, (WindowPtr)-1);
    if (!d)
        return -1;
    char b[256];
    short item = 0;
    settings->password[0] = 0;
    remote_password = settings->password;
    if (resource == 142 && !prefix)
        peer_legacy_dialog(d, 11);
    if (prefix && *prefix != 32) {
        snprintf(b, sizeof b, "%s/%u", settings->peer, *prefix);
        dialog_text(d, 4, b);
    } else
        dialog_text(d, 4, settings->peer);
    if (prefix && !existing)
        dialog_text(d, 9, "Password required:");
    snprintf(b, sizeof b, "%u", settings->port);
    dialog_text(d, 6, b);
    SetControlValue(dialog_control(d, 8), settings->enabled);
    SelectDialogItemText(d, 4, 0, 32767);
    for (;;) {
        ModalDialog(remote_password_filter, &item);
        if (item == 8) {
            ControlHandle c = dialog_control(d, 8);
            SetControlValue(c, !GetControlValue(c));
        }
        if (resource == 142 && item == 11) {
            peer_help(d);
            continue;
        }
        if (item == 1) {
            char address[16];
            unsigned short bits = 32;
            int enabled = GetControlValue(dialog_control(d, 8));
            dialog_read(d, 4, b);
            if (resource == 143) {
                if (strlen(b) >= sizeof address) {
                    SysBeep(1);
                    continue;
                }
                strcpy(address, b);
            } else if (prefix && !enabled && !existing && !*b && !*remote_password) {
                /* A passwordless command-line listener can still be stopped. */
                address[0] = 0;
            } else if (!dialog_peer(d, b, address, prefix ? &bits : NULL, 10))
                continue;
            if (prefix && !existing && !*remote_password && (*address || enabled)) {
                dialog_text(d, 10, "Enter a password to save these Telnet settings.");
                SelectDialogItemText(d, 7, 0, 32767);
                SysBeep(1);
                continue;
            }
            dialog_read(d, 6, b);
            char *end;
            unsigned long n = strtoul(b, &end, 10);
            if (!*b || *end || !n || n > 65535) {
                if (prefix)
                    dialog_text(d, 10, "Enter a port number from 1 to 65535.");
                SysBeep(1);
                continue;
            }
            strcpy(settings->peer, address);
            if (prefix)
                *prefix = bits;
            settings->port = n;
            settings->enabled = enabled;
            break;
        }
        if (item == 2) {
            memset(settings->password, 0, sizeof settings->password);
            break;
        }
    }
    remote_password = 0;
    DisposeDialog(d);
    service_dialog_closed(item == 1);
    return item == 1 ? 1 : 0;
}

static unsigned short ftp_dialog_port(DialogPtr d, short item) {
    char value[256];
    dialog_read(d, item, value);
    unsigned long n = 0;
    for (char *p = value; *p; ++p) {
        if (*p < '0' || *p > '9')
            return 0;
        n = n * 10 + *p - '0';
        if (n > 65535)
            return 0;
    }
    return n;
}

/* Password item 7 uses the same masked filter as Telnet. A running server
 * must be stopped before reconfiguration, so Cancel has no side effects. */
int app_ftp_settings_network(ClariceFTPSettings *settings, unsigned short *prefix) {
    if (shell_session_active())
        return -1;
    DialogPtr d = GetNewDialog(147, NULL, (WindowPtr)-1L);
    if (!d)
        return -1;
    SetPort(d);
    int running = cli_service_enabled_slot(FTP_SLOT);
    if (running || !prefix)
        peer_legacy_dialog(d, 17);
    char value[256];
    if (running) {
        int status = shell_ftp_status();
        const char *label = status == SERVICE_LISTENING      ? "Listening"
                            : status == SERVICE_CONNECTED    ? "Connected"
                            : status == SERVICE_TRANSFERRING ? "Transferring"
                                                             : "Retrying";
        snprintf(value, sizeof value, "%s (%d). Stop before changing settings.", label, status);
        dialog_text(d, 16, value);
        SetControlTitle(dialog_control(d, 1), (ConstStr255Param) "\pStop");
        for (int i = 3; i <= 14; i++)
            HideDialogItem(d, i);
        dialog_text(d, 15,
                    "Stopping ends any current FTP transfer. Incomplete uploads are discarded.");
    } else
        SelectDialogItemText(d, 4, 0, 32767);
    DrawDialog(d);
    remote_password = settings->login.password;
    short item;
    for (;;) {
        ModalDialog(remote_password_filter, &item);
        if (item == 2)
            break;
        if (!running && item == 17) {
            peer_help(d);
            continue;
        }
        if (!running && (item == 13 || item == 14)) {
            ControlHandle c = dialog_control(d, item);
            SetControlValue(c, !GetControlValue(c));
            if (!GetControlValue(dialog_control(d, 13)))
                SetControlValue(dialog_control(d, 14), 0);
        }
        if (item != 1)
            continue;
        if (running)
            break;
        char address[16], folder[256];
        unsigned short bits = 32;
        dialog_read(d, 4, value);
        if (!dialog_peer(d, value, address, prefix ? &bits : NULL, 16))
            continue;
        unsigned short port = ftp_dialog_port(d, 6);
        unsigned short data_port = ftp_dialog_port(d, 10);
        dialog_read(d, 12, folder);
        if (!*remote_password || folder[0] != '/' || !port || !data_port || port == data_port) {
            dialog_text(d, 16,
                        "Enter a password, absolute path and two different ports (1 to 65535).");
            SysBeep(1);
            continue;
        }
        strcpy(settings->login.peer, address);
        strcpy(settings->folder, folder);
        settings->login.port = port;
        settings->data_port = data_port;
        if (prefix)
            *prefix = bits;
        settings->write_enabled = GetControlValue(dialog_control(d, 13));
        settings->replace_enabled = GetControlValue(dialog_control(d, 14));
        settings->login.enabled = 1;
        break;
    }
    remote_password = NULL;
    DisposeDialog(d);
    service_dialog_closed(item == 1);
    return item == 1;
}

int app_ftp_settings(ClariceFTPSettings *s) {
    return app_ftp_settings_network(s, NULL);
}

int app_remote_settings_network(ClariceRemoteSettings *s, unsigned short *prefix, int existing) {
    return remote_settings_dialog(s, 142, prefix, existing);
}

int app_remote_settings(ClariceRemoteSettings *s) {
    return remote_settings_dialog(s, 142, NULL, 0);
}

int app_serial_remote_settings(ClariceRemoteSettings *s) {
    return remote_settings_dialog(s, 143, NULL, 0);
}

void app_remote_indicator(int transport, int connected) {
    static unsigned state;
    if (transport < 0 || transport > 2)
        return;
    unsigned bit = 1u << transport;
    unsigned next = connected ? state | bit : state & ~bit;
    if (next == state)
        return;
    state = next;
    unsigned char name[64];
    static const char *const titles[] = {"Clarice",
                                         "Clarice [Telnet]",
                                         "Clarice [Serial]",
                                         "Clarice [Telnet + Serial]",
                                         "Clarice [Telnet out]",
                                         "Clarice [Telnet out + in]",
                                         "Clarice [Telnet out + Serial]",
                                         "Clarice [Telnet out + in + Serial]"};
    pstr(name, titles[state]);
    SetWTitle(win, name);
}

#include "preferences-pages.inc"

static MenuHandle pref_popup_menus[4];
static int pref_popup_choices[4];
static int popup_slot(int item) {
    return item == prefFont ? 0 : item == prefScroll ? 1 : item == prefKey ? 2 : 3;
}

static pascal void draw_pref_popup(DialogPtr d, short item) {
    short type;
    Handle h;
    Rect r;
    GrafPtr old;
    unsigned char title[256];
    int k = popup_slot(item);
    if (!pref_popup_menus[k])
        return;
    GetPort(&old);
    SetPort(d);
    GetDialogItem(d, item, &type, &h, &r);
    EraseRect(&r);
    FrameRect(&r);
    GetMenuItemText(pref_popup_menus[k], pref_popup_choices[k], title);
    RgnHandle saved = NewRgn();
    if (saved) {
        GetClip(saved);
        Rect text = r;
        text.left += 4;
        text.right -= 22;
        ClipRect(&text);
        MoveTo(r.left + 6, r.top + 16);
        DrawString(title);
        SetClip(saved);
        DisposeRgn(saved);
    }
    for (int i = 0; i < 5; i++) {
        MoveTo(r.right - 17 + i, r.top + 9 + i);
        LineTo(r.right - 9 - i, r.top + 9 + i);
    }
    SetPort(old);
}

static int dialog_popup(DialogPtr d, int item, MenuHandle m, int selected) {
    short type;
    Handle h;
    Rect r;
    GrafPtr old;
    GetPort(&old);
    SetPort(d);
    GetDialogItem(d, item, &type, &h, &r);
    Point pt = {r.top, r.left};
    LocalToGlobal(&pt);
    CalcMenuSize(m);
    HiliteMenu(0);
    long choice = PopUpMenuSelect(m, pt.v, pt.h, selected);
    SetPort(old);
    int result = (short)choice;
    return result ? result : selected;
}

static void popup_title(DialogPtr d, int item, MenuHandle m, int selected) {
    short type;
    Handle h;
    Rect r;
    int k = popup_slot(item);
    pref_popup_menus[k] = m;
    pref_popup_choices[k] = selected;
    GetDialogItem(d, item, &type, &h, &r);
    SetDialogItem(d, item, userItem, (Handle)draw_pref_popup, &r);
    draw_pref_popup(d, item);
}
#include "font-preferences.inc"
static int startup_folder_window(int *mode, char *path) {
    DialogPtr dialog = GetNewDialog(144, 0, (WindowPtr)-1);
    if (!dialog) {
        SysBeep(1);
        return 0;
    }
    int selected = *mode;
    short item = 0;
    dialog_text(dialog, 5, path);
    SetControlValue(dialog_control(dialog, 3), selected == PREFS_STARTUP_HOME);
    SetControlValue(dialog_control(dialog, 4), selected == PREFS_STARTUP_CUSTOM);
    SelectDialogItemText(dialog, 5, 0, 32767);
    while (item != 2) {
        ModalDialog(script_dialog_key, &item);
        if (item == 3 || item == 4) {
            selected = item == 3 ? PREFS_STARTUP_HOME : PREFS_STARTUP_CUSTOM;
            SetControlValue(dialog_control(dialog, 3), selected == PREFS_STARTUP_HOME);
            SetControlValue(dialog_control(dialog, 4), selected == PREFS_STARTUP_CUSTOM);
        }
        if (item == 1) {
            char proposed[PREFS_STARTUP_PATH_CAP];
            /* GetDialogItemText returns Str255. Check the live edit first so
             * a longer pasted path can never be silently truncated. */
            TEHandle text = ((DialogPeek)dialog)->textH;
            int too_long = text && (*text)->teLength >= PREFS_STARTUP_PATH_CAP;
            if (too_long) {
                ParamText((const unsigned char *)"\pUse a startup path of at most 255 bytes.", 0, 0,
                          0);
                StopAlert(151, 0);
                continue;
            }
            dialog_read(dialog, 5, proposed);
            if (selected == PREFS_STARTUP_CUSTOM && shell_startup_directory(proposed, 0, 0, 0)) {
                ParamText(
                    (const unsigned char
                         *)"\pChoose an existing absolute folder: /path or native:Volume:Folder:.",
                    0, 0, 0);
                StopAlert(151, 0);
                continue;
            }
            *mode = selected;
            strcpy(path, proposed);
            DisposeDialog(dialog);
            SetPort(win);
            return 1;
        }
    }
    DisposeDialog(dialog);
    SetPort(win);
    return 0;
}

static void prompt_window(char *format) {
    static const char *const formats[] = {PROMPT_DEFAULT, "%m %~ >", "%1~ >"};
    static const char *const titles[] = {"Default", "Full path", "Minimal", "Custom"};
    DialogPtr d = GetNewDialog(145, 0, (WindowPtr)-1);
    if (!d)
        return;
    char value[256];
    short item;
    dialog_text(d, 6, format);
    SelectDialogItemText(d, 6, 0, 32767);
    do {
        dialog_read(d, 6, value);
        int preset = 0;
        while (preset < 3 && strcmp(value, formats[preset]))
            ++preset;
        dialog_text(d, 8, titles[preset]);
        ModalDialog(script_dialog_key, &item);
        if (item >= 3 && item <= 5)
            dialog_text(d, 6, formats[item - 3]);
        if (item == 1) {
            dialog_read(d, 6, value);
            TEHandle t = ((DialogPeek)d)->textH;
            if ((t && (*t)->teLength >= PROMPT_FORMAT_CAP) || !pref_prompt_valid(value)) {
                ParamText(
                    (const unsigned char *)"\pUse 1-63 printable characters without outer spaces.",
                    0, 0, 0);
                StopAlert(151, 0);
                item = 0;
            } else
                strcpy(format, value);
        }
    } while (item != 1 && item != 2);
    DisposeDialog(d);
}
/* A File menu action bypasses execute(). The previous command has already
 * unwound, but its interrupt can still make the parser refuse the next line.
 * Never clear an active script's cancellation when it calls prefs window. */
static void service_preferences(DialogPtr parent, const char *command) {
    int was_busy = busy, status = shell_status;
    if (!was_busy) {
        cancelled = interrupted = 0;
        busy = 1;
    }
    service_parent = parent;
    int result = shell_run_unrecorded(command);
    service_parent = NULL;
    InitCursor();
    busy = was_busy;
    shell_status = status;
    if (result && !cancelled && !done) {
        ParamText(
            (const unsigned char *)"\pService settings failed. Check the terminal for details.", 0,
            0, 0);
        StopAlert(151, 0);
    }
}

static void preferences_window(void) {
    sync_window_geometry();
    DialogPtr d = GetNewDialog(140, 0, (WindowPtr)-1);
    if (!d) {
        SysBeep(1);
        return;
    }
    MenuHandle lines = GetMenuHandle(134), controls = GetMenuHandle(136), fonts = 0, sizes = 0;
    unsigned char name[256];
    char b[256];
    char selected_prompt[PROMPT_FORMAT_CAP];
    strcpy(selected_prompt, prompt_format);
    char selected_startup_path[PREFS_STARTUP_PATH_CAP];
    int selected_startup_mode = startup_mode;
    strcpy(selected_startup_path, startup_path);
    short item = 0;
    int chosen = 1, size_choice = 1, cap = 1, ctrl = control_mode + 1;
    while (cap < 5 && history_sizes[cap - 1] != retained)
        ++cap;
    /* Font discovery can block the first dialog paint on a large System 7 collection. */
    CursHandle watch = GetCursor(watchCursor);
    if (watch && *watch)
        SetCursor(*watch);
    sizes = font_size_menu(font_id, font_size, &size_choice);
    if (sizes)
        fonts = font_family_menu(font_id, &chosen);
    InitCursor();
    if (!fonts || !sizes) {
        font_dialog_dispose(d, fonts, sizes);
        SysBeep(1);
        return;
    }
    InsertMenu(fonts, -1);
    InsertMenu(sizes, -1);
    popup_title(d, prefFont, fonts, chosen);
    popup_title(d, prefSize, sizes, size_choice);
    snprintf(b, sizeof b, "%d", columns);
    dialog_text(d, prefCols, b);
    snprintf(b, sizeof b, "%d", visible + 1);
    dialog_text(d, prefRows, b);
    SetControlValue(dialog_control(d, prefReverse), inverse);
    SetControlValue(dialog_control(d, prefFill), filled);
    SetControlValue(dialog_control(d, prefDrag), drag_live);
    popup_title(d, prefScroll, lines, cap);
    popup_title(d, prefKey, controls, ctrl);
    pref_open(d);
    while (item != 2) {
        ModalDialog(pref_key_filter, &item);
        if (item >= prefTerminal && item <= prefServices) {
            pref_switch(d, item);
            if (item == prefShell)
                pref_shell_summary(d, selected_prompt, selected_startup_mode,
                                   selected_startup_path);
            continue;
        }
        if (item == prefFTP) {
            if (cli_service_enabled_slot(FTP_SLOT)) {
                /* Stopping must work even when a second CLX image will not fit. */
                ClariceFTPSettings request = {0};
                if (app_ftp_settings(&request) == 1 && cli_service_stop_slot(FTP_SLOT))
                    SysBeep(1);
            } else
                service_preferences(d, "/bin/ftpd --preferences");
            SetPort(d);
            pref_server_state(d);
        }
        if (item == prefTelnet || item == prefSerial) {
            service_preferences(d, item == prefTelnet ? "/bin/telnetd --preferences"
                                                      : "/bin/seriald --preferences");
            SetPort(d);
            pref_server_state(d);
        }
        if (item == prefEdit || item == prefChange) {
            if (item == prefEdit)
                prompt_window(selected_prompt);
            else
                startup_folder_window(&selected_startup_mode, selected_startup_path);
            SetPort(d);
            pref_shell_summary(d, selected_prompt, selected_startup_mode, selected_startup_path);
        }
        if (item == prefReverse || item == prefFill || item == prefDrag) {
            ControlHandle c = dialog_control(d, item);
            SetControlValue(c, !GetControlValue(c));
        }
        if (item == prefFont) {
            int next_chosen = dialog_popup(d, prefFont, fonts, chosen);
            if (next_chosen == chosen)
                continue;
            short id;
            GetMenuItemText(fonts, next_chosen, name);
            int next_size = 1;
            MenuHandle next_sizes =
                installed_font(name, &id)
                    ? font_size_menu(id, font_menu_size(sizes, size_choice), &next_size)
                    : 0;
            if (!next_sizes) {
                SysBeep(1);
                continue;
            }
            DeleteMenu(211);
            font_menu_dispose(sizes);
            sizes = next_sizes;
            InsertMenu(sizes, -1);
            chosen = next_chosen;
            size_choice = next_size;
            popup_title(d, prefFont, fonts, chosen);
            popup_title(d, prefSize, sizes, size_choice);
        }
        if (item == prefSize) {
            size_choice = dialog_popup(d, prefSize, sizes, size_choice);
            popup_title(d, prefSize, sizes, size_choice);
        }
        if (item == prefScroll) {
            cap = dialog_popup(d, prefScroll, lines, cap);
            popup_title(d, prefScroll, lines, cap);
        }
        if (item == prefKey) {
            ctrl = dialog_popup(d, prefKey, controls, ctrl);
            popup_title(d, prefKey, controls, ctrl);
        }
        if (item == 1) {
            char cols[256], rows[256];
            short id;
            dialog_read(d, prefCols, cols);
            dialog_read(d, prefRows, rows);
            GetMenuItemText(fonts, chosen, name);
            int n = font_menu_size(sizes, size_choice), count = preference_number(cols),
                rowcount = preference_number(rows);
            if (!installed_font(name, &id) || n < 6 || n > 24 || count < 1 || rowcount < 1) {
                pref_switch(d, prefTerminal);
                SelectDialogItemText(d, count < 1 ? prefCols : prefRows, 0, 32767);
                StopAlert(141, 0);
                continue;
            }
            int want_fill = GetControlValue(dialog_control(d, prefFill)),
                dark = GetControlValue(dialog_control(d, prefReverse)),
                selected_drag_live = GetControlValue(dialog_control(d, prefDrag));
            int change_grid = count != columns || rowcount != visible + 1;
            if (change_grid && want_fill == filled && id == font_id && n == font_size &&
                same_grid(count, rowcount, cell_w, line_h))
                change_grid = 0;
            if (!change_grid && id == font_id && n == font_size && want_fill == filled &&
                dark == inverse && retained == history_sizes[cap - 1] && control_mode == ctrl - 1) {
                font_dialog_dispose(d, fonts, sizes);
                if (strcmp(selected_prompt, prompt_format) ||
                    startup_mode != selected_startup_mode ||
                    strcmp(startup_path, selected_startup_path) ||
                    drag_live != selected_drag_live) {
                    startup_mode = selected_startup_mode;
                    strcpy(startup_path, selected_startup_path);
                    strcpy(prompt_format, selected_prompt);
                    prompt_dirty = dirty = 1;
                    drag_live = selected_drag_live;
                    save_preferences();
                } else
                    unchanged_preferences();
                return;
            }
            Ptr storage = prepare_history(history_sizes[cap - 1]);
            if (!storage) {
                pref_switch(d, prefTerminal);
                ParamText((const unsigned char *)"\pInsufficient memory for that much scrollback.",
                          0, 0, 0);
                StopAlert(151, 0);
                continue;
            }
            SetPort(win);
            TextFont(id);
            TextSize(n);
            FontInfo f;
            GetFontInfo(&f);
            int width = CharWidth('M'), fixed = 1;
            for (int c = 32; c < 127; c++)
                if (CharWidth(c) != width)
                    fixed = 0;
            if (!fixed)
                width = f.widMax;
            if (width < 1)
                width = 6;
            int height = f.ascent + f.descent + f.leading;
            if (height < 1)
                height = 12;
            TextFont(font_id);
            TextSize(font_size);
            font_dialog_dispose(d, fonts, sizes);
            Point previous = {0, 0};
            LocalToGlobal(&previous);
            int was_filled = filled;
            Rect saved = normal_bounds;
            if (filled && !want_fill && !change_grid)
                set_fill_window();
            if (change_grid) {
                grid_window(count, rowcount, width, height);
                want_fill = 0;
            }
            font_id = id;
            font_size = n;
            if (want_fill && !filled)
                set_fill_window();
            if (!font_layout()) {
                if (storage != (Ptr)text)
                    DisposePtr(storage);
                filled = was_filled;
                normal_bounds = saved;
                MoveWindow(win, previous.h, previous.v, 1);
                return;
            }
            if (change_grid)
                filled = 0;
            accept_history(storage, history_sizes[cap - 1]);
            inverse = dark;
            control_mode = ctrl - 1;
            drag_live = selected_drag_live;
            startup_mode = selected_startup_mode;
            strcpy(startup_path, selected_startup_path);
            strcpy(prompt_format, selected_prompt);
            prompt_dirty = dirty = 1;
            if (current_line - retained + 1 > oldest_line)
                oldest_line = current_line - retained + 1;
            /* Closing a dialog invalidates only its former rectangle. Font/theme changes
      affect the entire terminal, including text outside that update region. */
            InvalRect(&win->portRect);
            save_preferences();
            return;
        }
    }
    /* Window Manager invalidation restores only the covered area on Cancel. */
    font_dialog_dispose(d, fonts, sizes);
}

int app_preferences(int argc, char **argv) {
    char b[256];
    if (argc == 1) {
        unsigned char name[256];
        GetFontName(font_id, name);
        if (name[0] > 31)
            name[0] = 31;
        name[name[0] + 1] = 0;
        snprintf(b, sizeof b, "Font %.31s, %d point; %d columns x %d rows\nColours %s\n", name + 1,
                 font_size, columns, visible + 1, inverse ? "white on black" : "black on white");
        term_puts(b);
        snprintf(
            b, sizeof b,
            "Scrollback %d lines; rendering automatic\nControl key: %s (physical Control always works)\n",
            retained, control_name(control_mode));
        term_puts(b);
        term_puts(drag_live ? "Scrollbar dragging: live redraw\n"
                            : "Scrollbar dragging: redraw on release\n");
        term_puts("Startup folder: ");
        term_puts(startup_mode == PREFS_STARTUP_HOME ? "/home" : startup_path);
        term_puts(" (local launch; /etc/profile may override)\n");
        return 0;
    }

    if (!strcmp(argv[1], "window")) {
        preferences_window();
        return 0;
    }
    if (!strcmp(argv[1], "fonts")) {
        MenuHandle m = GetMenuHandle(132);
        short i;
        for (i = 1; i <= CountMItems(m); i++) {
            unsigned char name[256];
            GetMenuItemText(m, i, name);
            term_write((char *)name + 1, name[0]);
            term_puts("\n");
        }
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "drag")) {
        int selected;
        if (!strcmp(argv[2], "live"))
            selected = 1;
        else if (!strcmp(argv[2], "release"))
            selected = 0;
        else
            return 2;
        if (drag_live == selected)
            return unchanged_preferences();
        drag_live = selected;
        save_preferences();
        return preferences_unsaved ? 1 : 0;
    }
    if (argc == 3 && !strcmp(argv[1], "startup")) {
        int mode = !strcmp(argv[2], "home") ? PREFS_STARTUP_HOME : PREFS_STARTUP_CUSTOM;
        if (mode == PREFS_STARTUP_CUSTOM &&
            (strlen(argv[2]) >= sizeof startup_path || shell_startup_directory(argv[2], 0, 0, 0))) {
            term_puts("Use an existing absolute startup folder, at most 255 bytes.\n");
            return 2;
        }
        if (startup_mode == mode && (mode == PREFS_STARTUP_HOME || !strcmp(startup_path, argv[2])))
            return unchanged_preferences();
        startup_mode = mode;
        if (mode == PREFS_STARTUP_CUSTOM)
            strcpy(startup_path, argv[2]);
        save_preferences();
        return preferences_unsaved ? 1 : 0;
    }
    Point previous = {0, 0};
    SetPort(win);
    LocalToGlobal(&previous);
    if (!strcmp(argv[1], "fill")) {
        if (!fill_window())
            return 1;
    } else if (argc == 3 && !strcmp(argv[1], "font")) {
        unsigned char name[256];
        short id;
        pstr(name, argv[2]);
        if (!installed_font(name, &id)) {
            term_puts("Font is not installed. Use prefs fonts.\n");
            return 2;
        }
        short chosen = id;
        int size = font_native_selection(&chosen, font_size, 0);
        if (!size || chosen != id) {
            term_puts("Font has no native monospaced bitmap size.\n");
            return 2;
        }
        if (id == font_id && size == font_size)
            return unchanged_preferences();
        font_id = id;
        font_size = size;
    } else if (argc == 3 && !strcmp(argv[1], "size")) {
        int size = preference_number(argv[2]);
        if (size < 6 || size > 24)
            return 2;
        short id = font_id;
        size = font_native_selection(&id, size, 0);
        if (!size)
            return 2;
        if (size == font_size && id == font_id)
            return unchanged_preferences();
        font_id = id;
        font_size = size;
    } else if (argc == 3 && !strcmp(argv[1], "colours")) {
        int dark;
        if (!strcmp(argv[2], "dark"))
            dark = 1;
        else if (!strcmp(argv[2], "light"))
            dark = 0;
        else
            return 2;
        if (dark == inverse)
            return unchanged_preferences();
        inverse = dark;
    } else if (argc == 3 && !strcmp(argv[1], "control")) {
        int k = control_parse(argv[2]);
        if (k < 0)
            return 2;
        if (k == control_mode)
            return unchanged_preferences();
        control_mode = k;
    } else if (argc == 3 && !strcmp(argv[1], "scrollback")) {
        int n = preference_number(argv[2]);
        if (n != 32 && n != 64 && n != 128 && n != 256 && n != 512)
            return 2;
        if (n == retained)
            return unchanged_preferences();
        Ptr storage = prepare_history(n);
        if (!storage) {
            term_puts("Insufficient memory for scrollback.\n");
            return 1;
        }
        accept_history(storage, n);
        if (current_line - retained + 1 > oldest_line)
            oldest_line = current_line - retained + 1;
        scrollback = 0;
    }

    else if (!strcmp(argv[1], "cache") || !strcmp(argv[1], "renderer")) {
        term_puts("Rendering is selected automatically.\n");
        return 2;
    } else if (argc == 3 && (!strcmp(argv[1], "columns") || !strcmp(argv[1], "rows"))) {
        int n = preference_number(argv[2]);
        if (n < 1)
            return 2;
        if (n == (!strcmp(argv[1], "columns") ? columns : visible + 1) ||
            same_grid(!strcmp(argv[1], "columns") ? n : columns,
                      !strcmp(argv[1], "rows") ? n : visible + 1, cell_w, line_h))
            return unchanged_preferences();
        grid_window(!strcmp(argv[1], "columns") ? n : columns,
                    !strcmp(argv[1], "rows") ? n : visible + 1, cell_w, line_h);
    } else {
        term_puts(
            "prefs [window | fonts | font name | size 6..24 | colours dark/light | control control/option/command | scrollback 32/64/128/256/512 | drag live/release | columns N | rows N | fill | startup home/path]\n");
        return 2;
    }
    /* Grid-only changes reuse the existing font glyphs, as manual resizing does. */
    if (!strcmp(argv[1], "columns") || !strcmp(argv[1], "rows")) {
        if (!layout()) {
            MoveWindow(win, previous.h, previous.v, 1);
            return 1;
        }
        filled = 0;
    } else if (!font_layout())
        return 1;
    SetPort(win);
    InvalRect(&win->portRect);
    save_preferences();
    term_present();
    /* The forced visible repaint is complete; do not paint it again on updateEvt. */
    ValidRect(&win->portRect);
    return preferences_unsaved ? 1 : 0;
}
/* Busy-command checkpoint. It may dispatch events and request a paint;
 * term_present below only paints. Do not make presentation recursively execute
 * queued shell commands or treat this checkpoint as a preemptive scheduler.
 */
int app_yield(void) {
#ifdef CLARICE_AWK_WORKER
    extern int awk_worker_poll(void);
    return awk_worker_poll();
#endif
#ifdef CLARICE_OFFLINE_INSTALLER
    return installer_poll();
#endif
    shell_service_poll(0);
    EventRecord ev;
    unsigned long now = TickCount();
    if (now - last_yield < 2)
        return (shell_session_active() ? shell_session_cancelled() : cancelled) || done;
    int ui = shell_session_ui_begin();
    unsigned long t = TickCount();
    for (int i = 0; i < 16 && !cancelled && !done; i++) {
        if (!WaitNextEvent(everyEvent, &ev, 0, 0))
            break;
        handle(&ev);
    }
    event_ticks += TickCount() - t;
    if (dirty && TickCount() - last_paint >= output_paint_ticks) {
        draw();
    }
    last_yield = TickCount();
    activity_tick(last_yield);
    shell_session_ui_end(ui);
    return (shell_session_active() ? shell_session_cancelled() : cancelled) || done;
}
/* Let cleanup commands yield normally after a local Ctrl+C or Command-period.
 * Restore the pending cancellation as the script unwinds. A second interrupt
 * still stops the handler. Never resume after shutdown or input rejection. */
int app_trap_interrupt(int handling) {
    if (shell_session_active() || done || input_blocked || !interrupted || (handling && !cancelled))
        return 0;
    cancelled = !handling;
    return 1;
}

/* Only move forward in the transcript. Repositioning into older output
 * would turn saved history into a writable screen. */
int app_terminal_position(int row, int col) {
    long first = current_line - visible;
    if (first < oldest_line)
        first = oldest_line;
    long dest = first + row;
    if (dest < current_line || row < 0 || row > visible || col < 0 || col >= columns)
        return 1;
    scrollback = last_cr = 0;
    while (current_line < dest)
        newline();
    char *line = text[current_line & history_mask];
    line[TERM_LAYOUT] = TERM_POSITIONED;
    size_t n = strlen(line);
    if (n < (size_t)col)
        memset(line + n, ' ', col - n);
    out_col = col;
    dirty = 1;
    return 0;
}

void app_terminal_mode(unsigned mode) {
    /* Never reintroduce bytes from a hidden record at the prompt. */
    if (tty_mode & CLARICE_NO_ECHO) {
        memset(tty_buffer, 0, sizeof tty_buffer);
        tty_count = tty_offset = 0;
    }
    tty_mode = mode;
}

/* Fixed 1 KiB queue, EOF on Ctrl-D, cancellable in either input mode. */
int app_terminal_available(void) {
    return win && !done;
}

long app_terminal_read(void *data, unsigned long count) {
    if (!count)
        return 0;
    if (tty_offset >= tty_count) {
        EventRecord ev;
        tty_count = tty_offset = tty_ready = 0;
        input[0] = 0;
        cursor = 0;
        tty_reading = 1;
        scrollback = 0;
        activity_hide();
        dirty = 1;
        while (!tty_ready && !cancelled && !done) {
            shell_service_poll(0);
            if (dirty)
                draw();
            if (WaitNextEvent(everyEvent, &ev, 6, 0))
                handle(&ev);
        }
        tty_reading = 0;
        dirty = 1;
        if (cancelled || done) {
            input[0] = 0;
            cursor = 0;
            return -1;
        }
    }
    unsigned long n = tty_count - tty_offset;
    if (n > count)
        n = count;
    memcpy(data, tty_buffer + tty_offset, n);
    tty_offset += n;
    return n;
}
/* Even after cancellation, yield one event-loop tick for native I/O teardown. */
int cli_pause_ticks(unsigned long ticks) {
    EventRecord ev;
    unsigned long start = TickCount();
    while (TickCount() - start < ticks) {
        int interrupted = app_yield();
        int ui = shell_session_ui_begin();
        if (dirty)
            draw();
        if (WaitNextEvent(everyEvent, &ev, 1, 0))
            handle(&ev);
        shell_session_ui_end(ui);
        if (interrupted)
            return 1;
    }
    return 0;
}
/* Presentation does not service events: only app_yield advances last_yield. */
void term_present(void) {
    int ui = shell_session_ui_begin();
    if (dirty)
        draw();
    shell_session_ui_end(ui);
}
/* Fixed queue, replayed only by the outer event loop: no recursive execute. */
static unsigned char ahead_keys[LINE_CAP];
static unsigned short ahead_mods[LINE_CAP];
static unsigned int ahead_head, ahead_count;
static int remote_pending;
/* Completion yields through the existing event pump. Ordinary queued input
   cancels the scan and is replayed by the outer loop, never recursively. */
int app_completion_poll(void) {
    if (app_yield())
        return 1;
    /* Extra Tabs belong to the same query. Finish this display before the outer
     * loop replays them; an actual edit still interrupts promptly. */
    for (unsigned int i = 0; i < ahead_count; i++)
        if (ahead_keys[(ahead_head + i) % LINE_CAP] != 9)
            return 1;
    return 0;
}

int app_completion_more(void) {
    if (app_completion_poll())
        return 0;
    completion_wait = 1;
    term_puts("\nMore matches? [y/N] ");
    term_present();
    while (completion_wait == 1 && !cancelled && !done && !ahead_count) {
        EventRecord ev;
        if (WaitNextEvent(everyEvent, &ev, 1, 0))
            handle(&ev);
    }
    int yes = completion_wait == 2 && !cancelled && !done && !ahead_count;
    completion_wait = 0;
    term_puts("\n");
    return yes;
}

#define PASTED_KEY 0x8000
static void copy_selection(void) {
    char b[ROWS * COLS];
    long n = 0;
    int a = select_start < select_end ? select_start : select_end,
        z = select_start > select_end ? select_start : select_end, i;
    /* An empty selection must leave the shared Macintosh scrap intact. */
    if (a < 0 || z <= a)
        return;
    for (i = a; i < z && i < (visible + 1) * columns; i++) {
        char c = last_screen[i / columns][i % columns];
        /* Zero cells pad the display. Explicit spaces belong to the text. */
        if (c)
            b[n++] = c;
        if (i % columns == columns - 1 && last_screen[i / columns][COLS - 2])
            b[n++] = '\r';
    }
    if (n && (ZeroScrap() != noErr || PutScrap(n, 'TEXT', b) != noErr))
        SysBeep(1);
}

static void insert_char(unsigned char c) {
    size_t n = strlen(input);
    if (input_blocked)
        return;
    if (n >= LINE_CAP - 1) {
        input_fail("command exceeds 1023 bytes");
        return;
    }
    memmove(input + cursor + 1, input + cursor, n - cursor + 1);
    input[cursor++] = (char)c;
    dirty = 1;
}
/* Validate the complete paste before changing the line. Newlines are retained
   (CR/CRLF normalized), never submitted as Return events. */
static void paste(void) {
    if (input_blocked)
        return;
    if (editor_screen || serial_input || tty_reading || paging || activity_interactive) {
        SysBeep(1);
        return;
    }
    Handle h = NewHandle(0);
    long off = 0, n, used = 0;
    size_t old = strlen(input);
    if (!h) {
        input_fail("clipboard allocation failed");
        return;
    }
    n = GetScrap(h, 'TEXT', &off);
    if (n < 0) {
        DisposeHandle(h);
        input_fail("clipboard text unavailable");
        return;
    }
    HLock(h);
    int bad = 0;
    for (long i = 0; i < n; i++) {
        unsigned char c = (unsigned char)(*h)[i];
        if (c == '\r') {
            if (i + 1 < n && (*h)[i + 1] == '\n')
                i++;
            c = '\n';
        }
        if ((c < 32 && c != '\n' && c != '\t') || c == 127) {
            bad = 1;
            break;
        }
        used++;
    }
    if (bad || used > (long)(busy ? LINE_CAP - ahead_count : LINE_CAP - 1 - old)) {
        HUnlock(h);
        DisposeHandle(h);
        input_fail(bad ? "clipboard contains unsupported control bytes"
                       : "paste exceeds 1023-byte command limit");
        return;
    }
    used = 0;
    for (long i = 0; i < n; i++) {
        unsigned char c = (unsigned char)(*h)[i];
        if (c == '\r') {
            if (i + 1 < n && (*h)[i + 1] == '\n')
                i++;
            c = '\n';
        }
        (*h)[used++] = c;
    }
    if (busy) {
        for (long i = 0; i < used; i++) {
            unsigned at = (ahead_head + ahead_count++) % LINE_CAP;
            ahead_keys[at] = (unsigned char)(*h)[i];
            ahead_mods[at] = PASTED_KEY;
        }
        HUnlock(h);
        DisposeHandle(h);
        return;
    }
    selection_clear();
    scrollback = 0;
    memmove(input + cursor + used, input + cursor, old - cursor + 1);
    memcpy(input + cursor, *h, used);
    cursor += used;
    dirty = 1;
    HUnlock(h);
    DisposeHandle(h);
}

static void history_move(int direction) {
    char b[LINE_CAP];
    if (!history_back)
        strcpy(saved_input, input);
    if (direction < 0) {
        if (history_get(history_back + 1, b)) {
            history_back++;
            strcpy(input, b);
        }
    } else if (history_back > 0) {
        history_back--;
        if (!history_back)
            strcpy(input, saved_input);
        else if (history_get(history_back, b))
            strcpy(input, b);
    }
    cursor = strlen(input);
    dirty = 1;
}

static void do_search(void) {
    char b[LINE_CAP];
    int k;
    busy = 1;
    cancelled = 0;
    k = history_search(search, search_back ? search_back + 1 : 1, b);
    busy = 0;
    if (k) {
        search_back = k;
        strcpy(input, b);
        cursor = strlen(input);
    }
    dirty = 1;
}

/* Any lost application-owned input poisons the pending submission. Return and
   queued suffixes cannot execute it; an explicit interrupt resets the latch. */
static void input_fail(const char *reason) {
    if (input_blocked)
        return;
    input_blocked = 1;
    input[0] = continued[0] = 0;
    cursor = continuing = 0;
    ahead_head = ahead_count = 0;
    if (busy || tty_reading)
        cancelled = 1;
    term_puts("\nInput rejected: ");
    term_puts(reason);
    term_puts(". Ctrl+C to resume.\n");
    shell_status = 2;
    dirty = 1;
}

/* Reuse the idle typeahead storage while serial owns keyboard input. */
static int serial_head, serial_count, serial_overflow;
int app_serial_input(int enabled) {
    if (shell_session_active())
        return -1;
    if (enabled && !serial_input) {
        serial_head = ahead_head;
        serial_count = ahead_count;
        serial_overflow = 0;
        ahead_head = ahead_count = 0;
    } else if (!enabled && serial_input) {
        if (serial_overflow)
            input_fail("serial keyboard queue overflow");
        serial_head = serial_count = serial_overflow = 0;
    }
    serial_input = enabled;
    last_cr = 0;
    return 0;
}
/* Separate import lets old runtimes reject remote-tty clients safely. */
int app_serial_tty(int enabled) {
    return app_serial_input(enabled ? 2 : 0);
}

int app_serial_key(void) {
    if (serial_overflow)
        return -2;
    if (!serial_count)
        return -1;
    int c = ahead_keys[serial_head];
    serial_head = (serial_head + 1) % LINE_CAP;
    serial_count--;
    return c;
}
/* Shell words deliberately follow whitespace, not shell quoting syntax. */
static int word_key(unsigned char c, unsigned short mods) {
    return (mods & cmdKey) && !(mods & (ControlKey | optionKey)) &&
           (c == 28 || c == 29 || c == 8 || c == 127);
}

static int word_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

static int word_position(const char *s, int at, int right) {
    if (right) {
        while (s[at] && !word_space(s[at]))
            at++;
        while (s[at] && word_space(s[at]))
            at++;
    } else {
        while (at && word_space(s[at - 1]))
            at--;
        while (at && !word_space(s[at - 1]))
            at--;
    }
    return at;
}
/* Input ownership order matters: canonical read, full-screen editor and busy
 * invocation paths precede idle-shell editing. Shortcuts for the idle shell must
 * not intercept bytes belonging to an editor or a remote/serial application.
 */
static void key(unsigned char c, unsigned short mods) {
    if (!busy && (c != 9 || mods == PASTED_KEY))
        shell_completion_reset();
    if (shell_session_active() && remote_pending) {
        if (ahead_count < LINE_CAP) {
            unsigned at = (ahead_head + ahead_count++) % LINE_CAP;
            ahead_keys[at] = c;
            ahead_mods[at] = mods;
        } else
            input_fail("pending input queue overflow");
        return;
    }
    if (mods == PASTED_KEY && !busy) {
        selection_clear();
        scrollback = 0;
        insert_char(c);
        return;
    }
    int n = strlen(input);
    if (scrollback && !((mods & shiftKey) && (c == 30 || c == 31))) {
        selection_clear();
        scrollback = 0;
        dirty = 1;
    }
    if (paging) {
        if ((mods & shiftKey) && (c == 30 || c == 31)) {
            scrollback += c == 30 ? visible : -visible;
            if (scrollback < 0)
                scrollback = 0;
            if (scrollback > scroll_limit())
                scrollback = scroll_limit();
            dirty = 1;
            return;
        }
        if (c == ' ') {
            page_action = 1;
            return;
        }
        if (c == 13) {
            page_action = 2;
            return;
        }
        if (c == 'q' || c == 'Q') {
            cancelled = 1;
            return;
        }
    }
    if ((mods & ControlKey) && c >= 32 && c < 127)
        c = control_ascii(c);
    if ((mods & cmdKey) && c == '.')
        c = 3;
    if (input_blocked) {
        if (c != 3)
            return;
        input_blocked = 0;
        ahead_head = ahead_count = 0;
    }
    if (completion_wait == 1 && c != 3) {
        if (c == 'y' || c == 'Y') {
            completion_wait = 2;
            return;
        }
        if (c == 'n' || c == 'N' || c == 13 || c == 27) {
            completion_wait = 3;
            return;
        }
        completion_wait = 3; /* Other typing belongs to the command, not the question. */
    }
    if (tty_reading && c != 3) {
        if (tty_mode & CLARICE_BYTE_INPUT) {
            if (c != 4 && !(mods & cmdKey)) {
                tty_buffer[0] = c == 13 ? '\n' : c;
                tty_count = 1;
                if (!(tty_mode & CLARICE_NO_ECHO))
                    term_write(tty_buffer, 1);
            } else if (c != 4)
                return;
            tty_ready = 1;
            return;
        }
        if (tty_mode & CLARICE_NO_ECHO) {
            /* Bypass the visible command buffer, including its edit overlay. */
            if (c == 13 || c == 4) {
                if (c == 13)
                    tty_buffer[tty_count++] = '\n';
                tty_ready = 1;
            } else if (c == 21)
                tty_count = 0;
            else if (c == 8 || c == 127) {
                if (tty_count)
                    tty_count--;
            } else if (c >= 32 && !(mods & cmdKey)) {
                if (tty_count < LINE_CAP - 1)
                    tty_buffer[tty_count++] = c;
                else
                    input_fail("terminal input too long");
            }
            return;
        }
        if (c == 13 || c == 4) {
            if (c == 4 && !n) {
                tty_ready = 1;
                return;
            }
            memcpy(tty_buffer, input, n);
            tty_count = n;
            if (c == 13)
                tty_buffer[tty_count++] = '\n';
            tty_offset = 0;
            term_write(input, n);
            if (c == 13)
                term_puts("\n");
            input[0] = 0;
            cursor = 0;
            tty_ready = 1;
            dirty = 1;
            return;
        }
        if (c == 8 || c == 127) {
            if (cursor) {
                memmove(input + cursor - 1, input + cursor, n - cursor + 1);
                cursor--;
            }
        } else if (c == 21) {
            input[0] = 0;
            cursor = 0;
        } else if (c >= 32 && !(mods & cmdKey))
            insert_char(c);
        dirty = 1;
        return;
    }
    if (editor_screen) {
        if ((mods & cmdKey) && c == 3) {
            interrupted = cancelled = 1;
        } else
            screen_key(c, mods & ControlKey);
        return;
    }
    if (busy) {
        if (c == 3 && (serial_input != 2 || (mods & cmdKey))) {
            interrupted = 1;
            cancelled = 1;
        } else if (serial_input) {
            if (!serial_overflow && serial_count < LINE_CAP) {
                ahead_keys[(serial_head + serial_count) % LINE_CAP] = c;
                serial_count++;
            } else
                serial_overflow = 1;
        } else if (c == 27 || (c == '.' && (mods & cmdKey)))
            cancelled = 1;
        else if (!paging && !activity_interactive && !(tty_mode & CLARICE_NO_ECHO)) {
            if (ahead_count < LINE_CAP) {
                unsigned int at = (ahead_head + ahead_count) % LINE_CAP;
                ahead_keys[at] = c;
                ahead_mods[at] = mods & (shiftKey | ControlKey);
                ahead_count++;
            } else
                input_fail("pending input queue overflow");
        }
        return;
    }
    if (c == 3) {
        char prefix[132];
        prompt_prefix(prefix);
        term_puts(prefix);
        term_puts(input);
        term_puts("^C\n");
        input[0] = saved_input[0] = continued[0] = 0;
        continuing = 0;
        cursor = history_back = searching = search_back = scrollback = 0;
        shell_status = 130;
        dirty = 1;
        return;
    }
    if (mods & cmdKey) {
        if (c == 'q' || c == 'Q') {
            app_quit();
            return;
        }
        if (c == 'c' || c == 'C') {
            copy_selection();
            return;
        }
        if (c == 'v' || c == 'V') {
            paste();
            return;
        }
        if (c == '.') {
            input[0] = 0;
            cursor = 0;
            searching = 0;
            dirty = 1;
            return;
        }
    }
    if (searching) {
        if (c == 13 || c == 27) {
            searching = 0;
            dirty = 1;
            return;
        }
        if (c == 18) {
            do_search();
            return;
        }
        if (c == 8 || c == 127) {
            size_t l = strlen(search);
            if (l)
                search[l - 1] = 0;
        } else if (c >= 32 && strlen(search) < sizeof(search) - 1) {
            size_t l = strlen(search);
            search[l] = c;
            search[l + 1] = 0;
        }
        search_back = 0;
        do_search();
        return;
    }
    /* Raw controls 28..31 have no shell action; only arrow events move history. */
    if ((mods & ControlKey) && c >= 28 && c <= 31)
        return;
    /* Clear only the existing highlight; a click alone changes no pixels. */
    selection_clear();
    if (!((mods & shiftKey) && (c == 30 || c == 31)))
        scrollback = 0;
    if (!dirty)
        input_only = 1;
    switch (c) {
        case 13:
            if (shell_session_active())
                remote_pending = 1;
            else
                execute();
            break;
        case 9: {
            int k;
            busy = completing = 1;
            cancelled = interrupted = 0;
            k = shell_complete(input, &cursor);
            busy = completing = 0;
            dirty = 1;
            if (interrupted) {
                ahead_head = ahead_count = 0;
                key(3, 0);
            } else if (!k)
                SysBeep(1);
            break;
        }
        case 8:
        case 127:
            if (cursor) {
                int start = word_key(c, mods) ? word_position(input, cursor, 0) : cursor - 1;
                memmove(input + start, input + cursor, n - cursor + 1);
                cursor = start;
            }
            break;
        case 1:
            cursor = 0;
            break;
        case 5:
            cursor = n;
            break;
        case 2:
        case 28:
            if (word_key(c, mods))
                cursor = word_position(input, cursor, 0);
            else if (cursor)
                cursor--;
            break;
        case 6:
        case 29:
            if (word_key(c, mods))
                cursor = word_position(input, cursor, 1);
            else if (cursor < n)
                cursor++;
            break;
        case 16:
        case 30:
            if (mods & shiftKey) {
                scrollback += visible;
                if (scrollback > scroll_limit())
                    scrollback = scroll_limit();
            } else
                history_move(-1);
            break;
        case 14:
        case 31:
            if (mods & shiftKey) {
                scrollback -= visible;
                int minimum = scroll_minimum();
                if (scrollback < minimum)
                    scrollback = minimum;
            } else
                history_move(1);
            break;
        case 4:
            if (cursor < n)
                memmove(input + cursor, input + cursor + 1, n - cursor);
            break;
        case 11:
            strcpy(killbuf, input + cursor);
            input[cursor] = 0;
            break;
        case 21:
            memcpy(killbuf, input, cursor);
            killbuf[cursor] = 0;
            memmove(input, input + cursor, n - cursor + 1);
            cursor = 0;
            break;
        case 23: {
            int old = cursor;
            while (cursor && input[cursor - 1] == ' ')
                cursor--;
            while (cursor && input[cursor - 1] != ' ')
                cursor--;
            memcpy(killbuf, input + cursor, old - cursor);
            killbuf[old - cursor] = 0;
            memmove(input + cursor, input + old, n - old + 1);
            break;
        }
        case 25: {
            int i;
            for (i = 0; killbuf[i]; i++)
                insert_char(killbuf[i]);
            break;
        }
        case 18:
            searching = 1;
            search[0] = 0;
            search_back = 0;
            break;
        case 3:
            term_puts("^C\n");
            input[0] = 0;
            cursor = 0;
            shell_status = 130;
            break;
        case 12:
            app_clear();
            break;
        default:
            if (c >= 32)
                insert_char(c);
            break;
    }
    dirty = 1;
}

static int claim_pending_screen(void) {
    unsigned required = 0;
    for (unsigned i = 0; i < ahead_count; i++) {
        unsigned at = (ahead_head + i) % LINE_CAP;
        unsigned char c = ahead_keys[at];
        required += (c >= 28 && c <= 31 && !(ahead_mods[at] & ControlKey)) ? 3 : 1;
    }
    if (required > 128) {
        input_fail("application input queue overflow");
        return -1;
    }
    while (ahead_count) {
        unsigned at = ahead_head;
        ahead_head = (ahead_head + 1) % LINE_CAP;
        ahead_count--;
        screen_key(ahead_keys[at], ahead_mods[at] & ControlKey);
    }
    return 0;
}
/* An unquoted (or double-quoted) final backslash escapes the submitted newline. */
static int continues_line(const char *s) {
    int quote = 0;
    for (; *s; s++) {
        if (*s == '\\' && quote != 1) {
            if (!s[1])
                return 1;
            s++;
            continue;
        }
        if (*s == '\'' && quote != 2)
            quote = quote == 1 ? 0 : 1;
        else if (*s == '"' && quote != 1)
            quote = quote == 2 ? 0 : 2;
    }
    return 0;
}

static void execute(void) {
    char command[LINE_CAP], prefix[132];
    size_t used = strlen(continued), n = strlen(input);
    if (input_blocked)
        return;
    if (used + n >= sizeof command) {
        input_fail("continued command exceeds 1023 bytes");
        return;
    }
    strcpy(command, continued);
    strcat(command, input);
    if (out_col)
        newline();
    prompt_prefix(prefix);
    term_puts(prefix);
    term_puts(input);
    term_puts("\n");
    input[0] = 0;
    cursor = history_back = 0;
    if (continues_line(command)) {
        strcpy(continued, command);
        continued[strlen(continued) - 1] = 0;
        continuing = 1;
        dirty = 1;
        return;
    }
    continued[0] = 0;
    continuing = 0;
    busy = 1;
    cancelled = interrupted = 0;
    dirty = 1;
    /* Echo Return immediately. Avoid switching the scroll thumb to
       output mode and straight back for a command with no visible output.
       Output, damage, a click on the bar or the next prompt will sync it. */
    paint_window(0, 1);
    activity_command = 1;
    activity_interactive = 0;
    activity_output_tick = TickCount();
    nano_submit(command);
    shell_run(command);
    activity_command = 0;
    activity_interactive = 0;
    activity_hide();
    busy = 0;
    if (out_col)
        newline();
    if (interrupted) {
        term_puts("^C\n");
        shell_status = 130;
    }
    dirty = 1;
}

#include "about.inc"
static void selection_extend(int end);

/* Position in the retained transcript, independent of command history. */
static char find_text[64];
static int found_column;

/* A dialog user item redraws the default ring after exposure on System 6. */
static pascal void find_default_ring(DialogPtr d, short item) {
    GrafPtr saved;
    PenState pen;
    short type;
    Handle handle;
    Rect bounds;
    GetPort(&saved);
    SetPort(d);
    GetDialogItem(d, item, &type, &handle, &bounds);
    GetPenState(&pen);
    PenSize(3, 3);
    FrameRoundRect(&bounds, 16, 16);
    SetPenState(&pen);
    SetPort(saved);
}

static void find_transcript(int again) {
    if (!again || !find_text[0]) {
        DialogPtr d = GetNewDialog(146, 0, (WindowPtr)-1);
        if (!d) {
            SysBeep(1);
            return;
        }
        short type;
        Handle handle;
        Rect bounds;
        GetDialogItem(d, 5, &type, &handle, &bounds);
        SetDialogItem(d, 5, type, (Handle)find_default_ring, &bounds);
        dialog_text(d, 4, find_text);
        SelectDialogItemText(d, 4, 0, 32767);
        short item;
        do {
            ModalDialog(script_dialog_key, &item);
            if (item == 1) {
                char value[256];
                dialog_read(d, 4, value);
                TEHandle field = ((DialogPeek)d)->textH;
                if (!value[0] || !field || (unsigned)(*field)->teLength >= sizeof find_text) {
                    SysBeep(1);
                    item = 0;
                } else {
                    strcpy(find_text, value);
                    found_row = -1;
                }
            }
        } while (item != 1 && item != 2);
        DisposeDialog(d);
        SetPort(win);
        if (item == 2)
            return;
    }
    /* Search newest first. A soft wrap continues a match; a hard return ends it. */
    long start = found_row >= oldest_line && found_row <= current_line ? found_row : current_line;
    int limit = start == found_row ? found_column : columns;
    for (long row = start; row >= oldest_line; --row, limit = columns) {
        const char *line = text[row & history_mask];
        for (int x = limit - 1; x >= 0; --x) {
            if (line[x] != find_text[0])
                continue;
            long r = row;
            int c = x, k = 0;
            while (find_text[k]) {
                if (c == columns || !text[r & history_mask][c]) {
                    if (r == current_line || !wrapped[r & history_mask])
                        break;
                    ++r;
                    c = 0;
                }
                if (text[r & history_mask][c] != find_text[k])
                    break;
                ++c;
                ++k;
            }
            if (find_text[k])
                continue;
            found_row = row;
            found_column = x;
            selection_clear();
            long first = viewport_live_first();
            scrollback = first > row ? first - row : 0;
            dirty = 1;
            draw();
            int begin = (row - drawn_first) * columns + x;
            int end = (r - drawn_first) * columns + c;
            if (begin >= 0 && begin < (visible + 1) * columns) {
                select_start = select_end = begin;
                selection_extend(end > (visible + 1) * columns ? (visible + 1) * columns : end);
            }
            return;
        }
    }
    found_row = -1;
    SysBeep(1);
}

static void save_transcript(void) {
    SFReply reply;
    Point where = {40, 30};
    SFPutFile(where, (const unsigned char *)"\pSave retained lines as:",
              (const unsigned char *)"\pTranscript", 0, &reply);
    SetPort(win);
    if (!reply.good)
        return;
    /* Snapshot the logical output before yielding inside the replacement path.
       Unsubmitted input does not belong to the transcript. */
    long bytes = 0;
    for (long r = oldest_line; r <= current_line; ++r)
        bytes += strlen(text[r & history_mask]) + (r < current_line && !wrapped[r & history_mask]);
    Ptr buffer = NewPtr(bytes ? bytes : 1);
    if (buffer) {
        long used = 0;
        for (long r = oldest_line; r <= current_line; ++r) {
            const char *line = text[r & history_mask];
            long n = strlen(line);
            memcpy(buffer + used, line, n);
            used += n;
            if (r < current_line && !wrapped[r & history_mask])
                buffer[used++] = '\r';
        }
        busy = 1;
        cancelled = 0;
        int result = shell_save_transcript(reply.vRefNum, reply.fName, buffer, used);
        busy = 0;
        DisposePtr(buffer);
        if (!result || cancelled) {
            cancelled = 0;
            return;
        }
    }
    ParamText((const unsigned char
                   *)"\pCould not save transcript. Check memory, disk space and the file name.",
              0, 0, 0);
    StopAlert(151, 0);
}

/* Item positions count the separators in the AppendMenu strings below. */
enum {
    fileSaveTranscript = 1,
    fileClearTerminal = 3,
    fileCancelCommand = 4,
    filePreferences = 6,
    fileQuit = 8
};
enum {
    editCopy = 1,
    editPaste = 2,
    editPrevious = 4,
    editNext = 5,
    editSelectAll = 7,
    editFind = 9,
    editFindAgain = 10,
    editReturnToPrompt = 11
};
enum { viewReverse = 1, viewFill = 2, viewStatus = 4 };

static void menu_item_enabled(MenuHandle menu, short item, int enabled) {
    if (!menu)
        return;
    if (enabled)
        EnableItem(menu, item);
    else
        DisableItem(menu, item);
}

static int terminal_editing(void) {
    return !busy && !editor_screen && !tty_reading && !serial_input && !paging;
}

static void update_menus(int inspect_scrap) {
    MenuHandle file = GetMenuHandle(129);
    MenuHandle edit = GetMenuHandle(130);
    MenuHandle view = GetMenuHandle(133);
    int selected = select_start >= 0 && select_end >= 0 && select_start != select_end;
    int editing = terminal_editing();
    int can_paste = !input_blocked && !editor_screen && !serial_input && !tty_reading && !paging &&
                    !activity_interactive;

    menu_item_enabled(GetMenuHandle(128), 1, about_available());
    menu_item_enabled(file, fileSaveTranscript, editing);
    menu_item_enabled(file, fileClearTerminal, !editor_screen);
    menu_item_enabled(file, filePreferences, !busy);

    /* Only a menu click or Command-V needs to consult the system scrap. */
    long offset;
    if (inspect_scrap && can_paste)
        can_paste = GetScrap(NULL, 'TEXT', &offset) > 0;
    menu_item_enabled(edit, editCopy, selected);
    menu_item_enabled(edit, editPaste, can_paste);
    menu_item_enabled(edit, editPrevious, editing && history_available(history_back + 1));
    menu_item_enabled(edit, editNext, editing && history_back > 0);
    menu_item_enabled(edit, editSelectAll, editing);
    menu_item_enabled(edit, editFind, editing);
    menu_item_enabled(edit, editFindAgain, editing && find_text[0]);
    menu_item_enabled(edit, editReturnToPrompt, editing && (scrollback || selected));

    if (view) {
        menu_item_enabled(view, viewReverse, !editor_screen);
        menu_item_enabled(view, viewFill, !editor_screen);
        menu_item_enabled(view, viewStatus, !editor_screen && !busy);
        CheckMenuItem(view, viewReverse, inverse);
        CheckMenuItem(view, viewFill, filled);
    }
}

static void menu(long choice) {
    short id = (short)(choice >> 16), item = (short)choice;
    if (id == 128) {
        if (item == 1) {
            about_window_open();
        } else {
            MenuHandle m = GetMenuHandle(128);
            unsigned char name[256];
            GetMenuItemText(m, item, name);
            OpenDeskAcc(name);
            SetPort(win);
        }
    }
    if (id == 129) {
        if (item == fileSaveTranscript && !busy)
            save_transcript();
        if (item == fileClearTerminal && !editor_screen)
            app_clear();
        if (item == fileCancelCommand)
            key(3, (editor_screen || serial_input == 2) ? cmdKey : 0);
        if (item == filePreferences && !busy) {
            preferences_window();
            HiliteMenu(0);
            return;
        }
        if (item == fileQuit)
            app_quit();
    }
    if (id == 130) {
        if (item == editCopy)
            copy_selection();
        if (item == editPaste)
            paste();
        if (item == editPrevious && !busy)
            history_move(-1);
        if (item == editNext && !busy)
            history_move(1);
        if (!busy && (item == editFind || item == editFindAgain))
            find_transcript(item == editFindAgain);
        if (!busy && item == editReturnToPrompt) {
            selection_clear();
            scrollback = 0;
            dirty = 1;
        }
        if (item == editSelectAll && !busy) {
            /* The inversion updates the visible window and any frame cache.
               Preserve a pending draw without scheduling another full paint. */
            selection_clear();
            select_start = select_end = 0;
            selection_extend((visible + 1) * columns);
            HiliteMenu(0);
            return;
        }
    }
    if (id == 132) {
        unsigned char name[256];
        GetMenuItemText(GetMenuHandle(132), item, name);
        short id;
        GetFNum(name, &id);
        if (id == font_id)
            unchanged_preferences();
        else {
            font_id = id;
            font_layout();
            SetPort(win);
            InvalRect(&win->portRect);
            save_preferences();
        }
    }
    if (id == 133 && !editor_screen) {
        if (item == viewStatus && !busy)
            app_metrics(0);
        if (item == viewReverse || item == viewFill) {
            if (item == viewReverse)
                inverse = !inverse;
            else
                fill_window();
            font_layout();
            SetPort(win);
            InvalRect(&win->portRect);
            save_preferences();
        }
    }
    HiliteMenu(0);
    dirty = 1;
}
/* Moving a fixed selection anchor changes only the interval between the old
   and new endpoints. Invert those pixels once per row; keep an enabled cache
   in sync so later presentation cannot restore the previous highlight. */
static void selection_extend(int end) {
    int a = select_end < end ? select_end : end, z = select_end > end ? select_end : end;
    if (a == z)
        return;
    HideCursor();
    while (a < z) {
        int row = a / columns, left = a % columns;
        /* Consecutive whole rows form a single rectangle. Keep partial
           first and last rows separate, in either drag direction. */
        int rows = left ? 1 : (z - a) / columns;
        if (!rows)
            rows = 1;
        int right = (row + rows) * columns;
        if (right > z)
            right = z;
        Rect r;
        SetRect(&r, TEXT_LEFT + left * cell_w, TEXT_TOP + row * line_h,
                TEXT_LEFT + (right - (row + rows - 1) * columns) * cell_w,
                TEXT_TOP + (row + rows) * line_h);
        SetPort(win);
        InvertRect(&r);
        if (render_mode && frame_pixels) {
            OffsetRect(&r, -TEXT_LEFT, -TEXT_TOP);
            SetPort(&frame_port);
            InvertRect(&r);
        }
        a = right;
    }
    SetPort(win);
    ShowCursor();
    select_end = end;
}

static void selection_clear(void) {
    if (select_start >= 0)
        selection_extend(select_start);
    select_start = select_end = -1;
}

static void selection_begin(int anchor) {
    /* Commit pending content before applying a screen-relative highlight. */
    if (dirty || force_draw)
        draw();
    selection_clear();
    select_start = select_end = anchor;
}

static int cell(Point p) {
    int x = (p.h - TEXT_LEFT) / cell_w, y = (p.v - TEXT_TOP) / line_h;
    if (x < 0)
        x = 0;
    if (x > columns)
        x = columns;
    if (y < 0)
        y = 0;
    if (y >= visible + 1)
        y = visible + 1 - 1;
    return y * columns + x;
}
/* BeginUpdate clips to the invalid region, but the compositors commit their
   complete model. Pending changes therefore need one normal visible-region
   paint after EndUpdate, not a clipped paint that forgets unpainted pixels. */
static void update_window(void) {
    SetPort(win);
    sync_window_geometry();
    int pending = dirty || force_draw;
    BeginUpdate(win);
    if (!pending) {
        Rect damage = (*win->visRgn)->rgnBBox;
        force_draw = dirty = 1;
        paint_window(&damage, 0);
    }
    EndUpdate(win);
    if (pending) {
        force_draw = dirty = 1;
        draw();
    }
}
/* Native event boundary: interpret modifiers here before routing a key to its
 * current owner. keyDown and autoKey deliberately share the same handling.
 */
/* The UI port may have changed while Finder or a desk accessory ran. Select
 * our window's port at native drawing boundaries; do not assume foreground
 * ownership merely because an event was delivered to this application. */
static void handle(EventRecord *ev) {
    if (about_event(ev))
        return;
    if (ev->what == mouseDown || ev->what == activateEvt || ev->what == updateEvt)
        activity_hide();
    WindowPtr clicked;
    switch (ev->what) {
        case mouseDown: {
            short part = FindWindow(ev->where, &clicked);
            if (part == inMenuBar) {
                update_menus(1);
                menu(MenuSelect(ev->where));
            } else if (part == inSysWindow)
                SystemClick(ev, clicked);
            else if (clicked == win) {
                SetPort(win);
                if (part == inDrag) {
                    Rect bounds = qd.screenBits.bounds;
                    bounds.top += 20;
                    DragWindow(win, ev->where, &bounds);
                    save_preferences();
                } else if (part == inGoAway) {
                    if (TrackGoAway(win, ev->where))
                        app_quit();
                } else if (part == inGrow && !editor_screen) {
                    Rect bounds;
                    long size;
                    int maxw, maxh;
                    geometry_limits(&maxw, &maxh);
                    SetRect(&bounds, 180, 100, maxw, maxh);
                    size = GrowWindow(win, ev->where, &bounds);
                    if (size) {
                        fit_window((short)size, (short)(size >> 16));
                        if (layout()) {
                            filled = 0;
                            InvalRect(&win->portRect);
                            save_preferences();
                        }
                    }
                } else if (part == inContent) {
                    if (FrontWindow() != win)
                        SelectWindow(win);
                    else {
                        Point p = ev->where;
                        ControlHandle control;
                        GlobalToLocal(&p);
                        if (busy && history_bar && PtInRect(p, &(*history_bar)->contrlRect))
                            sync_history_bar(0, -1);
                        short hit = FindControl(p, win, &control);
                        if (hit && control == history_bar) {
                            if (hit == inThumb)
                                drag_history(p);
                            else {
                                unsigned long repeat = TickCount() + 12;
                                scroll_action(control, hit);
                                while (StillDown() && !tracking_key_pending()) {
                                    GetMouse(&p);
                                    if (TickCount() >= repeat) {
                                        repeat = TickCount() + 3;
                                        if (TestControl(control, p) == hit) {
                                            unsigned long previous_frames = prepared_scroll_frames;
                                            scroll_action(control, hit);
                                            /* Large moves can still be crossing a refresh
                                               boundary. Shorten only desktop-size prepared
                                               repeats, retaining the initial click delay. */
                                            if (previous_frames != prepared_scroll_frames)
                                                repeat = last_paint +
                                                         (columns <= DEFAULT_COLUMNS && visible < 24
                                                              ? 2
                                                              : 3);
                                            else
                                                repeat = TickCount() + 3;
                                        }
                                    }
                                    SystemTask();
                                }
                            }
                        } else if (paging && p.v >= TEXT_TOP + visible * line_h &&
                                   p.v < TEXT_TOP + (visible + 1) * line_h) {
                            page_action = 1;
                        } else if (!editor_screen && p.v < TEXT_TOP + (visible + 1) * line_h) {
                            selection_begin(cell(p));
                            while (StillDown() && !tracking_key_pending()) {
                                GetMouse(&p);
                                selection_extend(cell(p));
                                SystemTask();
                            }
                            GetMouse(&p);
                            selection_extend(cell(p));
                        }
                    }
                }
            }
            break;
        }
        case keyDown:
        case autoKey: {

            unsigned char c =
                (unsigned char)(ev->message &
                                charCodeMask); /* On the Plus, shifted M0110A arrow packets translate to keypad / and =.
     Normalize their physical codes before character editing; main keyboard
     slash/equal use different codes. ADB machines retain their OS translation. */
            if (system_info.machineType == envMacPlus && (ev->modifiers & shiftKey)) {
                unsigned char code = (ev->message >> 8) & 255;
                if (code == 0x4d)
                    c = 30;
                else if (code == 0x48)
                    c = 31;
            }
            if ((ev->modifiers & cmdKey) && c == '.') {
                key(3, cmdKey);
                break;
            }
            /* Shell-only shortcut, before menu/control substitution; editors and native
    canonical/serial input retain their established modifier handling. */
            if (!busy && !editor_screen && !tty_reading && !searching && !paging &&
                word_key(c, ev->modifiers)) {
                key(c, ev->modifiers);
                break;
            }
            unsigned short mods = ev->modifiers;
            int explicit_control = control_mode == 2 && (mods & cmdKey) && (mods & optionKey);
            if ((mods & cmdKey) && !explicit_control) {
                if (c == 'c' || c == 'C' || c == 'v' || c == 'V' || c == 'a' || c == 'A' ||
                    c == 'h' || c == 'H' || c == 'j' || c == 'J' || c == 's' || c == 'S' ||
                    c == 'f' || c == 'F' || c == 'g' || c == 'G' || c == ',')
                    update_menus(c == 'v' || c == 'V');
                long action = MenuKey(c);
                if (action) {
                    menu(action);
                    break;
                }
                /* A dimmed menu shortcut still belongs to the shell. In Command
                   mode, translating an unavailable Previous Command would erase
                   a character. Command-Option explicitly bypasses this path. */
                if (control_mode != 2 || c == ',' ||
                    (terminal_editing() && (c == 'h' || c == 'H' || c == 'j' || c == 'J' ||
                                            c == 'g' || c == 'G' || c == 'v' || c == 'V')))
                    break;
            }

            if (control_requested(control_mode, mods)) {
                /* Translate with the active keyboard layout, without Option's accented
     characters or dead-key state. No cached resource or permanent buffer. */
                short script = GetScriptManagerVariable(
                    smKeyScript); /* Keep the 16-bit Pascal result in a frame slot: this Retro68 compiler
     otherwise reuses SP+2 after pushing the resource type. */
                volatile short id = GetScriptVariable(script, smScriptKeys);
                Handle map = GetResource('KCHR', id);
                if (map) {
                    uint32_t state = 0;
                    unsigned code = (ev->message >> 8) & 127;
                    unsigned char base = KeyTranslate(*map, code | (mods & shiftKey), &state);
                    if (base)
                        c = base;
                }
                c = control_ascii(c);
                mods = (mods & ~(cmdKey | optionKey)) | ControlKey;
            }

            key(c, mods);
            break;
        }
        case updateEvt:
            if ((WindowPtr)ev->message == win)
                update_window();
            break;
        case activateEvt:
            if ((WindowPtr)ev->message == win) {
                sync_window_geometry();
                background = !(ev->modifiers & activeFlag);
                if (editor_screen)
                    editor_screen->dirty[editor_screen->row] = 1;
                else if (!background) {
                    /* MultiFinder may expose a blank port before it sends
                     * updateEvt. Restore the visible terminal at activation,
                     * before the next slice of a busy command can run. */
                    SetPort(win);
                    force_draw = dirty = 1;
                    draw();
                    ValidRect(&win->portRect);
                    break;
                } else
                    draw_grow_icon();
                dirty = 1;
            }
            break;
        case osEvt:
            if ((ev->message >> 24) == 1) {
                background = !(ev->message & 1);
                dirty = 1;
                if (editor_screen)
                    force_draw = 1;
            }
            break;
        default:
            break;
    }
}
void app_hardware_summary(void (*write_line)(const char *)) {
    ClariceHardware h;
    char line[192], cpu[32], fpu[40], ram[32];
    cli_hardware(&h, sizeof h);
    static const char *cpus[] = {"unknown", "68000", "68010", "68020", "68030", "68040"};
    if (h.cpu < 6)
        strcpy(cpu, cpus[h.cpu]);
    else
        snprintf(cpu, sizeof cpu, "unknown (code %u)", h.cpu);
    if (h.fpu == 0)
        strcpy(fpu, "none");
    else if (h.fpu == 1)
        strcpy(fpu, "68881");
    else if (h.fpu == 2)
        strcpy(fpu, "68882");
    else if (h.fpu == 3)
        strcpy(fpu, "68040");
    else if (h.fpu == -2)
        strcpy(fpu, "present, type unknown");
    else
        strcpy(fpu, "unknown");
    if (h.ram)
        display_size(ram, h.ram);
    else
        strcpy(ram, "unknown");
    if (!h.model_name[0])
        snprintf(h.model_name, sizeof h.model_name, "Macintosh (model %ld)", (long)h.model);
    snprintf(line, sizeof line, "%s | CPU %s | FPU %s\n", h.model_name, cpu, fpu);
    write_line(line);
    snprintf(line, sizeof line, "RAM %s | Display %u x %u, %u-bit\n", ram, h.width, h.height,
             h.depth);
    write_line(line);
    if (h.system)
        snprintf(line, sizeof line, "System %x.%x.%x (reported)\n", h.system >> 8,
                 (h.system >> 4) & 15, h.system & 15);
    else
        strcpy(line, "System version unknown\n");
    write_line(line);
}

static void welcome(void) {
    char line[64];
    snprintf(line, sizeof line, "Clarice - build %lu\n", (unsigned long)CLARICE_UPDATE_BUILD);
    term_puts(line);
    app_hardware_summary(term_puts);
    term_puts("Type help for commands; Tab completes.\n\n");
}
#ifdef CLARICE_OFFLINE_INSTALLER
#include "installer-ui.inc"
#else
static void start_local_shell(void) {
    /* Consume the traditional Finder launch list before a startup script
     * can launch another application. Finder owns the working directory. */
    short message = appOpen, count = 0;
    AppFile document = {0};
    CountAppFiles(&message, &count);
    if (count == 1 && message == appOpen)
        GetAppFiles(1, &document);
    for (short i = count; i > 0; --i)
        ClrAppFiles(i);
    select_startup_directory();
    shell_profile();
    if (count && !done) {
        if (count == 1 && message == appOpen && document.fType == 'TEXT')
            shell_view_document(document.vRefNum, document.fName);
        else
            term_puts("Open one Clarice text file at a time. Printing is unavailable.\n");
        cancelled = 0;
    }
}
#endif
int main(void) {
    Rect r;
    MenuHandle m;
    EventRecord ev;
    int registration_safe = 0;
    unsigned long launch = TickCount();
    busy = 1;
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(0);
    InitCursor();
#ifdef CLARICE_OFFLINE_INSTALLER
    return installer_main(launch);
#endif
    /* Reserve 64 KiB beyond the monochrome Mac default stack before growing the heap. */
    SetApplLimit(LMGetApplLimit() - 65536);
    MaxApplZone();
    MoreMasters();
#ifdef CLARICE_AWK_WORKER
    extern int awk_worker_main(void);
    return awk_worker_main();
#endif
    /* Allocate before any terminal output. A larger scrollback can then give
       back the entire default ring instead of stranding 16.6 KiB under MultiFinder. */
    text = (char (*)[COLS])prepare_history(retained);
    if (!text) {
        ParamText((const unsigned char *)"\pInsufficient memory for terminal history.", 0, 0, 0);
        StopAlert(151, 0);
        return 1;
    }
    wrapped = (unsigned char *)(text + retained);
    SysEnvirons(1, &system_info);
    m = NewMenu(128, (const unsigned char *)"\p\024");
    AppendMenu(m, (const unsigned char *)"\pAbout Clarice;(-");
    AppendResMenu(m, 'DRVR');
    InsertMenu(m, 0);
    m = NewMenu(129, (const unsigned char *)"\pFile");
    AppendMenu(
        m,
        (const unsigned char
             *)"\pSave Transcript.../S;(-;Clear Terminal;Cancel Command/.;(-;Preferences.../,;(-;Quit/Q");
    InsertMenu(m, 0);
    m = NewMenu(130, (const unsigned char *)"\pEdit");
    AppendMenu(
        m,
        (const unsigned char
             *)"\pCopy/C;Paste/V;(-;Previous Command/H;Next Command/J;(-;Select All/A;(-;Find.../F;Find Again/G;Return to Prompt");
    InsertMenu(m, 0);
    m = NewMenu(132, (const unsigned char *)"\pFont");
    AppendResMenu(m, 'FONT');
    InsertMenu(m, -1);
    m = NewMenu(134, (const unsigned char *)"\pScrollback");
    AppendMenu(m, (const unsigned char *)"\p32 lines;64 lines;128 lines;256 lines;512 lines");
    InsertMenu(m, -1);
    m = NewMenu(136, (const unsigned char *)"\pControl key");
    AppendMenu(m, (const unsigned char *)"\pControl only;Option;Command");
    InsertMenu(m, -1);
    m = NewMenu(133, (const unsigned char *)"\pView");
    AppendMenu(m, (const unsigned char *)"\pReverse Colours;Fill Screen;(-;System Status");
    InsertMenu(m, 0);
    DrawMenuBar();
    /* Start at the standard document-frame position; still correct against the
    actual WDEF bounds below (including extensions and nonzero screens). */
    SetRect(&r, 3, menu_bar_height() + 21, 3 + TEXT_LEFT + DEFAULT_COLUMNS * cell_w + 16,
            menu_bar_height() + 285);
    OffsetRect(&r, qd.screenBits.bounds.left, qd.screenBits.bounds.top);
    win = NewWindow(&win_record, &r, (const unsigned char *)"\pClarice", 1, documentProc,
                    (WindowPtr)-1, 1, 0);
    if (!win)
        return 1;
    SetPort(win);
    {
        Rect frame = (*((WindowPeek)win)->strucRgn)->rgnBBox;
        int dx = qd.screenBits.bounds.left + 2 - frame.left,
            dy = qd.screenBits.bounds.top + menu_bar_height() + 2 - frame.top;
        if (dx || dy)
            MoveWindow(win, r.left + dx, r.top + dy, 1);
    }
    /* Let MultiFinder finish the foreground handoff without consuming queued input. */
    WaitNextEvent(0, &ev, 0, 0);
    SetPort(win);
    scroll_region = NewRgn();
    saved_clip = NewRgn();
    transfer_region = NewRgn();
    visible_region = NewRgn();
    OpenPort(&frame_port);
    frame_port.portBits.baseAddr = (Ptr)frame_pixels;
    frame_port.portBits.rowBytes = STRIDE;
    SetRect(&frame_port.portBits.bounds, 0, 0, 512, HEIGHT);
    frame_port.portRect = frame_port.portBits.bounds;
    ClipRect(&frame_port.portRect);
    frame_ready = 1;
    OpenPort(&prompt_port);
    prompt_port.portBits.baseAddr = (Ptr)prompt_pixels;
    prompt_port.portBits.rowBytes = STRIDE;
    SetRect(&prompt_port.portBits.bounds, 0, 0, 512, 64);
    prompt_port.portRect = prompt_port.portBits.bounds;
    ClipRect(&prompt_port.portRect);
    SetPort(win);
    SetRect(&r, win->portRect.right - 15, 0, win->portRect.right + 1, win->portRect.bottom - 14);
    history_bar = NewControl(win, &r, (const unsigned char *)"\p", 1, 0, 0, 0, scrollBarProc, 0);
    {
        int e = shell_init();
        if (e) {
            char text[180];
            unsigned char message[180];
            snprintf(
                text, sizeof text,
                "Cannot open Clarice Data (Mac OS %d). Check the installation locations. No alternate location was created.",
                e);
            pstr(message, text);
            ParamText(message, 0, 0, 0);
            StopAlert(151, 0);
            return 1;
        }
    }
    shell_state_path(prefs_path, "clarice.conf", "Clarice Preferences");
#ifndef CLARICE_OFFLINE_INSTALLER
    load_preferences();
#endif
    if (!font_layout()) {
        ParamText(
            (const unsigned char
                 *)"\pNo usable native monospaced bitmap font. Install Monaco 9 or another fixed-width bitmap font.",
            0, 0, 0);
        StopAlert(151, 0);
        return 1;
    }
    /* Paint through normal history only after the saved font and layout are ready. */
    term_puts("Starting Clarice...\n");
    draw();
    welcome();
    busy = 1;
#ifndef CLARICE_OFFLINE_INSTALLER
    {
        char pending[PATH_CAP];
        unsigned char pn[256];
        short ref;
        shell_state_path(pending, "update.incomplete", 0);
        pstr(pn, pending);
        OSErr marker_error = HOpen(0, 0, pn, fsRdPerm, &ref);
        if (marker_error == fnfErr)
            registration_safe = 1;
        else if (marker_error == noErr) {
            FSClose(ref);
            /* An interrupted update can return to the shell with its
             * marker intact. Leave that installation alone. */
            CInfoPBRec marker;
            /* Keep automatic finalisation out of recall. The same command
             * entered at the prompt still belongs in history. */
            registration_safe = shell_run_unrecorded("clarice update --finish") == 0 &&
                                update_info(pending, &marker) == fnfErr;
        }
    }
    /* An older updater may need a final transfer. Run profiles only once. */
    if (!update_handoff)
        start_local_shell();
#endif
    busy = 0;
    dirty = 1;
    initial_free = FreeMem();
    start_tick = TickCount() - launch;
    last_yield = TickCount();

    /* Drain a bounded batch, then present dirty state once. Typeahead retains
     * key/modifier order; the idle wait yields to other Macintosh applications
     * without imposing that sleep on an already queued key. */
    while (!done) {
        if (remote_pending && !shell_session_active() && !busy && !about_window) {
            remote_pending = 0;
            execute();
        }
        /* About keeps transport/cleanup alive; queued authentication and remote
         * commands resume through this same dispatcher after dismissal. */
        shell_service_poll(!busy && !done && !about_window);
        int serviced = 0;
        for (int i = 0; i < 32 && !done; i++) {
            if (!busy && ahead_count && !about_window) {
                unsigned int at = ahead_head;
                ahead_head = (ahead_head + 1) % LINE_CAP;
                ahead_count--;
                key(ahead_keys[at], ahead_mods[at]);
            } else if (WaitNextEvent(everyEvent, &ev, 0, 0))
                handle(&ev);
            else
                break;
            serviced = 1;
        }
        if (dirty)
            draw();
        about_idle();
        if (serviced || (ahead_count && !about_window))
            continue;
        int ftp_state = shell_ftp_status();
        if (WaitNextEvent(
                everyEvent, &ev,
                ftp_state == SERVICE_CONNECTED || ftp_state == SERVICE_TRANSFERRING ? 1 : 6, 0))
            handle(&ev);
    }
    about_window_close();
    UPDATE_LAUNCH_TRACE("cleanup begin");
    direct_stage_dispose();
    history_cache_dispose();
    glyph_planes_dispose();
    history_shutdown();
    DisposePtr((Ptr)text);
    if (tall_bar_pixels)
        DisposePtr(tall_bar_pixels);
    if (history_bar)
        DisposeControl(history_bar);
    if (frame_ready) {
        ClosePort(&prompt_port);
        ClosePort(&frame_port);
    }
    if (frame_pixels)
        DisposePtr((Ptr)frame_pixels);
    if (transfer_region)
        DisposeRgn(transfer_region);
    if (visible_region)
        DisposeRgn(visible_region);
    if (scroll_region)
        DisposeRgn(scroll_region);
    if (saved_clip)
        DisposeRgn(saved_clip);
    CloseWindow(win);
    if (registration_safe && !update_handoff)
        shell_finish_registration();
    UPDATE_LAUNCH_TRACE("cleanup done");
    if (update_handoff) {
        /* Invocation/stream/history cleanup has completed before transfer launch. */
        int e =
            launch_files ? launch_local(update_handoff, 0) : update_native_launch(update_handoff);
        release_document();
        DisposePtr(update_handoff);
        update_handoff = 0;
        if (e) {
            unsigned char message[160];
            char detail[150];
            snprintf(
                detail, sizeof detail,
                application_handoff
                    ? "Application could not launch (Mac OS %d)."
                    : "Update helper could not launch (Mac OS %d). Original application remains installed.",
                e);
            message[0] = strlen(detail);
            memcpy(message + 1, detail, message[0]);
            ParamText(message, 0, 0, 0);
            StopAlert(151, 0);
        }
    }
    ExitToShell();
    return 0;
}
