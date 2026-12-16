/* The 0.9.0 helper showed MultiFinder an empty application while copying
 * the forks. Setting hasBundle later cannot evict that generic file ID.
 * Use a fresh invisible stage and the existing post-exit commit. The
 * original transaction and Recovery Previous stay intact throughout. */
static int registration_needed(const UpdatePlan *p) {
    /* Both the standalone installer and current updater already set
     * hasBundle and clear hasBeenInited. Never unhide an application. */
    return !p->kind && !(p->metadata[8] & 0x40) && (p->metadata[8] & 0x21) != 0x20;
}

enum { regPlan, regSource, regFolder, regHelper, regStage, regJournal, regReceipt, regCount };
typedef struct {
    UpdatePlan copy;
    char dir[256], helper[256], journal[256], receipt[256];
    uint32_t id[regCount];
} Registration;

static int registration_id(const char *path, uint32_t *id, int directory) {
    CInfoPBRec c;
    int e = info(path, &c);
    if (e)
        return e;
    if ((c.hFileInfo.ioFlAttrib & 17) != (directory ? 16 : 0))
        return permErr;
    uint32_t actual = directory ? c.dirInfo.ioDrDirID : c.hFileInfo.ioDirID;
    if (!actual || (*id && *id != actual))
        return paramErr;
    *id = actual;
    return 0;
}

/* This small private receipt binds temporary names to the HFS objects we
 * created, including the receipt itself. It survives partial cleanup. */
static int registration_receipt(Registration *r, int create) {
    unsigned char record[4 + 4 * regCount + 2];
    int e = create ? cli_native_create(r->receipt, 'DATA', 'CLRC') : 0;
    if (!e)
        e = registration_id(r->receipt, &r->id[regReceipt], 0);
    if (e)
        return e;
    short ref;
    e = cli_native_open(r->receipt, 0, create, &ref);
    if (e)
        return e;
    int end = sizeof record - 2;
    if (create) {
        memcpy(record, "CRG1", 4);
        for (int i = 0; i < regCount; i++)
            update_put32(record + 4 + 4 * i, r->id[i]);
        unsigned crc = update_crc(record, end);
        record[end] = crc >> 8;
        record[end + 1] = crc;
        e = io_write(ref, record, sizeof record);
    } else {
        long size;
        e = GetEOF(ref, &size);
        if (!e && size != sizeof record)
            e = paramErr;
        if (!e)
            e = io_read(ref, record, sizeof record);
        if (!e && (memcmp(record, "CRG1", 4) ||
                   update_crc(record, end) != ((unsigned)record[end] << 8 | record[end + 1])))
            e = paramErr;
        for (int i = 0; !e && i < regCount; i++) {
            uint32_t value = update_be32(record + 4 + 4 * i);
            if (!value || (r->id[i] && value != r->id[i]))
                e = paramErr;
            r->id[i] = value;
        }
    }
    int closed = FSClose(ref);
    return e ? e : closed ? closed : create ? update_flush(r->receipt) : 0;
}

/* Never remove a file just because a previous attempt used this name. */
static int registration_remove(const char *path, uint32_t id, int directory) {
    if (!id)
        return 0;
    int e = registration_id(path, &id, directory);
    if (e == fnfErr)
        return 0;
    if (!e && !directory) {
        int busy = 1;
        e = update_open_guard(path, &busy);
        if (!e && busy)
            e = fBsyErr;
    }
    return e ? e : cli_native_delete(path);
}
static int registration_cleanup(Registration *r, int installed) {
    int e = installed ? registration_remove(r->copy.backup, r->id[regSource], 0)
                      : registration_remove(r->copy.stage, r->id[regStage], 0);
    if (!e && r->id[regFolder]) {
        /* A restart can fall between the two durable cleanup steps. */
        e = registration_id(r->dir, &r->id[regFolder], 1);
        if (!e) {
            e = registration_remove(r->helper, r->id[regHelper], 0);
            if (!e)
                e = registration_remove(r->journal, r->id[regJournal], 0);
            if (!e)
                e = registration_remove(r->dir, r->id[regFolder], 1);
        } else if (installed && e == fnfErr)
            e = 0;
    }
    if (!e)
        e = update_flush(r->copy.target);
    if (!e)
        e = registration_remove(r->receipt, r->id[regReceipt], 0);
    return e ? e : update_flush(r->copy.target);
}
static int registration_prepare(Registration *r) {
    int e = absent(r->copy.stage);
    if (!e)
        e = absent(r->copy.backup);
    if (!e)
        e = cli_native_mkdir(r->dir);
    if (!e)
        e = registration_id(r->dir, &r->id[regFolder], 1);
    /* Reserve all four names before the first cancellable copy. */
    if (!e)
        e = cli_native_create(r->helper, 'APPL', 'CLUP');
    if (!e)
        e = registration_id(r->helper, &r->id[regHelper], 0);
    if (!e)
        e = cli_native_create(r->journal, 'DATA', 'CLRC');
    if (!e)
        e = registration_id(r->journal, &r->id[regJournal], 0);
    if (!e)
        e = recovery_create_stage(r->copy.stage);
    if (!e)
        e = registration_id(r->copy.stage, &r->id[regStage], 0);
    if (!e)
        e = registration_receipt(r, 1);
    if (e) {
        int cleanup = registration_cleanup(r, 0);
        if (cleanup)
            return cleanup;
    }
    return e;
}

