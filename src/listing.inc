#include "shell-builtins.h"
#include "sys-directory.h"
#include "serial-names.h"
#include "adb-devices.h"
static const CInfoPBRec list_device = {0}, list_system = {0};
#define LS_START ((void)0)
#define LS_PHASE(n) ((void)0)
#define ls_emit emit
#define ls_yield(paged) ((paged)?app_page():app_yield())
/* Fixed-column output in catalog order. A small invocation-owned name block
   avoids a second catalog pass when it fits; otherwise retain streaming passes. */
typedef struct {
    int detail, human, paged, multi, used, presented, since_poll, measure, longest, next, width;
    char row[133], created[17];
    unsigned long created_seconds, last_poll;
    int created_valid, operand;
    struct ListOrder *order;
    struct ListTree *tree;
    char *buffer;
    unsigned buffered;
    unsigned char *names;
    unsigned named, names_capacity;
} Listing;
#define LIST_BUFFER_SIZE 4096
/* Fifty maximum-length HFS names. Each record has a length/directory byte
   followed by the native name. Bit 6 marks names requiring percent encoding. */
#define LIST_NAMES_SIZE (50 * 32)
#define LIST_NAMES_MAX (32U * 1024U)

/* The order applies within each directory. The existing HFS enumeration
   provides a stable secondary key, even for identical timestamps. */
enum {
    LIST_REVERSE = 4,
    LIST_TIME = 8,
    LIST_SIZE = 16,
    LIST_TREE = 32,
    LIST_HEADING = 64,
    LIST_GAP = 128
};
typedef struct ListRow {
    struct ListRow *next;
    unsigned long key;
    unsigned short size;
    unsigned short directory;
    char text[];
} ListRow;
typedef struct ListBlock {
    struct ListBlock *prev;
    unsigned long used;
    unsigned char bytes[2048];
} ListBlock;
typedef struct ListOrder {
    ListBlock *block;
    ListRow *rows;
    int flags;
} ListOrder;

/* Only pending directories need storage. The shared path retains the prefix
   of every pending sibling while we visit a subtree in display order. */
typedef struct ListChild {
    struct ListChild *next;
    long id;
    unsigned short prefix, count;
    char name[];
} ListChild;
typedef struct ListTree {
    ListChild *next, **tail;
    unsigned prefix;
    short volume;
    ListChild *current;
    char path[PATH_CAP];
} ListTree;

static int list_child(ListTree *tree, const char *name, const CInfoPBRec *pb) {
    /* Catalog dots are already encoded. Only synthetic navigation is skipped. */
    if (!strcmp(name, ".") || !strcmp(name, ".."))
        return 0;
    size_t n = strlen(name) + 1;
    if (tree->prefix + n > PATH_CAP) {
        error("ls", bdNamErr);
        return 1;
    }
    ListChild *child = cli_alloc(sizeof *child + n);
    if (!child) {
        error("ls", memFullErr);
        return 1;
    }
    /* Reuse the indexed directory identity. Virtual names and ordered rows
       without native records still go through the normal resolver. */
    child->id =
        pb && !same_name(name, "dev") && !same_name(name, "mnt") ? pb->dirInfo.ioDrDirID : 0;
    child->count = pb ? pb->dirInfo.ioDrNmFls : 0;
    child->prefix = tree->prefix;
    memcpy(child->name, name, n);
    child->next = *tree->tail;
    *tree->tail = child;
    tree->tail = &child->next;
    return 0;
}

static int list_collect(Listing *l, const CInfoPBRec *pb, const char *s, unsigned n,
                        unsigned name_at) {
    ListOrder *order = l->order;
    ListBlock *b = order->block;
    /* Entries are whole formatted lines or encoded catalog names. The native
       parameter block and its name pointer expire on the next catalog call. */
    unsigned bytes = (sizeof(ListRow) + n + 1 + sizeof(void *) - 1) & ~(sizeof(void *) - 1);
    if (!b || bytes > sizeof b->bytes - b->used) {
        b = cli_alloc(sizeof *b);
        if (!b) {
            error("ls", memFullErr);
            return 1;
        }
        b->prev = order->block;
        b->used = 0;
        order->block = b;
    }
    ListRow *r = (ListRow *)(b->bytes + b->used);
    b->used += bytes;
    r->next = order->rows;
    order->rows = r;
    /* In long rows retain the start of the encoded name for -R. */
    r->directory = !pb || (pb->hFileInfo.ioFlAttrib & 16) ? name_at : 0;
    r->key = 0;
    if (pb && pb != &list_device && pb != &list_system) {
        if (order->flags & LIST_TIME)
            r->key = r->directory ? pb->dirInfo.ioDrMdDat : pb->hFileInfo.ioFlMdDat;
        else if ((order->flags & LIST_SIZE) && !r->directory)
            r->key =
                (unsigned long)pb->hFileInfo.ioFlLgLen + (unsigned long)pb->hFileInfo.ioFlRLgLen;
    }
    r->size = n;
    memcpy(r->text, s, n);
    r->text[n] = 0;
    if (!l->detail) {
        int width = n + (r->directory && strcmp(s, ".") && strcmp(s, ".."));
        if (width > l->longest)
            l->longest = width;
    }
    return app_yield() ? 130 : 0;
}

/* Sort links rather than moving rows. Poll between small batches, including
   during merges. Blocks own all storage even if a merge is interrupted. */
