/* Shell/runtime translation unit. The included .inc files below share private
 * stream, namespace and invocation state; they are not independent libraries.
 * Keep their include order: later adapters use earlier private helpers/types.
 * Public Core/utility boundaries are declared in sys6.h and clx-imports.inc.
 */
#include "sys6.h"
#include "session.h"
#include "service.h"
#include "remote-settings.h"
static const ClariceSessionIO *session_io;
static int session_exit_requested;
#include <Files.h>
#include <Serial.h>
#include <Devices.h>
#include <Errors.h>
#include <MacMemory.h>
#include <Resources.h>
#include <OSUtils.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include <wctype.h>
#include <wchar.h>
#include <locale.h>
#include <langinfo.h>
#include <strings.h>

char shell_cwd[PATH_CAP];
int shell_status;
unsigned long shell_commands;
static short self_update_resources;
static short output_ref = -1, input_ref = -1, error_ref = -3, history_ref = -1;
static int script_depth;
static int output_error, history_enabled = 1;
static char home_path[PATH_CAP];
static char root_path[PATH_CAP], unix_cwd[PATH_CAP] = "/";
#include "shell-env.inc"
static unsigned long history_count;
static int builtin_help(const char *);
static const char *commands[] = {"clarice", "remote",     "env",         "time",    "command",
                                 "help",    "open",       "appinstall", "scrollbench", "prefs",   "sh",
                                 "test",    "printf",     "true",        "false",   "pwd",
                                 "cd",      "echo",       "export",      "history", "clear",
                                 "status",  "selftest",   "checks",      "exit",    0};
static void pstr(unsigned char *p, const char *s) {
    size_t n = strlen(s);
    if (n > 255)
        n = 255;
    p[0] = (unsigned char)n;
    memcpy(p + 1, s, n);
}
#include "streams.inc"
static void say(const char *s) {
    emit(s, (long)asm_length(s));
}

static const char *env_get(const char *key) {
    struct sh_env *e = env_find(sh_env, key);
    if (e)
        return e->value;
    if (!strcmp(key, "HOME"))
        return "/home";
    if (!strcmp(key, "PWD"))
        return unix_cwd;
    return "";
}

static int shell_relocate_cwd(const char *, const char *, int);
#include "update/locations-native.h"
#include "namespace.inc"
/* GetCatInfo resolves a full pathname but ioVRefNum is an input, not a
   resolved-volume output. Bind it before callers reuse the directory ID. */
static int info(const char *path, CInfoPBRec *pb) {
    unsigned char n[256];
    short vol;
    memset(pb, 0, sizeof *pb);
    int e = cli_native_volume(path, &vol);
    if (e)
        return e;
    pstr(n, path);
    pb->hFileInfo.ioNamePtr = n;
    pb->hFileInfo.ioVRefNum = vol;
    return PBGetCatInfoSync(pb);
}

static int directory(const char *s, short *vol, long *id) {
    char p[PATH_CAP];
    CInfoPBRec pb;
    int e = cli_resolve_info(s, p, 0, &pb);
    if (e)
        return e;
    if (!(pb.hFileInfo.ioFlAttrib & 16))
        return dirNFErr;
    *id = pb.dirInfo.ioDrDirID;
    *vol = pb.dirInfo.ioVRefNum;
    return 0;
}

static int resolve_directory(const char *path, char *native, char *canonical) {
    CInfoPBRec catalog;
    int e = cli_resolve_info(path, native, canonical, &catalog);
    if (e)
        return e;
    if (!(catalog.hFileInfo.ioFlAttrib & 16))
        return dirNFErr;
    size_t length = strlen(native);
    if (length && native[length - 1] != ':') {
        if (length + 1 >= PATH_CAP)
            return bdNamErr;
        native[length++] = ':';
        native[length] = 0;
    }
    return 0;
}

static void apply_directory(const char *native, const char *canonical) {
    strcpy(shell_cwd, native);
    strcpy(unix_cwd, canonical);
    shell_completion_reset();
}

