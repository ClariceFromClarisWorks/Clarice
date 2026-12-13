/* Native HFS traversal and inspection, with demand-allocated traversal and no link following. */
#include "mac-files.h"
#include "../help-output.h"
#include "file-content.h"
#include <errno.h>
static char **predicates;
static int predicate_count;
static int maxdepth = 2147483647, all, summarize, human, unit = 512, brief;
static int match(const char *p, const char *s) {
    extern int clarice_fnmatch(const char *, const char *, int);
    return clarice_fnmatch(p, s, 0) == 0;
}
/* Borrow validated invocation arguments; every predicate is conjunctive.
   No retained matching state or separately allocated expression tree. */
static int selected(const char *path, const char *base, int directory, int link) {
    for (int i = 0; i < predicate_count; i++) {
        const char *op = predicates[i];
        if (!strcmp(op, "-print"))
            continue;
        const char *value = predicates[++i];
        if (!strcmp(op, "-name") && !match(value, base))
            return 0;
        if (!strcmp(op, "-path") && !match(value, path))
            return 0;
        if (!strcmp(op, "-type") && *value != (link ? 'l' : directory ? 'd' : 'f'))
            return 0;
    }
    return 1;
}
/* A native redirect (including a pipeline spool) otherwise writes every path
   and newline separately. Terminal and device streams keep immediate output. */
extern short output_ref;
enum { WALK_BUFFER_SIZE = 4096 };
static char *walk_buffer;
static unsigned walk_used;
static void walk_drain(void) {
    if (walk_used && !output_error)
        emit(walk_buffer, walk_used);
    walk_used = 0;
}
static void walk_say(const char *s) {
    if (!walk_buffer) {
        say(s);
        return;
    }
    size_t n = strlen(s); /* One path, size field, tab or newline. */
    if (n > WALK_BUFFER_SIZE - walk_used)
        walk_drain();
    if (!output_error) {
        memcpy(walk_buffer + walk_used, s, n);
        walk_used += n;
    }
}
static void walk_error(const char *path, int err) {
    walk_drain();
    error(path, err);
}
/* Iterative depth-first traversal: one reclaimable frame per active directory.
   No recursion, directory-wide result array, or arbitrary depth ceiling. */
