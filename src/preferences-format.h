/* Bounded, non-executable preferences format; shared with host validation. */
#ifndef CLARICE_PREFERENCES_FORMAT_H
#define CLARICE_PREFERENCES_FORMAT_H
#include "control-keys.h"
#define PREFS_TEXT_MAX 2048
#define PREFS_STARTUP_PATH_CAP 256
enum { PREFS_STARTUP_HOME, PREFS_STARTUP_CUSTOM };
struct ClaricePrefs {
    char font[256];
    char prompt[64];
    int size, inverse, retained, width, height, x, y, fill, control, drag_live;
    int startup_mode;
    char startup_path[PREFS_STARTUP_PATH_CAP];
};
static int pref_uint(const char *s) {
    int n = 0;
    if (!*s)
        return -1;
    while (*s) {
        if (*s < '0' || *s > '9' || n > 10000)
            return -1;
        n = n * 10 + *s++ - '0';
    }
    return n;
}
static int pref_prompt_valid(const char *s) {
    size_t n = strlen(s);
    if (!n || n >= sizeof((struct ClaricePrefs *)0)->prompt || s[0] == ' ' || s[n - 1] == ' ')
        return 0;
    for (; *s; ++s)
        if ((unsigned char)*s < 32 || (unsigned char)*s == 127)
            return 0;
    return 1;
}
static char *pref_trim(char *s) {
    char *end;
    while (*s == ' ' || *s == '\t')
        s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t'))
        *--end = 0;
    return s;
}
static int pref_hex_digit(unsigned char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static void pref_startup_path(char *path, const char *hex) {
    size_t length = strlen(hex);
    if ((length & 1) || length / 2 >= PREFS_STARTUP_PATH_CAP)
        return;
    /* Validate first so malformed input cannot replace a valid saved path.
       Hex preserves HFS bytes and spaces without adding preference lines. */
    for (size_t i = 0; i < length; i += 2) {
        int high = pref_hex_digit(hex[i]);
        int low = pref_hex_digit(hex[i + 1]);
        if (high < 0 || low < 0 || (!high && !low))
            return;
    }
    for (size_t i = 0; i < length; i += 2)
        path[i / 2] = (char)((pref_hex_digit(hex[i]) << 4) | pref_hex_digit(hex[i + 1]));
    path[length / 2] = 0;
}

/* Invalid values/unknown keys leave defaults unchanged. CR, LF and CRLF accepted.
   Reject a whole oversized or binary file before changing any settings. */
static int prefs_parse(struct ClaricePrefs *p, char *data, size_t len) {
    if (len > PREFS_TEXT_MAX || memchr(data, 0, len))
        return 0;
    data[len] = 0;
    char *line = data;
    while (*line) {
        char *next = line;
        while (*next && *next != '\n' && *next != '\r')
            next++;
        if (*next)
            *next++ = 0;
        char *key = pref_trim(line), *eq = strchr(key, '=');
        if (*key != '#' && eq) {
            *eq++ = 0;
            key = pref_trim(key);
            char *v = pref_trim(eq);
            int n = pref_uint(v);
            if (!strcmp(key, "font")) {
                size_t k = strlen(v);
                if (k && k < sizeof p->font)
                    memcpy(p->font, v, k + 1);
            } else if (!strcmp(key, "prompt") && pref_prompt_valid(v))
                strcpy(p->prompt, v);
            else if (!strcmp(key, "size") && n >= 6 && n <= 24)
                p->size = n;
            else if (!strcmp(key, "colours")) {
                if (!strcmp(v, "dark"))
                    p->inverse = 1;
                else if (!strcmp(v, "light"))
                    p->inverse = 0;
            } else if (!strcmp(key, "control")) {
                int k = control_parse(v);
                if (k >= 0)
                    p->control = k;
            } else if (!strcmp(key, "drag")) {
                if (!strcmp(v, "live"))
                    p->drag_live = 1;
                else if (!strcmp(v, "release"))
                    p->drag_live = 0;
            } else if (!strcmp(key, "startup")) {
                if (!strcmp(v, "home"))
                    p->startup_mode = PREFS_STARTUP_HOME;
                else if (!strcmp(v, "custom"))
                    p->startup_mode = PREFS_STARTUP_CUSTOM;
            } else if (!strcmp(key, "startup_path_hex"))
                pref_startup_path(p->startup_path, v);
            else if (!strcmp(key, "scrollback") &&
                     (n == 32 || n == 64 || n == 128 || n == 256 || n == 512))
                p->retained = n;
            else if (!strcmp(key, "width") && n >= 180 && n <= 8192)
                p->width = n;
            else if (!strcmp(key, "height") && n >= 100 && n <= 8192)
                p->height = n;
            else if (!strcmp(key, "x") && n >= 0 && n <= 8192)
                p->x = n;
            else if (!strcmp(key, "y") && n >= 0 && n <= 8192)
                p->y = n;
            else if (!strcmp(key, "fill") && (n == 0 || n == 1))
                p->fill = n;
        }
        line = next;
    }
    return 1;
}
static int prefs_format(char *out, size_t cap, const struct ClaricePrefs *p) {
    static const char digits[] = "0123456789abcdef";
    char path_hex[PREFS_STARTUP_PATH_CAP * 2 - 1];
    const char *end = memchr(p->startup_path, 0, sizeof p->startup_path);
    if (!end)
        return -1;
    size_t length = (size_t)(end - p->startup_path);
    for (size_t i = 0; i < length; i++) {
        unsigned char byte = (unsigned char)p->startup_path[i];
        path_hex[i * 2] = digits[byte >> 4];
        path_hex[i * 2 + 1] = digits[byte & 15];
    }
    path_hex[length * 2] = 0;
    return snprintf(out, cap,
                    "# Clarice preferences; read at launch. Values are not shell commands.\n"
                    "control=%s\nfont=%s\nsize=%d\ncolours=%s\nscrollback=%d\ndrag=%s\n"
                    "startup=%s\nstartup_path_hex=%s\nprompt=%s\n"
                    "# Windowed content geometry; columns follow font and width.\n"
                    "width=%d\nheight=%d\nx=%d\ny=%d\nfill=%d\n",
                    control_name(p->control), p->font, p->size, p->inverse ? "dark" : "light",
                    p->retained, p->drag_live ? "live" : "release",
                    p->startup_mode == PREFS_STARTUP_CUSTOM ? "custom" : "home", path_hex,
                    p->prompt, p->width, p->height, p->x, p->y, p->fill);
}
#endif
