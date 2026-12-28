/* Clarice HFS file utilities. Algorithms reside in this loadable command image. */
#include "mac-files.h"
#include "finder-code.h"
#include "../help-output.h"
#include "file-progress.h"
#include "resource-map.h"
static int recursive, preserve, force, parents, nocreate;
static int overwrite, update_only;
extern long cli_read(int, void *, unsigned long);
extern int cli_resolve_info(const char *, char *, char *, CInfoPBRec *);
static unsigned long sequence;
static int fail(const char *what, int e) {
    if (progress_shown) {
        file_progress_known = 0;
        file_progress_show(-1);
        progress_shown = 0;
    }
    error(what, e);
    return e == 130 ? 130 : 1;
}
static void four(unsigned long value, char out[5]) {
    for (int i = 0; i < 4; i++) {
        unsigned char c = value >> (24 - i * 8);
        out[i] = c >= 32 && c < 127 ? c : '.';
    }
    out[4] = 0;
}
static int onoff(const char *s) {
    return !strcmp(s, "on") ? 1 : !strcmp(s, "off") ? 0 : -1;
}
static int attr(int argc, char **av) {
    int i = 1, lock = -1, invisible = -1, has_type = 0, has_creator = 0;
    unsigned long type = 0, creator = 0;
    for (; i < argc && av[i][0] == '-'; i++) {
        if (!strcmp(av[i], "--")) {
            i++;
            break;
        }
        if (i + 1 >= argc)
            return 2;
        if (!strcmp(av[i], "--type")) {
            has_type = parse_finder_code(av[++i], &type);
            if (!has_type)
                return 2;
        } else if (!strcmp(av[i], "--creator")) {
            has_creator = parse_finder_code(av[++i], &creator);
            if (!has_creator)
                return 2;
        } else if (!strcmp(av[i], "--locked")) {
            lock = onoff(av[++i]);
            if (lock < 0)
                return 2;
        } else if (!strcmp(av[i], "--invisible")) {
            invisible = onoff(av[++i]);
            if (invisible < 0)
                return 2;
        } else
            return 2;
    }
    /* The two-operand shorthand is parsed completely before any native writes.
    -- keeps literal filenames containing colons available in inspection mode. */
    if (argc - i == 2 && strchr(av[i + 1], ':') && !(i > 1 && !strcmp(av[i - 1], "--"))) {
        if (i != 1)
            return 2;
        if (strlen(av[2]) != 9 || av[2][4] != ':')
            return 2;
        char t[5];
        memcpy(t, av[2], 4);
        t[4] = 0;
        if (!parse_finder_code(t, &type) || !parse_finder_code(av[2] + 5, &creator))
            return 2;
        has_type = has_creator = 1;
        argc = 2;
    }
    if (i == argc)
        return 2;
    int status = 0;
    for (; i < argc; i++) {
        char native[PATH_CAP], canonical[PATH_CAP], a[5], b[5], text[160];
        CInfoPBRec pb;
        int e = checked(av[i], native, canonical, 0);
        if (!e)
            e = info(native, &pb);
        if (!e && (has_type || has_creator || invisible >= 0 || lock >= 0)) {
            if (isdir(&pb) && (has_type || has_creator || lock >= 0))
                e = paramErr;
            if (!e) {
                if (has_type)
                    pb.hFileInfo.ioFlFndrInfo.fdType = type;
                if (has_creator)
                    pb.hFileInfo.ioFlFndrInfo.fdCreator = creator;
                if (invisible >= 0) {
                    unsigned short flags = isdir(&pb) ? pb.dirInfo.ioDrUsrWds.frFlags
                                                      : pb.hFileInfo.ioFlFndrInfo.fdFlags;
                    flags = invisible ? flags | 0x4000 : flags & ~0x4000;
                    if (isdir(&pb))
                        pb.dirInfo.ioDrUsrWds.frFlags = flags;
                    else
                        pb.hFileInfo.ioFlFndrInfo.fdFlags = flags;
                }
                /* Unlock first only when explicitly requested. Never clear other flags. */
                if (lock == 0)
                    e = cli_native_lock(native, 0);
                if (!e && (has_type || has_creator || invisible >= 0))
                    e = cli_native_set(native, &pb);
                if (!e && lock == 1)
                    e = cli_native_lock(native, 1);
            }
        } else if (!e) {
            say(av[i]);
            say(": ");
            if (isdir(&pb))
                snprintf(text, sizeof text, "directory flags=%04x invisible=%s\n",
                         pb.dirInfo.ioDrUsrWds.frFlags,
                         pb.dirInfo.ioDrUsrWds.frFlags & 0x4000 ? "on" : "off");
            else {
                four(pb.hFileInfo.ioFlFndrInfo.fdType, a);
                four(pb.hFileInfo.ioFlFndrInfo.fdCreator, b);
                snprintf(text, sizeof text,
                         "type='%s' creator='%s' flags=%04x locked=%s invisible=%s\n", a, b,
                         pb.hFileInfo.ioFlFndrInfo.fdFlags,
                         pb.hFileInfo.ioFlAttrib & 1 ? "on" : "off",
                         pb.hFileInfo.ioFlFndrInfo.fdFlags & 0x4000 ? "on" : "off");
            }
            say(text);
        }
        if (e)
            status = fail("hfsattrib", e);
        if (app_yield())
            return 130;
    }
    return status;
}
static int mkdir_one(const char *path) {
    char native[PATH_CAP], canonical[PATH_CAP], part[PATH_CAP];
    int e;
    if (!parents) {
        e = checked(path, native, canonical, 1);
        return e ? e : cli_native_mkdir(native);
    }
    if (!*path || strlen(path) >= sizeof part)
        return bdNamErr;
    strcpy(part, path);
    size_t len = strlen(part);
    for (size_t i = 1; i <= len; i++)
        if (part[i] == '/' || !part[i]) {
            char c = part[i];
            part[i] = 0;
            CInfoPBRec pb;
            e = resolve(part, native);
            if (!e)
                e = info(native, &pb);
            if (e == fnfErr || e == dirNFErr) {
                e = checked(part, native, canonical, 1);
                if (!e)
                    e = cli_native_mkdir(native);
            } else if (!e && !isdir(&pb))
                e = dirNFErr;
            part[i] = c;
            if (e)
                return e;
            if (app_yield())
                return 130;
        }
    return 0;
}
/* Explicit DFS frames keep stack use constant; only active directories allocate. */
typedef struct RemoveFrame {
    struct RemoveFrame *parent;
    char native[PATH_CAP], path[PATH_CAP];
    short volume;
    unsigned short kept;
    long dirid;
} RemoveFrame;

enum { FILE_SKIPPED = 1 };
static int confirm_file(const char *, const char *);

/* A mounted spelling can reach / or a folder containing it. Walk up from
   the active root before touching the operand, never down through its files.
   Directory IDs are unique only within a volume. */
static int check_directory_removal(const CInfoPBRec *folder) {
    char path[PATH_CAP];
    CInfoPBRec root;
    int e = cli_resolve_info("/", path, NULL, &root);
    if (e)
        return e;
    short volume = root.dirInfo.ioVRefNum;
    if (!isdir(&root) || !volume || !folder->dirInfo.ioVRefNum)
        return dirNFErr;
    if (volume != folder->dirInfo.ioVRefNum)
        return 0;
    /* Even one-byte HFS names consume two bytes per level in a native path. */
    for (int depth = 0; depth < 128; depth++) {
        long id = root.dirInfo.ioDrDirID;
        if (id == folder->dirInfo.ioDrDirID) {
            errsay("Protected: active Clarice Data folder or its parent.\n");
            return fBsyErr;
        }
        long parent = root.dirInfo.ioDrParID;
        if (parent == 2)
            return 0;
        if (parent < 2 || parent == id)
            return dirNFErr;
        memset(&root, 0, sizeof root);
        root.dirInfo.ioNamePtr = (unsigned char *)path;
        root.dirInfo.ioVRefNum = volume;
        root.dirInfo.ioDrDirID = parent;
        root.dirInfo.ioFDirIndex = -1;
        e = PBGetCatInfoSync(&root);
        if (e)
            return e;
    }
    return dirNFErr;
}

