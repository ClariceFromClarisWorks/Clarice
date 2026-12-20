static unsigned long cli_ticks(void) {
    return TickCount();
}

static int cli_isatty(int fd) {
    short ref = fd == 0 ? input_ref : fd == 1 ? output_ref : fd == 2 ? error_ref : -2;
    return ref == -1 || ref == -3;
}

static unsigned long port_peak, port_remaining, module_ticks, module_bytes, module_load_ticks;
static void cli_port_stats(unsigned long peak, unsigned long remaining) {
    port_peak = peak;
    port_remaining = remaining;
}
/* Keep error reporting, cancellation and file cleanup viable under pressure.
   No reserved block or permanent arena; the stack has its own launch reserve. */
#include "heap-admission.h"
#ifdef __NEWLIB__
static int module_release_decimal(void);
#endif
static void *cli_alloc(unsigned long n) {
    int room = native_heap_room(n, 32768L, 1);
    if (!room) {
        errno = ENOMEM;
        return NULL;
    }
    void *p = NewPtr(n);
#ifdef __NEWLIB__
    /* The reserve fits, but fixed decimal scratch can split the free heap. */
    if (!p && MemError() == memFullErr && module_release_decimal())
        p = NewPtr(n);
#endif
    if (!p)
        errno = ENOMEM;
    return p;
}

static void cli_free(void *p) {
    if (p)
        DisposePtr((Ptr)p);
}
/* Data-fork I/O for portable command stdio. Standard descriptors stay separate. */
static int port_errno(int e) {
    switch (e) {
        case fnfErr:
        case dirNFErr:
            errno = ENOENT;
            break;
        case permErr:
        case wPrErr:
        case fLckdErr:
            errno = EACCES;
            break;
        case dskFulErr:
            errno = ENOSPC;
            break;
        case tmfoErr:
            errno = EMFILE;
            break;
        case memFullErr:
            errno = ENOMEM;
            break;
        case fBsyErr:
            errno = EBUSY;
            break;
        case userCanceledErr:
            errno = EINTR;
            break;
        default:
            errno = EIO;
            break;
    }
    return -1;
}
/* Opaque file tokens already distinguish virtual streams. Keep append intent
   above the native signed-short reference; no retained per-open allocation. */
#define PORT_APPEND_REF 131072
/* Portable handles already carry flags above the native 16-bit refnum.
   Aliases borrow the mark; closing one must never close the owner's stream. */
enum { ALIAS_READ = 0x10000, ALIAS_WRITE = 0x20000, ALIAS_REF = 0x40000, ALIAS_REMOTE = 0x80000 };
static int alias_access(int ref, int mode) {
    if ((ref & mode) && !!(ref & ALIAS_REMOTE) == !!session_io)
        return 1;
    errno = EBADF;
    return 0;
}

