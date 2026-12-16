/* Files, "The Drive Queue" and "Getting Volume Information". A drive
   number identifies one logical device. It isn't a persistent volume ID. */
enum { BLOCKS, MOUNTS };
static int volume_drive(const HParamBlockRec *pb) {
    int id = pb->volumeParam.ioVDrvInfo;
    if (id <= 0 || pb->volumeParam.ioVDRefNum >= 0 || pb->volumeParam.ioVFSID)
        return 0;
    DrvQEl *d = find_drive(id);
    if (!d || d->dQRefNum != pb->volumeParam.ioVDRefNum || d->dQFSID)
        return 0;
    unsigned state = ((const unsigned char *)d)[-3];
    return state && state < 0xfc ? id : 0;
}

static void volume_source(const HParamBlockRec *pb, char *out) {
    int drive = volume_drive(pb);
    if (drive)
        snprintf(out, 32, "/dev/drive.%d", drive);
    else
        strcpy(out, "-");
}

static int mount_name(const HParamBlockRec *pb, char *out) {
    unsigned char *p = pb->volumeParam.ioNamePtr;
    if (!p[0] || p[0] > 31)
        return bdNamErr;
    char raw[32];
    memcpy(raw, p + 1, p[0]);
    raw[p[0]] = 0;
    return encode_name(raw, out, 100);
}

static int get_volume(int index, HParamBlockRec *pb, unsigned char *name) {
    memset(pb, 0, sizeof *pb);
    pb->volumeParam.ioVolIndex = index;
    pb->volumeParam.ioNamePtr = name;
    return PBHGetVInfoSync(pb);
}

/* Duplicate labels must not silently select the first volume. A device
   operand is recognised only when the namespace stopped at that node. */
static int volume_operand(const char *path, HParamBlockRec *out, unsigned char *name) {
    char native[PATH_CAP], up[PATH_CAP];
    CInfoPBRec item;
    int drive = 0, found = 0;
    up[0] = 0;
    int e = cli_resolve_info(path, native, up, &item);
    if (e == permErr && *up) {
        char *leaf = strrchr(native, ':');
        if (leaf && (drive = drive_number(leaf + 1))) {
            *leaf = 0;
            if (list_device_directory(native))
                e = 0;
        }
    }
    if (e)
        return e;
    char *colon = strchr(native, ':');
    if (!colon)
        return bdNamErr;
    *colon = 0;
    for (int i = 1;; i++) {
        HParamBlockRec pb;
        unsigned char label[256];
        e = get_volume(i, &pb, label);
        if (e == nsvErr)
            return found ? 0 : nsvErr;
        if (e)
            return e;
        if (!label[0] || label[0] > 31)
            return bdNamErr;
        label[label[0] + 1] = 0;
        if (drive ? volume_drive(&pb) == drive : same_name((char *)label + 1, native)) {
            if (found)
                return dupFNErr;
            *out = pb;
            memcpy(name, label, label[0] + 1);
            out->volumeParam.ioNamePtr = name;
            found = 1;
        }
    }
}

static int mount_listing(void) {
    for (int i = 1;; i++) {
        HParamBlockRec pb;
        unsigned char name[256];
        int e = get_volume(i, &pb, name);
        if (e == nsvErr)
            return 0;
        char source[32], mount[100], line[184];
        if (e || (e = mount_name(&pb, mount))) {
            error("mount", e);
            return 1;
        }
        volume_source(&pb, source);
        int hfs = pb.volumeParam.ioVSigWord == 0x4244;
        const char *access = pb.volumeParam.ioVAtrb & 0x8080  ? "ro"
                             : hfs && !pb.volumeParam.ioVFSID ? "rw"
                                                              : "?";
        snprintf(line, sizeof line, "%s on /mnt/%s type %s (%s)\n", source, mount,
                 hfs ? "hfs" : "-", access);
        say(line);
        if (app_yield())
            return 130;
        if (output_error)
            return 1;
    }
}