int shell_startup_directory(const char *path, char *canonical, size_t capacity, int apply) {
    char native[PATH_CAP], resolved[PATH_CAP];
    if (!path || !*path || strlen(path) >= PATH_CAP)
        return bdNamErr;
    int native_spelling = !strncmp(path, "native:", 7);
    if (native_spelling) {
        const char *volume = path + 7, *colon = strchr(volume, ':');
        if (!colon || colon == volume || strstr(volume, "::"))
            return bdNamErr;
    } else if (*path != '/')
        return bdNamErr;
    /* Preferences contain pathname bytes, never shell quoting or expansion.
       Native names use literal percent bytes; Unix names quote them as %25. */
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        if (*p < 32 || *p == 127)
            return bdNamErr;
        if (!native_spelling && *p == '%') {
            if (!p[1] || !p[2] || !isxdigit(p[1]) || !isxdigit(p[2]))
                return bdNamErr;
            p += 2;
        }
    }
    int e = resolve_directory(path, native, resolved);
    if (!e)
        e = unix_from_native(native, resolved);
    if (e)
        return e;
    if (canonical && strlen(resolved) >= capacity)
        return bdNamErr;
    if (canonical)
        strcpy(canonical, resolved);
    if (apply)
        apply_directory(native, resolved);
    return 0;
}

static int open_path(const char *s, short perm, short *ref) {
    char p[PATH_CAP];
    unsigned char n[256];
    int e = resolve(s, p);
    if (e)
        return e;
    pstr(n, p);
    return HOpen(0, 0, n, perm, ref);
}
#define dispatch_legacy 0
/* Accept CLX1 native commands and explicitly supported shell scripts. */
static int program_kind_at(const char *path, short volume, long parent, unsigned char *name) {
    short ref;
    char head[96];
    long n = sizeof head - 1;
    int e = HOpen(volume, parent, name, fsRdPerm, &ref);
    if (e)
        return 0;
    e = FSRead(ref, &n, head);
    FSClose(ref);
    if (e && e != eofErr)
        return 0;
    head[n] = 0;
    if (n >= 4 && !memcmp(head, "CLX1", 4))
        return 2;
    if (memchr(head, 0, n))
        return 0;
    if (n >= 2 && head[0] == '#' && head[1] == '!') {
        char *end = strpbrk(head, "\r\n");
        if (!end)
            return 0;
        *end = 0;
        return !strcmp(head + 2, "/bin/sh") || !strcmp(head + 2, "/usr/bin/sh");
    }
    size_t len = strlen(path);
    return len >= 3 && !strcmp(path + len - 3, ".sh");
}

static int program_kind_native(const char *path, const char *native) {
    unsigned char name[256];
    pstr(name, native);
    return program_kind_at(path, 0, 0, name);
}
/* Reuse the resolved path while choosing an executable; no resident cache. */
static int program_kind(const char *path) {
    char native[PATH_CAP];
    if (resolve(path, native))
        return 0;
    return program_kind_native(path, native);
}

static int path_entry(const char **cursor, char *out) {
    while (*cursor) {
        const char *p = *cursor, *end = strchr(p, ':');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        *cursor = end ? end + 1 : 0;
        if (n >= PATH_CAP)
            continue;
        memcpy(out, p, n);
        out[n] = 0;
        if (!n)
            strcpy(out, ".");
        return 1;
    }
    return 0;
}