static int list_sort(ListOrder *o) {
    /* Collection prepends rows, so -r alone is already in the right order. */
    if (!(o->flags & (LIST_TIME | LIST_SIZE)))
        return 0;
    unsigned poll = 0;
    for (unsigned span = 1;; span *= 2) {
        ListRow *left = o->rows, **tail = &o->rows;
        unsigned runs = 0;
        while (left) {
            runs++;
            ListRow *right = left;
            unsigned a = 0, b = span;
            while (right && a < span) {
                right = right->next;
                a++;
                if (!(++poll & 127) && app_yield())
                    return 130;
            }
            while (a || (b && right)) {
                /* Equal keys take the older catalog entry first unless reversed. */
                if (!a || (b && right &&
                           ((o->flags & LIST_REVERSE) ? left->key > right->key
                                                      : left->key <= right->key))) {
                    *tail = right;
                    right = right->next;
                    b--;
                } else {
                    *tail = left;
                    left = left->next;
                    a--;
                }
                tail = &(*tail)->next;
                if (!(++poll & 127) && app_yield())
                    return 130;
            }
            left = right;
        }
        *tail = 0;
        if (runs < 2)
            return 0;
    }
}

static void list_drain(Listing *l) {
    if (l->buffered) {
        if (!output_error)
            ls_emit(l->buffer, l->buffered);
        l->buffered = 0;
    }
}

static void list_write(Listing *l, const char *s, unsigned n) {
    if (!l->buffer) {
        ls_emit(s, n);
        return;
    }
    if (n > LIST_BUFFER_SIZE - l->buffered)
        list_drain(l);
    if (output_error)
        return;
    if (n > LIST_BUFFER_SIZE) {
        ls_emit(s, n);
        return;
    }
    memcpy(l->buffer + l->buffered, s, n);
    l->buffered += n;
}

static int list_flush(Listing *l) {
    if (l->used) {
        l->row[l->used++] = '\n';
        list_write(l, l->row, l->used);
        l->used = 0;
        l->next = 0;
        if (!l->presented) {
            term_present();
            l->presented = 1;
        }
    }
    if (output_error)
        return 1;
    return (l->paged ? app_page() : app_yield()) ? 130 : 0;
}