/* The Finder can replace an entry while we wait for the answer.
   A confirmation belongs only to the original volume and catalog ID. */
static int confirm_remove(const char *action, const char *path, short volume, long id) {
    int e = confirm_file(action, path);
    if (e)
        return e;
    CInfoPBRec current;
    e = info(path, &current);
    if (e)
        return e;
    return current.hFileInfo.ioVRefNum == volume && current.hFileInfo.ioDirID == id ? 0 : paramErr;
}

static int remove_one(const char *path, int depth, int onlydir) {
    (void)depth;
    RemoveFrame *top = NULL;
    char pending[PATH_CAP], native[PATH_CAP], canonical[PATH_CAP], leaf[32], encoded[100];
    CInfoPBRec pb;
    int e = 0;
    /* Reject dot operands before resolution erases their spelling or traversal
    deletes contents. Ignore trailing separators, as Unix rm does. */
    size_t end = strlen(path), start;
    if (end >= sizeof pending)
        return bdNamErr;
    /* Match cli_remove: native HFS uses colons; every slash is a literal name
    byte, including a final slash. Never trim it into a different operand. */
    size_t prefix = !strncmp(path, "native:", 7) ? 7 : 0;
    char separator = prefix ? ':' : '/';
    while (end > prefix && path[end - 1] == separator)
        end--;
    if (end <= prefix)
        return bdNamErr;
    start = end;
    while (start > prefix && path[start - 1] != separator)
        start--;
    if (!prefix && end - start == 1 && path[start] == '.')
        return paramErr;
    if (!prefix && end - start == 2 && path[start] == '.' && path[start + 1] == '.')
        return paramErr;
    /* A trailing separator makes the resolver follow a final link. Strip it
    for this no-follow operation, then require an actual directory. */
    int trailing = end && path[end];
    strcpy(pending, path);
    if (trailing)
        pending[end] = 0;
    for (;;) {
        if (app_yield()) {
            e = 130;
            break;
        }
        file_progress_current(pending);
        file_progress_show(0);
        e = checked(pending, native, canonical, 0);
        if (!e)
            e = info(native, &pb);
        if (!e && trailing && !isdir(&pb)) {
            e = dirNFErr;
            break;
        }
        trailing = 0;
        if ((e == fnfErr || e == dirNFErr) && force)
            e = 0;
        else if (!e) {
            /* Check before prompting or descending. -f only excuses a missing operand. */
            if (!top && isdir(&pb) && (e = check_directory_removal(&pb)))
                break;
            int descend = isdir(&pb) && recursive && !onlydir;
            if (!onlydir && overwrite == 'i' && (descend || !isdir(&pb))) {
                e = confirm_remove(descend ? "descend into" : "remove", native,
                                   pb.hFileInfo.ioVRefNum, pb.hFileInfo.ioDirID);
                if (e == FILE_SKIPPED) {
                    if (top)
                        top->kept++;
                    e = 0;
                    goto next_entry;
                }
                if (e)
                    break;
            }
            if (descend) {
                if (!pb.hFileInfo.ioVRefNum) {
                    e = nsvErr;
                    break;
                }
                RemoveFrame *f = cli_alloc(sizeof *f);
                if (!f) {
                    e = memFullErr;
                    break;
                }
                f->parent = top;
                f->kept = 0;
                f->volume = pb.hFileInfo.ioVRefNum;
                f->dirid = pb.dirInfo.ioDrDirID;
                strcpy(f->native, native);
                strcpy(f->path, canonical);
                top = f;
            } else if (isdir(&pb) && !onlydir)
                e = paramErr;
            else if (!isdir(&pb) && onlydir)
                e = dirNFErr;
            else {
                e = cli_native_delete(native);
                if (!e)
                    file_progress_complete();
            }
        }
        if (e)
            break;
    next_entry:
        while (top) {
            /* A deletion shifts the next child into the same HFS index.
               Only a refusal advances the index and preserves its parents. */
            e = top->kept == 32767
                    ? fnfErr
                    : directory_nth(top->volume, top->dirid, top->kept + 1, leaf, &pb);
            if (!e) {
                e = encode_name(leaf, encoded, sizeof encoded);
                if (!e)
                    e = join_path(top->path, encoded, pending);
                break;
            }
            if (e != fnfErr)
                break;
            file_progress_current(top->path);
            e = top->kept ? FILE_SKIPPED : 0;
            if (!e && !onlydir && overwrite == 'i')
                e = confirm_remove("remove folder", top->native, top->volume, top->dirid);
            if (e == FILE_SKIPPED) {
                if (top->parent)
                    top->parent->kept++;
                e = 0;
            } else {
                if (!e)
                    e = cli_native_delete(top->native);
                if (e)
                    break;
                file_progress_complete();
            }
            RemoveFrame *f = top;
            top = f->parent;
            cli_free(f);
            if (app_yield()) {
                e = 130;
                break;
            }
        }
        if (e || !top)
            break;
    }
    while (top) {
        RemoveFrame *f = top;
        top = f->parent;
        cli_free(f);
    }
    return e;
}
/* Never treat an absent terminal, redirected script data or a failed read
   as permission. Consume the complete line, including an overlong answer. */
static int confirm_file(const char *action, const char *path) {
    if (!cli_isatty(0) || !cli_isatty(2)) {
        errsay("confirmation requires a terminal\n");
        return ioErr;
    }
    errsay(file_progress_command);
    errsay(": ");
    errsay(action);
    errsay(" ");
    errsay(path);
    errsay("? [y/N] ");
    if (output_error)
        return ioErr;
    char answer[4];
    unsigned n = 0;
    for (;;) {
        char ch;
        long count = cli_read(0, &ch, 1);
        if (app_yield())
            return 130;
        if (count != 1)
            return ioErr;
        if (ch == '\n')
            break;
        if (n < sizeof answer)
            answer[n++] = ch;
    }
    if ((n == 1 && (answer[0] == 'y' || answer[0] == 'Y')) ||
        (n == 3 && !strncasecmp(answer, "yes", 3)))
        return 0;
    return FILE_SKIPPED;
}

/* Keep the on-disk recovery name exactly eight then four hex digits. */
static void stage_hex(char *end, unsigned long value, unsigned digits) {
    do {
        *--end = "0123456789abcdef"[value & 15];
        value >>= 4;
    } while (--digits);
}

static int temporary_sibling(const char *destination, char *out, const CInfoPBRec *sibling) {
    const char *leaf = strrchr(destination, ':');
    if (!leaf)
        return bdNamErr;
    size_t prefix = leaf + 1 - destination;
    if (prefix + 30 > 255)
        return bdNamErr;
    memcpy(out, destination, prefix);
    for (int i = 0; i < 32; i++) {
        char *stage = out + prefix;
        memcpy(stage, "Clv tmp ", 8);
        stage_hex(stage + 16, cli_ticks(), 8);
        stage[16] = ' ';
        stage_hex(stage + 21, ++sequence, 4);
        stage[21] = 0;
        /* The stage receives the source Finder information after both forks
           close. Create the empty entry without setting throwaway codes. */
        unsigned char name[256];
        const char *path = sibling ? out + prefix : out;
        size_t length = sibling ? 21 : prefix + 21;
        name[0] = length;
        memcpy(name + 1, path, length);
        HParamBlockRec create = {0};
        create.fileParam.ioNamePtr = name;
        if (sibling) {
            create.fileParam.ioVRefNum = sibling->hFileInfo.ioVRefNum;
            create.fileParam.ioDirID = sibling->hFileInfo.ioFlParID;
        }
        int e = PBHCreateSync(&create);
        if (!e)
            return 0;
        if (e != dupFNErr)
            return e;
    }
    return dupFNErr;
}
static int sibling_name(const char *path, unsigned char name[32]) {
    const char *leaf = strrchr(path, ':');
    if (!leaf)
        return bdNamErr;
    size_t length = strlen(leaf + 1);
    if (!length || length > 31)
        return bdNamErr;
    name[0] = length;
    memcpy(name + 1, leaf + 1, length);
    return 0;
}

