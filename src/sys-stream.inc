/* Each open owns one small, immutable line. Duplicated shell descriptors
 * share the same offset. No volume pointer survives a File Manager call. */
typedef struct SysLine {
    struct SysLine *next;
    short code;
    unsigned short used, offset;
    char text[128];
} SysLine;
static SysLine *sys_lines;

static int sys_volume_value(const SysNode *node, char *out) {
    char raw[32];
    short ref;
    char volume_key_text[100];
    int e = mount_key(node->volume, strlen(node->volume), volume_key_text);
    if (!e)
        e = decode_name(volume_key_text, strlen(volume_key_text), raw);
    if (!e)
        e = volume_lookup(raw, &ref);
    if (e)
        return e;
    unsigned char label[256];
    HParamBlockRec pb;
    /* Negative volume indices expect an input name on old File Managers.
     * Enumerate exactly as mount does and recheck both ref and label. */
    for (int i = 1;; i++) {
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioNamePtr = label;
        pb.volumeParam.ioVolIndex = i;
        e = PBHGetVInfoSync(&pb);
        if (e)
            return e;
        if (pb.volumeParam.ioVRefNum == ref)
            break;
    }
    if (label[0] != strlen(raw) || memcmp(label + 1, raw, label[0]))
        return nsvErr;
    const char *key = node->name;
    unsigned long block = pb.volumeParam.ioVAlBlkSiz;
    if (!strcmp(key, "name"))
        strcpy(out, node->volume);
    else if (!strcmp(key, "mount"))
        snprintf(out, 128, "/mnt/%s", node->volume);
    else if (!strcmp(key, "filesystem")) {
        if (pb.volumeParam.ioVSigWord == 0x4244)
            strcpy(out, "hfs");
        else if (pb.volumeParam.ioVSigWord == 0xd2d7)
            strcpy(out, "mfs");
    } else if (!strcmp(key, "drive") || !strcmp(key, "removable")) {
        int drive = pb.volumeParam.ioVDrvInfo;
        DrvQEl *d = drive > 0 && !pb.volumeParam.ioVFSID ? find_drive(drive) : NULL;
        if (d && !d->dQFSID && d->dQRefNum == pb.volumeParam.ioVDRefNum && d->dQRefNum < 0) {
            unsigned state = ((const unsigned char *)d)[-3];
            if (state && state < 0xfc) {
                if (!strcmp(key, "drive"))
                    snprintf(out, 128, "/dev/drive.%d", drive);
                else if (state == 8 || state == 0x48)
                    strcpy(out, "no");
                else if (state == 1 || state == 2 || d->dQRefNum == -5)
                    strcpy(out, "yes");
            }
        }
    } else if (block) {
        unsigned long count = !strcmp(key, "allocation") ? 1
                              : !strcmp(key, "free")     ? (unsigned short)pb.volumeParam.ioVFrBlk
                                                     : (unsigned short)pb.volumeParam.ioVNmAlBlks;
        if (count <= 0xffffffffUL / block)
            snprintf(out, 128, "%lu bytes", block * count);
    }
    return 0;
}