static int list_item(Listing *l, const char *name, const CInfoPBRec *pb) {
    if (l->detail < 0)
        return app_yield() ? 130 : 0;
    LS_START;
    int dir = !pb || (pb->hFileInfo.ioFlAttrib & 16), e;
    if (l->detail) {
        char meta[PATH_CAP + 128], data[32], resource[32];
        unsigned int flags = pb ? pb->hFileInfo.ioFlFndrInfo.fdFlags : 0;
        int j;
        /* Fill the output row in place. The ordinary -l format omits N/B. */
        meta[0] = pb == &list_system   ? '-'
                  : pb == &list_device ? 'c'
                  : dir                ? 'd'
                  : is_link(pb)        ? 'l'
                                       : '-';
        meta[1] = pb && (pb->hFileInfo.ioFlAttrib & 1) ? 'L' : '-';
        meta[2] = flags & 0x4000 ? 'I' : '-';
        int k = 3, n;
        if (l->detail == 2) {
            static const char hex[] = "0123456789ABCDEF";
            meta[k++] = flags & 0x1000 ? 'N' : '-';
            meta[k++] = flags & 0x2000 ? 'B' : '-';
            meta[k++] = ' ';
            for (j = 12; j >= 0; j -= 4)
                meta[k++] =
                    pb && pb != &list_device && pb != &list_system ? hex[(flags >> j) & 15] : '-';
        }
        meta[k++] = ' ';
        if (!pb || dir || pb == &list_system || pb == &list_device) {
            memset(meta + k, ' ', 22);
            k += 22;
        } else if (!pb->hFileInfo.ioFlLgLen && !pb->hFileInfo.ioFlRLgLen && !l->human) {
            memcpy(meta + k, "         0          0 ", 22);
            k += 22;
        } else if (!l->human) {
            format_decimal_field(meta + k, (unsigned long)pb->hFileInfo.ioFlLgLen);
            k += 10;
            meta[k++] = ' ';
            format_decimal_field(meta + k, (unsigned long)pb->hFileInfo.ioFlRLgLen);
            k += 10;
            meta[k++] = ' ';
        } else {
            format_size(data, (unsigned long)pb->hFileInfo.ioFlLgLen, 1);
            format_size(resource, (unsigned long)pb->hFileInfo.ioFlRLgLen, 1);
            const char *sizes[2] = {data, resource};
            for (j = 0; j < 2; j++) {
                n = strlen(sizes[j]);
                if (n < 10) {
                    memset(meta + k, ' ', 10 - n);
                    k += 10 - n;
                }
                memcpy(meta + k, sizes[j], n);
                k += n;
                meta[k++] = ' ';
            }
        }
        for (j = 0; j < 8; j++) {
            if (j == 4)
                meta[k++] = ' ';
            unsigned char c = dir || pb == &list_system || pb == &list_device
                                  ? '-'
                                  : ((unsigned char *)&pb->hFileInfo.ioFlFndrInfo)[j];
            meta[k++] = (c >= 32 && c < 127) ? c : '.';
        }
        meta[k++] = ' ';
        if (pb && pb != &list_device && pb != &list_system) {
            unsigned long seconds =
                dir ? (unsigned long)pb->dirInfo.ioDrCrDat : (unsigned long)pb->hFileInfo.ioFlCrDat;
            /* One invocation-local value, exact timestamp key; no directory cache. */
            if (!l->created_valid || l->created_seconds != seconds) {
                format_created(l->created, seconds);
                l->created_seconds = seconds;
                l->created_valid = 1;
            }
            memcpy(meta + k, l->created, 16);
        } else
            memset(meta + k, ' ', 16);
        k += 16;
        meta[k++] = ' ';
        unsigned name_at = k;
        for (const char *p = name; *p; p++)
            meta[k++] = *p;
        if (dir && !l->operand && strcmp(name, ".") && strcmp(name, ".."))
            meta[k++] = '/';
        meta[k++] = '\n';
        LS_PHASE(2);
        if (l->order)
            return list_collect(l, pb, meta, k, name_at);
        list_write(l, meta, k);
        return output_error ? 1 : ls_yield(l->paged) ? 130 : 0;
    }
    if (l->order)
        return list_collect(l, pb, name, strlen(name), 1);
    /* Names arrive encoded; append the directory marker without printf or a
    second length scan. Preserve the historical 103-byte operand display bound. */
    char shown[104];
    int len = 0;
    while (name[len] && len < 103) {
        shown[len] = name[len];
        len++;
    }
    if (dir && strcmp(name, ".") && strcmp(name, "..") && len < 103)
        shown[len++] = '/';
    if (!l->multi) {
        shown[len++] = '\n';
        list_write(l, shown, len);
        return output_error ? 1 : ls_yield(l->paged) ? 130 : 0;
    }
    int width = app_columns();
    /* Advance one fixed cell instead of dividing to find the column count
       and multiplying every item back to its offset. A growing name or a
       resize starts a new row so an old cell never overlaps the new grid. */
    if (len > l->longest || width != l->width || l->next + l->longest > width) {
        if ((e = list_flush(l)))
            return e;
        if (len > l->longest)
            l->longest = len;
        l->width = width;
    }
    int at = l->next;
    if (len > width) {
        shown[len++] = '\n';
        list_write(l, shown, len);
        return output_error ? 1 : ls_yield(l->paged) ? 130 : 0;
    }
    memset(l->row + l->used, ' ', at - l->used);
    memcpy(l->row + at, shown, len);
    l->used = at + len;
    l->next = at + l->longest + 2;
    if (l->used == width)
        return list_flush(l);
    /* Poll immediately after a slow catalog call, even on a partial row. */
    unsigned long now = TickCount();
    if (++l->since_poll == 4 || now - l->last_poll >= 2) {
        l->since_poll = 0;
        l->last_poll = now;
        return app_yield() ? 130 : 0;
    }
    return 0;
}
/* Names are owned only by this list invocation, never retained between calls. */
static int list_measure(Listing *l, const char *raw, unsigned n, const char *shown, int dir) {
    unsigned displayed = strlen(shown);
    int width = (int)displayed + dir;
    if (width > l->longest)
        l->longest = width;
    if (l->names) {
        /* Keep native lengths so escaping never forces an earlier second pass.
           Every transformation by encode_name expands the name. Only those
           entries need another encoding when replayed. */
        int escaped = displayed != n;
        if (n > 31 || n + 1 > l->names_capacity - l->named) {
            cli_free(l->names);
            l->names = 0;
            l->named = 0;
        } else {
            l->names[l->named++] = (unsigned char)(n | (dir ? 0x80 : 0) | (escaped ? 0x40 : 0));
            memcpy(l->names + l->named, raw, n);
            l->named += n;
        }
    }
    return app_yield() ? 130 : 0;
}

static int list_replay(Listing *l, int all) {
    unsigned at = 0;
    CInfoPBRec pb;
    memset(&pb, 0, sizeof pb);
    /* Navigation entries are in display form. Literal HFS dot names are tagged below. */
    if (all) {
        int e = list_item(l, ".", 0);
        if (e)
            return e;
        e = list_item(l, "..", 0);
        if (e)
            return e;
    }
    while (at < l->named) {
        unsigned tag = l->names[at++], n = tag & 31;
        char stored[32], shown[100];
        memcpy(stored, l->names + at, n);
        stored[n] = 0;
        at += n;
        const char *name = stored;
        int e;
        if (tag & 0x40) {
            e = encode_name(stored, shown, sizeof shown);
            if (e) {
                error("ls", e);
                return 1;
            }
            name = shown;
        }
        pb.hFileInfo.ioFlAttrib = (tag & 0x80) ? 16 : 0;
        if ((e = list_item(l, name, &pb)))
            return e;
    }
    return list_flush(l);
}

