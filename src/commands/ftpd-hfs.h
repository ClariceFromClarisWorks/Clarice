/* HFS operations for the FTP export. User pathnames never reach a
 * Toolbox routine as paths. Each native lookup has a volume, parent CNID and
 * single Pascal leaf. A resumed upload rechecks its parent and destination. */
#include "mac-files.h"
#include "../update/native-files.h"

#define FTP_PATH_CAP 256
#define FTP_STAGE_PREFIX ".clarice-ftp-"

typedef unsigned char FtpLeaf[32];

typedef struct {
    short volume;
    long cnid;
    unsigned long created, volume_created;
} FtpRoot;

typedef struct {
    long parent;
    FtpLeaf name;
    CInfoPBRec catalog;
} FtpPath;

typedef struct {
    FtpPath target;
    FtpLeaf stage, backup;
    long stage_id;
    unsigned long stage_created;
    int replacing, staged, moved;
} FtpUpload;

static int ftp_volume_date(short volume, unsigned long *created) {
    HParamBlockRec params;
    memset(&params, 0, sizeof params);
    params.volumeParam.ioVRefNum = volume;
    int e = PBHGetVInfoSync(&params);
    if (!e)
        *created = params.volumeParam.ioVCrDate;
    return e;
}

static int ftp_root_init(FtpRoot *root, const char *path) {
    char native[PATH_CAP], canonical[PATH_CAP];
    int e = checked(path, native, canonical, 1);
    CInfoPBRec info;
    if (!e)
        e = update_info(native, &info);
    if (!e && !isdir(&info))
        e = dirNFErr;
    if (!e)
        e = update_volume(native, &root->volume);
    if (!e)
        e = ftp_volume_date(root->volume, &root->volume_created);
    if (!e) {
        root->cnid = info.dirInfo.ioDrDirID;
        root->created = info.dirInfo.ioDrCrDat;
    }
    return e;
}

static int ftp_catalog(const FtpRoot *root, long directory, FtpLeaf leaf, short index,
                       CInfoPBRec *catalog) {
    FtpLeaf ignored;
    memset(catalog, 0, sizeof *catalog);
    catalog->hFileInfo.ioVRefNum = root->volume;
    catalog->hFileInfo.ioNamePtr = leaf ? leaf : ignored;
    catalog->hFileInfo.ioDirID = directory;
    catalog->hFileInfo.ioFDirIndex = index;
    int e = PBGetCatInfoSync(catalog);
    catalog->hFileInfo.ioNamePtr = NULL;
    return e;
}

static int ftp_volume_valid(const FtpRoot *root) {
    unsigned long created;
    int e = ftp_volume_date(root->volume, &created);
    return e ? e : created == root->volume_created ? 0 : nsvErr;
}

static int ftp_inside(const FtpRoot *root, long directory) {
    int e = ftp_volume_valid(root);
    if (e)
        return e;
    long id = directory;
    for (unsigned depth = 0; id >= 2 && depth <= FTP_PATH_CAP / 2; ++depth) {
        CInfoPBRec catalog;
        e = ftp_catalog(root, id, NULL, -1, &catalog);
        if (e)
            return e;
        if (!isdir(&catalog) || catalog.dirInfo.ioDrDirID != id)
            return dirNFErr;
        if (id == root->cnid)
            return catalog.dirInfo.ioDrCrDat == root->created ? 0 : dirNFErr;
        long parent = catalog.dirInfo.ioDrParID;
        if (parent == id)
            return dirNFErr;
        id = parent;
    }
    return dirNFErr;
}

