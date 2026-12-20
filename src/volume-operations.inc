/* Shell-owned volume operations need the live and suspended cwd identities.
 * Keep the final native checks and mutation together, without event dispatch. */
static int volume_root_operand(const char *operand, char native[34]) {
    const char *label;
    size_t length;
    if (!strncmp(operand, "native:", 7)) {
        label = operand + 7;
        const char *colon = strchr(label, ':');
        if (!colon || colon[1] || colon == label || colon - label > 31)
            return bdNamErr;
        length = (size_t)(colon - label);
        memcpy(native, label, length);
    } else if (!strncmp(operand, "/mnt/", 5)) {
        label = operand + 5;
        const char *end = mount_end(label);
        char key[100];
        if ((*end && end[1]) || mount_key(label, end - label, key))
            return bdNamErr;
        label = key;
        length = strlen(label);
        if (!length || (length == 1 && label[0] == '.') ||
            (length == 2 && label[0] == '.' && label[1] == '.'))
            return bdNamErr;
        for (size_t i = 0; i < length; i++) {
            if (label[i] == '%') {
                if (i + 2 >= length || !isxdigit((unsigned char)label[i + 1]) ||
                    !isxdigit((unsigned char)label[i + 2]))
                    return bdNamErr;
                i += 2;
            }
        }
        int e = decode_name(label, length, native);
        if (e)
            return e;
        length = strlen(native);
    } else
        return bdNamErr;
    native[length++] = ':';
    native[length] = 0;
    return 0;
}

static int volume_path_in_use(const char *path, short target, const char *message,
                              const char **reason) {
    short volume;
    int e = update_volume(path, &volume);
    if (e)
        return e;
    if (volume != target)
        return 0;
    *reason = message;
    return fBsyErr;
}

static int volume_cwd_in_use(short target, const char **reason) {
    static const char message[] = "volume contains a current or saved shell directory";
    int e = volume_path_in_use(shell_cwd, target, message, reason);
    if (e)
        return e;
    for (struct sh_saved *saved = sh_saved_frames; saved; saved = saved->saved_next) {
        e = volume_path_in_use(saved->cwd, target, message, reason);
        if (e)
            return e;
    }
    if (local_session) {
        e = volume_path_in_use(local_session->shell.cwd, target, message, reason);
        if (e)
            return e;
    }
    if (remote_session)
        return volume_path_in_use(remote_session->shell.cwd, target, message, reason);
    return 0;
}

/* The SDK declares GetDCtlEntry but supplies no 68k glue. Apple's documented
 * unit table uses the one's complement of the driver reference as its index.
 * This lookup borrows one handle; it never changes the table or its owner. */
static DCtlHandle volume_driver_control(short reference) {
    if (reference >= 0)
        return 0;
    unsigned unit = (unsigned short)~reference;
    short count;
    DCtlHandle *table;
#ifdef __m68k__
    /* As in app.c's low-memory read, keep GCC from treating documented fixed
       globals as zero-sized C objects. Addresses still come from the SDK. */
    __asm__ volatile("move.w (%2),%0\n\tmove.l (%3),%1"
                     : "=d"(count), "=a"(table)
                     : "a"(&LMGetUnitNtryCnt()), "a"(&LMGetUTableBase())
                     : "cc", "memory");
#else
    count = LMGetUnitNtryCnt();
    table = LMGetUTableBase();
#endif
    if (!table || count <= 0 || unit >= (unsigned)count)
        return 0;
    return table[unit];
}

/* The standard floppy driver has a known one-medium-per-drive boundary.
 * Drive numbers and driver references are discovered, never hard-coded. */
static int volume_eject_supported(const HParamBlockRec *volume, const char **reason) {
    short drive = volume->volumeParam.ioVDrvInfo;
    short driver_ref = volume->volumeParam.ioVDRefNum;
    *reason = "eject supports only standard Macintosh HFS floppy drives";
    if (driver_ref >= 0)
        return paramErr;
    /* GetDrvQHdr also lacks SDK glue; use its documented native accessor. */
    QHdrPtr queue = &LMGetDrvQHdr();
    if (!queue)
        return paramErr;
    DrvQEl *entry;
#ifdef __m68k__
    __asm__ volatile("move.l (%1),%0" : "=a"(entry) : "a"(&queue->qHead) : "cc", "memory");
#else
    entry = (DrvQEl *)queue->qHead;
#endif
    int found = 0;
    for (; entry; entry = (DrvQEl *)entry->qLink) {
        if (entry->dQDrive != drive)
            continue;
        unsigned char state = ((const unsigned char *)entry)[-3];
        if (++found != 1 || entry->dQRefNum != driver_ref || entry->dQFSID ||
            (state != 1 && state != 2))
            return paramErr;
    }
    if (!found)
        return paramErr;
    DCtlHandle control = volume_driver_control(driver_ref);
    if (!control || !*control || (*control)->dCtlRefNum != driver_ref ||
        !((*control)->dCtlFlags & 0x20))
        return paramErr;
    /* Classic driver headers put the Pascal name at byte 18. ROM drivers use
       a pointer; RAM drivers use a handle (dRAMBased). Do not allocate or yield
       while reading this native-owned header, and retain no pointer to it. */
    const unsigned char *header = (const unsigned char *)(*control)->dCtlDriver;
    if (!header)
        return paramErr;
    if ((*control)->dCtlFlags & 0x40)
        header = *(const unsigned char *const *)header;
    if (!header || header[18] != 5 || memcmp(header + 19, ".Sony", 5))
        return paramErr;
    for (int index = 1;; index++) {
        HParamBlockRec other;
        memset(&other, 0, sizeof other);
        other.volumeParam.ioVolIndex = index;
        int e = PBHGetVInfoSync(&other);
        if (e == nsvErr)
            break;
        if (e)
            return e;
        if (other.volumeParam.ioVRefNum != volume->volumeParam.ioVRefNum &&
            other.volumeParam.ioVDrvInfo == drive) {
            *reason = "another mounted volume shares the floppy drive";
            return fBsyErr;
        }
    }
    return 0;
}

