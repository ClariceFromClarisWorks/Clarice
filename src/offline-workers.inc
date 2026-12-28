/* The worker applications are ordinary HFS files, not CLX commands.
 * Authenticate all staged applications before making any installed changes.
 * Never adopt or replace an unknown application on the strength of its name. */
#include "update/recovery-native.h"
#include "awk-compat.h"

/* offline-core-stamp.h supplies the ordered names, creators and fork checks. */
static int offline_worker_index(const char *leaf) {
    for (int i = 0; i < OFFLINE_WORKERS; i++)
        if (!strcmp(leaf, offline_workers_names[i]))
            return i;
    return -1;
}

static uint32_t offline_worker_creator(unsigned i) {
    return update_be32((const unsigned char *)offline_creators[i]);
}

static int offline_worker_check(const char *path, unsigned i, int installed) {
    CInfoPBRec c;
    int e = info(path, &c);
    if (e)
        return e;
    uint32_t size = c.hFileInfo.ioFlRLgLen;
    int prior = installed && !strcmp(offline_workers_names[i], "AwkWorker") && size == AW_2209_SIZE;
    if ((c.hFileInfo.ioFlAttrib & 16) || c.hFileInfo.ioFlFndrInfo.fdType != 'APPL' ||
        c.hFileInfo.ioFlFndrInfo.fdCreator != offline_worker_creator(i) || c.hFileInfo.ioFlLgLen ||
        (!prior && size != offline_worker_resource[i]))
        return paramErr;
    uint32_t crc;
    e = update_hash_fork(path, 1, &crc, size);
    if (e)
        return e;
    if (prior && crc == AW_2209_CRC)
        return 0;
    return size == offline_worker_resource[i] && crc == offline_worker_crc[i] ? 0 : paramErr;
}

static int offline_worker_copy(const char *source, const char *target, unsigned i) {
    char stage[256];
    strcpy(stage, target);
    char *leaf = strrchr(stage, ':') + 1;
    /* Stay within the target name's length even on deep installations. */
    snprintf(leaf, 13, ".aw%08lx%u", TickCount(), i);
    RecoveryFile copy;
    int e = recovery_copy(source, stage, offline_workers_names[i], &copy);
    if (e)
        return e;
    if (copy.data || copy.resource != offline_worker_resource[i] ||
        copy.resource_crc != offline_worker_crc[i] || copy.checksum_policy != 1 ||
        update_be32(copy.finder) != 'APPL' ||
        update_be32(copy.finder + 4) != offline_worker_creator(i))
        e = paramErr;
    if (!e)
        e = command_absent(target);
    if (!e)
        e = cli_native_rename(stage, target);
    if (e) {
        CInfoPBRec cat;
        if (!info(stage, &cat) && (uint32_t)cat.hFileInfo.ioDirID == copy.id)
            recovery_delete(stage);
        return e;
    }
    return update_flush(target);
}

/* With no mask, check the media. Otherwise discover missing targets or
 * install just the marked helpers by non-replacing rename. Fresh installs
 * and repairs also use this path. Only an eligible upgrade records the
 * missing helpers in a rollback snapshot. */
static int offline_workers(const char *media, unsigned *missing, int install) {
    for (unsigned i = 0; i < OFFLINE_WORKERS; i++) {
        const char *name = offline_workers_names[i];
        char source[256], target[256];
        int e = recovery_join(media, name, source);
        if (e)
            return e;
        if (!missing) {
            e = offline_worker_check(source, i, 0);
            if (e && e != userCanceledErr)
                errsay("Required helper missing or damaged in the installer.\n");
        } else {
            if (strlen(root_path) + 12 + strlen(name) >= sizeof target)
                return bdNamErr;
            strcpy(target, root_path);
            strcat(target, "etc:clarice:");
            strcat(target, name);
            if (install) {
                if (*missing & (1U << i))
                    e = offline_worker_copy(source, target, i);
            } else {
                e = offline_worker_check(target, i, 1);
                if (e == fnfErr) {
                    *missing |= 1U << i;
                    e = 0;
                } else if (e && e != userCanceledErr) {
                    errsay("Existing helper differs. Move it aside before installing.\n");
                }
            }
        }
        if (e)
            return e;
    }
    return 0;
}