static int ftp_reserved(const char *name, size_t length) {
    const char prefix[] = FTP_STAGE_PREFIX;
    if (length < sizeof prefix - 1)
        return 0;
    for (size_t i = 0; i < sizeof prefix - 1; ++i) {
        unsigned char ch = name[i];
        if (ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
        if (ch != (unsigned char)prefix[i])
            return 0;
    }
    return 1;
}

static int ftp_leaf_ok(const char *name, size_t length) {
    if (!length || length > 31 || ftp_reserved(name, length))
        return 0;
    for (size_t i = 0; i < length; ++i) {
        unsigned char ch = name[i];
        if (ch < 32 || ch == 127 || ch == ':' || ch == '/')
            return 0;
    }
    return 1;
}

static int ftp_normalize(const char *cwd, const char *input, char path[FTP_PATH_CAP]) {
    strcpy(path, *input == '/' ? "/" : cwd);
    while (*input) {
        while (*input == '/')
            ++input;
        if (!*input)
            break;
        const char *end = strchr(input, '/');
        size_t length = end ? (size_t)(end - input) : strlen(input);
        if (length == 2 && !memcmp(input, "..", 2)) {
            if (path[1] == 0)
                return dirNFErr;
            char *last = strrchr(path, '/');
            last[last == path] = 0;
        } else if (length != 1 || *input != '.') {
            size_t used = strlen(path);
            if (!ftp_leaf_ok(input, length) || used + 1 + length >= FTP_PATH_CAP)
                return bdNamErr;
            if (used > 1)
                path[used++] = '/';
            memcpy(path + used, input, length);
            path[used + length] = 0;
        }
        input += length;
    }
    return 0;
}

static int ftp_link(const CInfoPBRec *catalog) {
    return !isdir(catalog) &&
           (is_link(catalog) || ((unsigned short)catalog->hFileInfo.ioFlFndrInfo.fdFlags & 0x8000));
}

/* path is normalized. An absent final entry still supplies its verified parent. */
static int ftp_lookup(const FtpRoot *root, const char *path, FtpPath *found) {
    int e = ftp_inside(root, root->cnid);
    if (e)
        return e == fnfErr ? dirNFErr : e;
    found->parent = root->cnid;
    found->name[0] = 0;
    if (!path[1])
        return ftp_catalog(root, root->cnid, NULL, -1, &found->catalog);
    for (const char *part = path + 1;;) {
        const char *slash = strchr(part, '/');
        size_t length = slash ? (size_t)(slash - part) : strlen(part);
        found->name[0] = length;
        memcpy(found->name + 1, part, length);
        e = ftp_catalog(root, found->parent, found->name, 0, &found->catalog);
        if (e)
            return slash && e == fnfErr ? dirNFErr : e;
        if (ftp_link(&found->catalog))
            return permErr;
        if (!slash)
            return 0;
        if (!isdir(&found->catalog))
            return dirNFErr;
        found->parent = found->catalog.dirInfo.ioDrDirID;
        part = slash + 1;
    }
}

static int ftp_same_file(const CInfoPBRec *a, const CInfoPBRec *b) {
    return !isdir(a) && !isdir(b) && a->hFileInfo.ioDirID == b->hFileInfo.ioDirID &&
           a->hFileInfo.ioFlCrDat == b->hFileInfo.ioFlCrDat;
}

static int ftp_unchanged(const CInfoPBRec *a, const CInfoPBRec *b) {
    return ftp_same_file(a, b) && a->hFileInfo.ioFlMdDat == b->hFileInfo.ioFlMdDat &&
           a->hFileInfo.ioFlLgLen == b->hFileInfo.ioFlLgLen &&
           a->hFileInfo.ioFlRLgLen == b->hFileInfo.ioFlRLgLen &&
           a->hFileInfo.ioFlAttrib == b->hFileInfo.ioFlAttrib &&
           !memcmp(&a->hFileInfo.ioFlFndrInfo, &b->hFileInfo.ioFlFndrInfo,
                   sizeof a->hFileInfo.ioFlFndrInfo) &&
           !memcmp(&a->hFileInfo.ioFlXFndrInfo, &b->hFileInfo.ioFlXFndrInfo,
                   sizeof a->hFileInfo.ioFlXFndrInfo);
}

static int ftp_delete(const FtpRoot *root, long parent, FtpLeaf name) {
    HParamBlockRec params;
    memset(&params, 0, sizeof params);
    params.fileParam.ioVRefNum = root->volume;
    params.fileParam.ioDirID = parent;
    params.fileParam.ioNamePtr = name;
    return PBHDeleteSync(&params);
}

static int ftp_rename_leaf(const FtpRoot *root, long parent, FtpLeaf from, FtpLeaf to) {
    HParamBlockRec params;
    memset(&params, 0, sizeof params);
    params.fileParam.ioVRefNum = root->volume;
    params.fileParam.ioDirID = parent;
    params.fileParam.ioNamePtr = from;
    params.ioParam.ioMisc = (Ptr)to;
    return PBHRenameSync(&params);
}

static int ftp_create(const FtpRoot *root, long parent, FtpLeaf name) {
    HParamBlockRec params;
    memset(&params, 0, sizeof params);
    params.fileParam.ioVRefNum = root->volume;
    params.fileParam.ioDirID = parent;
    params.fileParam.ioNamePtr = name;
    int e = PBHCreateSync(&params);
    if (e)
        return e;
    CInfoPBRec catalog;
    e = ftp_catalog(root, parent, name, 0, &catalog);
    if (!e) {
        catalog.hFileInfo.ioFlFndrInfo.fdType = 'BINA';
        catalog.hFileInfo.ioFlFndrInfo.fdCreator = 'CLRC';
        catalog.hFileInfo.ioNamePtr = name;
        catalog.hFileInfo.ioDirID = parent;
        e = PBSetCatInfoSync(&catalog);
    }
    if (e)
        (void)ftp_delete(root, parent, name);
    return e;
}

static int ftp_mkdir(const FtpRoot *root, FtpPath *target) {
    HParamBlockRec params;
    memset(&params, 0, sizeof params);
    params.fileParam.ioVRefNum = root->volume;
    params.fileParam.ioDirID = target->parent;
    params.fileParam.ioNamePtr = target->name;
    return PBDirCreateSync(&params);
}

static int ftp_target_unchanged(const FtpRoot *root, FtpUpload *upload) {
    int e = ftp_inside(root, upload->target.parent);
    if (e)
        return e;
    CInfoPBRec current;
    e = ftp_catalog(root, upload->target.parent, upload->target.name, 0, &current);
    if (!upload->replacing)
        return e == fnfErr ? 0 : e ? e : dupFNErr;
    if (e)
        return e;
    return ftp_unchanged(&upload->target.catalog, &current) ? 0 : permErr;
}

static void ftp_recovery(long parent, const FtpLeaf leaf) {
    char message[96];
    snprintf(message, sizeof message, "ftpd: HFS recovery file in directory CNID %ld: %.*s\n",
             parent, (int)leaf[0], leaf + 1);
    errsay(message);
}

static int ftp_stage_owned(const FtpRoot *root, FtpUpload *upload, CInfoPBRec *catalog) {
    int e = ftp_volume_valid(root);
    if (!e)
        e = ftp_catalog(root, upload->target.parent, upload->stage, 0, catalog);
    if (e)
        return e;
    if (isdir(catalog) || catalog->hFileInfo.ioDirID != upload->stage_id)
        return permErr;
    return catalog->hFileInfo.ioFlCrDat == upload->stage_created ? 0 : permErr;
}

static void ftp_upload_abort(const FtpRoot *root, FtpUpload *upload) {
    if (upload->moved)
        ftp_recovery(upload->target.parent, upload->backup);
    if (!upload->staged)
        return;
    CInfoPBRec catalog;
    int e = ftp_stage_owned(root, upload, &catalog);
    if (!e)
        e = ftp_delete(root, upload->target.parent, upload->stage);
    if (e && e != fnfErr)
        ftp_recovery(upload->target.parent, upload->stage);
    upload->staged = 0;
}

static int ftp_upload_open(const FtpRoot *root, FtpUpload *upload, short *file) {
    char name[32];
    CInfoPBRec catalog;
    long parent = upload->target.parent;
    int e = ftp_target_unchanged(root, upload);
    if (e)
        return e;
    unsigned long ticks = TickCount();
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        snprintf(name, sizeof name, FTP_STAGE_PREFIX "%08lx-%x.old", ticks, attempt);
        update_pstr(upload->backup, name);
        e = ftp_catalog(root, parent, upload->backup, 0, &catalog);
        if (!e)
            continue;
        if (e != fnfErr)
            return e;
        memcpy(name + strlen(name) - 3, "new", 3);
        update_pstr(upload->stage, name);
        e = ftp_create(root, parent, upload->stage);
        if (e == dupFNErr)
            continue;
        if (e)
            return e;
        e = ftp_catalog(root, parent, upload->stage, 0, &catalog);
        if (e) {
            if (ftp_delete(root, parent, upload->stage))
                ftp_recovery(parent, upload->stage);
            return e;
        }
        upload->stage_id = catalog.hFileInfo.ioDirID;
        upload->stage_created = catalog.hFileInfo.ioFlCrDat;
        upload->staged = 1;
        return HOpen(root->volume, parent, upload->stage, fsWrPerm, file);
    }
    return dupFNErr;
}

