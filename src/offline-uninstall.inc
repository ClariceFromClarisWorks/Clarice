/* Installer-only removal. The catalog is kept until the last data deletion so
 * an interrupted removal remains identifiable. No Unix pathname resolution is
 * used: enumeration and deletion use the volume, parent ID and literal name. */
static int uninstall_path(const InstallLocations *p, const char *leaf, char out[256]) {
    if (strlen(p->data) + strlen(leaf) > 255)
        return bdNamErr;
    strcpy(out, p->data);
    strcat(out, leaf);
    if (!*leaf)
        out[strlen(out) - 1] = 0;
    return 0;
}

static int uninstall_catalog(const char *path, uint32_t *build) {
    /* Discovery checked the catalog metadata before opening it, with no yield
     * between those operations. Its native identity is checked again on close. */
    RepoReader r;
    memset(&r, 0, sizeof r);
    int e = update_open(path, 0, 0, &r.ref);
    if (e)
        return e;
    char line[256];
    int n = repo_next(&r, line, sizeof line);
    *build = 0;
    if (n != 1 || strcmp(line, "CLARICE-INSTALLED 1"))
        e = paramErr;
    while (!e && (n = repo_next(&r, line, sizeof line)) == 1) {
        RepoRecord rec;
        e = repo_record(line, &rec, 1);
        if (!e && rec.core)
            *build = rec.version;
        if (app_yield())
            e = userCanceledErr;
    }
    if (!e && (n || !*build))
        e = n < 0 ? n : paramErr;
    int x = FSClose(r.ref);
    return e ? e : x;
}

typedef struct {
    short volume;
    long id;
    uint32_t build;
} UninstallCore;
typedef struct {
    short volume;
    long dirs[3];
    long catalog;
    long catalog_size;
    unsigned long catalog_modified;
    int captured;
} UninstallData;
typedef struct {
    short application_volume, system_volume;
    long application, system;
} UninstallProtected;

static int uninstall_dirs(const InstallLocations *p, UninstallData *data, char catalog[256]);

/* Resolve the mounted volume once, then use native parent IDs for its fixed
 * scaffold leaves. The returned name pointer is temporary, as in update_info. */
static int uninstall_info(short volume, long parent, const char *path, CInfoPBRec *info) {
    unsigned char name[256];
    update_pstr(name, path);
    memset(info, 0, sizeof *info);
    info->hFileInfo.ioNamePtr = name;
    info->hFileInfo.ioVRefNum = volume;
    info->hFileInfo.ioDirID = parent;
    return PBGetCatInfoSync(info);
}

/* Compare with invocation-owned identities; never adopt a new path occupant.
 * Zero IDs also bind entries that were absent during scaffold discovery. */
static int uninstall_data_check(const InstallLocations *p, const UninstallData *data) {
    UninstallData current;
    char path[256];
    if (!data->captured)
        return paramErr;
    int error = uninstall_dirs(p, &current, path);
    if (error)
        return error;
    if (current.volume != data->volume || memcmp(current.dirs, data->dirs, sizeof current.dirs) ||
        current.catalog != data->catalog || current.catalog_size != data->catalog_size ||
        current.catalog_modified != data->catalog_modified)
        return paramErr;
    return 0;
}

static int uninstall_protected_id(const UninstallProtected *protected, short volume, long id) {
    return protected &&
           ((volume == protected->application_volume && id == protected->application) ||
            (volume == protected->system_volume && id == protected->system));
}

static int uninstall_pending(const UninstallData *data) {
    const char *pending[] = {"update.incomplete", UPDATE_PLAN_NAME};
    CInfoPBRec info;
    if (!data->dirs[2])
        return 0;
    for (unsigned i = 0; i < 2; i++) {
        int error = uninstall_info(data->volume, data->dirs[2], pending[i], &info);
        if (!error)
            return fBsyErr;
        if (error != fnfErr && error != dirNFErr)
            return error;
    }
    return 0;
}

/* Read-only discovery. Missing/invalid catalogs do not authorize recursive
 * deletion. An empty final scaffold is handled separately for retry. */
