/* Offline launcher only. Reuses the CLX installer, cp's fork-preserving staging,
   and the native updater transaction. Never linked into ordinary Clarice. */
#include "update/transaction.h"
#include "update/open-guard.h"
#define UPDATE_VERIFY_POLL() (app_yield()?userCanceledErr:0)
#include "update/verify.h"
#define RECOVERY_POLL() (app_yield()?userCanceledErr:0)
#include "offline-core-stamp.h"
#include "offline-workers.inc"
#include "offline-recovery.inc"
#include "update/recovery-restore.h"
#include "installer-payload.inc"
#include "offline-maintenance.inc"
#include "offline-backup.inc"
/* All transaction callbacks refer to this one plan. Probe/verify/rename/flush
 * are separate so an interruption can be distinguished from a completed rename.
 * A failed flush must not discard the marker or the recoverable original. */
static UpdatePlan offline_plan;
static const char *offline_slot(int n) {
    return n == 0 ? offline_plan.target : n == 1 ? offline_plan.stage : offline_plan.backup;
}
static int offline_probe(void *c, int slot) {
    (void)c;
    CInfoPBRec p;
    int e = info(offline_slot(slot), &p);
    return e == fnfErr ? 0 : e ? e : 1;
}
static int offline_check(void *c, int slot) {
    (void)c;
    return slot == 1 ? update_verify_candidate(offline_slot(slot), &offline_plan)
                     : update_verify_structure(offline_slot(slot), &offline_plan);
}
static int offline_closed(void *c, int slot) {
    (void)c;
    int busy = 1, e = update_open_guard(offline_slot(slot), &busy);
    return e ? e : busy ? fBsyErr : 0;
}
static int offline_move(void *c, int a, int b) {
    (void)c;
    return cli_native_rename(offline_slot(a), offline_slot(b));
}
static int offline_flush(void *c) {
    (void)c;
    return command_flush(offline_plan.target);
}
static int offline_marker(const char *text) {
    char path[256];
    if (strlen(root_path) + 30 > sizeof path)
        return bdNamErr;
    strcpy(path, root_path);
    strcat(path, "etc:clarice:update.incomplete");
    CInfoPBRec c;
    int e = info(path, &c);
    if (e == fnfErr)
        e = cli_native_create(path, 'TEXT', 'CLRC');
    if (e)
        return e;
    short ref;
    e = cli_native_open(path, 0, 1, &ref);
    if (e)
        return e;
    e = SetEOF(ref, 0);
    if (!e)
        e = recovery_write(ref, text, strlen(text));
    int x = FSClose(ref);
    if (!e)
        e = x;
    return e ? e : update_flush(path);
}
static int offline_ready(const char *target, uint32_t build, const UpdatePlan *verified) {
    /* Service the last safe cancellation before publishing the ready marker.
       From here through activation the transaction must finish or recover. */
    if (app_install_commit())
        return userCanceledErr;
    RepoRecord core;
    memset(&core, 0, sizeof core);
    core.core = 1;
    strcpy(core.name, "Clarice");
    core.version = build;
    /* Never certify an existing installation from its build number. Even
       a resumed transaction must identify this exact sealed Core. */
    if (verified && build == offline_core_build && verified->build == build &&
        !strcmp(verified->target, target) && verified->data_size == offline_core_data_size &&
        verified->data_crc == offline_core_data_crc &&
        verified->resource_size == offline_core_resource_size &&
        verified->resource_crc == offline_core_resource_crc) {
        core.size = REPO_CORE_FORKS;
        core.crc = repo_core_receipt(build, offline_core_data_size, offline_core_data_crc,
                                     offline_core_resource_size, offline_core_resource_crc);
    }
    char row[256], text[768];
    int e = repo_line(&core, row, sizeof row);
    if (e)
        return e;
    int n = repo_marker_header(text, sizeof text, 1, RELEASE_MANIFEST_SIZE, offline_manifest_crc);
    if (n < 0)
        return n;
    snprintf(text + n, sizeof text - n, "%s%s\n", row, target);
    return offline_marker(text);
}
/* The same durable Core plan used by the independent helper makes rerunning
 * the offline installer finish an interrupted handoff, not start a new one. */