typedef struct WalkFrame {
    struct WalkFrame *parent;
    char path[PATH_CAP];
    short volume;
    long dirid;
    unsigned long long size;
    int depth, index, directory;
} WalkFrame;
static WalkFrame *walk_frame(const char *path, int depth, WalkFrame *parent, int du, int *status,
                             const CInfoPBRec *known) {
    WalkFrame *f = cli_alloc(sizeof *f);
    CInfoPBRec pb;
    char canonical[PATH_CAP], native[PATH_CAP];
    if (!f && walk_buffer) {
        walk_drain();
        cli_free(walk_buffer);
        walk_buffer = NULL;
        f = cli_alloc(sizeof *f);
    }
    if (!f) {
        walk_error(path, memFullErr);
        *status = 1;
        return NULL;
    }
    memset(f, 0, sizeof *f);
    f->parent = parent;
    f->depth = depth;
    f->index = 1;
    if (strlen(path) >= PATH_CAP) {
        walk_error(path, bdNamErr);
        *status = 1;
        cli_free(f);
        return NULL;
    }
    strcpy(f->path, path);
    int e = 0;
    /* Indexed HFS enumeration already returns both forks and Finder metadata.
    Reuse that snapshot rather than resolving/statting every child again.
    No link following; retain the encoded CLI path for output only. */
    if (known) {
        pb = *known;
        strcpy(canonical, path);
    } else {
        e = resolve_ex(path, native, canonical, 0);
        if (!e)
            e = info(native, &pb);
    }
    if (!e) {
        f->volume = parent ? parent->volume : pb.hFileInfo.ioVRefNum;
        if (!f->volume)
            e = nsvErr;
    } /* Never use the default-volume selector. */
    if (e) {
        walk_error(path, e);
        *status = 1;
        cli_free(f);
        return NULL;
    }
    f->directory = isdir(&pb);
    f->dirid = f->directory ? pb.dirInfo.ioDrDirID : 0;
    int link = is_link(&pb);
    f->size = f->directory ? 0
                           : (unsigned long)pb.hFileInfo.ioFlPyLen +
                                 (unsigned long long)(unsigned long)pb.hFileInfo.ioFlRPyLen;
    const char *base = strrchr(canonical, '/');
    base = base && base[1] ? base + 1 : canonical;
    if (!du && selected(path, base, f->directory, link)) {
        walk_say(path);
        walk_say("\n");
    }
    return f;
}
static void walk_size(const char *path, unsigned long long size) {
    char b[64];
    if (human)
        format_size(b, size, 1);
    else
        snprintf(b, sizeof b, "%lu", (unsigned long)((size + unit - 1) / unit));
    walk_say(b);
    walk_say("\t");
    walk_say(path);
    walk_say("\n");
}
static int walk_entries(const char *path, int depth, int du, unsigned long long *total) {
    int status = 0;
    *total = 0;
    WalkFrame *f = walk_frame(path, depth, NULL, du, &status, NULL);
    while (f) {
        if (app_yield()) {
            status = 130;
            break;
        }
        if (output_error) {
            status = 1;
            break;
        }
        if (f->directory && f->depth < maxdepth) {
            /* The native catalog index is signed 16-bit; fail rather than wrap. */
            if (f->index > 32767) {
                walk_error(f->path, paramErr);
                status = 1;
                break;
            }
            CInfoPBRec pb;
            unsigned char name[256];
            char leaf[32], enc[100], child[PATH_CAP];
            /* Same native indexed enumeration as ls. Restore explicit parent/volume
      every time: HFS overwrites fields in this result block. */
            memset(&pb, 0, sizeof pb);
            pb.hFileInfo.ioNamePtr = name;
            pb.hFileInfo.ioVRefNum = f->volume;
            pb.hFileInfo.ioDirID = f->dirid;
            pb.hFileInfo.ioFDirIndex = f->index;
            int e = PBGetCatInfoSync(&pb);
            if (!e) {
                if (name[0] > 31)
                    e = bdNamErr;
                else {
                    memcpy(leaf, name + 1, name[0]);
                    leaf[name[0]] = 0;
                }
            }
            if (!e) {
                f->index++;
                e = encode_name(leaf, enc, sizeof enc);
                if (!e)
                    e = join_path(f->path, enc, child);
                if (e) {
                    walk_error(f->path, e);
                    status = 1;
                } else if (!isdir(&pb)) {
                    /* A leaf has no traversal state to retain. Keep the old child yield
        before accounting/output, including cancellation and output errors. */
                    if (!du && selected(child, enc, 0, is_link(&pb))) {
                        walk_say(child);
                        walk_say("\n");
                    }
                    if (app_yield()) {
                        status = 130;
                        break;
                    }
                    if (output_error) {
                        status = 1;
                        break;
                    }
                    unsigned long long size =
                        (unsigned long)pb.hFileInfo.ioFlPyLen +
                        (unsigned long long)(unsigned long)pb.hFileInfo.ioFlRPyLen;
                    f->size += size;
                    if (du && all)
                        walk_size(child, size);
                } else {
                    WalkFrame *next = walk_frame(child, f->depth + 1, f, du, &status, &pb);
                    if (next) {
                        f = next;
                        continue;
                    }
                }
            } else if (e != fnfErr) {
                walk_error(f->path, e);
                status = 1;
            } else
                goto finish;
            if (!e)
                continue;
        }
    finish:
        if (du && ((f->directory && (!summarize || !f->depth)) || all || !f->depth))
            walk_size(f->path, f->size);
        WalkFrame *parent = f->parent;
        if (parent)
            parent->size += f->size;
        else
            *total = f->size;
        cli_free(f);
        f = parent;
    }
    while (f) {
        WalkFrame *parent = f->parent;
        cli_free(f);
        f = parent;
    }
    return output_error ? 1 : status;
}
static int walk(const char *path, int depth, int du, unsigned long long *total) {
    if (output_ref >= 0 && (!du || !summarize))
        walk_buffer = cli_alloc(WALK_BUFFER_SIZE);
    int status = walk_entries(path, depth, du, total);
    walk_drain();
    if (walk_buffer) {
        cli_free(walk_buffer);
        walk_buffer = NULL;
    }
    return status == 130 ? 130 : output_error ? 1 : status;
}
static void code4(unsigned long value, char text[17]) {
    static const char hex[] = "0123456789ABCDEF";
    unsigned used = 0;
    for (unsigned i = 0; i < 4; i++) {
        unsigned char c = value >> (24 - 8 * i);
        if (c >= 32 && c < 127 && c != '\'' && c != '\\')
            text[used++] = c;
        else {
            text[used++] = '\\';
            text[used++] = 'x';
            text[used++] = hex[c >> 4];
            text[used++] = hex[c & 15];
        }
    }
    text[used] = 0;
}