/* Bound opens are valid only before the first progress handoff or poll. */
static int open_copy_fork(const char *path, int resource, int writing, short *ref,
                          const CInfoPBRec *sibling) {
    if (!sibling)
        return cli_native_open(path, resource, writing, ref);
    unsigned char leaf[32];
    int e = sibling_name(path, leaf);
    if (e)
        return e;
    if (resource)
        return HOpenRF(sibling->hFileInfo.ioVRefNum, sibling->hFileInfo.ioFlParID, leaf,
                       writing ? fsWrPerm : fsRdPerm, ref);
    return HOpen(sibling->hFileInfo.ioVRefNum, sibling->hFileInfo.ioFlParID, leaf,
                 writing ? fsWrPerm : fsRdPerm, ref);
}
/* Close both handles even on cancellation. Keep the first failure. */
static int close_fork_pair(short in, short out, int e) {
    if (in >= 0) {
        int c = cli_native_close(in);
        if (!e)
            e = c;
    }
    if (out >= 0) {
        int c = cli_native_close(out);
        if (!e)
            e = c;
    }
    return e;
}

static __attribute__((noinline)) int
copy_forks(const char *src, const char *dst, const CInfoPBRec *source, const CInfoPBRec *sibling) {
    char buf[4096];
    long room = sizeof buf;
    unsigned long stamp = progress_last;
    for (int resource = 0; resource < 2; resource++) {
        if (stamp != progress_last)
            sibling = NULL;
        short in = -1, out = -1;
        int e = open_copy_fork(src, resource, 0, &in, sibling ? source : NULL);
        while (!e) {
            long n = room;
            e = cli_native_read(in, buf, &n);
            if (e && e != eofErr)
                break;
            int eof = e == eofErr;
            e = 0;
            if (n) {
                /* Both staged forks start empty. Read through EOF even if
                   the source catalog originally reported zero bytes. */
                if (out < 0) {
                    e = open_copy_fork(dst, resource, 1, &out, sibling);
                    if (e)
                        break;
                }
                long wrote = n;
                e = cli_native_write(out, buf, &wrote);
                if (!e && wrote != n)
                    e = ioErr;
                if (!e && progress_enabled) {
                    file_progress_bytes += (unsigned long)n;
                    file_progress_show(0);
                }
            }
            room -= n;
            /* A short data fork can share the remainder of this chunk with
               the resource fork. Never skip the last pre-commit checkpoint. */
            if (resource || !room || (!eof && n) || !sibling) {
                if (!e && app_yield())
                    e = 130;
                room = sizeof buf;
                sibling = NULL;
            }
            if (e || eof || !n)
                break;
        }
        e = close_fork_pair(in, out, e);
        if (e)
            return e;
    }
    return 0;
}

/* Both operands have already been resolved to absolute native paths. */
static int same_native_volume(const char *a, const char *b) {
    size_t n = strchr(a, ':') - a;
    return (size_t)(strchr(b, ':') - b) == n && !strncasecmp(a, b, n);
}

/* A fresh missing-entry result is reusable until the next yield. The
   final native rename still fails if a new file appears during copying. */
static int copy_file(const char *src, const char *dst, CInfoPBRec *source, int absent,
                     const CInfoPBRec *missing) {
    unsigned long last_update = progress_last;
    file_progress_current(src);
    if (progress_enabled) {
        file_progress_known = 1;
        file_progress_total = (unsigned long)source->hFileInfo.ioFlLgLen +
                              (unsigned long)source->hFileInfo.ioFlRLgLen;
        file_progress_show(0);
    }
    CInfoPBRec target, meta;
    unsigned char from[32];
    int use_parent = 0;
    short stage_volume = 0;
    long parent = 0;
    /* Staging names are native HFS paths, at most 255 bytes plus NUL. */
    char temp[256], backup[256];
    int exists = 0, e = absent ? fnfErr : info(dst, &target);
    if (!e) {
        exists = 1;
        if (isdir(&target))
            return paramErr;
        if (same_native_volume(src, dst) && target.hFileInfo.ioDirID == source->hFileInfo.ioDirID)
            return paramErr;
        if (overwrite == 'n' || (update_only && (unsigned long)source->hFileInfo.ioFlMdDat <=
                                                    (unsigned long)target.hFileInfo.ioFlMdDat))
            return FILE_SKIPPED;
        if (target.hFileInfo.ioFlAttrib & 1)
            return fLckdErr;
        if (overwrite == 'i') {
            e = confirm_file("replace", dst);
            if (e)
                return e;
        }
    } else if (e != fnfErr)
        return e;
    if (progress_enabled && !progress_shown)
        file_progress_show(0);
    /* Resolve both parent IDs independently. Only an untouched missing
       leaf can provide a destination parent. Progress output can hand
       control away, so discard both IDs if we updated the display. */
    if (missing && (last_update != progress_last || !missing->hFileInfo.ioVRefNum))
        missing = NULL;
    e = temporary_sibling(dst, temp, missing);
    if (e)
        return e;
    /* Catalog work can cross the progress threshold before the first write. */
    if (progress_enabled && !progress_shown)
        file_progress_show(0);
    if (last_update != progress_last)
        missing = NULL;
    e = copy_forks(src, temp, source, missing);
    if (!e)
        e = info(temp, &meta);
    /* Interactive waits and fork copies yield. A move must never remove
       a different source that appeared while it was staging the file. */
    if (!e && file_progress_moving) {
        CInfoPBRec current;
        e = info(src, &current);
        if (!e && (isdir(&current) || current.hFileInfo.ioVRefNum != source->hFileInfo.ioVRefNum ||
                   current.hFileInfo.ioDirID != source->hFileInfo.ioDirID ||
                   current.hFileInfo.ioFlMdDat != source->hFileInfo.ioFlMdDat ||
                   current.hFileInfo.ioFlLgLen != meta.hFileInfo.ioFlLgLen ||
                   current.hFileInfo.ioFlRLgLen != meta.hFileInfo.ioFlRLgLen ||
                   (exists && target.hFileInfo.ioVRefNum != meta.hFileInfo.ioVRefNum)))
            e = ioErr;
    }
    if (!e) {
        meta.hFileInfo.ioFlFndrInfo = source->hFileInfo.ioFlFndrInfo;
        meta.hFileInfo.ioFlFndrInfo.fdFlags &= ~0x0100; /* Finder must initialise the new entry. */
        if (preserve) {
            meta.hFileInfo.ioFlCrDat = source->hFileInfo.ioFlCrDat;
            meta.hFileInfo.ioFlMdDat = source->hFileInfo.ioFlMdDat;
            meta.hFileInfo.ioFlBkDat = source->hFileInfo.ioFlBkDat;
            meta.hFileInfo.ioFlXFndrInfo = source->hFileInfo.ioFlXFndrInfo;
            if (!same_native_volume(src, dst)) {
                /* Desktop icon/comment IDs and home-folder IDs belong to the source
       volume. Preserve the other extended bytes, including script flags. */
                meta.hFileInfo.ioFlXFndrInfo.fdIconID = 0;
                meta.hFileInfo.ioFlXFndrInfo.fdComment = 0;
                meta.hFileInfo.ioFlXFndrInfo.fdPutAway = 0;
                meta.hFileInfo.ioFlFndrInfo.fdFlags &= ~1;
                meta.hFileInfo.ioFlFndrInfo.fdFldr = 0;
            }
        }
        stage_volume = meta.hFileInfo.ioVRefNum;
        parent = meta.hFileInfo.ioFlParID;
        use_parent = !exists && stage_volume < 0 && parent >= 2;
        if (!use_parent)
            e = cli_native_set(temp, &meta);
        else {
            /* Bind both operations to the same just-inspected HFS sibling. */
            e = sibling_name(temp, from);
            if (!e) {
                meta.hFileInfo.ioNamePtr = from;
                meta.hFileInfo.ioDirID = parent;
                meta.hFileInfo.ioFDirIndex = 0;
                e = PBSetCatInfoSync(&meta);
            }
        }
    }
    if (e) {
        cli_native_delete(temp);
        return e;
    }
    if (exists) {
        /* A confirmation or a date comparison applies to this entry only.
           A changed destination during staging must be left untouched. */
        if (overwrite == 'i' || update_only || file_progress_moving) {
            e = info(dst, &meta);
            if (!e && (isdir(&meta) || meta.hFileInfo.ioDirID != target.hFileInfo.ioDirID ||
                       meta.hFileInfo.ioFlMdDat != target.hFileInfo.ioFlMdDat))
                e = paramErr;
        }
        if (!e)
            e = temporary_sibling(dst, backup, NULL);
        if (!e)
            e = cli_native_delete(backup);
        if (!e)
            e = cli_native_rename(dst, backup);
        if (e) {
            cli_native_delete(temp);
            return e;
        }
    }
    /* Both leaves belong to the stage's freshly inspected parent.
       No yield between metadata and this non-replacing rename. */
    if (!use_parent)
        e = cli_native_rename(temp, dst);
    else {
        unsigned char to[32];
        e = sibling_name(dst, to);
        if (!e) {
            HParamBlockRec rename = {0};
            rename.fileParam.ioVRefNum = stage_volume;
            rename.fileParam.ioDirID = parent;
            rename.fileParam.ioNamePtr = from;
            rename.ioParam.ioMisc = (Ptr)to;
            e = PBHRenameSync(&rename);
        }
    }
    if (e) {
        if (exists) {
            int restore = cli_native_rename(backup, dst);
            if (restore) {
                errsay("copy recovery file: native:");
                errsay(backup);
                errsay("\n");
            }
        }
        cli_native_delete(temp);
        return e;
    }
    if (exists)
        e = cli_native_delete(backup);
    if (!e && preserve && (source->hFileInfo.ioFlAttrib & 1))
        e = cli_native_lock(dst, 1);
    if (!e && !file_progress_moving)
        file_progress_complete();
    return e;
}
/* For a cross-volume folder move retain only the native suffix and the two
   catalog identities per entry. Children precede their parents on this list.
   Never remove a name found during a second enumeration. */
