/* Installer-only uncompressed payload staging. The application remains an
 * ordinary MacBinary-wrapped APPL; its data fork is standard USTAR. Reuse the
 * existing offline installer after decoding the bundled applications.
 * Scratch identities belong to this invocation and never authorize recursive
 * deletion of unrelated files. A reset leaves an identifiable scratch folder. */
#include "update/install-tar.h"
typedef struct {
    long offset, id;
} InstallerMember;
typedef struct {
    long offset;
    uint32_t size;
} InstallerTool;

typedef struct {
    short input;
    InstallerTool tools[RELEASE_COUNT];
    unsigned count;
    long root_id;
    char folder[256];
    InstallerMember *members;
} InstallerPayload;

static int installer_payload_path(InstallerPayload *p, long offset, char path[256], uint32_t *size,
                                  int *directory) {
    unsigned char header[512];
    char name[101];
    int e = SetFPos(p->input, fsFromStart, offset);
    if (!e)
        e = recovery_read(p->input, header, sizeof header);
    if (!e)
        e = install_tar_header(header, name, size, directory);
    if (!e) {
        if (strlen(p->folder) + strlen(name) + 2 > 256)
            return bdNamErr;
        strcpy(path, p->folder);
        strcat(path, ":");
        strcat(path, name);
        size_t n = strlen(path);
        if (n > 4 && !strcmp(path + n - 4, ".bin"))
            path[n - 4] = 0;
    }
    return e;
}

static int installer_payload_copy(short input, short output, uint32_t size) {
    unsigned char buffer[4096];
    while (size) {
        unsigned n = size > sizeof buffer ? sizeof buffer : size;
        int e = app_yield() ? userCanceledErr : recovery_read(input, buffer, n);
        if (!e)
            e = recovery_write(output, buffer, n);
        if (e)
            return e;
        size -= n;
    }
    return 0;
}

static int installer_payload_file(InstallerPayload *p, const char *path, uint32_t size, long offset,
                                  long *id) {
    unsigned char header[128];
    const char *leaf = strrchr(path, ':') + 1;
    int worker = offline_worker_index(leaf);
    int application = worker >= 0 || !strcmp(leaf, "Clarice") || !strcmp(leaf, "Recover Clarice");
    UpdatePackage package;
    int e = 0;
    if (application) {
        e = recovery_read(p->input, header, sizeof header);
        if (!e)
            e = update_package_kind(header, size, &package,
                                    worker >= 0                ? offline_creators[worker]
                                    : !strcmp(leaf, "Clarice") ? "CLRC"
                                                               : "CLUP");
    }
    if (e)
        return e;
    e = command_absent(path);
    if (!e)
        e = cli_native_create(path,
                              application                   ? 'APPL'
                              : strstr(path, ":Utilities:") ? 'CLX1'
                                                            : 'TEXT',
                              worker >= 0 ? offline_worker_creator(worker)
                              : application && !strcmp(leaf, "Recover Clarice") ? 'CLUP'
                                                                                : 'CLRC');
    if (e)
        return e;
    CInfoPBRec cat;
    e = info(path, &cat);
    if (!e)
        *id = cat.hFileInfo.ioDirID;
    for (int fork = 0; !e && fork < (application ? 2 : 1); fork++) {
        short output = -1;
        e = cli_native_open(path, fork, 1, &output);
        if (!e && application)
            e = SetFPos(p->input, fsFromStart,
                        offset + 512 + (fork ? package.resource_offset : 128));
        if (!e)
            e = installer_payload_copy(
                p->input, output,
                application ? (fork ? package.resource_size : package.data_size) : size);
        if (output >= 0) {
            int x = FSClose(output);
            if (!e)
                e = x;
        }
    }
    if (!e && application) {
        e = info(path, &cat);
        if (!e) {
            cat.hFileInfo.ioFlCrDat = package.created;
            cat.hFileInfo.ioFlMdDat = package.modified;
            cat.hFileInfo.ioFlFndrInfo.fdFlags = package.flags & ~0x0100;
            e = cli_native_set(path, &cat);
        }
    }
    return e;
}

/* Delete only catalog identities created by this invocation, in reverse TAR
 * order. Unexpected children prevent directory deletion; never adopt them. */
static int installer_payload_close(InstallerPayload *p) {
    int e = 0;
    CInfoPBRec cat;
    if (p->root_id) {
        app_install_progress("Clearing temporary files", 0, 0);
        for (unsigned i = p->count;; i--) {
            /* Cancellation stops the install, not its cleanup. Let Finder run
               between deletions, then recheck the root before using a path.
               Keep each identity check and its deletion together. */
            (void)app_yield();
            e = info(p->folder, &cat);
            if (!e && cat.dirInfo.ioDrDirID != p->root_id)
                e = paramErr;
            if (e || !i)
                break;
            InstallerMember *m = p->members + i - 1;
            char path[256];
            uint32_t size;
            int directory;
            e = installer_payload_path(p, m->offset, path, &size, &directory);
            if (!e && m->id) {
                e = info(path, &cat);
                if (!e && (directory ? cat.dirInfo.ioDrDirID : cat.hFileInfo.ioDirID) != m->id)
                    e = paramErr;
                if (!e)
                    e = cli_native_delete(path);
            }
            if (e)
                break;
        }
        if (!e)
            e = cli_native_delete(p->folder);
        /* Commit the final directory removals before Launch can transfer out
         * of the installer. Closing file forks alone does not flush HFS catalog
         * changes on the scratch volume. */
        if (!e)
            e = command_flush(p->folder);
    }
    if (p->input >= 0) {
        int x = FSClose(p->input);
        if (!e)
            e = x;
    }
    if (p->members)
        DisposePtr((Ptr)p->members);
    return e;
}