static unsigned long list_ticks, list_first, list_entries;
static int list_walk(const char *s, const char *up, const CInfoPBRec *current, int detail, int all,
                     int devices, Listing *l) {
    LS_START;
    unsigned long started = TickCount();
    int e, i;
    list_first = list_entries = 0;
    if (!l->tree)
        app_page_begin();
    int mounts = !strcmp(up, "/mnt");
    if (!mounts) {
        if (!(current->hFileInfo.ioFlAttrib & 16)) {
            e = list_item(l, s, current);
            return e ? e : list_flush(l);
        }
    }
    if (l->measure && all) {
        /* Navigation entries are never suffixed or stored in the name block. */
        l->longest = 2;
    } else if (all && detail >= 0) {
        if ((e = list_item(l, ".", mounts ? 0 : current)))
            return e;
        CInfoPBRec parent;
        char path[PATH_CAP], native[PATH_CAP];
        strcpy(path, up);
        parent_path(path);
        const CInfoPBRec *p = 0;
        if ((detail > 0 || (l->order && (l->order->flags & LIST_TIME))) && strcmp(path, "/mnt")) {
            /* A resolved HFS folder already identifies its parent. Only the
             * pseudo-root, mounts and missing IDs require a namespace lookup. */
            if (!mounts && !strcmp(up, "/"))
                p = current;
            else if (!mounts && current->dirInfo.ioDrParID >= 2) {
                memset(&parent, 0, sizeof parent);
                parent.dirInfo.ioVRefNum = current->dirInfo.ioVRefNum;
                parent.dirInfo.ioDrDirID = current->dirInfo.ioDrParID;
                parent.dirInfo.ioFDirIndex = -1;
                parent.dirInfo.ioNamePtr = (unsigned char *)native;
                if (!PBGetCatInfoSync(&parent))
                    p = &parent;
            }
            if (!p && !cli_resolve_info(path, native, 0, &parent))
                p = &parent;
        }
        if ((e = list_item(l, "..", p)))
            return e;
    }
    int root = !strcmp(up, "/");
    if (root) {
        e = l->measure ? list_measure(l, "builtin", 7, "builtin", 1)
                       : list_item(l, "builtin", NULL);
        if (e)
            return e;
        list_entries++;
        if (sys_available()) {
            e = l->measure ? list_measure(l, "sys", 3, "sys", 1) : list_item(l, "sys", NULL);
            if (e)
                return e;
            list_entries++;
        }
    }
    if (devices) {
        int slots = DEVICE_SLOTS + storage_slots();
        for (int slot = 1; slot <= slots; slot++) {
            char node[12];
            const char *name = device_name(slot, devices, node);
            if (!name)
                continue;
            e = l->measure ? list_measure(l, name, strlen(name), name, 0)
                           : list_item(l, name, &list_device);
            if (e)
                return e;
            list_entries++;
        }
    }
    LS_PHASE(0);
    short v = mounts ? 0 : current->dirInfo.ioVRefNum;
    long id = mounts ? 0 : current->dirInfo.ioDrDirID;
    /* Reuse the synchronous parameter block. HFS overwrites ioDirID, so restore
    the explicit volume, parent ID and index before every call. */
    CInfoPBRec pb;
    unsigned char name[256];
    memset(&pb, 0, sizeof pb);
    for (i = 1;; i++) {
        char raw[32], shown[100];
        const CInfoPBRec *entry = &pb;
        if (mounts) {
            e = volume_name(i, raw);
            if (e == nsvErr)
                break;
            if (!e && !all && raw[0] == '.') {
                if (app_yield())
                    return 130;
                continue;
            }
            if (!e)
                e = volume_label(raw, shown);
            if (e) {
                error("ls", e);
                return 1;
            }
            entry = 0;
            if (detail > 0 || (l->order && (l->order->flags & LIST_TIME))) {
                char root[40];
                snprintf(root, sizeof root, "%s:", raw);
                if (!info(root, &pb))
                    entry = &pb;
            }
        } else {
            if (i > 32767) {
                error("ls", paramErr);
                return 1;
            }
            pb.hFileInfo.ioNamePtr = name;
            pb.hFileInfo.ioVRefNum = v;
            pb.hFileInfo.ioDirID = id;
            pb.hFileInfo.ioFDirIndex = i;
            e = PBGetCatInfoSync(&pb);
            if (e == fnfErr)
                break;
            if (e) {
                error("ls", e);
                return 1;
            }
            if (!all && name[0] && name[1] == '.') {
                if (app_yield())
                    return 130;
                continue;
            }
            /* HFS names are at most 31 bytes; reject malformed results before use. */
            if (name[0] > 31) {
                error("ls", bdNamErr);
                return 1;
            }
            name[name[0] + 1] = 0;
            if (root && same_name((char *)name + 1, "builtin"))
                continue;
            if (devices && device_present((char *)name + 1, devices))
                continue;
            if (encode_name((char *)name + 1, shown, sizeof shown))
                return 1;
        }
        /* The optional width pass already sees every real child. Never
           enqueue it twice on a low-memory two-pass listing. */
        if (!mounts && (pb.hFileInfo.ioFlAttrib & 16) && l->tree && !l->order &&
            (l->measure || !l->multi || detail) && list_child(l->tree, shown, &pb))
            return 1;
        LS_PHASE(1);
        list_entries++;
        if (l->measure)
            /* Replay volume labels exactly as shown. Long labels fall back
             * to the ordinary second pass instead of changing their spelling. */
            e = list_measure(l, mounts ? shown : (char *)name + 1, mounts ? strlen(shown) : name[0],
                             shown, !entry || (entry->hFileInfo.ioFlAttrib & 16));
        else
            e = list_item(l, shown, entry);
        if (e)
            return e;
        if (list_entries == 1) {
            if (!l->order && (!l->multi || detail)) {
                term_present();
                list_first = TickCount() - started;
            }
        }
    }
    return list_flush(l);
}
/* Match only the installation's dev directory, including a native or /mnt alias. */
static int list_device_directory(const char *native) {
    const char *leaf = strrchr(native, ':');
    if (!leaf || !same_name(leaf + 1, "dev"))
        return 0;
    char dev[PATH_CAP];
    return !resolve("/dev", dev) && same_name(native, dev);
}