static int sys_value(const SysNode *node, char *out) {
    const char *key = node->name;
    strcpy(out, "unavailable");
    if (node->parent == SYS_VOLUME)
        return sys_volume_value(node, out);
    if (node->parent == SYS_APP) {
        if (!strcmp(key, "build"))
            snprintf(out, 128, "%lu", (unsigned long)CLARICE_UPDATE_BUILD);
        else if (!strcmp(key, "version"))
            strcpy(out, CLARICE_IS_RELEASE ? CLARICE_PUBLIC_VERSION : "development");
        else if (!strcmp(key, "partition")) {
            /* Heap extent is not partition size. SIZE records a request only. */
            short prior = CurResFile();
            UseResFile(self_update_resources);
            Handle size = ResError() ? NULL : Get1Resource('SIZE', -1);
            UseResFile(prior);
            if (size && GetHandleSize(size) >= 10) {
                uint32_t bytes;
                memcpy(&bytes, *size + 2, 4);
                snprintf(out, 128, "%lu bytes requested, actual unavailable", (unsigned long)bytes);
            }
        } else {
            ClariceMemory m;
            if (!cli_memory(&m, sizeof m)) {
                unsigned long value = !strcmp(key, "heap")        ? m.heap_extent
                                      : !strcmp(key, "heap-free") ? m.free_bytes
                                                                  : m.largest;
                snprintf(out, 128, "%lu bytes", value);
            }
        }
        return 0;
    }
    ClariceHardware hw;
    if (cli_hardware(&hw, sizeof hw))
        return 0;
    if (!strcmp(key, "finder"))
        strcpy(out, application_switching());
    else if (!strcmp(key, "model") && hw.model_name[0])
        strcpy(out, hw.model_name);
    else if (!strcmp(key, "machine-id") && hw.model_namespace)
        snprintf(out, 128, "%ld (%s)", (long)hw.model,
                 hw.model_namespace == 2 ? "Gestalt" : "SysEnvirons");
    else if (!strcmp(key, "cpu") && hw.cpu > 0 && hw.cpu <= 5)
        snprintf(out, 128, "680%d0", hw.cpu - 1);
    else if (!strcmp(key, "fpu")) {
        static const char *const fpus[] = {"none", "68881", "68882", "68040"};
        if (hw.fpu >= 0 && hw.fpu < 4)
            strcpy(out, fpus[hw.fpu]);
        else if (hw.fpu == -2)
            strcpy(out, "present, type unknown");
    } else if (!strcmp(key, "system") && hw.system)
        snprintf(out, 128, "%x.%x.%x", hw.system >> 8, (hw.system >> 4) & 15, hw.system & 15);
    else if (!strcmp(key, "ram") && hw.ram)
        snprintf(out, 128, "%lu bytes", (unsigned long)hw.ram);
    else if (!strcmp(key, "width") && hw.width)
        snprintf(out, 128, "%u pixels", hw.width);
    else if (!strcmp(key, "height") && hw.height)
        snprintf(out, 128, "%u pixels", hw.height);
    else if (!strcmp(key, "depth") && hw.depth)
        snprintf(out, 128, "%u bit%s", hw.depth, hw.depth == 1 ? "" : "s");
    return 0;
}

static SysLine **sys_slot(int code) {
    SysLine **slot = &sys_lines;
    while (*slot && (*slot)->code != code)
        slot = &(*slot)->next;
    return slot;
}
static int sys_input(const char *path, short *ref) {
    SysNode node;
    int kind = sys_lookup(path, &node);
    if (kind <= 0)
        return kind;
    if (kind != SYS_VALUE)
        return permErr;
    int code = SYS_FIRST;
    while (code <= VSTREAM_LAST && *sys_slot(code))
        code++;
    if (code > VSTREAM_LAST)
        return tmfoErr;
    SysLine *line = malloc(sizeof *line);
    if (!line)
        return memFullErr;
    int e = sys_value(&node, line->text);
    if (e) {
        free(line);
        return e;
    }
    line->offset = 0;
    line->used = strlen(line->text);
    line->text[line->used++] = '\n';
    line->code = code;
    line->next = sys_lines;
    sys_lines = line;
    *ref = -code;
    return 1;
}
static long sys_read(int code, void *out, unsigned long n) {
    SysLine *line = *sys_slot(code);
    if (!line) {
        errno = EBADF;
        return -1;
    }
    unsigned long left = line->used - line->offset;
    if (n > left)
        n = left;
    if (n)
        memcpy(out, line->text + line->offset, n);
    line->offset += n;
    return n;
}
static int sys_close(int code) {
    SysLine **slot = sys_slot(code), *line = *slot;
    if (!line)
        return paramErr;
    *slot = line->next;
    free(line);
    return 0;
}
