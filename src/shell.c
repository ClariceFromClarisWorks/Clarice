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
#include <Multiverse.h>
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
#include "update/locations.h"
/* One native installation root also supplies the shell temporary
   directory. Its size follows the native HFS path in the location record. */
static char root_path[sizeof(((InstallLocations *)0)->data)];
static char unix_cwd[PATH_CAP] = "/";
#include "shell-env.inc"
static unsigned long history_count;
static int builtin_help(const char *);
static int volume_command(int, char **);
#include "shell-builtins.h"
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

/* Read actual geometry independently of editor limits and variable overrides. */
static unsigned terminal_dimension(int rows) {
    long size;
    if (session_io) {
        int op = rows ? CLARICE_SESSION_WIRE_ROWS : CLARICE_SESSION_WIRE_COLUMNS;
        size = cli_remote_wire(op, NULL, 0);
    } else
        size = rows ? app_screen_rows() : app_columns();
    if (size <= 0 || size > 65535)
        return rows ? 24 : 80;
    return (unsigned)size;
}

static const char *env_get(const char *key) {
    struct sh_env *e = env_find(sh_env, key);
    if (e)
        return e->value;
    if (!strcmp(key, "OPTIND") && sh_optoff != OPTIND_UNSET)
        return "1";
    if (!strcmp(key, "HOME"))
        return "/home";
    if (!strcmp(key, "PWD"))
        return unix_cwd;
    if (!env_terminal_default(key))
        return "";
    /* Inbound transports report no terminal type. Geometry alone cannot
     * establish VT100 support. Shell lookups consume the digits immediately. */
    if (*key == 'T')
        return session_io ? "dumb" : "clarice";
    static char dimensions[2][6];
    int rows = *key == 'L';
    snprintf(dimensions[rows], sizeof dimensions[rows], "%u", terminal_dimension(rows));
    return dimensions[rows];
}

static int shell_relocate_cwd(const char *, const char *, int);
#include "update/locations-native.h"
#include "namespace.inc"
#include "sys-directory.h"
/* PBGetCatInfo takes the volume as input. Pass a parent only for a leaf
 * under the directory resolved in this same synchronous lookup. */
static int catalog_info(const char *path, CInfoPBRec *pb, short vol, long parent) {
    unsigned char n[256];
    memset(pb, 0, sizeof *pb);
    pstr(n, path);
    pb->hFileInfo.ioNamePtr = n;
    pb->hFileInfo.ioVRefNum = vol;
    pb->hFileInfo.ioDirID = parent;
    return PBGetCatInfoSync(pb);
}
static int info(const char *path, CInfoPBRec *pb) {
    short vol;
    int e = cli_native_volume(path, &vol);
    if (e) {
        memset(pb, 0, sizeof *pb);
        return e;
    }
    return catalog_info(path, pb, vol, 0);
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
    mount_path_display(unix_cwd);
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
    /* Native readers such as od need a real File Manager reference.
     * Never hand them a virtual stream or map a write to the data fork. */
    int resource = 0;
    int e = perm == fsRdPerm ? stream_resolve(s, p, &resource) : resolve(s, p);
    if (e)
        return e;
    if (device_slot(p) >= 0)
        return permErr;
    pstr(n, p);
    return resource ? HOpenRF(0, 0, n, fsRdPerm, ref) : HOpen(0, 0, n, perm, ref);
}
/* probe_program returns a kind. select_program returns a lookup result
 * (found, missing or rejected) and writes the kind only on success. */
enum { PROGRAM_NONE, PROGRAM_SCRIPT, PROGRAM_CLX, PROGRAM_BUILTIN, PROGRAM_FTP_ALIAS, PROGRAM_AWK };
/* Only execution requests a reference. On a CLX match the caller owns
   the rewound file. Failed seeks fall back to opening it in the loader. */
static int probe_header(const char *path, short volume, long parent, unsigned char *name,
                        short *selected_ref) {
    short ref;
    char head[96];
    long n = sizeof head - 1;
    int e = HOpen(volume, parent, name, fsRdPerm, &ref);
    if (e)
        return PROGRAM_NONE;
    e = FSRead(ref, &n, head);
    int clx = (!e || e == eofErr) && n >= 4 && !memcmp(head, "CLX1", 4);
    if (clx && selected_ref && !SetFPos(ref, fsFromStart, 0)) {
        *selected_ref = ref;
        return PROGRAM_CLX;
    }
    FSClose(ref);
    if (e && e != eofErr)
        return PROGRAM_NONE;
    head[n] = 0;
    if (clx)
        return PROGRAM_CLX;
    if (memchr(head, 0, n))
        return PROGRAM_NONE;
    if (n >= 2 && head[0] == '#' && head[1] == '!') {
        char *end = strpbrk(head, "\r\n");
        if (!end)
            return PROGRAM_NONE;
        /* Classic CR-only input leaves the whole AWK program inside its first
         * comment. Accept only the exact installed interpreter and LF or CRLF. */
        int awk_line = *end == '\n' || end[1] == '\n';
        *end = 0;
        if (awk_line && !strcmp(head + 2, "/bin/awk -f"))
            return PROGRAM_AWK;
        return !strcmp(head + 2, "/bin/sh") || !strcmp(head + 2, "/usr/bin/sh") ? PROGRAM_SCRIPT
                                                                                : PROGRAM_NONE;
    }
    size_t len = strlen(path);
    return len >= 3 && !strcmp(path + len - 3, ".sh") ? PROGRAM_SCRIPT : PROGRAM_NONE;
}

/* No PATH search, link traversal or recursive interpreter lookup. A missing
 * CLX must also hide the script from type and command completion. */
static int probe_program(const char *path, short volume, long parent, unsigned char *name,
                         short *selected_ref) {
    int kind = probe_header(path, volume, parent, name, selected_ref);
    if (kind != PROGRAM_AWK)
        return kind;
    char native[PATH_CAP];
    unsigned char interpreter[256];
    if (native_path("/bin/awk", native))
        return PROGRAM_NONE;
    pstr(interpreter, native);
    if (probe_header("/bin/awk", 0, 0, interpreter, selected_ref) != PROGRAM_CLX)
        return PROGRAM_NONE;
    return PROGRAM_AWK;
}