typedef struct MoveEntry {
    struct MoveEntry *next;
    long from, to;
    unsigned long modified;
    int folder;
    char suffix[];
} MoveEntry;

typedef struct {
    const char *src, *dst;
    short from, to;
    MoveEntry *entries;
} FolderMove;

static long catalog_id(const CInfoPBRec *pb) {
    return isdir(pb) ? pb->dirInfo.ioDrDirID : pb->hFileInfo.ioDirID;
}

/* A native suffix starts at a colon. Embedded slashes, percent escapes and
   literal dot names must never be interpreted as Unix navigation here. */
static int remember_entry(FolderMove *m, const char *src, const char *dst, CInfoPBRec *pb) {
    size_t n = strlen(m->src), k = strlen(m->dst);
    if (strncmp(src, m->src, n) || (src[n] && src[n] != ':') || strncmp(dst, m->dst, k) ||
        strcmp(src + n, dst + k) || pb->hFileInfo.ioVRefNum != m->from || !catalog_id(pb))
        return paramErr;
    if (pb->hFileInfo.ioFlAttrib & 1)
        return fLckdErr;
    CInfoPBRec target;
    int e = info(dst, &target);
    if (!e)
        return dupFNErr;
    if (e != fnfErr)
        return e;
    MoveEntry *f = cli_alloc(sizeof *f + strlen(src + n) + 1);
    if (!f)
        return memFullErr;
    f->next = m->entries;
    f->from = catalog_id(pb);
    f->folder = isdir(pb);
    f->modified = pb->hFileInfo.ioFlMdDat;
    strcpy(f->suffix, src + n);
    m->entries = f;
    return 0;
}

/* System 6 stamps a resource file with the temporary sibling's Pascal
   name (48..70), timestamp and two fork lengths (114..125). Require the
   staging prefix and both lengths. Compare even the other reserved bytes. */
static int staged_recovery(const unsigned char *src, const unsigned char *dst, long data,
                           long resource, long count) {
    return be32(dst) == 256 && dst[48] == 21 && !memcmp(dst + 49, "Clv tmp ", 8) &&
           be32(dst + 118) == (uint32_t)data && be32(dst + 122) == (uint32_t)resource &&
           !memcmp(src, dst, 48) && !memcmp(src + 71, dst + 71, 43) &&
           !memcmp(src + 126, dst + 126, count - 126);
}

static int verify_fork(const char *src, const char *dst, int resource, long length,
                       long data_length) {
    if (!length)
        return 0;
    short a = -1, b = -1;
    unsigned char x[2048], y[2048];
    int check_map = 0;
    int e = cli_native_open(src, resource, 0, &a);
    if (!e)
        e = cli_native_open(dst, resource, 0, &b);
    for (long offset = 0; !e && offset < length;) {
        long n = length - offset;
        if (n > (long)sizeof x)
            n = sizeof x;
        long p = n, q = n;
        e = cli_native_read(a, x, &p);
        if (!e)
            e = cli_native_read(b, y, &q);
        if (!e && (p != n || q != n))
            e = ioErr;
        if (!e && memcmp(x, y, n)) {
            if (resource && !offset && n >= 256 && staged_recovery(x, y, data_length, length, n))
                check_map = 1;
            else
                e = ioErr;
        }
        if (!e && app_yield())
            e = 130;
        offset += n;
    }
    /* Only a structurally valid resource file owns a recovery record.
       The maps and payloads already matched byte-for-byte. Validate once,
       after the sequential reads, so a seek cannot skip any content. */
    if (!e && check_map) {
        ResourceMap map;
        e = validate_map(a, length, 0, 0, 0, &map, NULL);
        if (e == userCanceledErr)
            e = 130;
        else if (e == RSRC_MALFORMED || e == RSRC_UNSUPPORTED)
            e = ioErr;
    }
    return close_fork_pair(a, b, e);
}

/* First pass verifies the whole new tree. On the second pass recheck both
   identities immediately before deleting each source entry, with no yield
   between the checks and HDelete. Changed or unexpected entries stay put. */
static int finish_move(FolderMove *m, int removing) {
    char src[PATH_CAP], dst[PATH_CAP];
    CInfoPBRec a, b;
    for (MoveEntry *f = m->entries; f; f = f->next) {
        if (app_yield())
            return 130;
        strcpy(src, m->src);
        strcat(src, f->suffix);
        strcpy(dst, m->dst);
        strcat(dst, f->suffix);
        int e = info(src, &a);
        if (!e)
            e = info(dst, &b);
        if (e)
            return e;
        if (a.hFileInfo.ioVRefNum != m->from || b.hFileInfo.ioVRefNum != m->to ||
            catalog_id(&a) != f->from || catalog_id(&b) != f->to || f->folder != isdir(&a) ||
            f->folder != isdir(&b))
            return paramErr;
        if (!f->folder) {
            if (a.hFileInfo.ioFlMdDat != f->modified || b.hFileInfo.ioFlMdDat != f->modified ||
                a.hFileInfo.ioFlLgLen != b.hFileInfo.ioFlLgLen ||
                a.hFileInfo.ioFlRLgLen != b.hFileInfo.ioFlRLgLen ||
                a.hFileInfo.ioFlCrDat != b.hFileInfo.ioFlCrDat ||
                a.hFileInfo.ioFlBkDat != b.hFileInfo.ioFlBkDat ||
                ((a.hFileInfo.ioFlFndrInfo.fdFlags ^ b.hFileInfo.ioFlFndrInfo.fdFlags) & ~0x0101) ||
                a.hFileInfo.ioFlFndrInfo.fdType != b.hFileInfo.ioFlFndrInfo.fdType ||
                a.hFileInfo.ioFlFndrInfo.fdCreator != b.hFileInfo.ioFlFndrInfo.fdCreator)
                return ioErr;
            if (!removing) {
                e = verify_fork(src, dst, 0, a.hFileInfo.ioFlLgLen, 0);
                if (!e)
                    e = verify_fork(src, dst, 1, a.hFileInfo.ioFlRLgLen, a.hFileInfo.ioFlLgLen);
            }
        } else if (!removing) {
            /* Keep dates and portable flags, never the old desktop IDs. */
            b.dirInfo.ioDrCrDat = a.dirInfo.ioDrCrDat;
            b.dirInfo.ioDrMdDat = a.dirInfo.ioDrMdDat;
            b.dirInfo.ioDrBkDat = a.dirInfo.ioDrBkDat;
            b.dirInfo.ioDrUsrWds.frFlags = a.dirInfo.ioDrUsrWds.frFlags & ~0x0101;
            e = cli_native_set(dst, &b);
        }
        if (removing)
            e = cli_native_delete(src);
        if (e)
            return e;
    }
    return 0;
}