static int installer_payload_volume(const char *path, int *native, int *locked) {
    short volume;
    int e = update_volume(path, &volume);
    if (e)
        return e;
    HParamBlockRec pb = {0};
    pb.volumeParam.ioVRefNum = volume;
    e = PBHGetVInfoSync(&pb);
    if (e)
        return e;
    *native = !pb.volumeParam.ioVFSID && pb.volumeParam.ioVSigWord == 0x4244;
    *locked = pb.volumeParam.ioVAtrb & 0x8080;
    return 0;
}

/* Replace the installer path with a parent for the private scratch folder.
 * A shared filesystem can advertise an HFS signature yet fail to create
 * forked files. Read the installer there, but unpack on the Core disk. */
static int installer_payload_parent(char path[256], const char *core) {
    int native, locked;
    int e = installer_payload_volume(path, &native, &locked);
    if (e)
        return e;
    if (native) {
        char *leaf = strrchr(path, ':');
        if (!leaf || leaf - path + 31 > 255)
            return bdNamErr;
        leaf[1] = 0;
        return 0;
    }
    e = installer_payload_volume(core, &native, &locked);
    if (e)
        return e;
    if (!native || locked) {
        errsay("Installer: Select a writable HFS disk for Core.\n");
        return locked ? wPrErr : paramErr;
    }
    /* update_volume validated an unambiguous volume name and its colon. */
    size_t length = strchr(core, ':') - core + 1;
    memcpy(path, core, length);
    path[length] = 0;
    return 0;
}

static int installer_payload_open(InstallerPayload *p, const char *core) {
    memset(p, 0, sizeof *p);
    p->input = -1;
    char own[256];
    int e = update_application_path(own);
    if (!e)
        e = cli_native_open(own, 0, 0, &p->input);
    long bytes = 0;
    if (!e)
        e = GetEOF(p->input, &bytes);
    /* Retain compatibility with the previous unpacked-folder installer. */
    if (e || !bytes)
        return e;
    if (bytes < 1024 || bytes > 16777216L || bytes % 512)
        return paramErr;
    p->members = (InstallerMember *)NewPtrClear(256 * sizeof *p->members);
    if (!p->members)
        return memFullErr;
    e = installer_payload_parent(own, core);
    if (e)
        return e;
    for (unsigned attempt = 0; attempt < 100; attempt++) {
        char name[32];
        snprintf(name, sizeof name, "Clarice Kit %08lx-%u", TickCount(), attempt);
        strcpy(p->folder, own);
        strcat(p->folder, name);
        e = cli_native_mkdir(p->folder);
        if (e != dupFNErr)
            break;
    }
    CInfoPBRec cat;
    if (!e)
        e = info(p->folder, &cat);
    if (e)
        return e;
    p->root_id = cat.dirInfo.ioDrDirID;
    long offset = 0;
    int utilities = 0;
    unsigned indexed = 0;
    while (!e && offset <= bytes - 512) {
        char path[256];
        uint32_t size;
        int directory;
        e = installer_payload_path(p, offset, path, &size, &directory);
        if (e == 1) {
            /* Require the second end block and zero-only remaining padding. */
            if (offset > bytes - 1024 || !p->count || indexed != RELEASE_COUNT)
                return paramErr;
            unsigned char block[512];
            for (offset += 512; offset < bytes; offset += 512) {
                e = recovery_read(p->input, block, sizeof block);
                if (e)
                    return e;
                for (unsigned i = 0; i < sizeof block; i++)
                    if (block[i])
                        return paramErr;
            }
            return 0;
        }
        if (e)
            return e;
        if (p->count + indexed >= 256 || size > (uint32_t)(bytes - offset - 512))
            return paramErr;
        app_install_progress("Unpacking the installer", 0, 0);
        /* Tools have one data fork. Keep their checked ranges in the open
         * kit instead of creating and deleting a second HFS copy. Only real
         * scratch files belong to the cleanup list. */
        const char *relative = path + strlen(p->folder) + 1;
        if (!strncasecmp(relative, "Utilities:", 10)) {
            if (!utilities || directory || strncmp(relative, "Utilities:", 10))
                return paramErr;
            unsigned i = 0;
            while (i < RELEASE_COUNT && strcmp(relative + 10, release_names[i]))
                i++;
            if (i == RELEASE_COUNT || p->tools[i].offset || size < 36 || size > 368688UL)
                return paramErr;
            p->tools[i].offset = offset + 512;
            p->tools[i].size = size;
            indexed++;
            offset += 512 + ((size + 511) & ~511UL);
            if (app_yield())
                return userCanceledErr;
            continue;
        }
        InstallerMember *member = p->members + p->count++;
        member->offset = offset;
        if (directory) {
            if (!strcmp(relative, "Utilities"))
                utilities = 1;
            e = cli_native_mkdir(path);
            if (!e)
                e = info(path, &cat);
            if (!e)
                member->id = cat.dirInfo.ioDrDirID;
        } else
            e = installer_payload_file(p, path, size, offset, &member->id);
        offset += 512 + ((size + 511) & ~511UL);
    }
    return e ? e : paramErr;
}