/* Snapshot only scalar drive fields before yielding. One volume sweep,
   no queries per empty drive and no retained queue or catalog pointers. */
typedef struct {
    short drive, ref;
    unsigned char state;
    unsigned long long bytes;
    char mount[100];
} BlockRow;

static int block_listing(void) {
    int count = storage_slots();
    if (!count)
        return 0;
    BlockRow *rows = cli_alloc(count * sizeof *rows);
    if (!rows) {
        errsay("lsblk: insufficient memory\n");
        return 1;
    }
    int used = 0, result = 0;
    for (DrvQEl *d = first_drive(); d && used < count; d = (DrvQEl *)d->qLink) {
        if (d->dQDrive <= 0 || d->dQFSID || !find_drive(d->dQDrive))
            continue;
        BlockRow *r = &rows[used++];
        r->drive = d->dQDrive;
        r->ref = d->dQRefNum;
        r->state = ((const unsigned char *)d)[-3];
        r->bytes = 0;
        r->mount[0] = 0;
    }
    for (int i = 1;; i++) {
        HParamBlockRec pb;
        unsigned char name[256];
        int e = get_volume(i, &pb, name);
        if (e == nsvErr)
            break;
        if (e) {
            error("lsblk", e);
            result = 1;
            goto out;
        }
        int drive = volume_drive(&pb);
        for (int j = 0; j < used; j++) {
            BlockRow *r = &rows[j];
            if (drive != r->drive || pb.volumeParam.ioVDRefNum != r->ref)
                continue;
            /* A removable drive can report a placeholder block count. Use
               the mounted HFS allocation geometry, just as df does. */
            if (pb.volumeParam.ioVAlBlkSiz > 0)
                r->bytes = (unsigned long long)pb.volumeParam.ioVNmAlBlks *
                           (unsigned long)pb.volumeParam.ioVAlBlkSiz;
            if (*r->mount || mount_name(&pb, r->mount)) {
                errsay("lsblk: inconsistent volume identity\n");
                result = 1;
                goto out;
            }
        }
    }
    say("NAME        TYPE      SIZE RM MEDIA MOUNTPOINT\n");
    for (int j = 0; j < used; j++) {
        BlockRow *r = &rows[j];
        unsigned st = r->state;
        int empty = !st || st >= 0xfc;
        int removable = st == 1 || st == 2 || st >= 0xfc || r->ref == -5;
        int fixed = st == 8 || st == 0x48;
        const char *type = r->ref == -5 ? "floppy" : *r->mount ? "volume" : "drive";
        char size[32] = "-", line[192];
        if (r->bytes && !empty)
            format_size(size, r->bytes, 1);
        snprintf(line, sizeof line, "drive.%-5d %-6s %7s  %s %-5s %s%s\n", r->drive, type, size,
                 fixed       ? "0"
                 : removable ? "1"
                             : "-",
                 empty                             ? "no"
                 : fixed || removable || *r->mount ? "yes"
                                                   : "-",
                 *r->mount ? "/mnt/" : "-", r->mount);
        say(line);
        if (app_yield() || output_error) {
            result = output_error ? 1 : 130;
            break;
        }
    }
out:
    cli_free(rows);
    return result;
}

static int storage_command(int argc, int help, int kind) {
    if (help)
        return help_output(
            1, kind == MOUNTS
                   ? "Usage: mount\n"
                     "\n"
                     "List mounted volumes and paths. To use a disk, open its path in /mnt.\n"
                     "This command does not attach disk images, unmount or eject media.\n"
                   : "Usage: lsblk\n"
                     "\n"
                     "List logical drives, including empty drives, and mounted paths.\n"
                     "RM means removable. A dash means unknown. Drive numbers can change.\n");
    if (argc != 1) {
        errsay(kind == MOUNTS ? "usage: mount\n" : "usage: lsblk\n");
        return 2;
    }
    return kind == MOUNTS ? mount_listing() : block_listing();
}