typedef struct CopyFrame {
    struct CopyFrame *parent;
    char source[PATH_CAP], destination[PATH_CAP];
    int index;
    short volume;
    long dirid;
} CopyFrame;
static int copy_one(const char *source, const char *destination, FolderMove *move) {
    CopyFrame *top = NULL;
    char pending_src[PATH_CAP], pending_dst[PATH_CAP], src[PATH_CAP], dst[PATH_CAP], sc[PATH_CAP],
        dc[PATH_CAP], leaf[32], enc[100];
    CInfoPBRec pb, target;
    int e = 0;
    if (strlen(source) >= PATH_CAP || strlen(destination) >= PATH_CAP)
        return bdNamErr;
    strcpy(pending_src, source);
    strcpy(pending_dst, destination);
    for (;;) {
        if (app_yield()) {
            e = 130;
            break;
        }
        file_progress_current(pending_src);
        file_progress_show(0);
        e = resolve_ex(pending_src, src, sc, 0);
        if (!e)
            e = info(src, &pb);
        if (!e)
            e = checked(pending_dst, dst, dc, 0);
        if (e)
            break;
        if (same_name(sc, dc)) {
            e = paramErr;
            break;
        }
        if (move && (e = remember_entry(move, src, dst, &pb)))
            break;
        if (!isdir(&pb)) {
            e = copy_file(src, dst, &pb, move != NULL, NULL);
            if (e == FILE_SKIPPED)
                e = move ? dupFNErr : 0;
        } else {
            size_t n = strlen(src);
            if ((!recursive && !move) ||
                (!strncasecmp(src, dst, n) && (dst[n] == ':' || !dst[n]))) {
                e = paramErr;
                break;
            }
            if (!pb.hFileInfo.ioVRefNum) {
                e = nsvErr;
                break;
            }
            CopyFrame *f = cli_alloc(sizeof *f);
            if (!f) {
                e = memFullErr;
                break;
            }
            f->parent = top;
            f->index = 1;
            f->volume = pb.hFileInfo.ioVRefNum;
            f->dirid = pb.dirInfo.ioDrDirID;
            strcpy(f->source, sc);
            strcpy(f->destination, dc);
            top = f;
            e = info(dst, &target);
            if (e == fnfErr)
                e = cli_native_mkdir(dst);
            else if (!e && (move || !isdir(&target)))
                e = paramErr;
        }
        if (e)
            break;
        if (move) {
            e = info(dst, &target);
            if (!e && (target.hFileInfo.ioVRefNum != move->to || !catalog_id(&target)))
                e = nsvErr;
            if (e)
                break;
            move->entries->to = catalog_id(&target);
        }
        while (top) {
            if (top->index > 32767) {
                e = paramErr;
                break;
            }
            e = directory_nth(top->volume, top->dirid, top->index++, leaf, &target);
            if (!e) {
                e = encode_name(leaf, enc, sizeof enc);
                if (!e)
                    e = join_path(top->source, enc, pending_src);
                if (!e)
                    e = join_path(top->destination, enc, pending_dst);
                break;
            }
            if (e != fnfErr)
                break;
            file_progress_current(top->source);
            file_progress_complete();
            CopyFrame *f = top;
            top = f->parent;
            cli_free(f);
            e = 0;
            if (app_yield()) {
                e = 130;
                break;
            }
        }
        if (e || !top)
            break;
    }
    while (top) {
        CopyFrame *f = top;
        top = f->parent;
        cli_free(f);
    }
    return e;
}
static int move_folder(const char *src, const char *dst, const char *sc, const char *dc,
                       short vol) {
    char path[PATH_CAP];
    CInfoPBRec parent;
    int e = resolve(".", path);
    size_t n = strlen(src);
    if (e)
        return e;
    if (!strncasecmp(path, src, n) && (!path[n] || path[n] == ':'))
        return fBsyErr;
    strcpy(path, dst);
    char *p = strrchr(path, ':');
    if (!p)
        return bdNamErr;
    if (p == strchr(path, ':'))
        p++;
    *p = 0;
    e = info(path, &parent);
    if (e)
        return e;
    FolderMove m = {src, dst, vol, parent.hFileInfo.ioVRefNum, NULL};
    if (!m.from || !m.to || m.from == m.to)
        return nsvErr;
    int saved = overwrite;
    overwrite = 'n';
    e = copy_one(sc, dc, &m);
    overwrite = saved;
    if (!e)
        e = finish_move(&m, 0);
    if (!e)
        e = FlushVol(NULL, m.to);
    if (e) {
        if (m.entries)
            errsay("mv: source kept. Inspect the partial destination before retrying.\n");
    } else {
        e = finish_move(&m, 1);
        if (e)
            errsay("mv: destination complete. Some source entries remain.\n");
    }
    while (m.entries) {
        MoveEntry *item = m.entries;
        m.entries = item->next;
        cli_free(item);
    }
    return e;
}

#ifdef CLARICE_RESIDENT_FILES
/* A successful HFS lookup of a simple child proves its intermediate
   components were real folders. Links replacing an ancestor require
   the normal walk. Keep mounts and virtual directories on that path. */
static int transfer_source(const char *name, char *native, char *path, CInfoPBRec *pb) {
    if (*name && !strpbrk(name, "/:") && strcmp(name, ".") && strcmp(name, "..") &&
        strncmp(unix_cwd, "/mnt", 4) && !join_path(unix_cwd, name, path) &&
        !native_path(path, native) && device_slot(native) < 0) {
        int e = info(native, pb);
        if (e != dirNFErr && e != fnfErr)
            return e;
    }
    int e = resolve_full(name, native, path, 0, pb, NULL);
    return e ? e : pb->hFileInfo.ioResult;
}

/* Reuse only the exact, already checked parent of this source. A sibling
   folder may have changed since the last poll. Look up the folder and its
   child anew. Unusual paths and replaced folders use the full resolver. */
static int transfer_child(const char *sc, const CInfoPBRec *source, const char *parent,
                          const char *target, char *native, char *dc, CInfoPBRec *dest) {
    const char *base = strrchr(sc, '/'), *dir = strrchr(parent, '/');
    short volume = source->hFileInfo.ioVRefNum;
    long id = source->hFileInfo.ioFlParID;
    if (base && dir && base > sc && base - sc == dir - parent && volume < 0 && id >= 2 &&
        !isdir(source) && !memcmp(sc, parent, base - sc + 1) && strncmp(sc, "/mnt/", 5) &&
        !protected_path(parent) && !native_path(target, native)) {
        char *leaf = strrchr(native, ':');
        if (!leaf)
            return bdNamErr;
        *leaf = 0;
        const char *folder = strrchr(native, ':');
        int e = folder && device_slot(native) < 0 ? catalog_info(folder + 1, dest, volume, id)
                                                  : dirNFErr;
        *leaf = ':';
        if (!e && isdir(dest) && dest->dirInfo.ioDrDirID >= 2) {
            id = dest->dirInfo.ioDrDirID;
            e = catalog_info(leaf + 1, dest, volume, id);
            if (e == fnfErr) {
                dest->hFileInfo.ioResult = fnfErr;
                dest->hFileInfo.ioVRefNum = volume;
                dest->hFileInfo.ioFlParID = id;
                e = 0;
            }
            strcpy(dc, target);
            return e;
        }
        if (e && e != fnfErr && e != dirNFErr)
            return e;
    }
    return resolve_full(target, native, dc, 0, dest, NULL);
}
#endif