enum { LIST_AUTO, LIST_ONE, LIST_COLUMNS, LIST_OPERAND };

static int list_ordered(const char *s, const char *up, const CInfoPBRec *current, int all,
                        int devices, Listing *l, int order) {
    ListOrder o = {0, 0, order};
    l->order = &o;
    int e = list_walk(s, up, current, l->detail, all, devices, l);
    l->order = 0;
    if (!e)
        e = list_sort(&o);
    CInfoPBRec pb;
    if (!e && !l->detail) {
        memset(&pb, 0, sizeof pb);
        l->width = app_columns();
    }
    for (ListRow *r = o.rows; !e && r; r = r->next) {
        if (l->detail) {
            list_write(l, r->text, r->size);
            e = output_error ? 1 : ls_yield(l->paged) ? 130 : 0;
            if (!e && l->tree && r->directory && r->text[r->size - 2] == '/') {
                /* list_write has consumed the line. Drop only the directory suffix. */
                r->text[r->size - 2] = 0;
                e = list_child(l->tree, r->text + r->directory, 0);
            }
        } else {
            pb.hFileInfo.ioFlAttrib = r->directory ? 16 : 0;
            e = r->directory && l->tree && list_child(l->tree, r->text, 0)
                    ? 1
                    : list_item(l, r->text, &pb);
        }
    }
    while (o.block) {
        ListBlock *b = o.block;
        o.block = b->prev;
        cli_free(b);
    }
    return e ? e : list_flush(l);
}

/* Decide on headings only after the ordinary lookup has identified a
 * directory. A file operand already prints its own name. */
static void list_heading(const char *path, int flags) {
    if (flags & LIST_GAP)
        say("\n");
    if (flags & LIST_HEADING) {
        say(path);
        say(":\n");
    }
}

