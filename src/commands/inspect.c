/* Native HFS traversal and inspection, with demand-allocated traversal and no link following. */
#include "mac-files.h"
#include "../help-output.h"
#include "file-content.h"
#include <errno.h>
static int maxdepth = 2147483647, print_depth = 2147483647, all, summarize, human, unit = 512,
           brief;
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
/* Append a pathname and newline in a single pass on native redirects. */
static void walk_line(const char *s) {
    if (!walk_buffer) {
        say(s);
        say("\n");
        return;
    }
    size_t n = strlen(s);
    if (n + 1 > WALK_BUFFER_SIZE - walk_used)
        walk_drain();
    if (!output_error) {
        memcpy(walk_buffer + walk_used, s, n);
        walk_used += n;
        walk_buffer[walk_used++] = '\n';
    }
}
#include "find-predicates.h"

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
    /* All frame fields are assigned below. Avoid clearing PATH_CAP bytes. */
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
        if (!du)
            strcpy(canonical, path);
    } else {
        e = resolve_ex(path, native, du ? NULL : canonical, 0);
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
    f->size = f->directory ? 0
                           : (unsigned long)pb.hFileInfo.ioFlPyLen +
                                 (unsigned long long)(unsigned long)pb.hFileInfo.ioFlRPyLen;
    if (!du) {
        const char *base = strrchr(canonical, '/');
        base = base && base[1] ? base + 1 : canonical;
        if (selected(path, base, &pb))
            walk_line(path);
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
    walk_line(path);
}
static int walk_entries(const char *path, int depth, int du, unsigned long long *total) {
    int status = 0;
    if (total)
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
            char enc[100], child[PATH_CAP];
            /* Restore the parent and volume. HFS overwrites the result block. */
            memset(&pb, 0, sizeof pb);
            pb.hFileInfo.ioNamePtr = name;
            pb.hFileInfo.ioVRefNum = f->volume;
            pb.hFileInfo.ioDirID = f->dirid;
            pb.hFileInfo.ioFDirIndex = f->index;
            int e = PBGetCatInfoSync(&pb);
            if (!e) {
                if (name[0] > 31)
                    e = bdNamErr;
                else
                    name[name[0] + 1] = 0;
            }
            if (!e) {
                f->index++;
                /* A totals-only leaf already has both fork sizes. Keep path
                   validation near the limit, even when the row is hidden. */
                int show_file = du && all && f->depth < print_depth;
                if (!du || show_file || isdir(&pb) ||
                    strlen(f->path) + 3 * name[0] + 2 >= PATH_CAP) {
                    e = encode_name((char *)name + 1, enc, sizeof enc);
                    if (!e)
                        e = join_path(f->path, enc, child);
                }
                if (e) {
                    walk_error(f->path, e);
                    status = 1;
                } else if (!isdir(&pb)) {
                    /* No traversal frame for a leaf. Keep the child cancellation point. */
                    if (!du && selected(child, enc, &pb))
                        walk_line(child);
                    if (app_yield()) {
                        status = 130;
                        break;
                    }
                    if (output_error) {
                        status = 1;
                        break;
                    }
                    /* Plain find never requests an allocation total. */
                    if (!total)
                        continue;
                    unsigned long long size =
                        (unsigned long)pb.hFileInfo.ioFlPyLen +
                        (unsigned long long)(unsigned long)pb.hFileInfo.ioFlRPyLen;
                    f->size += size;
                    if (show_file)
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
        if (du && (!f->depth || (!summarize && f->depth <= print_depth)))
            walk_size(f->path, f->size);
        WalkFrame *parent = f->parent;
        if (total) {
            if (parent)
                parent->size += f->size;
            else
                *total = f->size;
        }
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
    if (output_ref >= 0 && (!du || (!summarize && print_depth)))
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
        if (content.suggest_type) {
            say("; suggested type '");
            say(content.suggest_type);
            say("', creator unknown\n");
        } else
            say("; suggested codes unknown\n");
    }
    return output_error ? 1 : 0;
}
static int usage(const char *name, int fd) {
#ifdef CLARICE_TOOL
    name = CLARICE_TOOL;
#endif
    const char *text;
    if (!strcmp(name, "find"))
        text =
            "Usage: find [path ...] [expression]\n"
            "\n"
            "Walk HFS directories. Starts at the current directory by default and skips "
            "symbolic-link targets.\n"
            "\n"
            "Tests (strongest first: !, implicit or explicit -a, -o). Quote parentheses.\n"
            "  -name PATTERN\tMatch an encoded basename.\n"
            "  -iname PATTERN\tIgnore ASCII case in basename.\n"
            "  -size [+|-]N[bck]\tLogical bytes in both forks, rounded up in 512-byte blocks (b, "
            "default), bytes (c) or KiB (k). Folders count as zero.\n"
            "  -mtime [+|-]N\tComplete days since modification. + more, - fewer, otherwise exact.\n"
            "  -empty\tFolder with no entries or regular file with two empty forks.\n"
            "  -path PATTERN\tMatch the printed pathname.\n"
            "  -type f|d|l\tf regular file, d directory, l Clarice link.\n"
            "  -maxdepth N\tLimit descent. Traversal uses available memory.\n"
            "  -print\tPrint matches (default). In boolean expressions only reached -print "
            "actions print.\n"
            "Quote patterns. Supports *, ?, brackets/ranges, ! negation, ASCII classes and "
            "backslash escapes. Native names are bytes.\n"
            "Use a shell loop for commands. No -exec.\n"
            "\n"
            "Example:\n"
            "  find . '(' -name '*.c' -o -name '*.h' ')'\n";
    else if (!strcmp(name, "du"))
        text = "Usage: du [-ashk] [-d depth] [--] [path ...]\n"
               "\n"
               "Report allocated space in both forks. Links are not followed.\n"
               "\n"
               "Options:\n"
               "  -d N\tPrint to depth N, counting all descendants. Arguments are depth 0.\n"
               "  -a\tInclude files.\n"
               "  -s\tShow only argument totals. Incompatible with -a or any -d except -d 0.\n"
               "  -h\tUse readable units.\n"
               "  -k\tUse 1024-byte units. Default: 512-byte units.\n"
               "HFS catalog and directory overhead are excluded. Traversal is limited by available "
               "memory and native path capacity.\n"
               "\n"
               "Example:\n"
               "  du -sh /home\n";
    else
        text = "Usage: file [-b] [--] FILE...\n"
               "\n"
               "Show HFS type, creator, fork sizes and likely contents.\n"
               "Print link targets without following them. Never change Finder codes.\n"
               "\n"
               "Options:\n"
               "  -b\tOmit filenames.\n"
               "\n"
               "Read up to 512 data bytes. Recognise text, JPEG, GIF, PNG, PDF,\n"
               "StuffIt, Compact Pro, BinHex and MacBinary headers where possible.\n"
               "A header does not verify the contents. Suggestions apply to data-only files. "
               "Resource data and filename extensions are ignored.\n"
               "\n"
               "Example:\n"
               "  file archive.bin\n";
    int rc = help_output(fd, text);
    if (rc)
        return rc;
    return help_output(fd, "\nExit status: 0 success, 1 file error, 2 usage, 130 interrupted.\n");
}
int clarice_main(int argc, char **av) {
#ifdef CLARICE_TOOL
    const char *name = CLARICE_TOOL;
#else
    const char *name = strrchr(av[0], '/');
    name = name ? name + 1 : av[0];
#endif
    if (argc == 2 && !strcmp(av[1], "--help"))
        return usage(name, 1);
    int i = 1, status = 0;
    if (!strcmp(name, "find")) {
        int first = 1;
        while (i < argc && av[i][0] != '-' && strcmp(av[i], "!") && strcmp(av[i], "(") &&
               strcmp(av[i], ")"))
            i++;
        int roots = i - first;
        if (i < argc) {
            tests = cli_alloc((argc - i) * sizeof *tests);
            if (!tests) {
                error("find", memFullErr);
                return 1;
            }
            if (!parse_tests(argc - i, av + i)) {
                cli_free(tests);
                usage(name, 2);
                return 2;
            }
        }
        for (i = 0; i < (roots ? roots : 1); i++) {
            int rc = walk(roots ? av[first + i] : ".", 0, 0, NULL);
            if (rc == 130) {
                status = rc;
                break;
            }
            if (rc)
                status = rc;
            if (output_error)
                break;
        }
        if (tests)
            cli_free(tests);
        return status;
    }

    int du = !strcmp(name, "du"), limited = 0;
    for (; i < argc && av[i][0] == '-' && av[i][1]; i++) {
        if (!strcmp(av[i], "--")) {
            i++;
            break;
        }
        for (int j = 1; av[i][j]; j++) {
            char c = av[i][j];
            if (du && c == 'a')
                all = 1;
            else if (du && c == 'd') {
                const char *arg = av[i] + j + 1;
                if (!*arg)
                    arg = ++i < argc ? av[i] : "";
                char *end;
                errno = 0;
                long n = strtol(arg, &end, 10);
                if (*arg < '0' || *arg > '9' || errno || *end || n < 0 || n > 2147483647L) {
                    usage(name, 2);
                    return 2;
                }
                print_depth = n;
                limited = 1;
                break;
            } else if (du && c == 's')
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
    if (du && summarize && (all || (limited && print_depth))) {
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