static int command_path_native(const char *name, char *out, int *kind, char *native) {
    CInfoPBRec pb;
    int rejected = 0;
    if (strchr(name, '/') || !strncmp(name, "native:", 7)) {
        if (strlen(name) >= PATH_CAP)
            return -1;
        strcpy(out, name);
        if (cli_resolve_info(out, native, 0, &pb))
            return 0;
        if (!(pb.hFileInfo.ioFlAttrib & 16)) {
            int k = dispatch_legacy ? program_kind(out) : program_kind_native(out, native);
            if (k) {
                if (kind)
                    *kind = k;
                return 1;
            }
        }
        errsay("command is not an executable command\n");
        return -1;
    }
    const char *p = env_get("PATH");
    while (path_entry(&p, out)) {
        size_t n = strlen(out);
        if (n + strlen(name) + 2 >= PATH_CAP)
            continue;
        strcat(out, "/");
        strcat(out, name);
        if (cli_resolve_info(out, native, 0, &pb))
            continue;
        if (!(pb.hFileInfo.ioFlAttrib & 16)) {
            int k = dispatch_legacy ? program_kind(out) : program_kind_native(out, native);
            if (k) {
                if (kind)
                    *kind = k;
                return 1;
            }
        }
        rejected = 1;
    }
    if (rejected)
        errsay("PATH command found, but it is not an executable command\n");
    return rejected ? -1 : 0;
}
/* Resolution metadata belongs to this selection only, never to a cache. */
static int command_path(const char *name, char *out, int *kind) {
    char native[PATH_CAP];
    return command_path_native(name, out, kind, native);
}

static int stream_input_open(const char *path, short *ref) {
    char native[PATH_CAP], canonical[PATH_CAP];
    unsigned char name[256];
    int e = stream_resolve(path, native, canonical);
    if (e)
        return e;
    int port = serial_device_port(native);
    if (port >= 0)
        return serial_stream_open(port, 0, ref);
    int kind = vstream_kind(canonical);
    if (kind) {
        *ref = -(kind * 4 + 1);
        return 0;
    }
    pstr(name, native);
    return HOpen(0, 0, name, fsRdPerm, ref);
}

static int redirect(const char *s, int append) {
    char p[PATH_CAP], canonical[PATH_CAP];
    unsigned char n[256];
    int e = stream_resolve(s, p, canonical);
    if (e)
        return e;
    int port = serial_device_port(p);
    if (port >= 0)
        return serial_stream_open(port, 1, &output_ref);
    int kind = vstream_kind(canonical);
    if (kind) {
        output_ref = -(kind * 4 + 2);
        return 0;
    }
    pstr(n, p);
    e = HOpen(0, 0, n, fsWrPerm, &output_ref);
    if (e == fnfErr) {
        e = HCreate(0, 0, n, 'S6UX', 'TEXT');
        if (!e)
            e = HOpen(0, 0, n, fsWrPerm, &output_ref);
    }
    if (e) {
        output_ref = -1;
        return e;
    }
    e = append ? SetFPos(output_ref, fsFromLEOF, 0) : SetEOF(output_ref, 0);
    if (e) {
        FSClose(output_ref);
        output_ref = -1;
    }
    return e;
}
/* Fixed-slot disk ring: 128 x 1028 byte records + header. A record is committed by writing its sequence last. */
#define HISTORY_SLOTS 128
#define HISTORY_SLOT (LINE_CAP+4)
static int hist_record(unsigned long seq, char *out, int writing) {
    unsigned long stored = 0;
    long n;
    OSErr e;
    long pos = 8 + (long)((seq - 1) % HISTORY_SLOTS) * HISTORY_SLOT;
    e = writing ? 0 : SetFPos(history_ref, fsFromStart, pos);
    if (e)
        return e;
    if (writing) {
        long size = 0;
        e = GetEOF(history_ref, &size);
        if (e)
            return e;
        if (size < pos + HISTORY_SLOT) {
            e = SetEOF(history_ref, pos + HISTORY_SLOT);
            if (e)
                return e;
        }
        e = SetFPos(history_ref, fsFromStart, pos);
        if (e)
            return e;
        n = 4;
        e = FSWrite(history_ref, &n, &stored);
        if (e || n != 4)
            return e ? e : ioErr;
        n = LINE_CAP;
        e = FSWrite(history_ref, &n, out);
        if (e || n != LINE_CAP)
            return e ? e : ioErr;
        e = SetFPos(history_ref, fsFromStart, pos);
        if (e)
            return e;
        n = 4;
        e = FSWrite(history_ref, &n, &seq);
        if (e)
            return e;
        return n == 4 ? 0 : ioErr;
    }
    n = 4;
    e = FSRead(history_ref, &n, &stored);
    if (e || n != 4 || stored != seq)
        return -1;
    n = LINE_CAP;
    e = FSRead(history_ref, &n, out);
    out[LINE_CAP - 1] = 0;
    if (e)
        return e;
    return n == LINE_CAP ? 0 : ioErr;
}