static int cli_file_open(const char *path, const char *mode) {
    short ref;
    char p[PATH_CAP];
    unsigned char name[256];
    int e;
    if (!mode || !mode[0] || !strchr("rwaxc", mode[0])) {
        errno = EINVAL;
        return -1;
    }
    int binary = 0, update = 0;
    for (const char *m = mode + 1; *m; m++) {
        if (*m == 'b' && !binary)
            binary = 1;
        else if (*m == '+' && !update)
            update = 1;
        else {
            errno = EINVAL;
            return -1;
        }
    }
    if (!strncmp(path, "/sys", 4) && mode[0] == 'r' && !update) {
        e = sys_input(path, &ref);
        if (e)
            return e == 1 ? VSTREAM_TAG - ref : port_errno(e);
    }
    int resource = 0;
    StreamTarget target;
    e = stream_target(path, p, mode[0] == 'r' && !update ? &resource : NULL, &target);
    if (e)
        return port_errno(e);
    int slot = device_slot(p);
    if (slot >= 0) {
        if (mode[0] == 'x') {
            errno = EEXIST;
            return -1;
        }
        int writing = mode[0] != 'r';
        if (slot == SLOT_NULL || slot == SLOT_ZERO)
            return VSTREAM_TAG + (slot - SLOT_NULL + 1) * 4 + (update ? 3 : writing ? 2 : 1);
        if (slot >= SLOT_TTY) {
            if ((update && slot != SLOT_TTY) || stream_alias(slot, writing, &ref)) {
                errno = slot == SLOT_TTY ? ENXIO : EBADF;
                return -1;
            }
            int mode_bits = update ? ALIAS_READ | ALIAS_WRITE : writing ? ALIAS_WRITE : ALIAS_READ;
            return ALIAS_REF | (session_io ? ALIAS_REMOTE : 0) | mode_bits | (unsigned short)ref;
        }
        if (update) {
            errno = EINVAL;
            return -1;
        }
        e = serial_stream_open(slot, writing, &ref);
        return e ? port_errno(e) : VSTREAM_TAG - ref;
    }
    if (target.volume && mode[0] == 'r' && !update && !resource) {
        pstr(name, strrchr(p, ':') + 1);
        e = HOpen(target.volume, target.parent, name, fsRdPerm, &ref);
        return e ? port_errno(e) : ref;
    }
    pstr(name, p);
    short permission = strchr(mode, '+') ? fsRdWrPerm : mode[0] == 'r' ? fsRdPerm : fsWrPerm;
    if (resource) {
        e = HOpenRF(0, 0, name, fsRdPerm, &ref);
        return e ? port_errno(e) : ref;
    }
    if (mode[0] == 'x') {
        e = HCreate(0, 0, name, 'CLRC', 'TEXT');
        if (e == dupFNErr) {
            errno = EEXIST;
            return -1;
        }
        if (e)
            return port_errno(e);
        e = HOpen(0, 0, name, permission, &ref);
        if (e) {
            int cleanup = HDelete(0, 0, name);
            if (cleanup)
                error("exclusive-create cleanup failed", cleanup);
            return port_errno(e);
        }
    } else {
        e = HOpen(0, 0, name, permission, &ref);
        if (e == fnfErr && mode[0] != 'r') {
            e = HCreate(0, 0, name, 'CLRC', 'TEXT');
            if (!e)
                e = HOpen(0, 0, name, permission, &ref);
        }
    }
    if (e)
        return port_errno(e);
    if (mode[0] == 'w')
        e = SetEOF(ref, 0);
    else if (mode[0] == 'a')
        e = SetFPos(ref, fsFromLEOF, 0);
    if (e) {
        FSClose(ref);
        return port_errno(e);
    }
    return mode[0] == 'a' ? (int)ref | PORT_APPEND_REF : ref;
}

static long cli_file_read(int ref, void *buf, unsigned long count) {
    if (ref & ALIAS_REF) {
        if (!alias_access(ref, ALIAS_READ))
            return -1;
        long result = stream_read((short)ref, buf, count);
        if (result < 0)
            errno = EIO;
        return result;
    }
    int code = vstream_code(ref);
    if (code >= SYS_FIRST)
        return sys_read(code, buf, count);
    if (code >= SERIAL_STREAM_FIRST)
        return serial_stream_read(code, buf, count);
    if (code)
        return vstream_read(ref, buf, count);
    long n = count;
    int e = FSRead(ref, &n, buf);
    return e && e != eofErr ? port_errno(e) : n;
}

static long cli_file_write(int ref, const void *buf, unsigned long count) {
    if (ref & ALIAS_REF) {
        if (!alias_access(ref, ALIAS_WRITE))
            return -1;
        long result = stream_write((short)ref, buf, count);
        if (result < 0)
            errno = EIO;
        return result;
    }
    int code = vstream_code(ref);
    if (code >= SYS_FIRST) {
        errno = EBADF;
        return -1;
    }
    if (code >= SERIAL_STREAM_FIRST)
        return serial_stream_write(code, buf, count);
    if (code)
        return vstream_write(ref, count);
    long n = count;
    int e;
    if (ref & PORT_APPEND_REF) {
        ParamBlockRec pb;
        memset(&pb, 0, sizeof pb);
        pb.ioParam.ioRefNum = (short)ref;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = count;
        pb.ioParam.ioPosMode = fsFromLEOF;
        e = PBWriteSync(&pb);
        n = pb.ioParam.ioActCount;
    } else
        e = FSWrite(ref, &n, buf);
    if (e)
        return port_errno(e);
    return n;
}

static int cli_file_close(int ref) {
    if (ref & ALIAS_REF)
        return 0;
    int code = vstream_code(ref);
    int e = code >= SYS_FIRST             ? sys_close(code)
            : code >= SERIAL_STREAM_FIRST ? serial_stream_close(code)
            : code                        ? 0
                                          : FSClose(ref);
    return e ? port_errno(e) : 0;
}
/* newlib retains FILE records for reuse. Allocate that bounded pool before any
   command image, so a late FILE allocation cannot split the freed image hole. */