static int transfer(int argc, char **av, int start, int moving) {
    if (argc - start < 2)
        return 2;
    /* Check the encoded operand before resolution or any per-source work. */
    if (strlen(av[argc - 1]) >= PATH_CAP)
        return fail(av[0], bdNamErr);
    int status = 0;
    /* The Unix paths can contain escapes. Only the decoded File Manager
       path is limited to 255 bytes plus NUL by native_path(). */
    char target[PATH_CAP], native[256], dc[PATH_CAP];
    CInfoPBRec dest;
    /* A single file operand needs no second resolution. Only follow a final
        link to decide whether the destination denotes a directory. */
    char parent[PATH_CAP];
    /* Resolve nonrecursive operands between polls. Reuse catalog results
       only while the application has kept control. */
#ifdef CLARICE_RESIDENT_FILES
    int reuse = !recursive;
#else
    int reuse = !recursive && !moving && argc - start == 2;
#endif
    if (reuse && app_yield())
        return 130;
    int absent = 0;
#ifdef CLARICE_RESIDENT_FILES
    int resolved = resolve_full(av[argc - 1], native, dc, 0, &dest, NULL);
#else
    int resolved = resolve_ex(av[argc - 1], native, dc, 0);
#endif
    int targetdir = 0;
    if (!resolved) {
#ifdef CLARICE_RESIDENT_FILES
        int existing = dest.hFileInfo.ioResult;
#else
        int existing = info(native, &dest);
#endif
        if (!existing) {
            targetdir = isdir(&dest);
            if (is_link(&dest)) {
                /* The per-operand target buffer is still unused here. */
                targetdir = !cli_resolve_info(av[argc - 1], target, parent, &dest) && isdir(&dest);
                if (targetdir) {
                    strcpy(native, target);
                    strcpy(dc, parent);
                }
            }
        } else if (existing == fnfErr)
            absent = reuse;
        else
            resolved = existing;
    }
    if (targetdir)
        strcpy(parent, dc);
    if (argc - start > 2 && !targetdir)
        return 2;
    for (int i = start; i < argc - 1; i++) {
        file_progress_current(av[i]);
        file_progress_show(0);
        char src[PATH_CAP], sc[PATH_CAP];
        CInfoPBRec pb;
        int e;
#ifdef CLARICE_RESIDENT_FILES
        e = transfer_source(av[i], src, sc, &pb);
        if (!e && protected_path(sc))
            e = paramErr;
#else
        e = checked(av[i], src, sc, 0);
#endif
        if (e) {
            status = fail(av[0], e);
            if (app_yield())
                return 130;
            continue;
        }
        if (targetdir) {
            /* Join encoded components only in the Unix namespace. A slash
               appended to a native destination becomes part of its name. */
            const char *base = strrchr(sc, '/');
            e = join_path(parent, base ? base + 1 : sc, target);
            if (!e && (argc - start != 2 || protected_path(parent))) {
#ifdef CLARICE_RESIDENT_FILES
                /* Resolve this child anew on every iteration. A missing leaf
                   stays missing for staging only until the next handoff. */
                e = transfer_child(sc, &pb, parent, target, native, dc, &dest);
                absent = !e && reuse && dest.hFileInfo.ioResult == fnfErr;
#else
                e = resolve_ex(target, native, dc, 0);
#endif
            } else if (!e) {
                /* One operand, no yield since resolving this folder. Both
                   native pieces already passed the resolver. Never reuse a
                   parent across prompts, operands or protected namespaces. */
                const char *leaf = strrchr(src, ':');
                size_t length = strlen(native);
                if (!leaf || !leaf[1] || !length || length + strlen(leaf) > 255)
                    e = bdNamErr;
                else {
                    if (native[length - 1] == ':')
                        leaf++;
                    strcat(native, leaf);
                    strcpy(dc, target);
                }
            }
        } else {
            strcpy(target, av[argc - 1]);
            e = resolved;
        }
        if (!e && protected_path(dc))
            e = paramErr;
        if (!e && same_name(sc, dc))
            e = paramErr;
        if (!e && !reuse && app_yield())
            return 130;
        if (!e && moving) {
            /* Recheck the source if we polled after resolving it. */
            int target_error = absent ? fnfErr : info(native, &dest);
            if (!reuse)
                e = info(src, &pb);
            if (!e && isdir(&pb))
                e = check_directory_removal(&pb);
            /* A known undeletable source must not commit a replacement first. */
            if (!e && (pb.hFileInfo.ioFlAttrib & 1))
                e = fLckdErr;
            if (!e && target_error && target_error != fnfErr)
                e = target_error;
            if (!e) {
                int cross_volume = !same_native_volume(src, native);
                if (target_error == fnfErr && !cross_volume) {
                    e = cli_native_rename(src, native);
                    if (e == paramErr)
                        e = cli_native_move(src, native);
                } else
                    e = paramErr;
                /* Only an unsupported native move needs copy/delete. Preserve genuine
       permission, lock, I/O and catalog errors without touching the target. */
                if (e == paramErr) {
                    if (isdir(&pb) && cross_volume) {
                        if (!target_error)
                            e = overwrite == 'n' ? FILE_SKIPPED : dupFNErr;
                        else {
                            int saved = preserve;
                            preserve = 1;
                            e = move_folder(src, native, sc, dc, pb.hFileInfo.ioVRefNum);
                            preserve = saved;
                        }
                    } else if (isdir(&pb)) {
                        errsay(
                            "mv: directory moves require the same parent or unchanged leaf name\n");
                    } else {
                        int saved = preserve;
                        preserve = 1;
                        /* Reuse both checked names and the source catalog record.
                           A declined copy must never reach source deletion. */
                        e = copy_file(src, native, &pb, target_error == fnfErr, NULL);
                        preserve = saved;
                        if (!e) {
                            e = cli_native_delete(src);
                            if (e)
                                errsay("mv: destination copied, but source could not be removed\n");
                        }
                    }
                }
            }
        } else if (!e && recursive)
            e = copy_one(av[i], target, 0);
        else if (!e) {
            /* No traversal stack or second resolution for an ordinary file. */
#ifdef CLARICE_RESIDENT_FILES
            if (!reuse)
#endif
                e = info(src, &pb);
            if (!e) {
                const CInfoPBRec *missing = NULL;
#ifdef CLARICE_RESIDENT_FILES
                /* A directory child was looked up after the progress call.
                   A single destination was looked up before it. */
                if (absent && (targetdir || !progress_shown) && pb.hFileInfo.ioVRefNum < 0 &&
                    pb.hFileInfo.ioFlParID >= 2)
                    missing = &dest;
#endif
                e = isdir(&pb) ? paramErr : copy_file(src, native, &pb, absent, missing);
            }
        }
        if (e == FILE_SKIPPED)
            e = 0;
        else if (!e && moving)
            file_progress_complete();
        if (e == 130)
            return 130;
        if (e)
            status = fail(av[0], e);
        if (app_yield())
            return 130;
    }
    return status;
}
static int symlink_command(int argc, char **av) {
    char native[PATH_CAP], canonical[PATH_CAP];
    if (argc != 4 || strcmp(av[1], "-s") || !*av[2] || strlen(av[2]) >= PATH_CAP)
        return 2;
    int e = checked(av[3], native, canonical, 0);
    if (e)
        return fail("ln", e);
    e = cli_native_create(native, 'S6LK', 'S6UX');
    if (e)
        return fail("ln", e);
    short ref;
    e = cli_native_open(native, 0, 1, &ref);
    if (!e) {
        long n = 5;
        e = cli_native_write(ref, "S6L1\n", &n);
        if (!e && n != 5)
            e = ioErr;
        if (!e) {
            n = strlen(av[2]);
            e = cli_native_write(ref, av[2], &n);
            if (!e && n != (long)strlen(av[2]))
                e = ioErr;
        }
        int c = cli_native_close(ref);
        if (!e)
            e = c;
    }
    if (e)
        cli_native_delete(native);
    return e ? fail("ln", e) : 0;
}
/* Core shares the same transfer implementation but only ships the
 * selected file operations. Specialise option and help paths at build time. */