static int list_impl(const char *s, int detail, int all, int paged, int human, int display,
                     ListTree *tree) {
    Listing l;
    memset(&l, 0, sizeof l);
    l.detail = detail;
    l.human = human;
    l.paged = paged;
    int order = display & (LIST_REVERSE | LIST_TIME | LIST_SIZE);
    int heading = display & (LIST_HEADING | LIST_GAP);
    display &= ~(order | heading);
    l.operand = display == LIST_OPERAND;
    l.multi = display == LIST_COLUMNS || (display == LIST_AUTO && output_ref < 0 && !script_depth);
    /* Buffer only native file output, not terminal/session/device streams. Failure
    to obtain this optional working memory retains direct streaming. */
    if (output_ref >= 0 && detail >= 0 && !l.operand)
        l.buffer = cli_alloc(LIST_BUFFER_SIZE);
    unsigned long start = TickCount();
    char np[PATH_CAP], up[PATH_CAP];
    /* Only the optional canonical result is read on a failed resolution. */
    up[0] = 0;
    CInfoPBRec current;
    /* Resolve once for both passes. This metadata belongs only to this invocation. */
    int e;
    if (!strncmp(s, "/sys", 4)) {
        SysNode node;
        int kind = sys_lookup(s, &node);
        if (kind) {
            memset(&current, 0, sizeof current);
            app_page_begin();
            l.longest = 16;
            if (kind > 0 && kind != SYS_VALUE)
                list_heading(s, heading);
            if (kind < 0) {
                error("ls", kind);
                e = 1;
            } else if (l.operand || kind == SYS_VALUE)
                e = list_item(&l, s, kind == SYS_VALUE ? &list_system : NULL);
            else
                for (int i = 0;; i++) {
                    char child[100];
                    int type;
                    e = sys_child(kind, i, child, &type);
                    if (e == fnfErr) {
                        e = 0;
                        break;
                    }
                    if (e) {
                        error("ls", e);
                        e = 1;
                        break;
                    }
                    e = list_item(&l, child, type == SYS_VALUE ? &list_system : NULL);
                    if (e)
                        break;
                }
            if (!e)
                e = list_flush(&l);
            goto finished;
        }
    }
    if (builtin_directory(s) || !strncmp(s, "/builtin/", 9)) {
        /* Shell entries have no HFS backing or Finder metadata. */
        memset(&current, 0, sizeof current);
        app_page_begin();
        if (!builtin_directory(s)) {
            if (!builtin_rank(s + 9)) {
                error("ls", fnfErr);
                e = 1;
            } else
                e = list_item(&l, s, &current);
        } else if (l.operand)
            e = list_item(&l, s, NULL);
        else {
            e = 0;
            list_heading(s, heading);
            l.longest = 11;
            for (int i = 0; builtins[i].name[0] && !e; i++)
                e = list_item(&l, builtins[i].name, &current);
        }
        if (!e)
            e = list_flush(&l);
        goto finished;
    }
    if (tree && tree->current && tree->current->id && !(detail && all)) {
        /* Detailed -a needs true self and parent records. Other modes use
           only the volume, folder ID and count hint from the catalog. */
        memset(&current, 0, sizeof current);
        current.hFileInfo.ioFlAttrib = 16;
        current.dirInfo.ioVRefNum = tree->volume;
        current.dirInfo.ioDrDirID = tree->current->id;
        current.dirInfo.ioDrNmFls = tree->current->count;
        np[0] = 0;
        e = 0;
    } else if (l.operand || tree) {
        /* -d and -R never follow a final link, even if a queued child changed. */
        e = strlen(s) >= PATH_CAP ? bdNamErr : resolve_ex(s, np, up, 0);
        if (!e)
            e = info(np, &current);
    } else
        e = cli_resolve_info(s, np, up, &current);
    int devices =
        !e && !l.operand && (current.hFileInfo.ioFlAttrib & 16) &&
        (!strcmp(up, "/dev") || list_device_directory(np));
    if (devices)
        devices |= adb_devices(NULL) | sound_device() | slot_devices();
    /* A reserved device lookup deliberately stops before the HFS catalog. Reuse
    that native path only after confirming it identifies this installation. */
    if (e == permErr && *up) {
        char *leaf = strrchr(np, ':');
        unsigned sound = leaf && same_name(leaf + 1, "sound") ? sound_device() : 0;
        if (leaf && (device_index(leaf + 1) >= 0 || adb_address(leaf + 1) || sound ||
                     storage_present(leaf + 1) || slot_number(leaf + 1))) {
            *leaf = 0;
            if (list_device_directory(np)) {
                l.multi = 0;
                e = list_item(&l, s, &list_device);
                if (!e && detail > 0 && sound) {
                    list_drain(&l);
                    say(sound & SOUND_DRIVER ? "Driver: .Sound (-4)\n" : "Driver: unknown\n");
                    if (sound & SOUND_ATTRIBUTES) {
                        say(sound & SOUND_STEREO ? "Stereo: yes" : "Stereo: not reported");
                        say(sound & SOUND_INPUT ? ", built-in input: yes\n"
                                                : ", built-in input: not reported\n");
                    } else
                        say("Capabilities: unknown\n");
                }
                if (!e)
                    e = list_flush(&l);
                goto finished;
            }
        }
    }
    /* /mnt is virtual even when its backing folder is absent. */
    if (e == fnfErr) {
        int missing = e;
        if (!resolve_ex(s, np, up, 1) && !strcmp(up, "/mnt"))
            e = 0;
        else
            e = missing;
    }
    if (e) {
        error("ls", e);
        e = 1;
    }
    if (!e && l.operand) {
        app_page_begin();
        if (detail)
            e = list_item(&l, s, !strcmp(up, "/mnt") ? 0 : &current);
        else {
            /* Keep the full typed pathname, including any literal HFS slash. */
            say(s);
            say("\n");
            e = output_error ? 1 : ls_yield(paged) ? 130 : 0;
        }
        goto finished;
    }
    int mounts = !e && !strcmp(up, "/mnt");
    int directory = !e && (mounts || (current.hFileInfo.ioFlAttrib & 16));
    if (directory && !tree && heading)
        list_heading(s, heading);
    if (tree && directory) {
        list_heading(s, LIST_HEADING | (tree->prefix ? LIST_GAP : heading));
        if (output_error || ls_yield(paged)) {
            e = output_error ? 1 : 130;
            goto finished;
        }
        /* List the mount points, but descend only into explicitly named volumes. */
        if (!mounts) {
            l.tree = tree;
            tree->volume = current.dirInfo.ioVRefNum;
            tree->tail = &tree->next;
            if (s != tree->path)
                strcpy(tree->path, !strncmp(s, "native:", 7) ? up : s);
            tree->prefix = strlen(tree->path);
            if (tree->prefix && tree->path[tree->prefix - 1] != '/')
                tree->prefix++;
        }
    }
    if (order && directory) {
        e = list_ordered(s, up, &current, all, devices, &l, order);
        goto finished;
    }
    if (!e && l.multi && !detail) {
        /* cli_alloc preserves UI/error headroom. Failure simply keeps two passes. */
        if (!directory)
            l.multi = 0; /* A single file requires no width pass. */
        else {
            l.names_capacity = LIST_NAMES_SIZE;
            if (!mounts) {
                /* The catalog count sizes storage only. Always enumerate to native EOF. */
                unsigned count = (unsigned short)current.dirInfo.ioDrNmFls;
                if (count > 50) {
                    unsigned long bytes = (unsigned long)count * 32;
                    l.names_capacity = bytes > LIST_NAMES_MAX ? LIST_NAMES_MAX : (unsigned)bytes;
                }
            }
            l.names = cli_alloc(l.names_capacity);
            l.measure = 1;
            e = list_walk(s, up, &current, detail, all, devices, &l);
            l.measure = 0;
            l.width = app_columns();
        }
    }
    if (!e)
        e = l.names ? list_replay(&l, all) : list_walk(s, up, &current, detail, all, devices, &l);
finished:
    list_ticks = TickCount() - start;
    /* Preserve already produced output on catalog errors and cancellation. Never
    retry a failed write; stream_write has already handled short writes. */
    list_drain(&l);
    if (l.buffer)
        cli_free(l.buffer);
    if (l.names)
        cli_free(l.names);
    return e == 130 ? 130 : output_error ? 1 : e;
}
static int list_recursive(const char *s, int detail, int all, int paged, int human, int display) {
    ListTree tree;
    tree.current = 0;
    tree.next = 0;
    tree.prefix = 0;
    app_page_begin();
    int e = list_impl(s, detail, all, paged, human, display, &tree);
    while (tree.next) {
        ListChild *p = tree.next;
        tree.next = p->next;
        if (!e) {
            tree.path[p->prefix - 1] = '/';
            strcpy(tree.path + p->prefix, p->name);
        }
        tree.current = p;
        if (!e)
            e = list_impl(tree.path, detail, all, paged, human, display, &tree);
        cli_free(p);
    }
    return e;
}