static int cli_empty_read(void *cookie, char *buf, int n) {
    (void)cookie;
    (void)buf;
    (void)n;
    return 0;
}

static int cli_prepare_stdio(void) {
    static int ready;
    FILE *slots[12];
    int count = 0;
    if (ready)
        return 0;
    while (count < 12) {
        slots[count] = funopen(0, cli_empty_read, 0, 0, 0);
        if (!slots[count])
            break;
        count++;
    }
    int ok = count == 12;
    while (count)
        fclose(slots[--count]);
    ready = ok;
    return ok ? 0 : -1;
}

static int cli_environment(int index, char *out, unsigned long capacity) {
    const char *name = 0, *value = 0;
    int at = 0;
    if (index < 0)
        return 0;
    for (int i = 0; i < DEFAULT_COUNT; i++)
        if (sh_env_defaults & (1 << i)) {
            const char *key = default_names[i];
            struct sh_env *e = env_find(sh_env, key);
            if (i >= DEFAULT_TERM && e)
                continue;
            if (at++ == index) {
                name = key;
                value =
                    e && (e->flags & (SH_ENV_SET | SH_ENV_EXPORT)) == (SH_ENV_SET | SH_ENV_EXPORT)
                        ? e->value
                    : i >= DEFAULT_TERM ? env_get(key)
                    : i                 ? unix_cwd
                                        : "/home";
                break;
            }
        }
    if (!name)
        for (struct sh_env *e = sh_env; e; e = e->next)
            if ((e->flags & (SH_ENV_SET | SH_ENV_EXPORT)) == (SH_ENV_SET | SH_ENV_EXPORT)) {
                if ((!strcmp(e->name, "HOME") && (sh_env_defaults & 1)) ||
                    (!strcmp(e->name, "PWD") && (sh_env_defaults & 2)))
                    continue;
                if (at++ == index) {
                    name = e->name;
                    value = e->value;
                    break;
                }
            }
    if (!name)
        return 0;
    if (strlen(name) + strlen(value) + 2 > capacity)
        return -1;
    snprintf(out, capacity, "%s=%s", name, value);
    return 1;
}

static int cli_path_kind(const char *path) {
    char native[PATH_CAP];
    CInfoPBRec pb;
    int e = resolve(path, native);
    if (!e)
        e = info(native, &pb);
    if (e)
        return port_errno(e);
    return !!(pb.hFileInfo.ioFlAttrib & 16);
}

static unsigned long cli_unix_time(void) {
    unsigned long now;
    GetDateTime(&now);
    return now - 2082844800UL;
}

static long cli_file_size(int ref) {
    if ((ref & ALIAS_REF) || vstream_code(ref)) {
        errno = ESPIPE;
        return -1;
    }
    long n;
    int e = GetEOF(ref, &n);
    return e ? port_errno(e) : n;
}

static long cli_stream_size(int fd) {
    short ref = fd == 0 ? input_ref : fd == 1 ? output_ref : error_ref;
    if (ref < 0) {
        errno = EBADF;
        return -1;
    }
    return cli_file_size(ref);
}

static long cli_file_seek(int ref, long offset, int whence) {
    if ((ref & ALIAS_REF) || vstream_code(ref)) {
        errno = ESPIPE;
        return -1;
    }
    long pos;
    short mode = whence == SEEK_SET   ? fsFromStart
                 : whence == SEEK_CUR ? fsFromMark
                 : whence == SEEK_END ? fsFromLEOF
                                      : -1;
    if (mode < 0) {
        errno = EINVAL;
        return -1;
    }
    int e = SetFPos(ref, mode, offset);
    if (!e)
        e = GetFPos(ref, &pos);
    return e ? port_errno(e) : pos;
}

static int cli_temp_create(char *path, unsigned long cap) {
    static unsigned long sequence;
    char native[PATH_CAP];
    unsigned char name[256];
    int e;
    for (int attempt = 0; attempt < 32; attempt++) {
        if (cap < 64) {
            errno = EINVAL;
            return -1;
        }
        snprintf(path, cap, "/tmp/clarice-sort-%lu-%lu", TickCount(), ++sequence);
        e = resolve(path, native);
        if (e)
            return port_errno(e);
        pstr(name, native);
        e = HCreate(0, 0, name, 'CLRC', 'TEXT');
        if (!e)
            return 0;
        if (e != dupFNErr)
            return port_errno(e);
    }
    errno = EEXIST;
    return -1;
}

