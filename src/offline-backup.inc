/* A Finder-readable snapshot beside the installation volume root. Build under
 * an unmistakably incomplete name. Never change the source or replace an old
 * backup, even when a full disk or cancellation interrupts the copy. */
static int offline_backup_source(const char *core, const char *data, char source[256]) {
    CInfoPBRec c;
    int e = update_info(data, &c);
    if (e || !(c.dirInfo.ioFlAttrib & 16))
        return e ? e : dirNFErr;
    strcpy(source, core);
    e = update_info(source, &c);
    if (e == fnfErr) {
        size_t length = strlen(data);
        if (length < 13 || strcmp(data + length - 13, "Clarice Data:"))
            return fnfErr;
        memcpy(source, data, length - 13);
        strcpy(source + length - 13, "Clarice");
        e = update_info(source, &c);
    }
    if (e || (c.hFileInfo.ioFlAttrib & 16) || c.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        c.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC')
        return e ? e : paramErr;
    uint32_t build;
    unsigned system;
    return update_stamp(source, &build, &system);
}

int shell_install_backup_available(const char *core, const char *data) {
    char source[256];
    return !offline_backup_source(core, data, source);
}

static int backup_mkdir(short volume, const char *path) {
    unsigned char name[256];
    update_pstr(name, path);
    HParamBlockRec pb;
    memset(&pb, 0, sizeof pb);
    pb.fileParam.ioVRefNum = volume;
    pb.fileParam.ioNamePtr = name;
    return PBDirCreateSync(&pb);
}

static int backup_append(char path[256], const char *leaf) {
    size_t length = strlen(path);
    if (length + strlen(leaf) + 1 > 255)
        return bdNamErr;
    path[length++] = ':';
    strcpy(path + length, leaf);
    return 0;
}

static int backup_file(const char *source, const char *target) {
    CInfoPBRec before, after;
    int e = update_info(source, &before);
    if (e)
        return e;
    RecoveryFile copied;
    e = recovery_copy(source, target, "backup", &copied);
    if (!e)
        e = update_info(source, &after);
    if (!e && (copied.source_id != (uint32_t)before.hFileInfo.ioDirID ||
               before.hFileInfo.ioDirID != after.hFileInfo.ioDirID ||
               before.hFileInfo.ioFlCrDat != after.hFileInfo.ioFlCrDat ||
               before.hFileInfo.ioFlMdDat != after.hFileInfo.ioFlMdDat ||
               before.hFileInfo.ioFlLgLen != after.hFileInfo.ioFlLgLen ||
               before.hFileInfo.ioFlRLgLen != after.hFileInfo.ioFlRLgLen ||
               before.hFileInfo.ioFlAttrib != after.hFileInfo.ioFlAttrib))
        e = fBsyErr;
    if (!e && (before.hFileInfo.ioFlAttrib & 1))
        e = recovery_lock(target, 1);
    return e;
}

typedef struct {
    long id;
    unsigned long modified;
    unsigned short source_length, target_length, children;
    short index;
} BackupFolder;

static int backup_tree(short volume, char source[256], char target[256]) {
    /* Each HFS component costs at least two bytes in a 255-byte path. */
    BackupFolder folders[128];
    unsigned depth = 0;
    for (;;) {
        int e = backup_mkdir(volume, target);
        if (e)
            return e;
        CInfoPBRec entry;
        e = update_info(source, &entry);
        if (e || !(entry.dirInfo.ioFlAttrib & 16))
            return e ? e : dirNFErr;
        folders[depth] =
            (BackupFolder){entry.dirInfo.ioDrDirID, entry.dirInfo.ioDrMdDat, strlen(source),
                           strlen(target),          entry.dirInfo.ioDrNmFls, 1};
        for (;;) {
            if (app_yield())
                return userCanceledErr;
            BackupFolder *folder = &folders[depth];
            source[folder->source_length] = target[folder->target_length] = 0;
            e = update_info(source, &entry);
            if (e)
                return e;
            if (!(entry.dirInfo.ioFlAttrib & 16) || entry.dirInfo.ioDrDirID != folder->id ||
                entry.dirInfo.ioDrMdDat != folder->modified ||
                entry.dirInfo.ioDrNmFls != folder->children)
                return fBsyErr;
            CInfoPBRec metadata = entry;
            unsigned char name[256];
            memset(&entry, 0, sizeof entry);
            entry.hFileInfo.ioNamePtr = name;
            entry.hFileInfo.ioVRefNum = volume;
            entry.hFileInfo.ioDirID = folder->id;
            if (folder->index == 32767)
                return paramErr; /* PBGetCatInfo takes a signed catalog index. */
            entry.hFileInfo.ioFDirIndex = folder->index++;
            e = PBGetCatInfoSync(&entry);
            if (e == fnfErr) {
                /* Set folder dates and Finder information after creating its children. */
                e = recovery_set(target, &metadata);
                if (e || !depth)
                    return e;
                --depth;
                continue;
            }
            if (e)
                return e;
            if (!name[0] || name[0] > 31)
                return bdNamErr;
            name[name[0] + 1] = 0;
            e = backup_append(source, (char *)name + 1);
            if (!e)
                e = backup_append(target, (char *)name + 1);
            if (e)
                return e;
            if (entry.hFileInfo.ioFlAttrib & 16) {
                if (++depth >= sizeof folders / sizeof *folders)
                    return bdNamErr;
                break;
            }
            e = backup_file(source, target);
            if (e)
                return e;
        }
    }
}

static int offline_full_backup(const char *core, const char *data) {
    char source[256], target[256], stage[256], complete[256];
    int e = offline_backup_source(core, data, source);
    int busy = 1;
    if (!e)
        e = update_open_guard(source, &busy);
    if (e || busy)
        return e ? e : fBsyErr;
    short volume;
    e = update_volume(data, &volume);
    if (e)
        return e;
    const char *colon = strchr(data, ':');
    int length = colon - data;
    unsigned long serial = TickCount();
    for (;; ++serial) {
        snprintf(stage, sizeof stage, "%.*s:Clarice Incomplete %08lx", length, data, serial);
        snprintf(complete, sizeof complete, "%.*s:Clarice Backup %08lx", length, data, serial);
        CInfoPBRec c;
        e = update_info(complete, &c);
        if (!e)
            continue;
        if (e != fnfErr)
            return e;
        e = backup_mkdir(volume, stage);
        if (e != dupFNErr)
            break;
        if (app_yield())
            return userCanceledErr;
    }
    if (e)
        return e;
    strcpy(target, stage);
    e = backup_append(target, "Clarice");
    if (!e)
        e = backup_file(source, target);
    if (!e)
        e = locations_record_path(source);
    if (!e) {
        CInfoPBRec c;
        e = update_info(source, &c);
        if (!e) {
            strcpy(target, stage);
            e = backup_append(target, "Clarice Locations");
            if (!e)
                e = backup_file(source, target);
        } else if (e == fnfErr)
            e = 0;
    }
    if (!e) {
        strcpy(source, data);
        size_t n = strlen(source);
        if (source[n - 1] == ':')
            source[n - 1] = 0;
        strcpy(target, stage);
        e = backup_append(target, "Clarice Data");
        if (!e)
            e = backup_tree(volume, source, target);
    }
    /* Flush verified files before the final rename. Incomplete copies stay
     * clearly marked and can be discarded from Finder after a failed attempt. */
    int flushed = FlushVol(0, volume);
    if (!e)
        e = flushed;
    if (!e)
        e = update_rename(stage, complete);
    if (!e)
        e = FlushVol(0, volume);
    return e;
}
