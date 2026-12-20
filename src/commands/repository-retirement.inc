/* Read the immutable pre-upgrade catalog. The recovery inventory also contains
 * entries for kit members, so membership in that inventory alone is insufficient. */
typedef struct {
    uint32_t version, size, crc;
} RetiredReceipt;
static int repo_retirement_receipts(const char *path, RetiredReceipt last[RETIRED_COUNT]) {
    char line[256];
    int e;
    RepoReader r;
    memset(&r, 0, sizeof r);
    e = update_open(path, 0, 0, &r.ref);
    if (e == fnfErr)
        return 0;
    if (e)
        return e;
    int n = repo_next(&r, line, sizeof line);
    if (n != 1 || strcmp(line, "CLARICE-INSTALLED 1"))
        e = paramErr;
    while (!e && (n = repo_next(&r, line, sizeof line)) == 1) {
        RepoRecord rec;
        e = repo_record(line, &rec, 1);
        if (e)
            break;
        unsigned i = retired_index(rec.name);
        if (i < RETIRED_COUNT) {
            last[i].version = rec.version;
            last[i].size = rec.size;
            last[i].crc = rec.crc;
        }
        if (app_yield())
            e = userCanceledErr;
    }
    if (!e && n < 0)
        e = n;
    int close = FSClose(r.ref);
    return e ? e : close;
}

static int repo_retire_commands(const RecoverySnapshot *s, const char *dir,
                                uint32_t running_build) {
    if (s->header.build >= BUILTIN_RETIREMENT_BUILD)
        return 0;
    RetiredReceipt last[RETIRED_COUNT] = {{0}}, live[RETIRED_COUNT] = {{0}};
    RepoRecord retired[RETIRED_COUNT];
    unsigned count = 0;
    char pathbuf[256];
    int e = 0;
    for (uint32_t j = 0; j < s->header.count; ++j) {
        const RecoveryFile *file = &s->files[j];
        if (!strcmp(file->name, "@catalog") && file->id) {
            e = recovery_member(dir, "@catalog", pathbuf);
            if (!e)
                e = repo_retirement_receipts(pathbuf, last);
            break;
        }
    }
    const char *catalog = "etc:clarice:installed.catalog";
    if (strlen(s->header.root) + strlen(catalog) >= sizeof pathbuf)
        return bdNamErr;
    strcpy(pathbuf, s->header.root);
    strcat(pathbuf, catalog);
    if (!e)
        e = repo_retirement_receipts(pathbuf, live);
    if (e)
        return e;
    for (unsigned i = 0; i < RETIRED_COUNT; ++i) {
        /* Delete only after crossing this command's migration boundary. */
        uint32_t boundary = retirement_build(i);
        if (s->header.build >= boundary || running_build < boundary)
            continue;
        const char *name = retired_commands[i];
        char path[256];
        if (strlen(s->header.root) + strlen(name) + 5 > sizeof path)
            return bdNamErr;
        strcpy(path, s->header.root);
        strcat(path, "bin:");
        strcat(path, name);
        if (live[i].version == boundary && live[i].size == 0 && live[i].crc == 0)
            continue;
        int catalogued = last[i].version && last[i].version < boundary &&
                         live[i].version == last[i].version && live[i].size == last[i].size &&
                         live[i].crc == last[i].crc;
        if (catalogued) {
            /* The catalog is append-only. A complete zero-size record drops
             * this old managed claim and the saved catalog restores it on rollback. */
            RepoRecord *r = &retired[count++];
            memset(r, 0, sizeof *r);
            strcpy(r->name, name);
            r->version = boundary;
        }
        CInfoPBRec c;
        e = update_info(path, &c);
        if (e == fnfErr)
            continue;
        if (e)
            return e;
        const RecoveryFile *f = NULL;
        for (uint32_t j = 0; j < s->header.count; ++j)
            if (!strcmp(name, s->files[j].name)) {
                f = &s->files[j];
                break;
            }
        const RetiredImage *image = retired_stock(i, last[i].size, last[i].crc);
        int stock = f && f->id && f->source_id && catalogued && image && f->data == last[i].size &&
                    f->data_crc == last[i].crc && !f->resource &&
                    retired_stock_finder(f->finder, f->extra) && !(c.hFileInfo.ioFlAttrib & 17) &&
                    (uint32_t)c.hFileInfo.ioDirID == f->source_id;
        if (stock) {
            e = recovery_member(dir, name, pathbuf);
            if (!e)
                e = retired_data_matches(path, pathbuf, image, &stock);
            if (e)
                return e;
        }
        if (!stock) {
            errsay("Preserved changed or unverified /bin/");
            errsay(name);
            errsay(".\n");
            continue;
        }
        int busy = 1;
        e = update_open_guard(path, &busy);
        if (e || busy)
            return e ? e : fBsyErr;
        /* Hashing yields. Rebind the HFS entry immediately before deletion. */
        e = update_info(path, &c);
        if (e == fnfErr)
            continue;
        if (e)
            return e;
        if ((uint32_t)c.hFileInfo.ioDirID != f->source_id || (c.hFileInfo.ioFlAttrib & 17) ||
            c.hFileInfo.ioFlMdDat != (long)f->modified ||
            c.hFileInfo.ioFlCrDat != (long)f->created ||
            (uint32_t)c.hFileInfo.ioFlLgLen != f->data || c.hFileInfo.ioFlRLgLen ||
            memcmp(&c.hFileInfo.ioFlFndrInfo, f->finder, 16) ||
            memcmp(&c.hFileInfo.ioFlXFndrInfo, f->extra, 16)) {
            errsay("Preserved changed /bin/");
            errsay(name);
            errsay(".\n");
            continue;
        }
        e = recovery_delete(path);
        if (!e)
            e = update_flush(path);
        if (e)
            return e;
        say("Retired /bin/");
        say(name);
        say(".\n");
    }
    return count ? repo_catalog_many(0, retired, count) : 0;
}