static int cli_remove(const char *path) {
    char native[PATH_CAP];
    unsigned char name[256];
    size_t n = strlen(path);
    if (!n || n >= sizeof native)
        return port_errno(bdNamErr);
    /* Do not let a separator force the final link to be followed. Native HFS
    operands use colons; a slash in a native leaf is an ordinary character. */
    size_t prefix = !strncmp(path, "native:", 7) ? 7 : 0;
    char separator = prefix ? ':' : '/';
    int trailing = path[n - 1] == separator;
    strcpy(native, path);
    while (n && native[n - 1] == separator)
        native[--n] = 0;
    if (n <= prefix)
        return port_errno(bdNamErr);
    /* resolve_ex copies its input before writing output: reuse the path buffer. */
    int e = resolve_ex(native, native, 0, 0);
    if (!e && serial_directory(native))
        e = permErr;
    if (!e && trailing) {
        CInfoPBRec p;
        e = info(native, &p);
        if (!e && !(p.hFileInfo.ioFlAttrib & 16))
            e = dirNFErr;
    }
    if (!e) {
        pstr(name, native);
        e = HDelete(0, 0, name);
    }
    return e ? port_errno(e) : 0;
}
/* Catalog and fork primitives; policy/utility algorithms live in /bin. */
static unsigned long cli_mac_time(void) {
    unsigned long n;
    GetDateTime(&n);
    return n;
}

static int cli_native_create(const char *path, unsigned long type, unsigned long creator) {
    unsigned char p[256];
    pstr(p, path);
    return HCreate(0, 0, p, creator, type);
}

static int cli_native_delete(const char *path) {
    unsigned char p[256];
    pstr(p, path);
    return HDelete(0, 0, p);
}

static int cli_native_mkdir(const char *path) {
    unsigned char p[256];
    long id;
    pstr(p, path);
    return create_dir(p, &id);
}

static int cli_native_open(const char *path, int resource, int write, short *ref) {
    unsigned char p[256];
    pstr(p, path);
    return resource ? HOpenRF(0, 0, p, write ? fsWrPerm : fsRdPerm, ref)
                    : HOpen(0, 0, p, write ? fsWrPerm : fsRdPerm, ref);
}

static int cli_native_close(short ref) {
    return FSClose(ref);
}

static int cli_native_read(short ref, void *buf, long *n) {
    return FSRead(ref, n, buf);
}

static int cli_native_write(short ref, const void *buf, long *n) {
    return FSWrite(ref, n, buf);
}

static int cli_native_set(const char *path, CInfoPBRec *pb) {
    unsigned char p[256];
    pstr(p, path);
    pb->hFileInfo.ioNamePtr = p;
    pb->hFileInfo.ioVRefNum = 0;
    pb->hFileInfo.ioDirID = 0;
    pb->hFileInfo.ioFDirIndex = 0;
    return PBSetCatInfoSync(pb);
}

static int cli_native_lock(const char *path, int locked) {
    unsigned char p[256];
    pstr(p, path);
    HParamBlockRec pb;
    memset(&pb, 0, sizeof pb);
    pb.fileParam.ioNamePtr = p;
    return locked ? PBHSetFLockSync(&pb) : PBHRstFLockSync(&pb);
}

static int cli_native_nth(const char *path, int index, char *leaf, CInfoPBRec *pb) {
    CInfoPBRec dir;
    int e = info(path, &dir);
    unsigned char p[256];
    if (e)
        return e;
    if (!(dir.hFileInfo.ioFlAttrib & 16))
        return dirNFErr;
    memset(pb, 0, sizeof *pb);
    pb->hFileInfo.ioNamePtr = p;
    e = cli_native_volume(path, &pb->hFileInfo.ioVRefNum);
    if (e)
        return e;
    pb->hFileInfo.ioDirID = dir.dirInfo.ioDrDirID;
    pb->hFileInfo.ioFDirIndex = index;
    e = PBGetCatInfoSync(pb);
    if (!e) {
        memcpy(leaf, p + 1, p[0]);
        leaf[p[0]] = 0;
    }
    return e;
}

