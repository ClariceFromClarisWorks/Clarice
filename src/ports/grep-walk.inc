/* HFS adapter for sbase grep. Follow named roots, never discovered
 * Clarice links. The caller owns the grep status across all operands. */
/* musl uses hidden as an attribute macro, Multiversal as a field. */
#undef hidden
#include "../commands/mac-files.h"
extern int cli_resolve_info(const char *, char *, char *, CInfoPBRec *);

static int recursive;

static void search_input(FILE *fp, const char *path, int *status) {
    int m = grep(fp, path);
    if (m == Error || (*status != Error && m == Match))
        *status = m;
    if (fp != stdin && fshut(fp, path))
        *status = Error;
}

static void search_file(const char *path, int *status) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        if (!sflag)
            weprintf("fopen %s:", path);
        *status = Error;
    } else
        search_input(fp, path, status);
}

typedef struct SearchDir {
    struct SearchDir *parent;
    long id;
    unsigned index, prefix;
} SearchDir;

static void search_tree(const char *operand, int *status) {
    CInfoPBRec pb;
    char path[PATH_CAP];
    int e = cli_resolve_info(operand, path, NULL, &pb);
    if (!e && !isdir(&pb)) {
        search_file(operand, status);
        return;
    }
    if (!e && !pb.hFileInfo.ioVRefNum)
        e = nsvErr;
    if (e) {
        if (!sflag)
            error(operand, e);
        *status = Error;
        return;
    }
    short volume = pb.hFileInfo.ioVRefNum;
    size_t length = strlen(operand);
    int native = !strncmp(operand, "native:", 7), saved = many;
    if (length >= sizeof path) {
        if (!sflag)
            error(operand, bdNamErr);
        *status = Error;
        return;
    }
    strcpy(path, operand);
    many = 1;
    SearchDir *dir = NULL;
    /* Allocate only for active directories. port_exit also recovers these
       frames and any open stream on cancellation, -q or allocation failure. */
    for (;;) {
        SearchDir *next = enmalloc(Error, sizeof *next);
        *next = (SearchDir){dir, pb.dirInfo.ioDrDirID, 1, length};
        dir = next;
        while (dir) {
            if (app_yield())
                exit(130);
            path[dir->prefix] = 0;
            char leaf[32], encoded[100];
            e = dir->index > 32767 ? paramErr
                                   : directory_nth(volume, dir->id, dir->index++, leaf, &pb);
            if (e) {
                if (e != fnfErr) {
                    if (!sflag)
                        error(path, e);
                    *status = Error;
                }
                SearchDir *parent = dir->parent;
                free(dir);
                dir = parent;
                continue;
            }
            if (!isdir(&pb) && is_link(&pb))
                continue;
            char sep = native ? ':' : '/';
            if (!native)
                e = encode_name(leaf, encoded, sizeof encoded);
            const char *part = native ? leaf : encoded;
            length = dir->prefix;
            if (!e && length + strlen(part) + 2 > sizeof path)
                e = bdNamErr;
            if (e) {
                if (!sflag)
                    error(path, e);
                *status = Error;
                continue;
            }
            if (length && path[length - 1] != sep)
                path[length++] = sep;
            strcpy(path + length, part);
            if (isdir(&pb)) {
                length += strlen(part);
                break;
            }
            search_file(path, status);
        }
        if (!dir)
            break;
    }
    many = saved;
}