/* Batch bulk paints, but keep event polling at two ticks and page/first-entry
   presentation immediate. Restore the ordinary cadence on every exit. */
static int list(const char *s, int detail, int all, int paged, int human, int display) {
    app_output_batch(1);
    int e = (display & LIST_TREE)
                ? list_recursive(s, detail, all, paged, human, display & ~LIST_TREE)
                : list_impl(s, detail, all, paged, human, display, 0);
    app_output_batch(0);
    return e;
}
/* Options are validated first. Revisit borrowed argv for operands instead of
   copying them into a fixed stack array; no allocation or argv mutation. */
static const char *listing_operand(int argc, char **av, int *index, int *options) {
    while (*index < argc) {
        const char *path = av[(*index)++];
        if (*options && !strcmp(path, "--")) {
            *options = 0;
            continue;
        }
        if (*options && path[0] == '-' && path[1])
            continue;
        return path;
    }
    return NULL;
}

static int ls_command(int argc, char **av) {
    if (argc == 2 && !strcmp(av[1], "--help"))
        return help_output(
            1, "Usage: ls [-lah1CdPrtSR] [--full] [--legend] [--] [path ...]\n"
               "\n"
               "List in HFS catalog order.\n"
               "\n"
               "Options:\n"
               "  -l\tKind, flags, both forks, type, creator, date, name.\n"
               "  -a\tInclude dot names, . and ..\n"
               "Named files always show. Literal HFS . and .. print as %2E and %2E%2E.\n"
               "  -h\tKiB/MiB. Zero means empty.\n"
               "  -1\tOne per line.\n"
               "  -C\tColumns even when redirected. -l wins.\n"
               "  -R\tList subdirectories. Skip links and stop at /mnt. -d wins.\n"
               "  -r\tReverse directory order, including ties.\n"
               "  -t\tNewest HFS modification first.\n"
               "  -S\tLargest combined logical fork size first. Directories count as zero.\n"
               "Last -t or -S wins. Ties keep catalog order.\n"
               "  -d\tList paths themselves. Do not follow links.\n"
               "  -P\tDisable paging.\n"
               "  --full\tAdd N/B flags and Finder hex.\n"
               "  --legend\tExplain columns. Implies -l.\n"
               "Long listing:\n"
               "  d directory, l Clarice link, c stream or informational device, - file.\n"
               "  L locked, I Finder invisible, N name-locked, B bundle if supported, - clear.\n"
               "  Logical bytes, blank for directories or devices.\n"
               "  HFS creation date YYYY-MM-DD HH:MM if known.\n"
               "  Codes use . for nonprinting bytes, literal ???? and ---- for directories.\n"
               "HFS has no Unix owners, groups or permissions.\n"
               "\n"
               "Example:\n"
               "  ls --legend /mnt\n");
    int recursive = 0, order = 0, detail = 0, all = 0, paged = 1, human = 0, display = LIST_AUTO,
        legend = 0, options = 1, n = 0, i;
    int operand = 1, operand_options = 1;
    for (i = 1; i < argc; i++) {
        if (options && !strcmp(av[i], "--legend")) {
            legend = 1;
            continue;
        }
        if (options && !strcmp(av[i], "--full")) {
            detail = 2;
            continue;
        }
        if (options && !strcmp(av[i], "--")) {
            options = 0;
            continue;
        }
        if (options && av[i][0] == '-' && av[i][1]) {
            const char *f = av[i] + 1;
            while (*f) {
                switch (*f++) {
                    case 'l':
                        if (!detail)
                            detail = 1;
                        break;
                    case 'a':
                        all = 1;
                        break;
                    case 'h':
                        human = 1;
                        break;
                    case '1':
                    case 'C':
                        if (display != LIST_OPERAND)
                            display = f[-1] == '1' ? LIST_ONE : LIST_COLUMNS;
                        break;
                    case 'R':
                        recursive = LIST_TREE;
                        break;
                    case 'r':
                        order |= LIST_REVERSE;
                        break;
                    case 't':
                    case 'S':
                        order = (order & LIST_REVERSE) | (f[-1] == 't' ? LIST_TIME : LIST_SIZE);
                        break;
                    case 'd':
                        display = LIST_OPERAND;
                        break;
                    case 'P':
                        paged = 0;
                        break;
                    default:
                        errsay("usage: ls [-lah1CdPrtSR] [--full] [--legend] [--] [path ...]\n");
                        return 2;
                }
            }
        } else
            n++;
    }
    if (legend) {
        if (!detail)
            detail = 1;
        if (cli_isatty(1) && app_columns() < 73)
            say("FLG: d directory, l link, c device, - file, L locked, I invisible.\n");
        else
            say("FLG: kind (d directory, l link, c device, - file), L locked, I invisible.\n");
        say("DATA/RESOURCE: logical fork sizes; blank for directories.\n"
            "TYPE/CREA: Macintosh type/creator; '.' marks nonprintable bytes.\n"
            "CREATED: HFS creation date/time. NAME: encoded filename.\n");
        if (human)
            say("Sizes use KiB/MiB; zero means an empty fork.\n");
        else
            say("Sizes are bytes; zero means an empty fork.\n");
        if (detail == 2)
            say("FLAGS also has N name-locked, B bundle; HEX is raw Finder flags.\n");
        if (output_error)
            return 1;
    }
    if (display == LIST_OPERAND)
        recursive = 0;
    int result = 0;
    for (i = 0; i < (n ? n : 1); i++) {
        const char *path = n ? listing_operand(argc, av, &operand, &operand_options) : ".";
        int heading = 0;
        if (n > 1 && display != LIST_OPERAND) {
            if (display == LIST_ONE && !legend)
                heading = LIST_HEADING | (i ? LIST_GAP : 0);
            else
                list_heading(path, (recursive ? 0 : LIST_HEADING) | (i ? LIST_GAP : 0));
        }
        if (legend && (!i || display != LIST_OPERAND)) {
            say(detail == 2 ? "FLAGS HEX  " : "FLG ");
            say("      DATA   RESOURCE TYPE CREA CREATED          NAME\n");
            if (output_error)
                return 1;
        }
        int e = list(path, detail, all, paged && output_ref < 0 && !script_depth, human,
                     display | order | recursive | heading);
        if (e == 130)
            return e;
        if (e)
            result = e;
        if (output_error)
            return 1;
    }
    return result;
}