static int cli_native_rename(const char *oldpath, const char *newpath) {
    CInfoPBRec pb;
    unsigned char oldname[256], newname[256];
    char parent1[PATH_CAP], parent2[PATH_CAP];
    strcpy(parent1, oldpath);
    strcpy(parent2, newpath);
    char *a = strrchr(parent1, ':'), *b = strrchr(parent2, ':');
    if (!a || !b)
        return bdNamErr;
    *a = 0;
    *b = 0;
    if (!same_name(parent1, parent2))
        return paramErr;
    int e = info(oldpath, &pb);
    if (e)
        return e;
    pstr(oldname, a + 1);
    pstr(newname, b + 1);
    short vol;
    e = cli_native_volume(oldpath, &vol);
    if (!e && (pb.hFileInfo.ioFlAttrib & 16))
        e = shell_relocate_cwd(oldpath, newpath, 0);
    if (!e)
        e = HRename(vol, pb.hFileInfo.ioFlParID, oldname, newname);
    if (!e && (pb.hFileInfo.ioFlAttrib & 16))
        shell_relocate_cwd(oldpath, newpath, 1);
    return e;
}

static int cli_native_move(const char *oldpath, const char *newpath) {
    char parent[PATH_CAP];
    unsigned char src[256], dst[256];
    strcpy(parent, newpath);
    char *leaf = strrchr(parent, ':');
    const char *oldleaf = strrchr(oldpath, ':');
    if (!leaf || !oldleaf || !same_name(leaf + 1, oldleaf + 1))
        return paramErr;
    leaf[1] = 0;
    pstr(src, oldpath);
    pstr(dst, parent);
    CMovePBRec pb;
    memset(&pb, 0, sizeof pb);
    pb.ioNamePtr = src;
    pb.ioNewName = dst;
    CInfoPBRec cat;
    int e = info(oldpath, &cat);
    if (!e && (cat.hFileInfo.ioFlAttrib & 16))
        e = shell_relocate_cwd(oldpath, newpath, 0);
    if (!e)
        e = PBCatMoveSync(&pb);
    if (!e && (cat.hFileInfo.ioFlAttrib & 16))
        shell_relocate_cwd(oldpath, newpath, 1);
    return e;
}

#include "memory-info.h"
int cli_memory(ClariceMemory *out, unsigned long capacity) {
    if (!out || capacity < sizeof *out)
        return -1;
    THz zone = GetZone();
    long total = 0, largest = 0;
    out->heap_extent = (unsigned long)((char *)zone->bkLim - (char *)zone);
    out->free_bytes = FreeMem();
    out->largest = MaxBlock();
    /* Pinned Multiversal emits A062, which preserves the caller's A0 rather
    than returning contig. PurgeSpace needs the A0-result flag (A162).
    This is native trap glue, not an OS patch; no purge is performed. */
#ifdef __m68k__
    register long result_total __asm__("d0");
    register long result_largest __asm__("a0");
    __asm__ volatile(".word 0xA162"
                     : "=d"(result_total), "=a"(result_largest)::"d1", "a1", "cc", "memory");
    total = result_total;
    largest = result_largest;
#else
    PurgeSpace(&total, &largest);
#endif
    out->after_purge = total;
    out->largest_after_purge = largest;
    return 0;
}

/* dd requires data-fork resize. HFS extension is explicitly zero-filled rather
   than exposing newly allocated disk contents. The caller owns partial output
   on failure/cancellation; this is not the editor safe-replacement interface. */
static int cli_file_resize(int ref, long size) {
    if ((ref & ALIAS_REF) || vstream_code(ref) || size < 0) {
        errno = EINVAL;
        return -1;
    }
    long old, pos;
    int e = GetEOF(ref, &old);
    if (!e)
        e = GetFPos(ref, &pos);
    if (e)
        return port_errno(e);
    if (size <= old) {
        e = SetEOF(ref, size);
        return e ? port_errno(e) : 0;
    }
    e = SetFPos(ref, fsFromLEOF, 0);
    if (e)
        return port_errno(e);
    unsigned char zero[512] = {0};
    int cancelled = 0;
    while (old < size) {
        long n = size - old;
        if (n > (long)sizeof zero)
            n = sizeof zero;
        long want = n;
        e = FSWrite(ref, &n, zero);
        old += n;
        if (!e && n != want)
            e = ioErr;
        if (e)
            break;
        if (app_yield()) {
            cancelled = 1;
            break;
        }
    }
    {
        int restore = SetFPos(ref, fsFromStart, pos);
        if (!e)
            e = restore;
    }
    if (cancelled) {
        errno = EINTR;
        return -1;
    }
    return e ? port_errno(e) : 0;
}