static int describe_content(const char *native, const CInfoPBRec *info, FileContent *content) {
    if (info->hFileInfo.ioFlLgLen < 0 || info->hFileInfo.ioFlRLgLen < 0)
        return paramErr;
    unsigned char bytes[512];
    long requested = info->hFileInfo.ioFlLgLen;
    if (requested > (long)sizeof bytes)
        requested = sizeof bytes;
    if (requested) {
        short ref;
        int error = cli_native_open(native, 0, 0, &ref);
        if (error)
            return error;
        long actual = requested;
        error = cli_native_read(ref, bytes, &actual);
        if (!error && actual != requested)
            error = ioErr;
        int closed = cli_native_close(ref);
        if (!error)
            error = closed;
        if (error)
            return error;
    }
    *content =
        file_content(bytes, requested, info->hFileInfo.ioFlLgLen, info->hFileInfo.ioFlRLgLen);
    return 0;
}

static int describe(const char *path) {
    char native[PATH_CAP], canonical[PATH_CAP];
    CInfoPBRec catalog;
    if (app_yield())
        return 130;
    int result = resolve_ex(path, native, canonical, 0);
    if (!result)
        result = info(native, &catalog);
    if (result) {
        error(path, result);
        return 1;
    }
    if (isdir(&catalog)) {
        if (!brief) {
            say(path);
            say(": ");
        }
        say("HFS directory\n");
    } else if (is_link(&catalog)) {
        char target[PATH_CAP];
        result = link_target(native, target);
        if (result) {
            error(path, result);
            return 1;
        }
        if (!brief) {
            say(path);
            say(": ");
        }
        say("Clarice symbolic link to ");
        say(target);
        say("\n");
    } else {
        FileContent content = {"unknown or ambiguous", 0};
        result = describe_content(native, &catalog, &content);
        /* Event service follows the read/close attempt; errors are reported below. */
        int cancelled = app_yield();
        if (result) {
            error(path, result);
            return cancelled ? 130 : 1;
        }
        if (cancelled)
            return 130;
        char type[17], creator[17], text[160];
        code4(catalog.hFileInfo.ioFlFndrInfo.fdType, type);
        code4(catalog.hFileInfo.ioFlFndrInfo.fdCreator, creator);
        if (!brief) {
            say(path);
            say(": ");
        }
        snprintf(
            text, sizeof text,
            "HFS file; stored type '%s', creator '%s'; data %lu bytes, resource %lu bytes; content: ",
            type, creator, (unsigned long)catalog.hFileInfo.ioFlLgLen,
            (unsigned long)catalog.hFileInfo.ioFlRLgLen);
        say(text);
        say(content.description);
        say(content.suggest_text ? "; suggested type 'TEXT', creator unknown\n"
                                 : "; suggested codes unknown\n");
    }
    return output_error ? 1 : 0;
}
static int usage(const char *name, int fd) {
    const char *text;
    if (!strcmp(name, "find"))
        text =
            "Usage:\n"
            "  find [path ...] [-name PATTERN] [-path PATTERN] [-type f|d|l] [-maxdepth N] [-print]\n"
            "Walk HFS directories. Starts at the current directory by default and skips symbolic-link targets.\n"
            "Predicates (all must match):\n"
            "  -name PATTERN\tMatch an encoded basename.\n"
            "  -path PATTERN\tMatch the printed pathname.\n"
            "  -type f|d|l\tMatch a nondirectory, directory or link.\n"
            "  -maxdepth N\tLimit descent. Traversal uses available memory.\n"
            "  -print\tPrint matches (default).\n"
            "Quote patterns. Supports *, ?, brackets/ranges, ! negation, ASCII classes and backslash escapes. Native names are bytes.\n"
            "No -o, -exec or other expressions.\n"
            "Example:\n"
            "  find . -name '*.txt'\n";
    else if (!strcmp(name, "du"))
        text =
            "Usage:\n"
            "  du [-ashk] [--] [path ...]\n"
            "Report allocated space in both forks. Links are not followed.\n"
            "Options:\n"
            "  -a\tInclude files.\n"
            "  -s\tShow only argument totals; cannot combine with -a.\n"
            "  -h\tUse readable units.\n"
            "  -k\tUse 1024-byte units. Default: 512-byte units.\n"
            "HFS catalog and directory overhead are excluded. Traversal is limited by available memory and native path capacity.\n";
    else
        text =
            "Usage:\n"
            "  file [-b] [--] file ...\n"
            "Show HFS kind, symbolic target, stored type/creator and both fork sizes. Links are not followed.\n"
            "Inspect at most 512 data-fork bytes for ASCII text, PNG/GIF/PDF headers or MacBinary II/III framing.\n"
            "Headers are observations, not complete file validation. Other content is unknown or ambiguous.\n"
            "Suggest TEXT only for complete short ASCII data-only files; creator is unknown. Suggestions never change metadata.\n"
            "Resource content is not inspected. No filename-suffix guesses.\n"
            "Options:\n"
            "  -b\tOmit filenames.\n";
    int rc = help_output(fd, text);
    if (rc)
        return rc;
    return help_output(fd, "Status: 0 success, 1 file error, 2 usage, 130 interrupted.\n");
}
int clarice_main(int argc, char **av) {
    const char *name = strrchr(av[0], '/');
    name = name ? name + 1 : av[0];
    if (argc == 2 && !strcmp(av[1], "--help"))
        return usage(name, 1);
    int i = 1, status = 0;
    if (!strcmp(name, "find")) {
        int first = 1;
        while (i < argc && av[i][0] != '-')
            i++;
        int roots = i - first;
        predicates = av + i;
        predicate_count = argc - i;
        /* Validate the complete expression before producing output. */
        for (; i < argc; i++) {
            if (!strcmp(av[i], "-print"))
                continue;
            if (i + 1 >= argc) {
                usage(name, 2);
                return 2;
            }
            if (!strcmp(av[i], "-name") || !strcmp(av[i], "-path")) {
                ++i;
            } else if (!strcmp(av[i], "-type")) {
                const char *value = av[++i];
                if (strlen(value) != 1 || !strchr("fdl", *value)) {
                    usage(name, 2);
                    return 2;
                }
            } else if (!strcmp(av[i], "-maxdepth")) {
                char *end;
                errno = 0;
                long n = strtol(av[++i], &end, 10);
                if (errno || *end || !*av[i] || n < 0 || n > 2147483647L) {
                    usage(name, 2);
                    return 2;
                }
                maxdepth = n;
            } else {
                usage(name, 2);
                return 2;
            }
        }
        for (i = 0; i < (roots ? roots : 1); i++) {
            unsigned long long n;
            int rc = walk(roots ? av[first + i] : ".", 0, 0, &n);
            if (rc == 130)
                return rc;
            if (rc)
                status = rc;
            if (output_error)
                break;
        }
        return status;
    }

    int du = !strcmp(name, "du");
    for (; i < argc && av[i][0] == '-' && av[i][1]; i++) {
        if (!strcmp(av[i], "--")) {
            i++;
            break;
        }
        for (int j = 1; av[i][j]; j++) {
            char c = av[i][j];
            if (du && c == 'a')
                all = 1;
            else if (du && c == 's')
                summarize = 1;
            else if (du && c == 'h')
                human = 1;
            else if (du && c == 'k')
                unit = 1024;
            else if (!du && c == 'b')
                brief = 1;
            else {
                usage(name, 2);
                return 2;
            }
        }
    }
    if (du && all && summarize) {
        usage(name, 2);
        return 2;
    }
    if (i == argc) {
        if (du) {
            unsigned long long n;
            return walk(".", 0, 1, &n);
        }
        usage(name, 2);
        return 2;
    }
    for (; i < argc; i++) {
        unsigned long long n;
        int rc = du ? walk(av[i], 0, 1, &n) : describe(av[i]);
        if (rc == 130)
            return rc;
        if (rc)
            status = rc;
        if (app_yield())
            return 130;
    }
    return status;
}