static void history_add(const char *s) {
    char record[LINE_CAP];
    long n;
    OSErr e;
    unsigned long head[2];
    if (history_ref < 0 || !history_enabled || !s[0] || s[0] == ' ')
        return;
    memset(record, 0, sizeof record);
    strncpy(record, s, sizeof(record) - 1);
    if (hist_record(history_count + 1, record, 1)) {
        term_puts("history: write failed; history disabled\n");
        history_enabled = 0;
        return;
    }
    head[0] = 0x53364831;
    head[1] = history_count + 1;
    e = SetFPos(history_ref, fsFromStart, 0);
    if (!e) {
        n = 8;
        e = FSWrite(history_ref, &n, head);
        if (!e && n != 8)
            e = ioErr;
    }
    if (e) {
        history_enabled = 0;
        term_puts("history: header write failed; history disabled\n");
    } else {
        /* A committed slot is visible only after its header is committed too. */
        history_count = head[1];
    }
}

int history_get(int back, char *out) {
    if (history_ref < 0 || back < 1 || back > HISTORY_SLOTS || (unsigned long)back > history_count)
        return 0;
    return hist_record(history_count - (unsigned long)back + 1, out, 0) == 0;
}

int history_search(const char *needle, int start, char *out) {
    int i;
    for (i = start; i <= HISTORY_SLOTS && (unsigned long)i <= history_count; i++) {
        if (history_get(i, out) && asm_contains(out, needle))
            return i;
        if (app_yield())
            break;
    }
    return 0;
}

void history_shutdown(void) {
    if (history_ref >= 0) {
        FSClose(history_ref);
        history_ref = -1;
        FlushVol(0, 0);
    }
}
#ifdef CLARICE_OFFLINE_INSTALLER
/* No history, profile execution or legacy-report migration for the installer. */
int shell_install_locations(char *core, char *data, int *fixed) {
    InstallLocations p;
    int e = locations_read(&p);
    *fixed = !e;
    if (e == fnfErr)
        e = locations_default(&p);
    if (e)
        return e;
    CInfoPBRec c;
    if (!*fixed) {
        e = info(p.data, &c);
        if (!e)
            *fixed = 1;
        else if (e != fnfErr)
            return e;
    }
    strcpy(core, p.core);
    strcpy(data, p.data);
    return 0;
}

int shell_install_folder(const char *path, short *volume, long *id) {
    char parent[256];
    if (strlen(path) > 255)
        return bdNamErr;
    strcpy(parent, path);
    size_t n = strlen(parent);
    if (n && parent[n - 1] == ':')
        parent[--n] = 0;
    char *leaf = strrchr(parent, ':');
    if (!leaf)
        return bdNamErr;
    leaf[1] = 0;
    int e = update_volume(parent, volume);
    if (e)
        return e;
    CInfoPBRec c;
    e = update_info(parent, &c);
    if (e)
        return e;
    if (!(c.hFileInfo.ioFlAttrib & 16))
        return dirNFErr;
    *id = c.dirInfo.ioDrDirID;
    return 0;
}

int shell_install_choice(short wdref, int data, char *out) {
    WDPBRec wd;
    memset(&wd, 0, sizeof wd);
    wd.ioVRefNum = wdref;
    int e = PBGetWDInfoSync(&wd);
    if (e)
        return e;
    e = locations_directory(wd.ioWDVRefNum, wd.ioWDDirID, out);
    if (e)
        return e;
    const char *leaf = data ? "Clarice Data:" : "Clarice";
    if (strlen(out) + strlen(leaf) > 255)
        return bdNamErr;
    strcat(out, leaf);
    return 0;
}