static int registration_copy(Registration *r) {
    UpdatePlan *q = &r->copy;
    int e = absent(q->backup);
    if (!e)
        e = registration_id(q->target, &r->id[regSource], 0);
    if (!e)
        e = registration_id(q->stage, &r->id[regStage], 0);
    if (!e)
        e = registration_id(r->helper, &r->id[regHelper], 0);
    if (!e)
        e = install_helper_at(r->helper, r->id[regHelper]);
    if (!e)
        e = registration_id(r->journal, &r->id[regJournal], 0);
    if (e)
        return e;
    /* A cancelled copy may contain a prefix. Do not adopt altered bytes. */
    for (int fork = 0; fork < 2; fork++) {
        uint32_t size = fork ? q->resource_size : q->data_size;
        uint32_t crc;
        e = recovery_prefix(q->target, q->stage, fork, size, 1);
        if (!e)
            e = registration_id(q->stage, &r->id[regStage], 0);
        if (!e)
            e = recovery_fork(q->target, q->stage, fork, size, &crc, 1);
        if (!e && crc != (fork ? q->resource_crc : q->data_crc))
            e = ioErr;
        if (e)
            return e;
    }
    CInfoPBRec c;
    e = info(q->stage, &c);
    if (e)
        return e;
    if ((uint32_t)c.hFileInfo.ioDirID != r->id[regStage])
        return paramErr;
    memcpy(&c.hFileInfo.ioFlFndrInfo, q->metadata, 16);
    memcpy(&c.hFileInfo.ioFlXFndrInfo, q->extra, 16);
    c.hFileInfo.ioFlCrDat = q->created;
    c.hFileInfo.ioFlMdDat = q->modified;
    e = cli_native_set(q->stage, &c);
    if (!e)
        e = update_flush(q->stage);
    if (!e)
        e = registration_id(r->journal, &r->id[regJournal], 0);
    if (!e)
        e = recovery_resume_plan(r->journal, q);
    if (!e)
        e = registration_id(r->helper, &r->id[regHelper], 0);
    /* The helper checks both closed forks again before either rename. */
    return e ? e : app_update_handoff(r->helper);
}

static int registration_run(Registration *r, const UpdatePlan *p, const char *path, int *handed) {
    int e = registration_id(path, &r->id[regPlan], 0);
    if (e)
        return e;
    strcpy(r->dir, path);
    char *leaf = strrchr(r->dir, ':') + 1;
    if (leaf - r->dir + 25 > 255)
        return bdNamErr;
    snprintf(leaf, 24, ".reg-%08lx-%08lx", (unsigned long)p->original_id, (unsigned long)p->build);
    strcpy(r->receipt, r->dir);
    strcat(r->receipt, ".id");
    e = recovery_join(r->dir, update_helper_leaf, r->helper);
    if (!e)
        e = recovery_join(r->dir, UPDATE_PLAN_NAME, r->journal);
    if (e)
        return e;
    uint32_t running = 0;
    e = registration_id(p->target, &running, 0);
    if (e)
        return e;
    e = registration_receipt(r, 0);
    int fresh = e == fnfErr;
    if (e && !fresh)
        return e;

    UpdatePlan *q = &r->copy;
    *q = *p;
    q->metadata[8] = (q->metadata[8] | 0x20) & ~1;
    if (fresh) {
        /* The second commit may have finished cleanup just before a reset. */
        CInfoPBRec c;
        e = info(p->target, &c);
        if (e)
            return e;
        if (!memcmp(&c.hFileInfo.ioFlFndrInfo, q->metadata, 16))
            return update_verify_candidate(p->target, q);
        r->id[regSource] = running;
    }
    q->original_id = r->id[regSource];
    q->original_modified = p->modified;
    snprintf(strrchr(q->stage, ':') + 1, 26, ".cu-%08lx-%08lx.new", (unsigned long)q->original_id,
             (unsigned long)q->build);
    strcpy(q->backup, q->stage);
    strcpy(q->backup + strlen(q->backup) - 3, "old");
    if (!fresh) {
        e = registration_id(r->dir, &r->id[regFolder], 1);
        if (e && !(e == fnfErr && running == r->id[regStage]))
            return e;
    }
    if (running == r->id[regStage]) {
        e = absent(q->stage);
        if (!e)
            e = update_verify_candidate(q->target, q);
        if (!e) {
            e = registration_id(q->backup, &r->id[regSource], 0);
            if (e == fnfErr)
                e = 0;
            else if (!e)
                e = update_verify_candidate(q->backup, p);
        }
        if (!e)
            e = registration_cleanup(r, 1);
        return e;
    }
    if (running != r->id[regSource] || running == p->original_id)
        return paramErr;
    e = update_verify_candidate(p->target, p);
    if (e)
        return e;
    RecoverySnapshot snapshot;
    RecoveryRotation rotation;
    e = repo_recovery_load(&snapshot, &rotation);
    if (e)
        return e;
    e = recovery_verify(rotation.path[0], &snapshot);
    recovery_dispose(&snapshot);
    if (e)
        return e;
    say("Registering Clarice with Finder. Please wait for restart.\n");
    term_present();
    if (fresh)
        e = registration_prepare(r);
    if (!e)
        e = registration_copy(r);
    if (!e)
        *handed = 1;
    return e;
}

static int register_update(const UpdatePlan *p, const char *path, int *handed) {
    Registration *r = cli_alloc(sizeof *r);
    if (!r)
        return memFullErr;
    memset(r, 0, sizeof *r);
    int e = registration_run(r, p, path, handed);
    cli_free(r);
    return e;
}