static int volume_preflight(const char *native, int eject, short *target, short *drive,
                            short *driver, unsigned long *created, const char **reason) {
    HParamBlockRec volume;
    SysEnvRec system;
    WDPBRec system_directory;
    FCBPBRec core;
    InstallLocations installed;
    *reason = "cannot verify the target volume";
    int e = update_volume(native, target);
    if (e)
        return e;
    memset(&volume, 0, sizeof volume);
    volume.volumeParam.ioVRefNum = *target;
    e = PBHGetVInfoSync(&volume);
    if (e)
        return e;
    if (volume.volumeParam.ioVRefNum != *target)
        return nsvErr;
    if (volume.volumeParam.ioVFSID || volume.volumeParam.ioVSigWord != 0x4244 ||
        volume.volumeParam.ioVDrvInfo <= 0) {
        *reason = "only online native HFS volumes are supported";
        return paramErr;
    }
    *drive = volume.volumeParam.ioVDrvInfo;
    *driver = volume.volumeParam.ioVDRefNum;
    *created = volume.volumeParam.ioVCrDate;

    *reason = "cannot verify the running System volume";
    e = SysEnvirons(1, &system);
    if (e)
        return e;
    if (!system.sysVRefNum)
        return nsvErr;
    memset(&system_directory, 0, sizeof system_directory);
    system_directory.ioVRefNum = system.sysVRefNum;
    e = PBGetWDInfoSync(&system_directory);
    if (e)
        return e;
    if (!system_directory.ioWDVRefNum)
        return nsvErr;
    if (system_directory.ioWDVRefNum == *target) {
        *reason = "the running System volume is protected";
        return fBsyErr;
    }

    *reason = "cannot verify the running Clarice Core volume";
    if (self_update_resources <= 0)
        return rfNumErr;
    memset(&core, 0, sizeof core);
    core.ioRefNum = self_update_resources;
    e = PBGetFCBInfoSync(&core);
    if (e)
        return e;
    if (!core.ioFCBVRefNum)
        return nsvErr;
    if (core.ioFCBVRefNum == *target) {
        *reason = "the running Clarice Core volume is protected";
        return fBsyErr;
    }

    *reason = "cannot verify Clarice installation volumes";
    e = locations_load(&installed);
    if (e)
        return e;
    static const char required[] = "Clarice Core and data volumes are protected";
    e = volume_path_in_use(installed.core, *target, required, reason);
    if (!e)
        e = volume_path_in_use(installed.data, *target, required, reason);
    if (!e)
        e = volume_path_in_use(root_path, *target, required, reason);
    if (e)
        return e;
    *reason = "cannot verify current and saved shell directories";
    e = volume_cwd_in_use(*target, reason);
    if (e)
        return e;
    if (eject) {
        e = volume_eject_supported(&volume, reason);
        if (e)
            return e;
    }
    *reason = 0;
    return 0;
}

/* Drive numbers can be reused. A match requires one live queue entry and
 * one mounted volume, with the same driver on both sides. Copy the name
 * before the next File Manager call. No borrowed pointer survives a yield. */