static int uninstall_probe(InstallLocations *p, uint32_t *build, int *present, UninstallCore *core,
                           UninstallData *data) {
    memset(core, 0, sizeof *core);
    memset(data, 0, sizeof *data);
    int recorded = 1, e = locations_read(p);
    if (e == fnfErr) {
        recorded = 0;
        e = locations_default(p);
    }
    if (e)
        return e;
    if (!locations_valid(p))
        return paramErr;
    char path[256];
    CInfoPBRec c;
    e = uninstall_dirs(p, data, path);
    if (e)
        return e;
    if (!data->catalog)
        return fnfErr;
    e = uninstall_catalog(path, build);
    if (e)
        return e;
    e = uninstall_data_check(p, data);
    if (e)
        return e;
    e = update_info(p->core, &c);
    if (!recorded && e == fnfErr) {
        char old[256];
        strcpy(old, p->data);
        old[strlen(old) - 13] = 0;
        strcat(old, "Clarice");
        e = update_info(old, &c);
        if (!e)
            strcpy(p->core, old);
    }
    *present = e != fnfErr;
    if (e == fnfErr)
        return 0;
    if (e)
        return e;
    if (c.hFileInfo.ioFlAttrib & 16 || c.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        c.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC')
        return paramErr;
    uint32_t actual;
    unsigned system;
    e = update_stamp(p->core, &actual, &system);
    if (e)
        return e;
    if (actual != *build)
        return paramErr;
    int busy;
    e = update_open_guard(p->core, &busy);
    if (e || busy)
        return e ? e : fBsyErr;
    core->volume = c.hFileInfo.ioVRefNum;
    core->id = c.hFileInfo.ioDirID;
    core->build = actual;
    return 0;
}
/* The progress handoff can let Finder replace or open the selected file.
 * Bind deletion to discovery's native identity, then repeat the mutable
 * ownership checks without yielding between validation and HDelete. */
static int uninstall_remove_core(const char *path, const UninstallCore *core) {
    CInfoPBRec info;
    int error = update_info(path, &info);
    if (error == fnfErr)
        return 0;
    if (error)
        return error;
    if (!core->id || info.hFileInfo.ioVRefNum != core->volume ||
        info.hFileInfo.ioDirID != core->id || info.hFileInfo.ioFlAttrib & 16 ||
        info.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        info.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC')
        return paramErr;
    uint32_t build;
    unsigned system;
    error = update_stamp(path, &build, &system);
    if (error)
        return error;
    if (build != core->build)
        return paramErr;
    int busy;
    error = update_open_guard(path, &busy);
    if (error || busy)
        return error ? error : fBsyErr;
    return recovery_delete(path);
}
/* One stack entry per possible HFS component in a 255-byte installation path.
 * The tree itself may have deeper native paths: reject safely at this bound,
 * never truncate a name. No invocation or permanent heap allocation. */
static int uninstall_tree(const InstallLocations *p, const UninstallData *data,
                          const UninstallProtected *protected, int dry) {
    short volume = data->volume;
    long root = data->dirs[0], etc = data->dirs[1], settings = data->dirs[2],
         catalog = data->catalog;
    struct {
        long id;
        short index;
    } stack[128];
    unsigned depth = 0, removed = 0;
    stack[0].id = root;
    stack[0].index = 1;
    for (;;) {
        if (app_yield())
            return userCanceledErr;
        int e = uninstall_data_check(p, data);
        if (e)
            return e;
        if (!dry) {
            e = uninstall_pending(data);
            if (e)
                return e;
        }
        unsigned char name[256];
        CInfoPBRec c;
        /* A moved ancestor can carry the current directory out of Data while its
         * immediate parent stays unchanged. Check every retained native link. */
        for (unsigned ancestor = 1; ancestor <= depth; ancestor++) {
            memset(&c, 0, sizeof c);
            c.dirInfo.ioNamePtr = name;
            c.dirInfo.ioVRefNum = volume;
            c.dirInfo.ioDrDirID = stack[ancestor].id;
            c.dirInfo.ioFDirIndex = -1;
            e = PBGetCatInfoSync(&c);
            if (e)
                return e;
            if (!(c.dirInfo.ioFlAttrib & 16) || c.dirInfo.ioDrParID != stack[ancestor - 1].id)
                return paramErr;
        }
        memset(&c, 0, sizeof c);
        c.hFileInfo.ioNamePtr = name;
        c.hFileInfo.ioVRefNum = volume;
        c.hFileInfo.ioDirID = stack[depth].id;
        c.hFileInfo.ioFDirIndex = stack[depth].index;
        e = PBGetCatInfoSync(&c);
        if (e == fnfErr) {
            if (!depth)
                return 0;
            long id = stack[depth--].id;
            if (id == etc || id == settings) {
                stack[depth].index++;
                continue;
            }
            memset(&c, 0, sizeof c);
            c.dirInfo.ioNamePtr = name;
            c.dirInfo.ioVRefNum = volume;
            c.dirInfo.ioDrDirID = id;
            c.dirInfo.ioFDirIndex = -1;
            e = PBGetCatInfoSync(&c);
            if (e)
                return e;
            if (c.dirInfo.ioDrParID != stack[depth].id)
                return paramErr;
        } else if (e)
            return e;
        else if (c.hFileInfo.ioFlAttrib & 16) {
            long id = c.dirInfo.ioDrDirID;
            if (id <= 2 || depth + 1 >= 128)
                return paramErr;
            if (uninstall_protected_id(protected, volume, id))
                return fBsyErr;
            if (dry && id != etc && id != settings)
                return paramErr;
            stack[++depth].id = id;
            stack[depth].index = 1;
            continue;
        } else if ((long)c.hFileInfo.ioDirID == catalog) {
            stack[depth].index++;
            continue;
        } else if (dry)
            return paramErr;
        else if (uninstall_protected_id(protected, volume, c.hFileInfo.ioDirID))
            return fBsyErr;
        /* File Manager interprets neither '.' nor '/' specially in this leaf. */
        e = HDelete(volume, stack[depth].id, name);
        if (e)
            return e;
        if (!(++removed & 15))
            app_install_progress("Removing Clarice Data (including /home)", removed, removed + 1);
    }
}

static int uninstall_dirs(const InstallLocations *p, UninstallData *data, char catalog[256]) {
    char path[256];
    const char *leaf[] = {path, "etc", "clarice"};
    memset(data, 0, sizeof *data);
    int e = update_volume(p->data, &data->volume);
    if (e)
        return e;
    e = uninstall_path(p, "", path);
    if (e)
        return e;
    for (int i = 0; i < 3; i++) {
        long parent = i ? data->dirs[i - 1] : 0;
        if (i && !parent)
            continue;
        CInfoPBRec info;
        e = uninstall_info(data->volume, parent, leaf[i], &info);
        if (e == fnfErr || e == dirNFErr)
            continue;
        if (e)
            return e;
        if (!(info.hFileInfo.ioFlAttrib & 16) || info.hFileInfo.ioVRefNum != data->volume ||
            info.dirInfo.ioDrDirID <= 2)
            return paramErr;
        if (i && info.dirInfo.ioDrParID != parent)
            return paramErr;
        data->dirs[i] = info.dirInfo.ioDrDirID;
    }
    e = uninstall_path(p, "etc:clarice:installed.catalog", catalog);
    if (e)
        return e;
    if (data->dirs[2]) {
        CInfoPBRec info;
        e = uninstall_info(data->volume, data->dirs[2], "installed.catalog", &info);
        if (!e) {
            if (info.hFileInfo.ioFlAttrib & 16 || info.hFileInfo.ioVRefNum != data->volume ||
                info.hFileInfo.ioFlParID != data->dirs[2] || info.hFileInfo.ioFlLgLen < 0 ||
                info.hFileInfo.ioFlRLgLen || info.hFileInfo.ioFlFndrInfo.fdType != 'TEXT' ||
                info.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC')
                return paramErr;
            data->catalog = info.hFileInfo.ioDirID;
            data->catalog_size = info.hFileInfo.ioFlLgLen;
            data->catalog_modified = info.hFileInfo.ioFlMdDat;
        } else if (e != fnfErr && e != dirNFErr)
            return e;
    }
    data->captured = 1;
    return 0;
}

static int uninstall_locations(InstallLocations *p, UninstallCore *core, UninstallData *data) {
    uint32_t build;
    int present;
    int e = uninstall_probe(p, &build, &present, core, data);
    if (e == fnfErr || e == dirNFErr) {
        /* After deleting the catalog, only empty protected directories may remain.
         * The immutable location record still identifies them; never adopt files. */
        if (!data->captured || data->catalog)
            return e;
        e = locations_read(p);
        if (e)
            return e;
        CInfoPBRec c;
        e = update_info(p->core, &c);
        if (e != fnfErr)
            return e ? e : paramErr;
        e = uninstall_data_check(p, data);
        if (e)
            return e;
        if (data->dirs[0])
            e = uninstall_tree(p, data, 0, 1);
    }
    return e;
}

int shell_uninstall_locations(char *core, char *data) {
    InstallLocations locations;
    UninstallCore identity;
    UninstallData data_identity;
    int error = uninstall_locations(&locations, &identity, &data_identity);
    if (error)
        return error;
    strcpy(core, locations.core);
    strcpy(data, locations.data);
    return 0;
}

int shell_uninstall(const char *core, const char *data, int all) {
    InstallLocations p;
    UninstallCore identity;
    UninstallData data_identity;
    UninstallProtected protected = {0};
    int e = uninstall_locations(&p, &identity, &data_identity);
    if (e)
        return e;
    if (strcmp(core, p.core) || strcmp(data, p.data))
        return paramErr;
    app_install_progress("Removing the identified Clarice application", 0, 2);
    if (app_yield())
        return userCanceledErr;
    e = uninstall_data_check(&p, &data_identity);
    if (e)
        return e;
    char path[256], own[256];
    e = update_application_path(own);
    if (e)
        return e;
    /* Never remove the running installer or pending update/recovery state. */
    unsigned char a[256], b[256];
    update_pstr(a, own);
    update_pstr(b, p.core);
    if (EqualString(a, b, 0, 1))
        return fBsyErr;
    if (all) {
        /* A selected Data folder must never contain the active System Folder or
         * this installer, even after a user has rearranged folders in Finder. */
        char system[256];
        e = locations_system(system);
        if (e)
            return e;
        const char *protected_paths[] = {own, system};
        size_t n = strlen(p.data);
        for (unsigned i = 0; i < 2; i++)
            if (strlen(protected_paths[i]) >= n) {
                memcpy(a + 1, protected_paths[i], n);
                a[0] = n;
                update_pstr(b, p.data);
                if (EqualString(a, b, 0, 1))
                    return fBsyErr;
            }
        CInfoPBRec info;
        e = update_info(own, &info);
        if (e)
            return e;
        if (info.hFileInfo.ioFlAttrib & 16 || !info.hFileInfo.ioDirID)
            return paramErr;
        /* Native identities remain protective if Finder later moves these objects
         * into Data during a traversal handoff. No new resource reference is held. */
        protected.application_volume = info.hFileInfo.ioVRefNum;
        protected.application = info.hFileInfo.ioDirID;
        size_t length = strlen(system);
        if (!length || system[length - 1] != ':')
            return paramErr;
        system[length - 1] = 0;
        e = update_info(system, &info);
        if (e)
            return e;
        if (!(info.hFileInfo.ioFlAttrib & 16) || info.dirInfo.ioDrDirID <= 2)
            return paramErr;
        protected.system_volume = info.hFileInfo.ioVRefNum;
        protected.system = info.dirInfo.ioDrDirID;
    }
    /* Pending recovery state can also appear during the progress handoff. */
    e = uninstall_pending(&data_identity);
    if (e)
        return e;
    e = locations_write(&p);
    if (e)
        return e;
    e = uninstall_remove_core(p.core, &identity);
    if (!e)
        e = update_flush(p.core);
    if (e || !all)
        return e;
    if (data_identity.dirs[0])
        e = uninstall_tree(&p, &data_identity, &protected, 0);
    if (e)
        return e;
    e = uninstall_data_check(&p, &data_identity);
    if (e)
        return e;
    /* Preserve catalog authority until every other entry is gone. If interrupted
     * here, discovery accepts only the empty scaffold, not a substitute tree. */
    /* No handoff occurs between this identity check and final scaffold cleanup. */
    if (data_identity.catalog) {
        e = uninstall_path(&p, "etc:clarice:installed.catalog", path);
        if (!e)
            e = recovery_delete(path);
        if (e)
            return e;
    }
    const char *last[] = {"etc:clarice", "etc", ""};
    for (unsigned i = 0; i < 3; i++)
        if (data_identity.dirs[2 - i]) {
            e = uninstall_path(&p, last[i], path);
            if (!e)
                e = recovery_delete(path);
            if (e)
                return e;
        }
    e = locations_record_path(path);
    if (!e) {
        InstallLocations saved;
        int r = locations_read(&saved);
        if (!r) {
            if (strcmp(saved.core, p.core) || strcmp(saved.data, p.data))
                return paramErr;
            e = recovery_delete(path);
        } else if (r != fnfErr)
            e = r;
    }
    if (!e)
        e = update_flush(p.core);
    return e;
}