#ifdef CLARICE_RESIDENT_FILES
#define FILE_ENTRY static inline __attribute__((always_inline))
#else
#define FILE_ENTRY static
#endif
FILE_ENTRY int usage(const char *name, int fd) {
#if defined(CLARICE_TOOL) && !defined(CLARICE_RESIDENT_FILES)
    name = CLARICE_TOOL;
#endif
    const char *text;
    if (!strcmp(name, "hfsattrib"))
        text = "Usage: hfsattrib [options] [--] file ...\n"
               "       hfsattrib file TYPE:CREA\n"
               "\n"
               "Inspect or change HFS metadata. With no options, display it.\n"
               "\n"
               "Options:\n"
               "  --type CODE\tSet the four-byte file type.\n"
               "  --creator CODE\tSet the four-byte creator.\n"
               "  --locked on|off\tSet the Finder lock.\n"
               "  --invisible on|off\tSet Finder visibility.\n"
               "Codes are case-sensitive. A dot can mean a literal dot or any byte outside "
               "printable ASCII. Use file NAME to see escaped codes before editing.\n"
               "Directories support visibility only.\n"
               "Use -- before operands when a literal colon in the last filename could be read as "
               "shorthand.\n"
               "\n"
               "Example:\n"
               "  hfsattrib thing.sit SIT!:SITx\n";
    else if (!strcmp(name, "cp"))
        text = "Usage: cp [-Rrpufin] [--no-progress] [--] source ... destination\n"
               "\n"
               "Copy both forks and Finder type/creator. Copy symbolic links as links.\n"
               "\n"
               "Options:\n"
               "  -R, -r\tCopy folders recursively using available memory.\n"
               "  -u\tSkip files with an equal or newer HFS modification time.\n"
               "  -p\tPreserve file creation and modification dates and locked state.\n"
               "  -i\tAsk on the terminal before replacing a file. Only y or yes accepts.\n"
               "  -n\tSkip existing files.\n"
               "  -f\tRestore normal replacement. Last -i, -n or -f wins. Locks still apply.\n"
               "  --no-progress\tSuppress progress.\n"
               "Directory metadata preservation is unavailable. Existing files are replaced after "
               "both forks copy successfully.\n"
               "\n"
               "Example:\n"
               "  cp -i report /home/copy\n";
    else if (!strcmp(name, "mv"))
        text =
            "Usage: mv [-fin] [--no-progress] [--] source ... destination\n"
            "\n"
            "Rename or move HFS items. Regular files can cross volumes with both forks preserved.\n"
            "On one volume, move a folder first and rename it separately.\n"
            "Across volumes, give a folder a new destination. No merging. Both forks of "
            "each file are compared before removing the source tree.\n"
            "Across volumes, individual file moves check identity, modification time and "
            "fork lengths.\n"
            "After an error or interruption, inspect both locations. Retry to a new name "
            "only if the source is complete.\n"
            "\n"
            "Options:\n"
            "  -i\tAsk on the terminal before replacing a file. Only y or yes accepts.\n"
            "  -n\tSkip existing files.\n"
            "  -f\tRestore normal replacement. Last -i, -n or -f wins. Locks still apply.\n"
            "  --no-progress\tSuppress progress.\n"
            "\n"
            "Example:\n"
            "  mv -i draft final\n";
    else if (!strcmp(name, "touch"))
        text = "Usage: touch [-c] [-r file | -t time] [--] file ...\n"
               "\n"
               "Update modification time or create an empty file with unset type/creator.\n"
               "\n"
               "Options:\n"
               "  -c\tSkip absent files.\n"
               "  -r file\tCopy the modification time from file.\n"
               "  -t time\tLocal [[CC]YY]MMDDhhmm[.ss] within the HFS date range.\n"
               "HFS has no access-time field. -a is unsupported.\n"
               "\n"
               "Example:\n"
               "  touch -r original copy\n";
    else if (!strcmp(name, "mkdir"))
        text = "Usage: mkdir [-p] [--] directory ...\n"
               "\n"
               "Create directories.\n"
               "\n"
               "Options:\n"
               "  -p\tCreate missing parents and accept existing directories.\n"
               "\n"
               "Example:\n"
               "  mkdir -p 'Work/May'\n";
    else if (!strcmp(name, "rm"))
        text = "Usage: rm [-fi] [-rR] [--no-progress] [--] file ...\n"
               "\n"
               "Delete directly, bypassing Trash. Links themselves are removed. Cancellation "
               "cannot undo deletions.\n"
               "\n"
               "Options:\n"
               "  -r, -R\tRemove folders recursively using available memory.\n"
               "  -i\tAsk before descent and deletion. Terminal only, y or yes confirms.\n"
               "  -f\tIgnore absent files. Last -i or -f wins. Finder locks still apply.\n"
               "  --no-progress\tSuppress progress.\n"
               "\n"
               "Example:\n"
               "  rm -i draft\n";
    else if (!strcmp(name, "rmdir"))
        text = "Usage: rmdir [--] directory ...\n"
               "\n"
               "Remove empty directories.\n"
               "\n"
               "Example:\n"
               "  rmdir 'Work/May'\n";
    else if (!strcmp(name, "ln"))
        text = "Usage: ln -s target link\n"
               "\n"
               "Create a bounded Clarice symbolic link. Hard links and -f are unsupported.\n"
               "\n"
               "Example:\n"
               "  ln -s /home/notes shortcut\n";
    else
        text = "Usage: readlink [-f | -e] [--] path ...\n"
               "\n"
               "Print the stored target of a symbolic link.\n"
               "\n"
               "Options:\n"
               "  -f\tResolve links and print an absolute path. Only the last name may be absent.\n"
               "  -e\tResolve links and require the complete path to exist.\n"
               "\n"
               "Example:\n"
               "  readlink -e shortcut\n";
    int rc = help_output(fd, text);
    if (rc)
        return rc;
    if (!strcmp(name, "cp") || !strcmp(name, "mv") || !strcmp(name, "rm")) {
        rc = help_output(fd, "\nProgress appears during longer interactive operations.\n");
        if (rc)
            return rc;
    }
    return help_output(fd, "\nExit status: 0 success, 1 file error, 2 usage, 130 interrupted.\n");
}
/* Parse [[CC]YY]MMDDhhmm[.ss] in local Macintosh time. The Toolbox
   normalizes invalid dates and wraps at the HFS epoch limit, so check
   the round trip before making any changes. */