static int volume_for_drive(int number, char root[34], short *ref) {
    DrvQEl *entry = find_drive(number);
    if (!entry || entry->dQFSID || entry->dQRefNum >= 0)
        return nsvErr;
    short driver = entry->dQRefNum;
    *ref = 0;
    for (int index = 1; index <= 32767; index++) {
        unsigned char name[256];
        HParamBlockRec pb = {0};
        pb.volumeParam.ioVolIndex = index;
        pb.volumeParam.ioNamePtr = name;
        int e = PBHGetVInfoSync(&pb);
        if (e)
            return e == nsvErr && *ref ? 0 : e;
        if (pb.volumeParam.ioVDrvInfo != number)
            continue;
        if (*ref || driver != pb.volumeParam.ioVDRefNum || !pb.volumeParam.ioVRefNum || !name[0] ||
            name[0] > 31 || memchr(name + 1, ':', name[0]) || memchr(name + 1, 0, name[0]))
            return paramErr;
        *ref = pb.volumeParam.ioVRefNum;
        memcpy(root, name + 1, name[0]);
        root[name[0]] = ':';
        root[name[0] + 1] = 0;
    }
    return paramErr;
}

typedef struct {
    short ref, drive, driver;
    unsigned long created;
} VolumeIdentity;

static int volume_check(char *root, int number, int eject, VolumeIdentity *id,
                        const char **reason) {
    short ref = 0;
    if (number) {
        *reason = "no unique volume for this drive";
        int e = volume_for_drive(number, root, &ref);
        if (e)
            return e;
    }
    int e = volume_preflight(root, eject, &id->ref, &id->drive, &id->driver, &id->created, reason);
    if (!e && number && (id->ref != ref || id->drive != number)) {
        *reason = "drive mapping changed";
        return nsvErr;
    }
    return e;
}

/* The original reference must disappear, including any offline entry.
 * A newly mounted replacement must never be ejected. */
static int volume_detached(const VolumeIdentity *id, const char **reason) {
    for (int index = 1; index <= 32767; ++index) {
        HParamBlockRec pb = {0};
        pb.volumeParam.ioVolIndex = index;
        int e = PBHGetVInfoSync(&pb);
        if (e == nsvErr)
            return 0;
        if (e)
            return e;
        if (pb.volumeParam.ioVRefNum == id->ref) {
            *reason = pb.volumeParam.ioVDrvInfo ? "volume is still mounted"
                                                : "volume is offline but still registered";
            return fBsyErr;
        }
        if (pb.volumeParam.ioVDrvInfo == id->drive) {
            *reason = "drive still has a mounted volume";
            return fBsyErr;
        }
    }
    return paramErr;
}

/* Keep the parameter blocks off the normal command dispatch stack. */
static __attribute__((noinline)) int volume_command(int argc, char **argv) {
    const char *name = argv[0], *reason = NULL;
    int eject = !strcmp(name, "eject");
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return builtin_help(name);
    int first = argc > 1 && !strcmp(argv[1], "--") ? 2 : 1;
    int number = !eject && argc == first + 1 && !strncmp(argv[first], "/dev/", 5)
                     ? drive_number(argv[first] + 5)
                     : 0;
    char root[34];
    if (argc != first + 1 || (!number && volume_root_operand(argv[first], root))) {
        errsay(eject ? "usage: eject [--] /mnt/VOLUME or native:VOLUME:\n"
                     : "usage: umount [--] /mnt/VOLUME, /dev/drive.N or native:VOLUME:\n");
        return 2;
    }
    VolumeIdentity original, current;
    int e = volume_check(root, number, eject, &original, &reason);
    if (e)
        goto failed;
    if (eject) {
        char encoded[100];
        size_t length = strlen(root);
        root[length - 1] = 0;
        e = volume_label(root, encoded);
        root[length - 1] = ':';
        if (e)
            goto failed;
        say("Ejecting floppy /mnt/");
        say(encoded);
        say("\n");
        if (output_error)
            return 1;
    }
    if (app_yield())
        return 130;

    /* No events after the final check. PBUnmountVol flushes the volume and
     * refuses open user files. Never close someone else's file to proceed. */
    e = volume_check(root, number, eject, &current, &reason);
    if (e)
        goto failed;
    if (original.ref != current.ref || original.drive != current.drive ||
        original.driver != current.driver || original.created != current.created) {
        reason = "volume changed before unmount";
        e = nsvErr;
        goto failed;
    }
    ParamBlockRec operation = {0};
    operation.volumeParam.ioVRefNum = current.ref;
    e = PBUnmountVol(&operation);
    if (e)
        goto failed;
    shell_completion_reset();
    reason = "cannot confirm unmount";
    e = volume_detached(&current, &reason);
    if (e)
        goto failed;
    if (eject) {
        DrvQEl *entry = find_drive(current.drive);
        if (!entry || entry->dQRefNum != current.driver || entry->dQFSID) {
            reason = "volume unmounted, but drive changed before eject";
            e = nsvErr;
            goto failed;
        }
        memset(&operation, 0, sizeof operation);
        operation.volumeParam.ioVRefNum = current.drive;
        e = PBEject(&operation);
        if (e) {
            reason = "volume unmounted, but eject failed";
            goto failed;
        }
    }
    return 0;

failed:
    if (reason) {
        errsay(name);
        errsay(": ");
        errsay(reason);
        errsay("\n");
    }
    error(name, e);
    return 1;
}