#include "storage.inc"

/* Keep the compact one-digit layout unless a live drive needs more space.
 * Snapshot only the width. No drive queue pointer survives an event yield. */
static int df_device_width(void) {
    int width = 12;
    for (DrvQEl *d = first_drive(); d; d = (DrvQEl *)d->qLink) {
        int id = d->dQDrive;
        if (id < 10 || d->dQFSID || d->dQRefNum >= 0)
            continue;
        int needed = id < 100 ? 13 : id < 1000 ? 14 : id < 10000 ? 15 : 16;
        unsigned state = ((const unsigned char *)d)[-3];
        if (needed > width && state && state < 0xfc && find_drive(id))
            width = needed;
    }
    return width;
}

static int df_row(HParamBlockRec *pb, int human, int device_width, int avail_width) {
    char size[32], used[32], free_space[32], line[224], raw[32], mount[100];
    unsigned long blocks = (unsigned short)pb->volumeParam.ioVNmAlBlks,
                  free_blocks = (unsigned short)pb->volumeParam.ioVFrBlk,
                  block_size = (unsigned long)pb->volumeParam.ioVAlBlkSiz;
    if (free_blocks > blocks) {
        errsay("df: inconsistent volume allocation counts\n");
        return 1;
    }
    unsigned long long total = (unsigned long long)blocks * block_size,
                       available = (unsigned long long)free_blocks * block_size;
    format_size(size, human ? total : (total + 1023) >> 10, human);
    format_size(used, human ? total - available : (total - available + 1023) >> 10, human);
    format_size(free_space, human ? available : (available + 1023) >> 10, human);
    if (mount_name(pb, mount))
        return 1;
    volume_source(pb, raw);
    unsigned long percent = blocks ? ((blocks - free_blocks) * 100 + blocks - 1) / blocks : 0;
    snprintf(line, sizeof line, "%-*s %7s %7s %*s %3lu%% /mnt/%s\n", device_width, raw, size, used,
             avail_width, free_space, percent, mount);
    say(line);
    return output_error ? 1 : app_yield() ? 130 : 0;
}

static int df_command(int argc, char **av) {
    int human = 0, options = 1, n = 0, i, result = 0;
    int operand = 1, operand_options = 1;
    for (i = 1; i < argc; i++) {
        if (options && !strcmp(av[i], "--")) {
            options = 0;
            continue;
        }
        if (options && av[i][0] == '-' && av[i][1]) {
            const char *p = av[i] + 1;
            while (*p) {
                if (*p == 'h')
                    human = 1;
                else if (*p == 'k')
                    human = 0;
                else {
                    errsay("usage: df [-h|-k] [--] [path ...]\n");
                    return 2;
                }
                p++;
            }
        } else
            n++;
    }
    int device_width = df_device_width();
    /* Human sizes fit in seven columns. Give the spare column to drive.10
     * so its mount point stays in the same place on the compact display. */
    int avail_width = human && device_width > 12 ? 7 : 8;
    char header[64];
    snprintf(header, sizeof header, "%-*s %7s %7s %*s Use%% Mounted on\n", device_width, "Device",
             human ? "Size" : "Size-KB", human ? "Used" : "Used-KB", avail_width,
             human ? "Avail" : "Avail-KB");
    say(header);
    for (i = n ? 0 : 1;; i++) {
        HParamBlockRec pb;
        unsigned char name[256];
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioNamePtr = name;
        int e;
        if (n) {
            if (i >= n)
                break;
            e = volume_operand(listing_operand(argc, av, &operand, &operand_options), &pb, name);
            if (e == 130)
                return e;
        } else {
            pb.volumeParam.ioVolIndex = i;
            e = PBHGetVInfoSync(&pb);
        }
        if (!n && e == nsvErr)
            break;
        if (e) {
            error("df", e);
            if (!n)
                return 1;
            result = 1;
            continue;
        }
        e = df_row(&pb, human, device_width, avail_width);
        if (e == 130)
            return e;
        if (e)
            result = e;
    }
    return result;
}