static int touch_stamp(const char *text, unsigned long *stamp) {
    unsigned n = 0;
    short fields[7] = {0};
    const char *p = text;
    while (*p && *p != '.') {
        if (n == 6 || p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9')
            return 0;
        fields[n++] = (p[0] - '0') * 10 + p[1] - '0';
        p += 2;
    }
    if (n < 4)
        return 0;
    if (*p) {
        if (p[1] < '0' || p[1] > '5' || p[2] < '0' || p[2] > '9' || p[3])
            return 0;
        fields[n] = (p[1] - '0') * 10 + p[2] - '0';
    }
    DateTimeRec when, check;
    if (n == 4)
        SecondsToDate(cli_mac_time(), &when);
    else if (n == 5)
        when.year = fields[0] + (fields[0] < 69 ? 2000 : 1900);
    else
        when.year = fields[0] * 100 + fields[1];
    when.month = fields[n - 4];
    when.day = fields[n - 3];
    when.hour = fields[n - 2];
    when.minute = fields[n - 1];
    when.second = fields[n];
    when.dayOfWeek = 0;
    if (when.year < 1904 || when.year > 2040 || !when.month || when.month > 12 || !when.day ||
        when.day > 31 || when.hour > 23 || when.minute > 59)
        return 0;
    ULONGINT value;
    DateToSeconds(&when, &value);
    SecondsToDate(value, &check);
    if (when.year != check.year || when.month != check.month || when.day != check.day ||
        when.hour != check.hour || when.minute != check.minute || when.second != check.second)
        return 0;
    *stamp = value;
    return 1;
}

/* Keep each CLX entry point specialised even when GCC declines to inline
 * files_main. Passing a runtime name here embeds every file operation. */
#ifdef CLARICE_RESIDENT_FILES
FILE_ENTRY int files_main(int argc, char **av, const char *name) {
#else
static int files_main(int argc, char **av) {
#ifdef CLARICE_TOOL
    const char *name = CLARICE_TOOL;
#else
    const char *name = strrchr(av[0], '/');
    name = name ? name + 1 : av[0];
#endif
#endif
    if (argc == 2 && !strcmp(av[1], "--help"))
        return usage(name, 1);
    if (!strcmp(name, "hfsattrib")) {
        int rc = attr(argc, av);
        if (rc == 2)
            usage(name, 2);
        return rc;
    }
    if (!strcmp(name, "ln")) {
        int rc = symlink_command(argc, av);
        if (rc == 2)
            usage(name, 2);
        return rc;
    }
    const char *reference = NULL;
    int explicit_time = 0, canonical_mode = 0;
    unsigned long stamp = 0;
    int i = 1;
    for (; i < argc && av[i][0] == '-' && av[i][1]; i++) {
        if (!strcmp(av[i], "--")) {
            i++;
            break;
        }
        if (!strcmp(av[i], "--no-progress") &&
            (!strcmp(name, "cp") || !strcmp(name, "mv") || !strcmp(name, "rm"))) {
            progress_enabled = 0;
            continue;
        }
        for (int j = 1; av[i][j]; j++) {
            char c = av[i][j];
            if ((!strcmp(name, "cp") || !strcmp(name, "rm")) && (c == 'R' || c == 'r'))
                recursive = 1;
            else if ((!strcmp(name, "cp") || !strcmp(name, "mv")) &&
                     (c == 'n' || c == 'i' || c == 'f'))
                overwrite = c;
            else if (!strcmp(name, "readlink") && (c == 'f' || c == 'e'))
                canonical_mode = c;
            else if (!strcmp(name, "cp") && c == 'u')
                update_only = 1;
            else if (!strcmp(name, "cp") && c == 'p')
                preserve = 1;
            else if (!strcmp(name, "rm") && (c == 'i' || c == 'f')) {
                overwrite = c;
                force = c == 'f';
            } else if (!strcmp(name, "mkdir") && c == 'p')
                parents = 1;
            else if (!strcmp(name, "touch") && c == 'c')
                nocreate = 1;
            else if (!strcmp(name, "touch") && (c == 'r' || c == 't')) {
                const char *arg = av[i] + j + 1;
                if (!*arg)
                    arg = ++i < argc ? av[i] : NULL;
                if (explicit_time || !arg || (c == 't' && !touch_stamp(arg, &stamp))) {
                    usage(name, 2);
                    return 2;
                }
                if (c == 'r')
                    reference = arg;
                explicit_time = 1;
                break;
            } else {
                usage(name, 2);
                return 2;
            }
        }
    }
    if (!strcmp(name, "cp") || !strcmp(name, "mv")) {
        int rc = transfer(argc, av, i, !strcmp(name, "mv"));
        if (rc == 2)
            usage(name, 2);
        return rc;
    }
    if (overwrite == 'i')
        progress_enabled = 0;
    if (i == argc) {
        if (!strcmp(name, "rm") && force)
            return 0;
        usage(name, 2);
        return 2;
    }
    if (reference) {
        char path[PATH_CAP];
        CInfoPBRec ref;
        int e = cli_resolve_info(reference, path, NULL, &ref);
        if (e)
            return fail(reference, e);
        stamp = isdir(&ref) ? ref.dirInfo.ioDrMdDat : ref.hFileInfo.ioFlMdDat;
    }
    int status = 0;
    for (; i < argc; i++) {
        char native[PATH_CAP], canonical[PATH_CAP], target[PATH_CAP];
        CInfoPBRec pb;
        int e = 0;
        if (!strcmp(name, "mkdir"))
            e = mkdir_one(av[i]);
        else if (!strcmp(name, "rm") || !strcmp(name, "rmdir"))
            e = remove_one(av[i], 0, !strcmp(name, "rmdir"));
        else if (!strcmp(name, "readlink")) {
            if (canonical_mode == 'e') {
                e = cli_resolve_info(av[i], native, target, &pb);
            } else if (canonical_mode)
                e = resolve_ex(av[i], native, target, 1);
            else {
                e = resolve_ex(av[i], native, NULL, 0);
                if (!e)
                    e = link_target(native, target);
            }
            if (!e) {
                /* Both helpers leave a terminator. Reuse it to emit one
                   complete line, including on a redirected HFS stream. */
                size_t length = strlen(target);
                target[length] = '\n';
                emit(target, length + 1);
            }
        } else if (!strcmp(name, "touch")) {
            e = checked(av[i], native, canonical, 1);
            if (!e) {
                e = info(native, &pb);
                int set_time = !e;
                if (e == fnfErr) {
                    e = nocreate ? 0 : cli_native_create(native, 0, 0);
                    /* A new document already has the current time. Only
                       an explicit stamp needs the new catalog fields. */
                    if (!e && !nocreate && explicit_time) {
                        e = info(native, &pb);
                        set_time = !e;
                    }
                }
                if (set_time) {
                    unsigned long value = explicit_time ? stamp : cli_mac_time();
                    if (isdir(&pb))
                        pb.dirInfo.ioDrMdDat = value;
                    else
                        pb.hFileInfo.ioFlMdDat = value;
                    e = cli_native_set(native, &pb);
                }
            }
        } else
            return 127;
        if (e == 130)
            return 130;
        if (e)
            status = fail(name, e);
        if (app_yield())
            return 130;
    }
    return output_error ? 1 : status;
}

#ifdef CLARICE_RESIDENT_FILES
#define FILES_MAIN() files_main(argc, av, name)
FILE_ENTRY int run_file_tool(int argc, char **av, const char *name) {
    /* Unlike a fresh CLX, successive calls share static storage. */
    recursive = preserve = force = parents = nocreate = overwrite = update_only = 0;
#else
#define FILES_MAIN() files_main(argc, av)
int clarice_main(int argc, char **av) {
#ifdef CLARICE_TOOL
    const char *name = CLARICE_TOOL;
#else
    const char *name = strrchr(av[0], '/');
    name = name ? name + 1 : av[0];
#endif
#endif
    /* readlink has no transfer phase. Do not load progress formatting
       or inspect the terminal when resolving a stored pathname. */
    if (!strcmp(name, "readlink"))
        return FILES_MAIN();
    file_progress_command = name;
    file_progress_moving = !strcmp(name, "mv");
    file_progress_count = file_progress_bytes = file_progress_total = 0;
    file_progress_known = 0;
    file_progress_name[0] = 0;
    progress_begin();
    if (strcmp(name, "cp") && strcmp(name, "mv") && strcmp(name, "rm"))
        progress_enabled = 0;
    int rc = FILES_MAIN();
    if (progress_shown) {
        file_progress_known = 0;
        file_progress_show(rc ? -1 : 1);
    }
    progress_enabled = 0;
    return rc;
}

#undef FILES_MAIN
#undef FILE_ENTRY
#ifdef CLARICE_RESIDENT_FILES
int clarice_main(int argc, char **av) {
    if (!strcmp(av[0], "mv"))
        return run_file_tool(argc, av, "mv");
    if (!strcmp(av[0], "rm"))
        return run_file_tool(argc, av, "rm");
    return run_file_tool(argc, av, "cp");
}
#endif