int shell_install_init(const char *core, const char *data) {
    InstallLocations p;
    strcpy(p.core, core);
    strcpy(p.data, data);
    self_update_resources = CurResFile();
    int e = locations_write(&p);
    if (!e)
        e = namespace_install();
    if (!e) {
        strcpy(shell_cwd, root_path);
        strcpy(home_path, root_path);
    }
    return e;
}
#endif
int shell_init(void) {
    self_update_resources = CurResFile();
    unsigned char vol[256];
    short vr;
    WDPBRec pb;
    unsigned long head[2];
    long n = 8;
    char path[PATH_CAP];
    unsigned char pn[256];
    GetVol(vol, &vr);
    memcpy(shell_cwd, vol + 1, vol[0]);
    shell_cwd[vol[0]] = ':';
    shell_cwd[vol[0] + 1] = 0;
    /* GetVol may return a working-directory reference; resolve its actual volume name. */
    memset(&pb, 0, sizeof pb);
    pb.ioVRefNum = vr;
    pb.ioWDIndex = 0;
    if (!PBGetWDInfoSync(&pb))
        vr = pb.ioWDVRefNum;
    {
        HParamBlockRec vp;
        memset(&vp, 0, sizeof vp);
        vp.volumeParam.ioNamePtr = vol;
        vp.volumeParam.ioVRefNum = vr;
        if (!PBHGetVInfoSync(&vp)) {
            memcpy(shell_cwd, vol + 1, vol[0]);
            shell_cwd[vol[0]] = ':';
            shell_cwd[vol[0] + 1] = 0;
        }
    }
    {
        int e = namespace_install();
        if (e)
            return e;
    }
    strcpy(shell_cwd, root_path);
    strcpy(home_path, root_path);
    migrate_reports();
    env_set("PATH=/bin:/usr/bin");
    shell_state_path(path, "clarice.history", "Clarice History");
    pstr(pn, path);
    {
        int e = HOpen(0, 0, pn, fsRdWrPerm, &history_ref);
        if (e == fnfErr) {
            e = HCreate(0, 0, pn, 'S6UX', 'DATA');
            if (!e)
                e = HOpen(0, 0, pn, fsRdWrPerm, &history_ref);
        }
        if (e)
            history_ref = -1;
    }
    if (history_ref >= 0) {
        if (FSRead(history_ref, &n, head) || n != 8 || head[0] != 0x53364831) {
            SetEOF(history_ref, 0);
            history_count = 0;
        } else
            history_count = head[1];
    } else
        term_puts("History disk unavailable; session remains usable.\n");
    return 0;
}
/* Parser storage has a hard cap; expansion never executes commands. */
static int parse(const char *s, char *buf, char **argv, char **target, int *append) {
    int argc = 0, used = 0, q = 0, active = 0, redirect_pending = 0;
    *target = 0;
    *append = 0;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (!q && (c == ' ' || c == '\t')) {
            if (active) {
                buf[used++] = 0;
                active = 0;
            }
            continue;
        }
        if (!q && (c == '|' || c == '&' || c == ';' || c == '<' || c == '`'))
            return -2;
        if (!q && c == '>') {
            if (active) {
                buf[used++] = 0;
                active = 0;
            }
            if (*target || redirect_pending)
                return -1;
            redirect_pending = 1;
            if (*s == '>') {
                *append = 1;
                s++;
            }
            continue;
        }
        if (!active) {
            if (argc >= MAX_ARGS || used > 2040)
                return -1;
            if (redirect_pending) {
                *target = buf + used;
                redirect_pending = 0;
            } else
                argv[argc++] = buf + used;
            active = 1;
        }
        if (c == '\'' && q != 2) {
            q = q == 1 ? 0 : 1;
            continue;
        }
        if (c == '"' && q != 1) {
            q = q == 2 ? 0 : 2;
            continue;
        }
        if (c == '\\' && q != 1) {
            if (!*s)
                return -1;
            c = (unsigned char)*s++;
        } else if (c == '$' && q != 1) {
            char key[32], num[20];
            const char *value;
            int k = 0, brace = 0;
            if (*s == '(')
                return -2;
            if (*s == '?') {
                s++;
                snprintf(num, sizeof num, "%d", shell_status);
                value = num;
            } else {
                if (*s == '{') {
                    brace = 1;
                    s++;
                }
                while (isalnum((unsigned char)*s) || *s == '_') {
                    if (k >= 31)
                        return -1;
                    key[k++] = *s++;
                }
                key[k] = 0;
                if (brace) {
                    if (*s != '}')
                        return -1;
                    s++;
                }
                if (!k) {
                    c = '$';
                    goto ordinary;
                }
                value = env_get(key);
            }
            if (used + (int)strlen(value) >= 2040)
                return -1;
            strcpy(buf + used, value);
            used += (int)strlen(value);
            continue;
        }
    ordinary:
        if (used >= 2040)
            return -1;
        buf[used++] = (char)c;
    }
    if (q || redirect_pending)
        return -1;
    if (active)
        buf[used++] = 0;
    argv[argc] = 0;
    return argc;
}
static int selftest(void) {
    unsigned long t = TickCount(), n;
    int fail = 0;
    char b[2048], *av[MAX_ARGS + 1], *dst;
    int ap;
    {
        static const char *samples[] = {"",
                                        "a",
                                        "abc",
                                        "abababa",
                                        "0123456789abcdefghijk",
                                        "odd address",
                                        "xxxxxxxxxxxxxxxxxxxxxxxx"};
        unsigned int x, y;
        for (x = 0; x < sizeof samples / sizeof samples[0]; x++)
            for (y = 0; y < sizeof samples / sizeof samples[0]; y++) {
                if (asm_length(samples[x]) != strlen(samples[x]))
                    fail++;
                if (asm_contains(samples[x], samples[y]) != (strstr(samples[x], samples[y]) != 0))
                    fail++;
            }
        for (x = 0; x < sizeof samples / sizeof samples[0]; x++) {
            char odd[80];
            strcpy(odd + 1, samples[x]);
            if (asm_length(odd + 1) != strlen(samples[x]))
                fail++;
        }
    }
    {
        unsigned char src[14], got[56], ref[56];
        int x;
        for (x = 0; x < 14; x++)
            src[x] = (unsigned char)(x * 19);
        memset(got, 0x55, sizeof got);
        memset(ref, 0x55, sizeof ref);
        for (x = 0; x < 14; x++)
            ref[1 + x * 4] = src[x];
        asm_glyph(got + 1, src, 4, 14);
        if (memcmp(got, ref, sizeof got))
            fail++;
    }
    if (!asm_contains("abc", "") || !asm_contains("abc", "bc") || asm_contains("abc", "abcd") ||
        asm_contains("abc", "z"))
        fail++;
    if (parse("echo 'a b' \"\" x\\ y", b, av, &dst, &ap) != 4 || strcmp(av[1], "a b") ||
        strcmp(av[2], "") || strcmp(av[3], "x y"))
        fail++;
    if (parse("echo 'bad", b, av, &dst, &ap) >= 0 || parse("cat a | cat", b, av, &dst, &ap) != -2)
        fail++;
    {
        char line[LINE_CAP] = "ec";
        int pos = 2;
        if (shell_complete(line, &pos) != 1 || strcmp(line, "echo ") || pos != 5)
            fail++;
    }
    for (n = 0; n < 10000; n++) {
        if (!asm_contains("0123456789abcdefghijk", "efgh"))
            fail++;
        if ((n & 255) == 0)
            app_yield();
    }
    {
        char text[128];
        snprintf(text, sizeof text, "selftest: %s; 10000 scans, %lu ticks\n",
                 fail ? "FAIL" : "PASS", (unsigned long)(TickCount() - t));
        say(text);
    }
    return fail ? 1 : 0;
}
#include "port-files.inc"
#include "safe-save.inc"
#include "service.inc"
#include "module.inc"
#include "self-update.inc"
#include "help.inc"
static int run_args(int argc, char **av) {
    int i, status = 0;
    if (!argc)
        return 0;
    shell_commands++;
    if (session_io &&
        (!strcmp(av[0], "prefs") || !strcmp(av[0], "scrollbench") || !strcmp(av[0], "checks") ||
         !strcmp(av[0], "selftest") || (!strcmp(av[0], "status") && argc < 2))) {
        errsay("command requires the local graphical terminal\n");
        return 2;
    }
    if (!strcmp(av[0], "remote")) {
        if (argc == 2 && !strcmp(av[1], "off"))
            status = shell_service_stop() ? 1 : 0;
        else if (argc == 2 && !strcmp(av[1], "status")) {
            shell_service_status(0);
            shell_service_status(1);
        } else {
            say("remote status | off; start with telnetd --no-password --peer IPv4 [--port N]\n");
            status = argc == 1 ? 0 : 2;
        }
    } else if (!strcmp(av[0], "open")) {
        if (argc == 2 && !strcmp(av[1], "--help"))
            return builtin_help("open");
        int first = argc > 1 && !strcmp(av[1], "--") ? 2 : 1;
        if (argc != first + 1 || (first == 1 && av[first][0] == '-')) {
            errsay("usage: open [--] application\n");
            return 2;
        }
        if (session_io) {
            errsay("open requires the local Macintosh terminal\n");
            return 1;
        }
        char path[PATH_CAP];
        CInfoPBRec file;
        int e = cli_resolve_info(av[first], path, 0, &file);
        if (!e && ((file.hFileInfo.ioFlAttrib & 16) || file.hFileInfo.ioFlFndrInfo.fdType != 'APPL')) {
            errsay("open: expected a Macintosh application (APPL)\n");
            return 1;
        }
        if (!e && !file.hFileInfo.ioFlRLgLen) {
            errsay("open: Macintosh application has no resource fork\n");
            return 1;
        }
        if (!e) {
            e = app_open_application(path);
            if (e) {
                errsay("open: could not launch ");
                errsay(av[first]);
                errsay("\n");
                if (!mac_error_description(e))
                    errsay("Check available application memory and whether the application is already open.\n");
            }
        }
        if (e) {
            error("open", e);
            status = 1;
        }
    } else if (!strcmp(av[0], "help"))
        status = help_command(argc, av);
    else if (!strcmp(av[0], "clarice"))
        status = self_update_command(argc, av);
    else if (!strcmp(av[0], "appinstall"))
        status = argc == 2 && !strcmp(av[1], "--help") ? builtin_help("appinstall")
                                                       : appinstall_command(argc, av);
    else if (!strcmp(av[0], "pwd")) {
        say(unix_cwd);
        say("\n");
    } else if (!strcmp(av[0], "echo")) {
        for (i = 1; i < argc; i++) {
            if (i > 1)
                say(" ");
            say(av[i]);
        }
        say("\n");
    } else if (!strcmp(av[0], "cd")) {
        if (argc > 2) {
            errsay("usage: cd [directory]\n");
            return 2;
        }
        char path[PATH_CAP], canonical[PATH_CAP];
        const char *to = argc > 1 ? av[1] : env_get("HOME");
        int e = resolve_directory(to, path, canonical);
        if (e) {
            error("cd", e);
            status = 1;
        } else
            apply_directory(path, canonical);
    }

    else if (!strcmp(av[0], "export")) {
        if (argc == 1) {
            for (struct sh_env *e = sh_env; e; e = e->next) {
                say(e->name);
                say("=");
                say(e->value);
                say("\n");
            }
        }
        for (i = 1; i < argc; i++)
            if (env_set(av[i])) {
                errsay("export: invalid name/value or environment full\n");
                status = 2;
            }
    } else if (!strcmp(av[0], "history")) {
        if (argc > 1 && !strcmp(av[1], "off"))
            history_enabled = 0;
        else if (argc > 1 && !strcmp(av[1], "on"))
            history_enabled = 1;
        else if (argc > 1 && !strcmp(av[1], "clear")) {
            if (history_ref >= 0 && !SetEOF(history_ref, 0))
                history_count = 0;
            else
                status = 1;
        } else {
            char line[LINE_CAP];
            for (i = HISTORY_SLOTS; i >= 1; i--)
                if (history_get(i, line)) {
                    say(line);
                    say("\n");
                    if (app_yield()) {
                        status = 130;
                        break;
                    }
                }
        }
    } else if (!strcmp(av[0], "clear")) {
        if (session_io)
            say("\033[2J\033[H");
        else
            app_clear();
    } else if (!strcmp(av[0], "status") && argc == 2 && !strcmp(av[1], "runtime")) {
        char b[240];
        snprintf(
            b, sizeof b,
            "Runtime: heap=%ld largest=%ld image=%lu ticks=%lu load=%lu owned-peak=%lu remaining=%lu\n",
            FreeMem(), MaxBlock(), module_bytes, module_ticks, module_load_ticks, port_peak,
            port_remaining);
        say(b);
        snprintf(
            b, sizeof b,
            "Loader ticks: read=%lu validate=%lu imports=%lu relocations=%lu prepare=%lu events=%lu (events included above)\n",
            module_read_ticks, module_validate_ticks, module_import_ticks, module_reloc_ticks,
            module_prepare_ticks, module_poll_ticks);
        say(b);
        snprintf(
            b, sizeof b,
            "Verification ticks: mode=%s header=%lu record=%lu payload=%lu metadata=%lu structure=%lu (structure included in relocations)\n",
            module_fast ? "fast" : "full", module_header_ticks, module_record_ticks,
            module_payload_ticks, module_metadata_ticks, module_structure_ticks);
        say(b);
    } else if (!strcmp(av[0], "status")) {
        if (argc > 2 || (argc == 2 && strcmp(av[1], "-h"))) {
            say("usage: status [-h]\n");
            status = 2;
        } else
            app_metrics(argc == 2);
    } else if (!strcmp(av[0], "scrollbench"))
        status = app_scroll_bench(
            argc > 1 && !strcmp(av[1], "cached")   ? 3
            : argc > 1 && !strcmp(av[1], "native") ? 2
                                                   : argc > 1 && !strcmp(av[1], "quick"));
    else if (!strcmp(av[0], "prefs"))
        status = app_preferences(argc, av);
    else if (!strcmp(av[0], "checks"))
        app_run_checks();
    else if (!strcmp(av[0], "selftest"))
        status =
                                                   selftest();
    else if (!strcmp(av[0], "exit"))
        app_quit();
    else {
        say("command not found: ");
        say(av[0]);
        say("\n");
        command_install_hint(av[0]);
        status = 127;
    }
    if (output_error)
        status = 1;
    shell_status = status;
    return status;
}
#include "catalog-prefix.h"
static int classic_catalog_order(short volume) {
    SysEnvRec env;
    HParamBlockRec pb;
    if (SysEnvirons(1, &env) || env.systemVersion < 0x0600 || env.systemVersion >= 0x0700)
        return 0;
    memset(&pb, 0, sizeof pb);
    pb.volumeParam.ioVRefNum = volume;
    return !PBHGetVInfoSync(&pb) && pb.volumeParam.ioVFSID == 0 &&
           pb.volumeParam.ioVSigWord == 0x4244;
}
#include "completion.inc"

#include "sh.inc"
#include "session.inc"

static void complete_functions(Completion *c) {
    int n = 0;
    for (struct sh_function *f = sh_functions; f && !c->stop; f = f->next) {
        if (!(n++ & 7) && app_completion_poll()) {
            c->stop = 2;
            break;
        }
        if (!builtin_name(f->name))
            completion_item(c, f->name);
    }
}

#ifdef CLARICE_OFFLINE_INSTALLER
#include "offline-install.inc"
#include "offline-uninstall.inc"
#endif