static int offline_resume(const char *target, int *finished) {
    *finished = 0;
    char path[256];
    if (strlen(root_path) + strlen(UPDATE_PLAN_NAME) + 13 > sizeof path)
        return bdNamErr;
    strcpy(path, root_path);
    strcat(path, "etc:clarice:");
    strcat(path, UPDATE_PLAN_NAME);
    UpdatePlan pending;
    int e = recovery_plan_read(path, &pending);
    if (e == fnfErr) {
        strcpy(path, root_path);
        strcat(path, "etc:clarice:update.incomplete");
        short ref;
        e = update_open(path, 0, 0, &ref);
        if (e == fnfErr)
            return 0;
        if (e)
            return e;
        char text[768];
        long bytes;
        e = GetEOF(ref, &bytes);
        if (!e && (bytes < 0 || bytes >= (long)sizeof text))
            e = paramErr;
        if (!e)
            e = recovery_read(ref, text, bytes);
        int x = FSClose(ref);
        if (!e)
            e = x;
        if (e)
            return e;
        text[bytes] = 0;
        const char *body;
        uint32_t size, crc;
        int bound;
        int kind = repo_marker_parse(text, &size, &crc, &body, &bound);
        if (kind < 0)
            return kind;
        if (bound && (size != RELEASE_MANIFEST_SIZE || crc != offline_manifest_crc)) {
            errsay("Resume with the original kit or repository; this source differs.\n");
            return paramErr;
        }
        if (kind != 2)
            return 0;
        char *row = (char *)body, *end = strchr(row, '\n');
        if (!end)
            return paramErr;
        *end++ = 0;
        RepoRecord core;
        e = repo_record(row, &core, 1);
        if (e || !core.core)
            return paramErr;
        char *nl = strchr(end, '\n');
        if (!nl || nl[1])
            return paramErr;
        *nl = 0;
        if (strcmp(end, target))
            return paramErr;
        uint32_t build;
        unsigned system;
        e = update_stamp(target, &build, &system);
        if (e == fnfErr)
            return 0;
        if (e)
            return e;
        if (build == core.version)
            *finished = 1;
        return 0;
    }
    if (e)
        return e;
    if (pending.kind || strcmp(pending.target, target))
        return paramErr;
    offline_plan = pending;
    char recovery[256];
    strcpy(recovery, root_path);
    strcat(recovery, "etc:clarice:");
    strcat(recovery, RECOVERY_CURRENT);
    RecoverySnapshot snapshot;
    e = recovery_inventory(recovery, &snapshot, 0);
    if (e)
        return e;
    e = strcmp(snapshot.header.root, root_path) ? paramErr : recovery_verify(recovery, &snapshot);
    recovery_dispose(&snapshot);
    if (e)
        return e;
    CInfoPBRec current, previous;
    int a = info(target, &current), b = info(pending.backup, &previous);
    int saved = !b && (uint32_t)previous.hFileInfo.ioDirID == pending.original_id &&
                previous.hFileInfo.ioFlMdDat == pending.original_modified;
    if (!a && !update_verify_candidate(target, &pending)) {
        e = offline_ready(target, pending.build, &pending);
        if (!e)
            *finished = 1;
        return e;
    }
    if (a == fnfErr && saved) {
        e = offline_closed(0, 2);
        if (!e)
            e = offline_move(0, 2, 0);
        if (!e)
            e = offline_flush(0);
        if (e)
            return e;
    }
    e = info(target, &current);
    if (e)
        return e;
    if ((uint32_t)current.hFileInfo.ioDirID != pending.original_id ||
        current.hFileInfo.ioFlMdDat != pending.original_modified)
        return paramErr;
    e = offline_ready(target, pending.build, &pending);
    if (e)
        return e;
    UpdateOps ops = {0, offline_probe, offline_check, offline_closed, offline_move, offline_flush};
    UpdateResult result = update_commit(&ops);
    if (!result.error)
        *finished = 1;
    return result.error;
}
static int offline_install_directory(char target[256], int repair, const char *core,
                                     const char *data, int full_backup,
                                     const InstallerPayload *payload) {
    const char *payload_folder = payload->folder;
    unsigned steps = sizeof standard_commands / sizeof *standard_commands - 1 + 4;
    app_install_progress("Checking installation and recovery", 1, steps);
    char own[256], source[PATH_CAP], kit[PATH_CAP];
    CInfoPBRec original, cat;
    int e = update_application_path(own);
    if (e)
        return e;
    char *leaf = strrchr(own, ':');
    if (!leaf)
        return bdNamErr;
    *++leaf = 0;
    if (payload_folder && *payload_folder) {
        if (strlen(payload_folder) + 2 > sizeof own)
            return bdNamErr;
        strcpy(own, payload_folder);
        strcat(own, ":");
    }
    if (strlen(own) + 10 >= sizeof source)
        return bdNamErr;
    strcpy(source, own);
    strcat(source, "Clarice");
    strcpy(kit, own);
    strcat(kit, "Utilities");
    unsigned char manifest[RELEASE_MANIFEST_SIZE];
    char media[256];
    strcpy(media, own);
    media[strlen(media) - 1] = 0;
    e = offline_manifest(media, manifest);
    if (e)
        return e;
    uint32_t build = 0, installed = 0;
    unsigned system = 0, oldsystem = 0;
    int source_busy = 1;
    e = update_open_guard(source, &source_busy);
    if (e || source_busy)
        return e ? e : fBsyErr;
    e = update_stamp(source, &build, &system);
    if (e)
        return e;
    if (build != offline_core_build || build != update_be32(manifest + 8))
        return paramErr;
    SysEnvRec env;
    e = SysEnvirons(1, &env);
    if (e)
        return e;
    if (system > (unsigned short)env.systemVersion)
        return paramErr;
    e = info(source, &cat);
    if (e)
        return e;
    if (cat.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        cat.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC')
        return paramErr;
    /* Check the packaged source before location, namespace, recovery or
       utility writes. The same expected checksums verify the staged copy. */
    app_install_progress("Checking sealed Core forks", 1, steps);
    uint32_t hash;
    e = update_hash_fork(source, 0, &hash, offline_core_data_size);
    if (!e && hash != offline_core_data_crc)
        e = paramErr;
    if (!e)
        e = update_hash_fork(source, 1, &hash, offline_core_resource_size);
    if (!e && hash != offline_core_resource_crc)
        e = paramErr;
    if (e) {
        if (e != userCanceledErr)
            errsay("Core does not match the sealed installer kit. No managed files changed.\n");
        return e;
    }
    app_install_progress("Checking archive helpers", 1, steps);
    e = offline_workers(media, NULL, 0);
    if (e)
        return e;
    if (full_backup) {
        app_install_progress("Saving full Clarice backup", 1, steps);
        e = offline_full_backup(core, data);
        if (e) {
            errsay("Full backup failed. Existing installation kept. Check space and retry.\n");
            return e;
        }
    }
    e = shell_install_init(core, data);
    if (e)
        return e;
    memset(&offline_plan, 0, sizeof offline_plan);
    e = locations_core(root_path, offline_plan.target);
    if (e)
        return e;
    strcpy(target, offline_plan.target);

    strcpy(offline_plan.stage, target);
    strcpy(strrchr(offline_plan.stage, ':') + 1, "Clarice Installing");
    strcpy(offline_plan.backup, target);
    strcpy(strrchr(offline_plan.backup, ':') + 1, "Clarice Previous");
    char origin[256];
    strcpy(origin, target);
    int migrating = 0;
    CInfoPBRec destination;
    e = info(target, &destination);
    if (e == fnfErr) {
        size_t n = strlen(root_path);
        if (n < 13 || strcmp(root_path + n - 13, "Clarice Data:"))
            return paramErr;
        memcpy(origin, root_path, n - 13);
        strcpy(origin + n - 13, "Clarice");
        e = info(origin, &destination);
        if (!e)
            migrating = 1;
        else if (e == fnfErr) {
            e = 0;
            strcpy(origin, target);
        }
        if (e)
            return e;
    } else if (e)
        return e;
    int present = migrating ? 1 : offline_probe(0, 0), copy = 1;
    if (present < 0)
        return present;
    if (present) {
        e = info(origin, &original);
        if (e)
            return e;
        if (original.hFileInfo.ioFlAttrib & 17 ||
            original.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
            original.hFileInfo.ioFlFndrInfo.fdCreator != 'CLRC')
            return paramErr;
        {
            int busy = 1;
            e = update_open_guard(origin, &busy);
            if (e || busy)
                return e ? e : fBsyErr;
        }
        e = update_stamp(origin, &installed, &oldsystem);
        if (e)
            return e;
        copy = build > installed;
    }
    if (present && build < installed) {
        errsay("This kit is older than the installed Core. No managed files changed.\n");
        return paramErr;
    }
    if (repair && (!present || build != installed || migrating)) {
        errsay(
            "Repair requires the kit matching the installed Core. Repair that version before upgrading.\n");
        return paramErr;
    }
    e = offline_pending();
    if (e) {
        errsay("Use the original kit to resume this installation.\n");
        return e;
    }
    unsigned missing = 0;
    e = offline_workers(media, &missing, 0);
    if (e)
        return e;
    OfflineTool tools[RELEASE_COUNT];
    memset(tools, 0, sizeof tools);
    uint32_t catalog_core;
    e = offline_catalog_read(tools, &catalog_core);
    if (e)
        return e;
    int changes;
    app_install_progress("Checking standard tools", 1, steps);
    if (*payload_folder) {
        for (unsigned i = 0; i < RELEASE_COUNT; i++) {
            if (payload->tools[i].size != update_be32(manifest + 56 + 32 * i + 24))
                return paramErr;
            tools[i].input = payload->input;
            tools[i].offset = payload->tools[i].offset;
        }
    }
    e = offline_tools_plan(kit, manifest, tools, repair, &changes);
    if (e)
        return e;
    {
        int finished = 0;
        e = offline_resume(target, &finished);
        if (e)
            return e;
        if (finished) {
            if (changes || missing)
                return paramErr;
            return 0;
        }
    }
    if (present && catalog_core && catalog_core != installed) {
        errsay("Installed Core does not match its catalog. Use existing recovery first.\n");
        return paramErr;
    }
    if (present && !copy && !migrating && !changes && !missing) {
        /* Adopt exact legacy files into the catalog; do not rotate recovery. */
        e = offline_tools_install(kit, manifest, tools, repair);
        return e ? e : offline_ready(target, installed, NULL);
    }
    if (present) {
        char media[256];
        strcpy(media, own);
        size_t n = strlen(media);
        if (n && media[n - 1] == ':')
            media[n - 1] = 0;
        if (!repair) {
            app_install_progress("Saving rollback files", 1, steps);
            e = offline_recovery(origin, media, installed, missing);
            if (e)
                return e;
        }
        if (migrating) {
            RecoveryFile previous;
            e = recovery_copy(origin, target, "@core", &previous);
            if (e)
                return e;
            e = info(target, &original);
            if (e)
                return e;
        }
        offline_plan.original_id = original.hFileInfo.ioDirID;
        offline_plan.original_modified = original.hFileInfo.ioFlMdDat;
        char *name = strrchr(offline_plan.stage, ':') + 1;
        snprintf(name, sizeof offline_plan.stage - (name - offline_plan.stage),
                 ".cu-%08lx-%08lx.new", (unsigned long)offline_plan.original_id,
                 (unsigned long)build);
        strcpy(offline_plan.backup, offline_plan.stage);
        strcpy(offline_plan.backup + strlen(offline_plan.backup) - 3, "old");
    }
    if (copy && (e = command_absent(offline_plan.backup))) {
        errsay("Installer: staged files retained; use Recover Clarice or inspect before retry.\n");
        return e;
    }
    {
        char marker[128];
        int n = repo_marker_header(marker, sizeof marker, 0, RELEASE_MANIFEST_SIZE,
                                   offline_manifest_crc);
        if (n < 0)
            return n;
        e = offline_marker(marker);
        if (e)
            return e;
    }
    if (missing) {
        app_install_progress("Installing archive helpers", 1, steps);
        e = offline_workers(media, &missing, 1);
        if (e)
            return e;
    }
    e = offline_tools_install(kit, manifest, tools, repair);
    if (e)
        return e;
    if (!copy) {
        say("Installed core is the same build or newer; kept unchanged.\n");
        return offline_ready(target, installed, NULL);
    }
    app_install_progress("Copying and checking Clarice Core", steps - 2, steps);
    say("Copying and checking Clarice Core (both forks)...\n");
    offline_plan.build = build;
    offline_plan.data_size = offline_core_data_size;
    offline_plan.resource_size = offline_core_resource_size;
    offline_plan.data_crc = offline_core_data_crc;
    offline_plan.resource_crc = offline_core_resource_crc;
    RecoveryFile image;
    e = recovery_stat(source, "@core", &image);
    if (e)
        return e;
    image.data_crc = offline_plan.data_crc;
    image.resource_crc = offline_plan.resource_crc;
    /* An interrupted copy belongs to recovery. Only remove a failed
     * copy when this invocation created the staging file. */
    e = info(offline_plan.stage, &cat);
    int fresh_stage = e == fnfErr;
    if (fresh_stage)
        e = recovery_create_stage(offline_plan.stage);
    if (e)
        return e;
    e = recovery_resume_copy(source, offline_plan.stage, &image);
    if (e) {
        if (fresh_stage) {
            int cleanup = recovery_delete(offline_plan.stage);
            if (cleanup)
                return cleanup;
        }
        return e;
    }
    e = info(offline_plan.stage, &cat);
    if (e)
        return e;
    if (present) {
        cat.hFileInfo.ioFlFndrInfo = original.hFileInfo.ioFlFndrInfo;
        cat.hFileInfo.ioFlXFndrInfo = original.hFileInfo.ioFlXFndrInfo;
        update_core_bundle(&cat);
        cat.hFileInfo.ioFlCrDat = original.hFileInfo.ioFlCrDat;
        e = cli_native_set(offline_plan.stage, &cat);
        if (e)
            return e;
    }
    offline_plan.created = cat.hFileInfo.ioFlCrDat;
    offline_plan.modified = cat.hFileInfo.ioFlMdDat;
    memcpy(offline_plan.metadata, &cat.hFileInfo.ioFlFndrInfo, 16);
    memcpy(offline_plan.extra, &cat.hFileInfo.ioFlXFndrInfo, 16);
    if (present) {
        char planpath[256];
        if (strlen(root_path) + strlen(UPDATE_PLAN_NAME) + 13 > 256)
            return bdNamErr;
        strcpy(planpath, root_path);
        strcat(planpath, "etc:clarice:");
        strcat(planpath, UPDATE_PLAN_NAME);
        e = recovery_plan_write(planpath, &offline_plan);
        if (e)
            return e;
    }
    e = offline_ready(target, build, &offline_plan);
    if (e)
        return e;
    app_install_progress("Activating verified installation", steps - 1, steps);
    UpdateOps ops = {0, offline_probe, offline_check, offline_closed, offline_move, offline_flush};
    UpdateResult result = update_commit(&ops);
    if (result.error) {
        /* The durable plan may already refer to this stage. A cancelled check is
     retryable; never delete the candidate while leaving its plan behind. */
        errsay("Installer: Core staging and recovery files retained for retry.\n");
        return result.error;
    }
    say("Installation complete. Launching installed Clarice...\n");
    return 0;
}

/* This is a read-only lower bound. Actual allocation depends on the old
   files, full backup, HFS allocation blocks and any saved recovery set. */
static int installer_free_kib(const char *path, short *volume, unsigned long *available) {
    int e = update_volume(path, volume);
    if (e)
        return e;
    HParamBlockRec pb = {0};
    pb.volumeParam.ioVRefNum = *volume;
    e = PBHGetVInfoSync(&pb);
    if (e)
        return e;
    if (pb.volumeParam.ioVAtrb & 0x8080)
        return wPrErr;
    if (pb.volumeParam.ioVFSID || pb.volumeParam.ioVSigWord != 0x4244)
        return paramErr;
    *available = (unsigned long)(unsigned short)pb.volumeParam.ioVFrBlk *
                 (pb.volumeParam.ioVAlBlkSiz / 512) / 2;
    return 0;
}

int shell_install_details(const char *core, const char *data, InstallDetails *details) {
    char source[256];
    memset(details, 0, sizeof *details);
    details->tools = RELEASE_COUNT;
    int e = offline_backup_source(core, data, source, &details->installed);
    if (!e) {
        details->previous = 1;
        details->repair = details->installed == offline_core_build && !strcmp(source, core);
    } else if (e != fnfErr)
        return e;
    short dest, scratch;
    e = installer_free_kib(core, &dest, &details->available_kib);
    if (e)
        return e;

    char own[256];
    e = update_application_path(own);
    if (e)
        return e;
    short ref;
    e = cli_native_open(own, 0, 0, &ref);
    if (e)
        return e;
    long bytes = 0;
    e = GetEOF(ref, &bytes);
    int closed = cli_native_close(ref);
    if (e || closed)
        return e ? e : closed;
    if (bytes < 0 || bytes > 16777216L)
        return paramErr;
    if (bytes) {
        e = installer_payload_parent(own, core);
        if (e)
            return e;
        unsigned long available;
        e = installer_free_kib(own, &scratch, &available);
        if (e)
            return e;
        unsigned long temporary = ((unsigned long)bytes + 1023) / 1024;
        if (scratch == dest)
            details->minimum_kib = temporary;
        else if (temporary > available) {
            details->scratch_full = 1;
            return dskFulErr;
        }
    }
    if (!details->previous)
        details->minimum_kib +=
            (offline_core_data_size + offline_core_resource_size + offline_core_tools_size + 1023) /
            1024;
    else if (details->installed < offline_core_build)
        details->minimum_kib += (offline_core_data_size + offline_core_resource_size + 1023) / 1024;
    details->minimum_kib += (offline_core_workers_size + 1023) / 1024;
    return details->minimum_kib > details->available_kib ? dskFulErr : 0;
}

int shell_install_offline(char target[256], int repair, const char *core, const char *data,
                          int full_backup) {
    InstallerPayload payload;
    int e = installer_payload_open(&payload, core);
    if (!e)
        e = offline_install_directory(target, repair, core, data, full_backup, &payload);
    int cleanup = installer_payload_close(&payload);
    if (cleanup) {
        errsay("Installer scratch files retained; remove after recovery: native:");
        errsay(payload.folder);
        errsay("\n");
    }
    return e ? e : cleanup;
}
