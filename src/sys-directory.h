/* Read-only system facts, shared by ls, completion and input streams.
 * The actual HFS name wins. A resolver error never authorises overlaying it. */
#ifndef CLARICE_SYS_DIRECTORY_H
#define CLARICE_SYS_DIRECTORY_H
#include "mount-name.h"
enum { SYS_ROOT = 1, SYS_MAC, SYS_APP, SYS_VOLUMES, SYS_VOLUME, SYS_VALUE };
typedef struct {
    int kind, parent;
    char name[100], volume[100];
} SysNode;

static int sys_available(void) {
    char path[PATH_CAP], canonical[PATH_CAP] = "";
    return resolve_ex("/sys", path, canonical, 0) == permErr && !strcmp(canonical, "/sys");
}

/* Enumerate mounted labels on every visit. A number is never a media identity. */
static int sys_child(int parent, int i, char *name, int *kind) {
    static const char *const root[] = {"mac", "clarice", "volumes", NULL};
    static const char *const mac[] = {"model",  "machine-id", "cpu",    "fpu",   "system", "ram",
                                      "finder", "width",      "height", "depth", NULL};
    static const char *const app[] = {"build",        "version",   "heap", "heap-free",
                                      "heap-largest", "partition", NULL};
    static const char *const volume[] = {"name",  "filesystem", "mount",
                                         "drive", "allocation", "capacity",
                                         "free",  "removable",  NULL};
    if (parent == SYS_VOLUMES) {
        char raw[256];
        int e = volume_name(i + 1, raw);
        *kind = SYS_VOLUME;
        return e == nsvErr ? fnfErr : e ? e : volume_label(raw, name);
    }
    const char *const *items = parent == SYS_ROOT  ? root
                               : parent == SYS_APP ? app
                               : parent == SYS_MAC ? mac
                                                   : volume;
    if (!items[i])
        return fnfErr;
    *kind = parent == SYS_ROOT ? SYS_MAC + i : SYS_VALUE;
    strcpy(name, items[i]);
    return 0;
}

/* Zero means ordinary HFS lookup. Negative results are File Manager errors. */
static int sys_lookup(const char *s, SysNode *node) {
    if (strncmp(s, "/sys", 4) || (s[4] && s[4] != '/') || !sys_available())
        return 0;
    s += 4;
    node->kind = SYS_ROOT;
    while (*s) {
        if (node->kind == SYS_VALUE)
            return dirNFErr;
        if (!*++s)
            break;
        const char *end = node->kind == SYS_VOLUMES ? mount_end(s) : strchr(s, '/');
        size_t n = end ? (size_t)(end - s) : strlen(s);
        char label[100];
        const char *match = s;
        size_t match_len = n;
        if (node->kind == SYS_VOLUMES) {
            if (mount_key(s, n, label))
                return bdNamErr;
            mount_display(label);
            match = label;
            match_len = strlen(label);
        }
        int matches = 0;
        node->parent = node->kind;
        for (int i = 0;; i++) {
            char candidate[100];
            int kind;
            int e = sys_child(node->parent, i, candidate, &kind);
            if (e == fnfErr)
                break;
            if (e)
                return e;
            if (strlen(candidate) != match_len || strncasecmp(match, candidate, match_len))
                continue;
            if (++matches > 1)
                return dupFNErr;
            strcpy(node->name, candidate);
            if (kind == SYS_VOLUME)
                strcpy(node->volume, candidate);
            node->kind = kind;
            if (kind != SYS_VOLUME)
                break;
        }
        if (!matches)
            return fnfErr;
        s += n;
    }
    return node->kind;
}
#endif