/* Use the same sibling-stage and rollback strategy as the Clarice safe-save
 * service, with CNID-bound operations instead of shell pathname resolution. */
static int ftp_apply_metadata(const FtpRoot *root, FtpUpload *upload) {
    long parent = upload->target.parent;
    int e = ftp_target_unchanged(root, upload);
    CInfoPBRec stage;
    if (!e)
        e = ftp_stage_owned(root, upload, &stage);
    if (e)
        return e;
    HFileInfo *old = &upload->target.catalog.hFileInfo;
    stage.hFileInfo.ioFlFndrInfo = old->ioFlFndrInfo;
    stage.hFileInfo.ioFlXFndrInfo = old->ioFlXFndrInfo;
    stage.hFileInfo.ioFlCrDat = old->ioFlCrDat;
    stage.hFileInfo.ioNamePtr = upload->stage;
    stage.hFileInfo.ioDirID = parent;
    e = PBSetCatInfoSync(&stage);
    if (!e)
        upload->stage_created = old->ioFlCrDat;
    return e;
}

static int ftp_copy_metadata(const FtpRoot *root, FtpUpload *upload, char *buffer, long size,
                             int (*poll)(void)) {
    short input, output;
    long parent = upload->target.parent;
    int e = ftp_target_unchanged(root, upload);
    if (!e)
        e = HOpenRF(root->volume, parent, upload->target.name, fsRdPerm, &input);
    if (e)
        return e;
    e = HOpenRF(root->volume, parent, upload->stage, fsWrPerm, &output);
    if (!e) {
        for (;;) {
            long n = size;
            e = FSRead(input, &n, buffer);
            int end = e == eofErr;
            if (e && !end)
                break;
            e = 0;
            if (n) {
                long written = n;
                e = FSWrite(output, &written, buffer);
                if (!e && written != n)
                    e = ioErr;
            }
            if (e || end || !n)
                break;
            if (!poll()) {
                e = userCanceledErr;
                break;
            }
        }
        int close_error = FSClose(output);
        if (!e)
            e = close_error;
    }
    int close_error = FSClose(input);
    if (!e)
        e = close_error;
    return e ? e : ftp_apply_metadata(root, upload);
}