static int program_kind_at(const char *path, short volume, long parent, unsigned char *name) {
    return probe_program(path, volume, parent, name, NULL);
}
static int program_kind_native(const char *path, const char *native, const CInfoPBRec *entry,
                               short *selected_ref) {
    unsigned char name[256];
    /* The resolver has just inspected this exact leaf, including any
       final link traversal. No parent survives the open. */
    if (entry && entry->hFileInfo.ioVRefNum < 0 && entry->hFileInfo.ioFlParID >= 2) {
        pstr(name, strrchr(native, ':') + 1);
        return probe_program(path, entry->hFileInfo.ioVRefNum, entry->hFileInfo.ioFlParID, name,
                             selected_ref);
    }
    pstr(name, native);
    return probe_program(path, 0, 0, name, selected_ref);
}
/* Completion follows links here. Execution already has the resolved entry. */
static int program_kind(const char *path) {
    char native[PATH_CAP];
    if (resolve(path, native))
        return 0;
    return program_kind_native(path, native, NULL, NULL);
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

/* Report repeated PATH components once without building a command cache. */
static int repeated_directory(const char *path, const char *last) {
    char dir[PATH_CAP], prior[PATH_CAP];
    const char *at = last;
    if (!path_entry(&at, dir))
        return 0;
    while (path && path != last && path_entry(&path, prior))
        if (same_name(prior, dir))
            return 1;
    return 0;
}

static const char *const ftp_aliases[] = {"ftpget", "ftpput", NULL};

/* A resident tool occupies its old PATH position only if its catalog entry
 * is absent. Never bypass a replacement, broken link, or unreadable file.
 * Keep this fallback local to command selection, not general file access. */
static int select_program(char *path, int *kind, char *native, short *selected_ref) {
    CInfoPBRec pb;
    /* Resolve the parent of a relative or dotted spelling normally. The
       final leaf must itself be missing, even if a symlink is dangling. */
    const char *leaf = strrchr(path, !strncmp(path, "native:", 7) ? ':' : '/');
    int direct = leaf && leaf - path == 4 && !strncasecmp(path, "/bin/", 5);
    /* Keep the requested spelling for command -v and argv[0]. Only an
     * absent /bin entry can fall back to the shared, verified FTP module. */
    if (direct && (same_name(leaf + 1, ftp_aliases[0]) || same_name(leaf + 1, ftp_aliases[1])) &&
        !native_path(path, native) && info(native, &pb) == fnfErr) {
        if (cli_resolve_info("/bin/ftp", native, 0, &pb))
            return 0;
        if ((pb.hFileInfo.ioFlAttrib & 16) ||
            program_kind_native("/bin/ftp", native, &pb, selected_ref) != PROGRAM_CLX)
            return -1;
        if (kind)
            *kind = PROGRAM_FTP_ALIAS;
        return 1;
    }
    if (leaf) {
        for (int i = 0; builtins[i].name[0]; i++) {
            const char *name = builtins[i].name;
            if (builtins[i].rank != BUILTIN_PATH || !same_name(leaf + 1, name))
                continue;
            int absent;
            if (direct)
                absent = !native_path(path, native) && info(native, &pb) == fnfErr;
            else {
                char canonical[PATH_CAP];
                absent = !resolve_full(path, native, canonical, 0, &pb, NULL) &&
                         pb.hFileInfo.ioResult == fnfErr && !strncasecmp(canonical, "/bin/", 5) &&
                         same_name(canonical + 5, name);
            }
            if (absent) {
                strcpy(path, "/bin/");
                strcpy(path + 5, name);
                if (kind)
                    *kind = PROGRAM_BUILTIN;
                return 1;
            }
            break;
        }
    }
    if (cli_resolve_info(path, native, 0, &pb))
        return 0;
    if (pb.hFileInfo.ioFlAttrib & 16)
        return -1;
    int k = program_kind_native(path, native, &pb, selected_ref);
    if (!k)
        return -1;
    if (kind)
        *kind = k;
    return 1;
}

/* Share the execution search with queries that need to continue past one hit. */
static int next_program(const char **cursor, const char *name, char *out, int *kind, char *native,
                        int *rejected, const char *start, short *selected_ref) {
    while (*cursor) {
        const char *last = *cursor;
        if (!path_entry(cursor, out))
            break;
        if (start && repeated_directory(start, last))
            continue;
        if (builtin_directory(out))
            continue;
        size_t n = strlen(out);
        if (n + strlen(name) + 2 >= PATH_CAP)
            continue;
        if (out[n - 1] != '/')
            strcat(out, "/");
        strcat(out, name);
        int found = select_program(out, kind, native, selected_ref);
        if (found > 0)
            return 1;
        if (found < 0)
            *rejected = 1;
    }
    return 0;
}

static int command_path_native(const char *name, char *out, int *kind, char *native,
                               short *selected_ref) {
    int rejected = 0;
    if (strchr(name, '/') || !strncmp(name, "native:", 7)) {
        if (strlen(name) >= PATH_CAP)
            return -1;
        strcpy(out, name);
        int found = select_program(out, kind, native, selected_ref);
        if (found >= 0)
            return found;
        errsay("command is not an executable command\n");
        return -1;
    }
    const char *p = env_get("PATH");
    if (next_program(&p, name, out, kind, native, &rejected, NULL, selected_ref))
        return 1;
    if (rejected)
        errsay("PATH command found, but it is not an executable command\n");
    return rejected ? -1 : 0;
}
/* Resolution metadata belongs to this selection only, never to a cache. */
static int command_path(const char *name, char *out, int *kind) {
    char native[PATH_CAP];
    return command_path_native(name, out, kind, native, NULL);
}

static int stream_input_open(const char *path, short *ref, int *borrowed) {
    char native[PATH_CAP];
    unsigned char name[256];
    int resource;
    int e;
    if (!strncmp(path, "/sys", 4) && (e = sys_input(path, ref)) != 0)
        return e == 1 ? 0 : e;
    e = stream_resolve(path, native, &resource);
    if (e)
        return e;
    int slot = device_slot(native);
    if (slot >= SLOT_TTY) {
        *borrowed = 1;
        return stream_alias(slot, 0, ref);
    }
    if (slot >= SLOT_NULL) {
        *ref = -((slot - SLOT_NULL + 1) * 4 + 1);
        return 0;
    }
    if (slot >= 0)
        return serial_stream_open(slot, 0, ref);
    pstr(name, native);
    return resource ? HOpenRF(0, 0, name, fsRdPerm, ref) : HOpen(0, 0, name, fsRdPerm, ref);
}

static int redirect(const char *s, int append, int exclusive, int *borrowed) {
    char p[PATH_CAP];
    unsigned char n[256];
    StreamTarget target;
    int e = stream_target(s, p, NULL, &target);
    if (e)
        return e;
    int slot = device_slot(p);
    if (slot >= SLOT_TTY) {
        *borrowed = 1;
        return stream_alias(slot, 1, &output_ref);
    }
    if (slot >= SLOT_NULL) {
        output_ref = -((slot - SLOT_NULL + 1) * 4 + 2);
        return 0;
    }
    if (slot >= 0)
        return serial_stream_open(slot, 1, &output_ref);
    /* No yield since the final lookup. Let HCreate arbitrate a new
       entry even if a concurrent writer took the name in the meantime. */
    pstr(n, target.volume ? strrchr(p, ':') + 1 : p);
    e = exclusive || target.missing ? fnfErr
                                    : HOpen(target.volume, target.parent, n, fsWrPerm, &output_ref);
    if (e == fnfErr) {
        e = HCreate(target.volume, target.parent, n, 'CLRC', 'TEXT');
        if (!e)
            e = HOpen(target.volume, target.parent, n, fsWrPerm, &output_ref);
        if (exclusive)
            return e;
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
static long history_offset(unsigned long seq) {
    return 8 + (long)((seq - 1) % HISTORY_SLOTS) * HISTORY_SLOT;
}

static int hist_record(unsigned long seq, char *out, int writing) {
    unsigned long stored = 0;
    long n;
    OSErr e;
    long pos = history_offset(seq);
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

/* Menu tracking must not read a history record from disk. */
int history_available(int back) {
    return history_ref >= 0 && back >= 1 && back <= HISTORY_SLOTS &&
           (unsigned long)back <= history_count;
}

int history_get(int back, char *out) {
    if (!history_available(back))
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
    if (!e)
        strcpy(shell_cwd, root_path);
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

#include <mrsh/parser.h>
static int selftest_completion(void);

static int selftest_literal(const struct mrsh_word *word, const char *expected) {
    if (!word)
        return 0;
    char *value = mrsh_word_str(word);
    int matches = value && !strcmp(value, expected);
    free(value);
    return matches;
}

static int selftest_pipeline(const struct mrsh_program *program) {
    if (!program || program->body.len != 1)
        return 0;
    const struct mrsh_command_list *list = program->body.data[0];
    if (list->and_or_list->type != MRSH_AND_OR_LIST_PIPELINE)
        return 0;
    const struct mrsh_pipeline *pipe = (const void *)list->and_or_list;
    if (pipe->commands.len != 2)
        return 0;
    const struct mrsh_simple_command *first = pipe->commands.data[0];
    const struct mrsh_simple_command *second = pipe->commands.data[1];
    return first->command.type == MRSH_SIMPLE_COMMAND &&
           second->command.type == MRSH_SIMPLE_COMMAND && selftest_literal(first->name, "echo") &&
           first->arguments.len == 3 && selftest_literal(first->arguments.data[0], "a b") &&
           selftest_literal(first->arguments.data[1], "") &&
           selftest_literal(first->arguments.data[2], "x y") &&
           selftest_literal(second->name, "cat") && !second->arguments.len;
}

/* Use the shell's parser without aliases, expansion or execution. An allocation
 * failure must never count as the expected syntax error. */
static int selftest_parser(void) {
    const char *source = "echo 'a b' \"\" x\\ y | cat";
    struct mrsh_parser *parser = mrsh_parser_with_data(source, strlen(source));
    struct mrsh_program *program = mrsh_parse_program(parser);
    int ok = !mrsh_parser_error(parser, NULL) && selftest_pipeline(program);
    mrsh_program_destroy(program);
    mrsh_parser_destroy(parser);
    if (!ok)
        return 0;

    source = "echo 'bad";
    parser = mrsh_parser_with_data(source, strlen(source));
    program = mrsh_parse_program(parser);
    const char *error = mrsh_parser_error(parser, NULL);
    ok = !program && error && !strcmp(error, "single quotes not terminated");
    mrsh_program_destroy(program);
    mrsh_parser_destroy(parser);
    return ok;
}

static int selftest(void) {
    unsigned long t = TickCount(), n;
    int fail = 0;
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
    if (!selftest_parser())
        fail++;
    if (!selftest_completion())
        fail++;
    for (n = 0; n < 10000; n++) {
        if (!asm_contains("0123456789abcdefghijk", "efgh"))
            fail++;
        if ((n & 255) == 0 && app_yield())
            return 130;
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

int shell_save_transcript(short wdref, const unsigned char *name, const char *bytes, long size) {
    WDPBRec wd = {0};
    wd.ioVRefNum = wdref;
    char path[PATH_CAP] = "native:", stage[PATH_CAP];
    if (PBGetWDInfoSync(&wd) || locations_directory(wd.ioWDVRefNum, wd.ioWDDirID, path + 7))
        return 1;
    size_t prefix = strlen(path);
    if (!name[0] || prefix + name[0] > 262 || memchr(name + 1, ':', name[0]))
        return 1;
    memcpy(path + prefix, name + 1, name[0]);
    path[prefix + name[0]] = 0;
    CInfoPBRec existing;
    int e = info(path + 7, &existing);
    if (e != fnfErr && (e || existing.hFileInfo.ioFlFndrInfo.fdType != 'TEXT'))
        return 1;
    SafeSave *save = cli_replace_begin(path, stage, sizeof stage);
    if (!save)
        return 1;
    short ref;
    e = cli_native_open(save->stage, 0, 1, &ref);
    if (!e) {
        while (size && !e) {
            long count = size > 4096 ? 4096 : size;
            if (app_yield()) {
                e = userCanceledErr;
                break;
            }
            e = FSWrite(ref, &count, bytes);
            if (!e && !count)
                e = ioErr;
            size -= count;
            bytes += count;
        }
        int closed = FSClose(ref);
        if (!e)
            e = closed;
    }
    if (e) {
        cli_replace_abort(save);
        return 1;
    }
    return cli_replace_commit(save);
}
#include "service.inc"
#include "module.inc"
#include "self-update.inc"
#include "sys-stream.inc"

/* MultiFinder can inspect a newly installed application while it is
 * running and clear hasBundle without registering the document types.
 * This can happen after the first quit. Retry on a later normal exit
 * only for the running application that Finder marked as initialized. */
void shell_finish_registration(void) {
    char path[256];
    CInfoPBRec cat;
    if (update_application_path(path) || info(path, &cat) || (cat.hFileInfo.ioFlAttrib & 17) ||
        cat.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        cat.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC' ||
        (cat.hFileInfo.ioFlFndrInfo.fdFlags & 0x2100) != 0x0100)
        return;
    update_core_bundle(&cat);
    if (!cli_native_set(path, &cat))
        update_flush(path);
}

static int shell_topic(const char *name);
#include "help.inc"
#include "clipboard.inc"
/* Finder's records are hints. Recheck the actual application and refuse a
   second live match rather than choosing by volume order or modification time. */
static int finder_candidate(short volume, long parent, const unsigned char *leaf, long creator,
                            char *path) {
    if (parent < 2 || !leaf[0] || leaf[0] > 31 || memchr(leaf + 1, ':', leaf[0]) ||
        memchr(leaf + 1, 0, leaf[0]))
        return bdNamErr;
    char native[256];
    int e = locations_directory(volume, parent, native);
    if (e == fnfErr || e == dirNFErr)
        return 0;
    if (e)
        return e;
    size_t size = strlen(native);
    if (size + leaf[0] > 255)
        return bdNamErr;
    if (!strncasecmp(strchr(native, ':'), ":Trash:", 7))
        return 0;
    memcpy(native + size, leaf + 1, leaf[0]);
    native[size + leaf[0]] = 0;
    CInfoPBRec file;
    e = info(native, &file);
    if (e == fnfErr || e == dirNFErr)
        return 0;
    if (e)
        return e;
    if (file.hFileInfo.ioVRefNum != volume || file.hFileInfo.ioFlParID != parent ||
        (file.hFileInfo.ioFlAttrib & 16) || file.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        file.hFileInfo.ioFlFndrInfo.fdCreator != creator || !file.hFileInfo.ioFlRLgLen)
        return 0;
    if (*path && strcmp(path, native))
        return dupFNErr;
    strcpy(path, native);
    return 0;
}

/* System 6 HFS Desktop resource APPL 0 holds even-padded records.
   Read the creator and parent without assuming longword alignment. */
static int finder_records(short volume, long creator, char *path, const unsigned char *record,
                          long remaining) {
    while (remaining > 0) {
        if (remaining < 9 || !record[8] || record[8] > 31)
            return ioErr;
        long size = (10 + record[8]) & ~1;
        if (size > remaining)
            return ioErr;
        if (!memcmp(record, &creator, 4)) {
            long parent;
            memcpy(&parent, record + 4, 4);
            int e = finder_candidate(volume, parent, record + 8, creator, path);
            if (e)
                return e;
        }
        record += size;
        remaining -= size;
    }
    return 0;
}

static int finder_desktop(short volume, long creator, char *path) {
    /* As in rsrc, suppress automatic preload of unrelated icons and restore
       the caller's resource context before servicing events. */
    short previous = CurResFile();
    Boolean load;
    const Boolean *address = &LMGetResLoad();
    __asm__ volatile("move.b (%1),%0" : "=d"(load) : "a"(address));
    SetResLoad(0);
    short ref = OpenRFPerm((const unsigned char *)"\pDesktop", volume, fsRdPerm);
    int e = ResError();
    if (ref >= 0) {
        SetResLoad(1);
        Handle h = Get1Resource('APPL', 0);
        e = ResError();
        if (h && *h) {
            HLock(h);
            e = finder_records(volume, creator, path, (unsigned char *)*h, GetHandleSize(h));
            HUnlock(h);
        } else if (e == resNotFound)
            e = 0;
        else if (!e)
            e = memFullErr;
        CloseResFile(ref);
        if (!e)
            e = ResError();
    } else if (e == fnfErr || e == resFNotFound)
        e = 0;
    UseResFile(previous);
    SetResLoad(load);
    return e;
}

/* Desktop Manager owns the shared database. Never close or update it here. */
static int finder_database(short volume, long creator, char *path) {
    DTPBRec db = {0};
    db.ioVRefNum = volume;
    int e = PBDTGetPath(&db);
    if (e)
        return e;
    for (int i = 1; i <= 32767; ++i) {
        if (app_yield())
            return userCanceledErr;
        unsigned char name[256];
        DTPBRec entry = {0};
        entry.ioDTRefNum = db.ioDTRefNum;
        entry.ioIndex = i;
        entry.ioFileCreator = creator;
        entry.ioNamePtr = name;
        e = PBDTGetAPPLSync(&entry);
        if (e == -5012) /* afpItemNotFound */
            return 0;
        if (e)
            return e;
        e = finder_candidate(volume, entry.ioAPPLParID, name, creator, path);
        if (e)
            return e;
    }
    return paramErr;
}

static int creator_application(long creator, char *path) {
    if (!creator || creator == '????' || creator == '    ' || creator == 'CLRC')
        return fnfErr;
    *path = 0;
    for (int index = 1; index <= 32767; ++index) {
        if (app_yield())
            return userCanceledErr;
        HParamBlockRec pb = {0};
        pb.volumeParam.ioVolIndex = index;
        unsigned char name[256];
        pb.volumeParam.ioNamePtr = name;
        int e = PBHGetVInfoSync(&pb);
        if (e == nsvErr)
            return *path ? 0 : fnfErr;
        if (e)
            return e;
        short volume = pb.volumeParam.ioVRefNum;
        GetVolParmsInfoBuffer caps = {0};
        HParamBlockRec query = {0};
        query.ioParam.ioVRefNum = volume;
        query.ioParam.ioBuffer = (Ptr)&caps;
        query.ioParam.ioReqCount = sizeof caps;
        e = PBHGetVolParmsSync(&query);
        if (!e && (caps.vMAttrib & (1L << bHasDesktopMgr)))
            e = finder_database(volume, creator, path);
        else if (!pb.volumeParam.ioVFSID && pb.volumeParam.ioVSigWord == 0x4244)
            e = finder_desktop(volume, creator, path);
        else
            continue;
        if (e)
            return e;
    }
    return paramErr;
}

/* Never execute a command from the caller's PATH or run a script in their
   working directory. Exercise the parser and read the standard tool headers. */
static int installation_checks(void) {
    static const char *tools[] = {"/bin/ls", "/bin/cat",  "/bin/cp", "/bin/mv",
                                  "/bin/rm", "/bin/grep", "/bin/wc"};
    int status = selftest();
    if (status == 130)
        return status;
    for (unsigned i = 0; i < sizeof tools / sizeof tools[0]; i++) {
        if (app_yield())
            return 130;
        int kind;
        char path[PATH_CAP];
        int resident = builtin_rank(tools[i] + 5) == BUILTIN_PATH;
        int readable = command_path(tools[i], path, &kind) > 0 &&
                       kind == (resident ? PROGRAM_BUILTIN : PROGRAM_CLX);
        say(tools[i]);
        if (resident)
            say(readable ? " builtin OK\n" : " missing or shadowed builtin\n");
        else
            say(readable ? " header OK\n" : " missing or invalid header\n");
        if (!readable)
            status = 1;
    }
    say(status ? "checks: FAIL\n" : "checks: PASS\n");
    return status;
}

static int diagnostic_command(int argc, char **av) {
    int mode = 0;
    if (argc == 2 && !strcmp(av[1], "--help"))
        return builtin_help(av[0]);

    if (argc != 1) {
        if (argc == 2 && !strcmp(av[0], "scrollbench")) {
            if (!strcmp(av[1], "quick"))
                mode = 1;
            else if (!strcmp(av[1], "native"))
                mode = 2;
            else if (!strcmp(av[1], "cached"))
                mode = 3;
        }
        if (!mode) {
            errsay("Invalid arguments. See help ");
            errsay(av[0]);
            errsay("\n");
            return 2;
        }
    }
    if (session_io) {
        errsay("command requires the local graphical terminal\n");
        return 2;
    }
    if (!strcmp(av[0], "scrollbench"))
        return app_scroll_bench(mode);
    if (!strcmp(av[0], "selftest"))
        return selftest();
    return installation_checks();
}

static int sh_integer(const char *, int *);
static unsigned terminal_mode;

/* Input modes belong to one top-level command, including nested scripts.
 * The prompt and a subsequent local or remote command always start cooked. */
static int terminal_set(unsigned mode) {
    if (session_io) {
        if (cli_remote_wire(CLARICE_SESSION_WIRE_INPUT_MODE, NULL, mode) < 0)
            return 1;
    } else
        app_terminal_mode(mode);
    terminal_mode = mode;
    return 0;
}

/* CLX 1.16. Read one complete hidden record using the same terminal as stty.
 * Never fall back to visible input if a terminal cannot switch modes. */
static int cli_read_password(char *password, unsigned capacity) {
    unsigned saved = terminal_mode;
    if (!password || !capacity || !cli_isatty(0) || !cli_isatty(2) || terminal_set(CLARICE_NO_ECHO))
        return -1;
    errsay("Password: ");
    long n = output_error ? -1 : cli_read(0, password, capacity);
    int failed = terminal_set(saved);
    errsay("\n");
    if (failed || output_error || n <= 0 || password[n - 1] != '\n' || memchr(password, 0, n)) {
        memset(password, 0, capacity);
        return -1;
    }
    password[n - 1] = 0;
    return 0;
}

static void terminal_restore(void) {
    if (terminal_mode) {
        terminal_set(0);
        terminal_mode = 0;
    }
}

/* Resolve a Standard File or Finder selection to the same HFS file.
 * The caller owns the working directory. Never follow a shadowing link. */
static int selected_document(short wdref, const unsigned char *name, char *argument, int viewer) {
    WDPBRec wd = {0};
    CInfoPBRec file;
    char path[256], resolved[PATH_CAP];
    short volume;
    wd.ioVRefNum = wdref;
    if (!name[0] || name[0] > 31 || memchr(name + 1, ':', name[0]) ||
        memchr(name + 1, 0, name[0]) || PBGetWDInfoSync(&wd) ||
        locations_directory(wd.ioWDVRefNum, wd.ioWDDirID, path))
        return 0;
    size_t prefix = strlen(path);
    if (prefix + name[0] >= sizeof path)
        return 0;
    memcpy(path + prefix, name + 1, name[0]);
    path[prefix + name[0]] = 0;
    /* Refuse shadowed HFS names such as dev:zero. The viewer must
     * resolve the same ordinary file on the Finder-selected volume. */
    if (cli_native_volume(path, &volume) || volume != wd.ioWDVRefNum ||
        unix_from_native(path, argument) || cli_resolve_info(argument, resolved, NULL, &file) ||
        strcmp(resolved, path) || (file.hFileInfo.ioFlAttrib & 16))
        return 0;
    return !viewer || (file.hFileInfo.ioFlFndrInfo.fdType == 'TEXT' &&
                       file.hFileInfo.ioFlFndrInfo.fdCreator == 'CLRC');
}

/* Pass a literal absolute path to the installed viewer. A document name
 * may contain shell syntax and even a text script is always opened as data. */
void shell_view_document(short wdref, const unsigned char *name) {
    char argument[PATH_CAP];
    if (!selected_document(wdref, name, argument, 1))
        goto invalid;
    char *args[] = {"less", argument, NULL};
    output_error = 0;
    shell_status = module_load("/bin/less", 2, args, 1);
    terminal_restore();
    prompt_dirty = 1;
    return;
invalid:
    term_puts("Cannot open the selected Clarice text file.\n");
}

static int script_dialog_command(int argc, char **av) {
    if (argc == 2 && !strcmp(av[1], "--help"))
        return builtin_help(av[0]);
    int kind = !strcmp(av[0], "choose")   ? SCRIPT_CHOOSE
               : !strcmp(av[0], "prompt") ? SCRIPT_PROMPT
                                          : SCRIPT_CONFIRM;
    if (argc != 2 && !(kind == SCRIPT_CHOOSE && argc == 1)) {
        errsay("Expected one message. Use --help for details.\n");
        return 2;
    }
    const char *message = argc == 2 ? av[1] : "Choose a file";
    if (!*message || strlen(message) > 80 || strpbrk(message, "\r\n")) {
        errsay("Use a single line of 1 to 80 bytes.\n");
        return 2;
    }
    if (session_io || !cli_isatty(0)) {
        errsay("A local terminal with interactive input is required.\n");
        return 2;
    }
    short directory;
    unsigned char name[32];
    char answer[PATH_CAP];
    int rc = app_script_dialog(kind, message, answer, &directory, name);
    if (rc == 2)
        errsay("The local foreground dialog is unavailable.\n");
    if (rc || kind == SCRIPT_CONFIRM)
        return rc;
    if (kind == SCRIPT_CHOOSE &&
        (!selected_document(directory, name, answer, 0) || strpbrk(answer, "\r\n"))) {
        errsay("choose: cannot represent the selected file safely\n");
        return 2;
    }
    say(answer);
    say("\n");
    return output_error ? 2 : 0;
}

static int terminal_stty(int argc, char **av) {
    unsigned mode = terminal_mode;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(av[i], "sane"))
            mode = 0;
        else if (!strcmp(av[i], "-echo"))
            mode |= CLARICE_NO_ECHO;
        else if (!strcmp(av[i], "echo"))
            mode &= ~CLARICE_NO_ECHO;
        else if (!strcmp(av[i], "raw"))
            mode |= CLARICE_BYTE_INPUT;
        else if (!strcmp(av[i], "cooked") || !strcmp(av[i], "-raw"))
            mode &= ~CLARICE_BYTE_INPUT;
        else {
            errsay("Usage: stty size | sane | [-]echo | raw | cooked\n");
            return 2;
        }
    }
    if (terminal_set(mode)) {
        errsay("stty: mode unavailable or input pending\n");
        return 1;
    }
    return 0;
}

static void terminal_size(int *rows, int *cols) {
    *rows = terminal_dimension(1);
    *cols = terminal_dimension(0);
}

static int terminal_output(int argc, char **av) {
    int rows, cols, row, col;
    char text[32];
    terminal_size(&rows, &cols);
    if (argc == 2 && (!strcmp(av[1], "cols") || !strcmp(av[1], "lines"))) {
        snprintf(text, sizeof text, "%d\n", av[1][0] == 'c' ? cols : rows);
        say(text);
        return 0;
    }
    int clear = argc == 2 && !strcmp(av[1], "clear");
    if (!clear && (argc != 4 || strcmp(av[1], "cup") || !sh_integer(av[2], &row) ||
                   !sh_integer(av[3], &col) || row < 0 || col < 0 || row >= rows || col >= cols)) {
        errsay("Usage: tput cols | lines | clear | cup ROW COL\n");
        return 2;
    }
    if (!cli_isatty(1))
        return 1;
    if (clear) {
        if (session_io)
            say("\033[2J\033[H");
        else
            app_clear();
    } else if (session_io) {
        snprintf(text, sizeof text, "\033[%d;%dH", row + 1, col + 1);
        say(text);
    } else if (app_terminal_position(row, col)) {
        errsay("tput: cannot move into earlier output\n");
        return 1;
    }
    return 0;
}

/* Query the effective input after redirection. Opening /dev/tty explicitly
 * selects the controlling terminal, even if the original input was a file. */
static int terminal_query(int argc, char **av) {
    int size = av[0][0] == 's';
    if (argc == 2 && !strcmp(av[1], "--help"))
        return builtin_help(av[0]);
    int silent = !size && argc == 2 && !strcmp(av[1], "-s");
    if (!strcmp(av[0], "tput"))
        return terminal_output(argc, av);
    if (!strcmp(av[0], "reset")) {
        if (argc != 1) {
            errsay("Usage: reset\n");
            return 2;
        }
        return !cli_isatty(0) || terminal_set(0);
    }
    if (size ? argc < 2 : argc != 1 && !silent) {
        errsay(size ? "Usage: stty size\n" : "Usage: tty [-s]\n");
        return 2;
    }
    int terminal = cli_isatty(0);
    if (silent)
        return !terminal;
    if (!terminal) {
        if (input_ref == -2)
            errsay(size ? "stty: stdin closed\n" : "tty: stdin closed\n");
        else if (size)
            errsay("stty: stdin is not a terminal\n");
        else
            say("not a tty\n");
        return 1;
    }
    if (size) {
        if (argc != 2 || strcmp(av[1], "size"))
            return terminal_stty(argc, av);
        int rows, cols;
        char text[26];
        terminal_size(&rows, &cols);
        snprintf(text, sizeof text, "%d %d\n", rows, cols);
        say(text);
    } else if (!session_io)
        say("local\n");
    else if (cli_remote_wire(CLARICE_SESSION_WIRE_TELNET, NULL, 0) > 0)
        say("telnet\n");
    /* Only one remote shell can run. A serial listener alone is insufficient. */
    else if (service_status[1] && service_status[1]() == 1)
        say("serial\n");
    else
        say("remote\n");
    return 0;
}

static int history_list(void) {
    /* Read one entire slot at its absolute position. The ring can wrap
       and the newest write may be incomplete, so validate every sequence. */
    struct {
        unsigned long seq;
        char line[LINE_CAP];
    } slot;
    ParamBlockRec pb = {0};
    pb.ioParam.ioRefNum = history_ref;
    pb.ioParam.ioBuffer = (Ptr)&slot;
    long end = 0;
    if (history_ref < 0)
        return 0;
    int known_length = !GetEOF(history_ref, &end);
    enum { prefix = 124 };
    for (int i = HISTORY_SLOTS; i >= 1; i--) {
        if ((unsigned long)i > history_count)
            continue;
        unsigned long seq = history_count - (unsigned long)i + 1;
        pb.ioParam.ioPosMode = fsFromStart;
        pb.ioParam.ioPosOffset = history_offset(seq);
        /* Local history is committed only between commands. Check the full
           slot against EOF before reading just its sequence and first text.
           Read the rest only when the prefix has no terminator. */
        if (known_length && pb.ioParam.ioPosOffset + HISTORY_SLOT > end)
            continue;
        /* If the length query failed, retain the original full-slot read. */
        pb.ioParam.ioReqCount = known_length ? 4 + prefix : HISTORY_SLOT;
        if (PBReadSync(&pb) || pb.ioParam.ioActCount != pb.ioParam.ioReqCount || slot.seq != seq)
            continue;
        if (known_length && !memchr(slot.line, 0, prefix)) {
            long length = LINE_CAP - prefix;
            if (FSRead(history_ref, &length, slot.line + prefix) || length != LINE_CAP - prefix)
                continue;
        }
        slot.line[LINE_CAP - 1] = 0;
        long n = asm_length(slot.line);
        slot.line[n] = '\n';
        emit(slot.line, n + 1);
        if (app_yield())
            return 130;
    }
    return 0;
}

static int resident_cat(int, char **);
static int ls_command(int, char **);
static int resident_files(int, char **);
static int run_args(int argc, char **av) {
    int i, status = 0;
    if (!argc)
        return 0;
    shell_commands++;
    if (argc == 2 && !strcmp(av[1], "--help") &&
        (!strcmp(av[0], "history") || !strcmp(av[0], "remote") || !strcmp(av[0], "pwd") ||
         !strcmp(av[0], "clear") || !strcmp(av[0], "prefs")))
        status = builtin_help(av[0]);
    else if (argc != 1 && (!strcmp(av[0], "pwd") || !strcmp(av[0], "clear"))) {
        errsay(!strcmp(av[0], "pwd") ? "Usage: pwd\n" : "Usage: clear\n");
        return 2;
    } else if (!strcmp(av[0], "scrollbench") || !strcmp(av[0], "checks") ||
               !strcmp(av[0], "selftest"))
        status = diagnostic_command(argc, av);
    else if (session_io && (!strcmp(av[0], "prefs") || (!strcmp(av[0], "status") && argc < 2))) {
        errsay("command requires the local graphical terminal\n");
        return 2;
    } else if (!strcmp(av[0], "pbcopy") || !strcmp(av[0], "pbpaste"))
        status = clipboard_command(argc, av);
    else if (!strcmp(av[0], "remote")) {
        if (argc == 2 && !strcmp(av[1], "off"))
            status = shell_service_stop() ? 1 : 0;
        else if (argc == 2 && !strcmp(av[1], "status")) {
            shell_service_status(TELNET_SLOT);
            shell_service_status(SERIAL_SLOT);
            shell_service_status(FTP_SLOT);
        } else {
            say("Usage: remote status | remote off\nSee help remote before stopping services.\n");
            status = argc == 1 ? 0 : 2;
        }
    } else if (!strcmp(av[0], "open")) {
        if (argc == 2 && !strcmp(av[1], "--help"))
            return builtin_help("open");
        int explicit_app = argc > 1 && !strcmp(av[1], "-a");
        int first = explicit_app ? 3 : argc > 1 && !strcmp(av[1], "--") ? 2 : 1;
        if (argc != first + 1 || (first == 1 && av[first][0] == '-')) {
            errsay("usage: open [--] file | open -a application document\n");
            return 2;
        }
        if (session_io) {
            errsay("open requires the local Macintosh terminal\n");
            return 1;
        }
        char path[PATH_CAP];
        CInfoPBRec file;
        int e = cli_resolve_info(av[first], path, 0, &file);
        char doc[PATH_CAP];
        short volume = 0;
        long parent = 0;
        unsigned long type = 0;
        const char *leaf = NULL;
        if (!e && (file.hFileInfo.ioFlAttrib & 16)) {
            errsay("open: choose an application or document, not a directory\n");
            return 1;
        }
        if (!e && (explicit_app || file.hFileInfo.ioFlFndrInfo.fdType != 'APPL')) {
            strcpy(doc, path);
            leaf = strrchr(doc, ':');
            if (!leaf || !leaf[1])
                return 1;
            leaf++;
            parent = file.hFileInfo.ioFlParID;
            type = file.hFileInfo.ioFlFndrInfo.fdType;
            e = cli_native_volume(doc, &volume);
            long creator = file.hFileInfo.ioFlFndrInfo.fdCreator;
            if (!e && explicit_app)
                e = cli_resolve_info(av[2], path, 0, &file);
            else if (!e) {
                e = creator_application(creator, path);
                if (e == userCanceledErr)
                    return 130;
                if (e == fnfErr || e == dupFNErr || e == dirNFErr) {
                    errsay(e == dupFNErr ? "open: multiple matching applications. "
                                         : "open: no matching Finder application. ");
                    errsay("Use open -a application document.\n");
                    return 1;
                }
                if (!e)
                    e = info(path, &file);
                if (!e && file.hFileInfo.ioFlFndrInfo.fdCreator != creator)
                    e = fnfErr;
            }
            if (!e && ((file.hFileInfo.ioFlAttrib & 16) ||
                       file.hFileInfo.ioFlFndrInfo.fdType != 'APPL')) {
                errsay("open: expected a Macintosh application (APPL)\n");
                return 1;
            }
        }
        if (!e && !file.hFileInfo.ioFlRLgLen) {
            errsay("open: Macintosh application has no resource fork\n");
            return 1;
        }
        if (!e) {
            e = app_open_application(path, volume, parent, type, leaf);
            if (e) {
                errsay("open: could not launch ");
                errsay(av[first]);
                errsay("\n");
                if (!mac_error_description(e))
                    errsay(
                        "Check available application memory and whether the application is already open.\n");
            }
        }
        if (e) {
            error("open", e);
            status = 1;
        }
    } else if (!strcmp(av[0], "umount") || !strcmp(av[0], "eject"))
        status = volume_command(argc, av);
    else if (!strcmp(av[0], "tty") || !strcmp(av[0], "stty") || !strcmp(av[0], "tput") ||
             !strcmp(av[0], "reset"))
        status = terminal_query(argc, av);
    else if (!strcmp(av[0], "help"))
        status = help_command(argc, av);
    else if (!strcmp(av[0], "confirm") || !strcmp(av[0], "prompt") || !strcmp(av[0], "choose"))
        status = script_dialog_command(argc, av);
    else if (!strcmp(av[0], "system-info"))
        status = system_info(argc, av);
    else if (!strcmp(av[0], "clarice"))
        status = clarice_command(argc, av);
    else if (!strcmp(av[0], "appinstall"))
        status = argc == 2 && !strcmp(av[1], "--help") ? builtin_help("appinstall")
                                                       : appinstall_command(argc, av);
    else if (!strcmp(av[0], "cat"))
        status = resident_cat(argc, av);
    else if (!strcmp(av[0], "ls"))
        status = ls_command(argc, av);
    else if (!strcmp(av[0], "cp") || !strcmp(av[0], "mv") || !strcmp(av[0], "rm"))
        status = resident_files(argc, av);
    else if (!strcmp(av[0], "pwd")) {
        say(unix_cwd);
        say("\n");
    } else if (!strcmp(av[0], "echo")) {
        /* Combine short words and their separators. Send long arguments
           directly, without copying or imposing a limit on the line. */
        char line[96];
        size_t used = 0;
        for (i = 1; i < argc; i++) {
            size_t n = asm_length(av[i]);
            if (used + n + 1 > sizeof line) {
                emit(line, used);
                used = 0;
            }
            if (n >= sizeof line)
                emit(av[i], n);
            else {
                memcpy(line + used, av[i], n);
                used += n;
            }
            line[used++] = i + 1 < argc ? ' ' : '\n';
        }
        if (argc == 1)
            line[used++] = '\n';
        emit(line, used);
    } else if (!strcmp(av[0], "cd")) {
        if (argc > 2) {
            errsay("usage: cd [directory]\n");
            return 2;
        }
        char path[PATH_CAP], canonical[PATH_CAP];
        const char *to = argc > 1 ? av[1] : env_get("HOME");
        canonical[0] = 0;
        int e = resolve_directory(to, path, canonical);
        if (e) {
            if (e == permErr && builtin_directory(canonical))
                errsay("cd: /builtin lists built-in commands. Use ls /builtin.\n");
            else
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
        if (argc > 2 ||
            (argc == 2 && strcmp(av[1], "off") && strcmp(av[1], "on") && strcmp(av[1], "clear"))) {
            errsay("Usage: history [on|off|clear]\n");
            status = 2;
        } else if (argc == 2 && !strcmp(av[1], "off"))
            history_enabled = 0;
        else if (argc > 1 && !strcmp(av[1], "on"))
            history_enabled = 1;
        else if (argc > 1 && !strcmp(av[1], "clear")) {
            if (history_ref >= 0 && !SetEOF(history_ref, 0))
                history_count = 0;
            else
                status = 1;
        } else {
            status = history_list();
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
    } else if (!strcmp(av[0], "prefs")) {
        status = app_preferences(argc, av);
        if (status == 2 && argc == 3 && !strcmp(av[1], "scrollback"))
            errsay("Usage: prefs scrollback 32|64|128|256|512\n");
    } else if (!strcmp(av[0], "exit"))
        app_quit();
    else {
        say("command not found: ");
        say(av[0]);
        say("\n");
        command_install_hint(av[0]);
        status = 127;
    }
    /* A closed diagnostic stream must not mask a utility's usage status. */
    if (output_error && status != 130 && (!status || builtin_rank(av[0]) != BUILTIN_PATH))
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

#if defined(CLARICE_AWK_WORKER) || defined(CLARICE_AWK_CLIENT)
#include "awk-worker.inc"
#endif
#include "sh.inc"
#include "session.inc"
#include "volume-operations.inc"

static void complete_functions(Completion *c) {
    int n = 0;
    for (struct sh_function *f = sh_functions; f && !c->stop; f = f->next) {
        if (!(n++ & 7) && completion_poll(c)) {
            c->stop = 2;
            break;
        }
        if (!builtin_rank(f->name))
            completion_item(c, f->name);
    }
}

#ifdef CLARICE_OFFLINE_INSTALLER
#include "offline-install.inc"
#include "offline-uninstall.inc"
#endif

#include "commands/created.c"
#include "commands/decimal.c"
/* Build cat, ls (via listing.inc) and the file tools into Core. select_program gives
 * these commands their usual PATH position only for a missing /bin entry.
 * Exercise both this dispatch and an installed override after changing them. */
#define CLARICE_TOOL "cat"
#define clarice_main resident_cat
#include "commands/core.c"
#undef clarice_main
#undef CLARICE_TOOL

#define CLARICE_TOOL "cp"
#define CLARICE_RESIDENT_FILES 1
#define clarice_main resident_files
#include "commands/files.c"