static int ftp_upload_commit(const FtpRoot *root, FtpUpload *upload) {
    CInfoPBRec catalog;
    long parent = upload->target.parent;
    int e = ftp_target_unchanged(root, upload);
    if (!e)
        e = ftp_stage_owned(root, upload, &catalog);
    if (!e)
        e = FlushVol(NULL, root->volume);
    if (e)
        return e;
    /* No event yield between final validation, rename and rollback. */
    if (upload->replacing) {
        e = ftp_rename_leaf(root, parent, upload->target.name, upload->backup);
        if (e)
            return e;
        upload->moved = 1;
        e = FlushVol(NULL, root->volume);
    }
    if (!e)
        e = ftp_rename_leaf(root, parent, upload->stage, upload->target.name);
    if (!e) {
        upload->staged = 0;
        e = FlushVol(NULL, root->volume);
        if (!e) {
            if (upload->moved && !ftp_delete(root, parent, upload->backup)) {
                upload->moved = 0;
                (void)FlushVol(NULL, root->volume);
            }
            return 0;
        }
        /* Publication was not confirmed. Move the new file out of the
         * destination before restoring the original. If even that fails,
         * report both locations and keep the original recovery copy. */
        if (ftp_rename_leaf(root, parent, upload->target.name, upload->stage)) {
            ftp_recovery(parent, upload->target.name);
            return e;
        }
        upload->staged = 1;
    }
    if (upload->moved && !ftp_rename_leaf(root, parent, upload->backup, upload->target.name)) {
        upload->moved = 0;
        if (FlushVol(NULL, root->volume))
            ftp_recovery(parent, upload->target.name);
    }
    return e;
}
