/* Included by shell.c after native files, safe saves and optional services.
 * Each ordinary invocation owns its image, metadata and copied argument vector.
 * Embedded images are borrowed; a registered service explicitly takes its image
 * beyond the invocation. The common close path handles every other exit.
 */
/* Multiversal declares KillIO but does not supply its 68K glue. */
static pascal OSErr module_kill_io(short ref) {
    ParamBlockRec pb;
    memset(&pb, 0, sizeof pb);
    pb.ioParam.ioRefNum = ref;
    return PBKillIOSync(&pb);
}
extern unsigned long asm_fnv1a(unsigned long, const unsigned char *, unsigned long);
/* CLX1: bounded, relocatable native commands, independently loaded per run. */
#include "heap-admission.h"
/* Loader-owned headers, locked images and validated relocation sites are even.
   68000 move.l needs word alignment, not four-byte alignment. */
static unsigned long clx_u32(const unsigned char *p) {
#ifdef __m68k__
    unsigned long v;
    /* Allow d16(An) for adjacent fields. This saves two address calculations
       per relocation when the metadata handle increases register pressure. */
    __asm__("move.l %1,%0" : "=d"(v) : "m"(*(const unsigned char (*)[4])p) : "cc", "memory");
    return v;
#else
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) |
           p[3];
#endif
}

static void clx_put32(unsigned char *p, unsigned long v) {
#ifdef __m68k__
    __asm__ volatile("move.l %0,(%1)" ::"d"(v), "a"(p) : "cc", "memory");
#else
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
#endif
}
extern long __mulsi3(long, long);
extern long long __muldi3(long long, long long);
extern unsigned long __udivsi3(unsigned long, unsigned long);
extern unsigned long __umodsi3(unsigned long, unsigned long);
#include <stdarg.h>

/* A funopen writer can call back into a command while vfprintf still
   references a decimal result. String formatting has no stream callback. */
static unsigned char module_formatting;

static int module_vfprintf(FILE *stream, const char *format, va_list args) {
    unsigned char saved = module_formatting;
    module_formatting = 1;
    int result = vfprintf(stream, format, args);
    module_formatting = saved;
    return result;
}

static int module_fprintf(FILE *stream, const char *format, ...) {
    va_list args;
    va_start(args, format);
    int result = module_vfprintf(stream, format, args);
    va_end(args);
    return result;
}

#ifdef __NEWLIB__
#include <sys/reent.h>

#ifdef __m68k__
/* The only fiprintf consumers in this core are newlib assertions.
   Keep assertions enabled and use the existing full stream formatter. */
int __wrap_fiprintf(FILE *, const char *, ...) __attribute__((alias("module_fprintf")));
#endif

/* Only the foreground CLX entry can retry. Native string conversions
   finish synchronously and CLX never receives a raw dtoa result. */
static int module_release_decimal(void) {
    if (!service_loading || service_polling || module_formatting)
        return 0;
    struct _reent *active = _REENT;
    if (!_REENT_MP_FREELIST(active))
        return 0;

    /* Detach only numeric scratch. Newlib owns its lists and must never
       reclaim the live reentrancy record, FILE pool or command streams. */
    struct _reent idle = {0};
    _REENT_MP_RESULT(&idle) = _REENT_MP_RESULT(active);
    _REENT_MP_RESULT_K(&idle) = _REENT_MP_RESULT_K(active);
    _REENT_MP_P5S(&idle) = _REENT_MP_P5S(active);
    _REENT_MP_FREELIST(&idle) = _REENT_MP_FREELIST(active);
    _REENT_MP_RESULT(active) = NULL;
    _REENT_MP_RESULT_K(active) = 0;
    _REENT_MP_P5S(active) = NULL;
    _REENT_MP_FREELIST(active) = NULL;
    _reclaim_reent(&idle);
    return 1;
}
#endif

/* A fixed sorted export table replaces a linear chain of string comparisons.
   No heap allocation or invocation cache; names and ABI bindings are unchanged. */
static int cli_appcheck(const char *);
static int cli_appinstall(const char *, const char *, unsigned long);
static int cli_read_password(char *password, unsigned capacity);
static void *clx_import(const char *name) {
    static const struct {
        const char *name;
        void *address;
    } exports[] = {
#define CLX_IMPORT(name, symbol) {name,(void*)(symbol)},
#include "clx-imports.inc"
#undef CLX_IMPORT
    };
    unsigned low = 0, high = sizeof exports / sizeof exports[0];
    while (low < high) {
        unsigned mid = low + (high - low) / 2;
        int order = strcmp(name, exports[mid].name);
        if (!order)
            return exports[mid].address;
        if (order < 0)
            high = mid;
        else
            low = mid + 1;
    }
    return 0;
}
/* Runtime 1.0: native 68000 CLX calling convention and explicit import table.
   This capability does not claim POSIX semantics or a public libc ABI. */
#define CLX_RUNTIME_MAJOR 1
#define CLX_RUNTIME_MINOR 16
#define CLX_STRING_INNER(x) #x
#define CLX_STRING(x) CLX_STRING_INNER(x)
#define CLX_CAPABILITIES 1UL
/* Loading and explicit installation use the normal cancellable event path. */
static unsigned long module_poll_ticks;
static int module_poll(void) {
    unsigned long t = TickCount();
    int result;
    result = app_yield();
    module_poll_ticks += TickCount() - t;
    return result;
}

static unsigned long module_read_ticks, module_validate_ticks, module_import_ticks,
    module_reloc_ticks, module_prepare_ticks;
static unsigned long clx_hash(unsigned long hash, const unsigned char *p, unsigned long n) {
    return asm_fnv1a(hash, p, n);
}

static unsigned long module_header_ticks, module_record_ticks, module_payload_ticks,
    module_metadata_ticks, module_structure_ticks;
static int module_fast, clx_fast_blocked;
static int module_native_error;
#include "clx-record.inc"
#ifdef CLARICE_OFFLINE_INSTALLER
#include "update/crc32.h"
/* Reuse one fully checked image only for the duration of its offline copy.
 * Later files must match every byte, including the complete CLX header.
 * No file identity, date, or receipt alone can satisfy this comparison. */
typedef struct {
    unsigned char *bytes;
    unsigned long length, used, metadata;
    int verified;
    /* Only the synchronous source call borrows the installer fork. The
     * stage and destination always open their own independent HFS files. */
    const char *source;
    short input;
    long offset;
    int final_read, crc_checked;
    uint32_t expected_crc;
} InstallImage;
static InstallImage install_image;

/* Callers use the same source argument throughout a replacement. Never
 * reopen the running application by name or close its borrowed data fork. */
static int install_seek_source(short *ref) {
    int e = SetFPos(install_image.input, fsFromStart, install_image.offset);
    if (!e)
        *ref = install_image.input;
    return e;
}

static __attribute__((noinline)) int install_compare(short ref, const unsigned char *header,
                                                     unsigned long header_size,
                                                     unsigned long length,
                                                     unsigned long *metadata) {
    unsigned char block[2048] __attribute__((aligned(2)));
    if (header_size > length || length != install_image.length ||
        memcmp(header, install_image.bytes, header_size))
        return paramErr;
    UpdateCRC32 crc;
    if (install_image.final_read) {
        update_crc32_init(&crc);
        update_crc32_bytes(&crc, header, header_size);
    }
    for (unsigned long at = header_size; at < length;) {
        long n = length - at > sizeof block ? sizeof block : length - at;
        long want = n;
        int e = FSRead(ref, &n, block);
        if (e || n != want)
            return e ? e : ioErr;
        if (memcmp(install_image.bytes + at, block, n))
            return paramErr;
        if (install_image.final_read)
            update_crc32_bytes(&crc, block, n);
        at += n;
        if (module_poll())
            return userCanceledErr;
    }
    if (install_image.final_read) {
        if (update_crc32_sum(&crc) != install_image.expected_crc)
            return paramErr;
        install_image.crc_checked = 1;
    }
    *metadata = install_image.metadata;
    return 0;
}

static void install_remember(const unsigned char *bytes, unsigned long length) {
    if (install_image.bytes && length <= install_image.length - install_image.used) {
        memcpy(install_image.bytes + install_image.used, bytes, length);
        install_image.used += length;
    }
}
#endif
/* Full verification and low-memory admission share a single read of the
 * original bytes. Only the latter retains an image and checked patches. */
enum { MODULE_CHUNK = 2048 };
struct compact_load {
    unsigned char *image, *patches;
    void **imports;
};

static int module_stream_payload(short ref, unsigned long size, unsigned long nr, unsigned long ni,
                                 unsigned long expected, unsigned long *metadata_hash,
                                 const char **reason, unsigned char *block,
                                 struct compact_load *load) {
    unsigned long checksum = 2166136261UL, previous = 0;
    long length;
    int e;
    if (metadata_hash)
        *metadata_hash = 2166136261UL;
    for (unsigned long left = size; left;) {
        length = left > MODULE_CHUNK ? MODULE_CHUNK : left;
        long want = length;
        e = FSRead(ref, &length, block);
        if (e || length != want) {
            return e ? e : ioErr;
        }
#ifdef CLARICE_OFFLINE_INSTALLER
        install_remember(block, length);
#endif
        checksum = clx_hash(checksum, block, length);
        if (load)
            memcpy(load->image + (size - left), block, length);
        left -= length;
        if (module_poll()) {
            return userCanceledErr;
        }
    }
    for (unsigned long i = 0; i < nr;) {
        unsigned long count = nr - i;
        if (count > MODULE_CHUNK / 12)
            count = MODULE_CHUNK / 12;
        length = count * 12;
        long want = length;
        e = FSRead(ref, &length, block);
        if (e || length != want) {
            return e ? e : ioErr;
        }
#ifdef CLARICE_OFFLINE_INSTALLER
        install_remember(block, length);
#endif
        checksum = clx_hash(checksum, block, length);
        if (metadata_hash)
            *metadata_hash = clx_hash(*metadata_hash, block, length);
        for (unsigned long j = 0; j < count; j++, i++) {
            unsigned char *r = block + j * 12;
            unsigned long at = clx_u32(r), kind = clx_u32(r + 4), target = clx_u32(r + 8);
            if ((at & 1) || at > size - 4 || (i && at < previous + 4))
                return paramErr;
            previous = at;
            if (kind == 1) {
                if (target > size)
                    return paramErr;
            } else if (kind == 2) {
                if (target >= ni)
                    return paramErr;
            } else
                return paramErr;
            if (load) {
                /* The checked offset is even. Tag imports in its spare bit. */
                clx_put32(load->patches + i * 8, at | (kind - 1));
                clx_put32(load->patches + i * 8 + 4, target);
            }
        }
        if (module_poll()) {
            return userCanceledErr;
        }
    }
    for (unsigned long i = 0; i < ni;) {
        unsigned long count = ni - i;
        if (count > MODULE_CHUNK / 64)
            count = MODULE_CHUNK / 64;
        length = count * 64;
        long want = length;
        e = FSRead(ref, &length, block);
        if (e || length != want) {
            return e ? e : ioErr;
        }
#ifdef CLARICE_OFFLINE_INSTALLER
        install_remember(block, length);
#endif
        checksum = clx_hash(checksum, block, length);
        if (metadata_hash)
            *metadata_hash = clx_hash(*metadata_hash, block, length);
        for (unsigned long j = 0; j < count; j++, i++) {
            char *name = (char *)block + j * 64;
            if (!memchr(name, 0, 64) || !*name)
                return paramErr;
            void *symbol = clx_import(name);
            if (!symbol) {
                *reason = "incompatible runtime imports";
                return paramErr;
            }
            if (load)
                load->imports[i] = symbol;
        }
        if (module_poll()) {
            return userCanceledErr;
        }
    }
    if (checksum != expected) {
        *reason = "CLX payload checksum mismatch";
        return paramErr;
    }
    return 0;
}

/* Keep verification scratch off the ordinary command launch stack. */
static __attribute__((noinline)) int
module_verify_payload(short ref, unsigned long size, unsigned long nr, unsigned long ni,
                      unsigned long expected, unsigned long *metadata_hash, const char **reason) {
    unsigned char block[MODULE_CHUNK] __attribute__((aligned(2)));
    return module_stream_payload(ref, size, nr, ni, expected, metadata_hash, reason, block, NULL);
}

/* Consume a selected file reference on every exit. The installer owns its
 * shared source reference and the caller owns any embedded image. Validate
 * the entire relocation and import description before patching the image.
 * Verification stops before entry. Only a registered service keeps storage
 * after the command returns. All paths converge on close below. */
static int module_load_selected_source(const char *path, int argc, char **argv, int execute,
                                       unsigned char *embedded, long embedded_size,
                                       const char *selected_native, short ref) {
    unsigned long started = TickCount(), phase = started;
    /* A check can run inside a command. Count its yields separately and
       restore the caller's count unless this load enters a new command. */
    unsigned long saved_poll_ticks = module_poll_ticks;
    module_poll_ticks = 0;
    unsigned char header[48] __attribute__((aligned(2))) = {0};
    long length = 32, total = 0;
    unsigned char *file = 0, *meta = 0;
    Handle image = NULL, metadata = NULL;
    int status = 126, executed = 0;
    char **command_argv = 0;
    unsigned long reading = 0, validation = 0, imports_time = 0, relocations = 0, preparation = 0;
    char native[PATH_CAP], receipt_path[PATH_CAP];
    unsigned char identity[32], receipt[CLX_RECORD_BYTES] __attribute__((aligned(2)));
    int eligible = 0, matched = 0, fast = 0;
    unsigned long record_time = 0, payload_time = 0, metadata_time = 0, header_time = 0,
                  structure_time = 0, metadata_hash = 0;
    const char *reason = "damaged or truncated CLX image";
    unsigned long version = 0, header_size = 32;
    int e = 0;
#ifdef CLARICE_OFFLINE_INSTALLER
    const int borrowed =
        !execute && !embedded && install_image.source && path == install_image.source;
#else
    const int borrowed = 0;
#endif
    if (embedded) {
        total = embedded_size;
        if (total < 32)
            goto close;
        memcpy(header, embedded, 32);
#ifdef CLARICE_OFFLINE_INSTALLER
    } else if (borrowed) {
        total = install_image.length;
        if (total < 36 || total > 368688L)
            goto close;
        e = install_seek_source(&ref);
        if (!e)
            e = FSRead(ref, &length, header);
        if (e || length != 32)
            goto close;
#endif
    } else {
        /* Keep this invocation's resolved name for receipt/identity checks. No
         * yield occurs between resolution/open and the first identity check. */
        unsigned char pn[256];
        if (selected_native) {
            strcpy(native, selected_native);
            e = 0;
        } else
            e = resolve(path, native);
        if (!e && ref < 0) {
            pstr(pn, native);
            e = HOpen(0, 0, pn, fsRdPerm, &ref);
        }
        if (e) {
            ref = -1;
            reason = "cannot open installed command";
            goto close;
        }
        e = FSRead(ref, &length, header);
        if (e || length != 32)
            goto close;
        if ((e = GetEOF(ref, &total)))
            goto close;
    }
    version = clx_u32(header + 4);
    if (memcmp(header, "CLX1", 4))
        goto close;
    if (version != 1 && version != 2) {
        reason = "unsupported CLX format version";
        goto close;
    }
    if (version == 2) {
        header_size = 48;
        if (total < 48)
            goto close;
        if (embedded)
            memcpy(header + 32, embedded + 32, 16);
        else {
            length = 16;
            e = FSRead(ref, &length, header + 32);
            if (e || length != 16)
                goto close;
        }
    }
    reading += TickCount() - phase;
    phase = TickCount();

    unsigned long size = clx_u32(header + 8), entry = clx_u32(header + 12),
                  nr = clx_u32(header + 16), ni = clx_u32(header + 20);
    if (clx_u32(header + 28) || size < 4 || size > 262144 || entry >= size || (entry & 1) ||
        nr > 8192 || ni > 128 || total != (long)(header_size + size + nr * 12 + ni * 64))
        goto close;
    if (version == 2) {
        if (clx_hash(2166136261UL, header, 44) != clx_u32(header + 44))
            goto close;
        if (clx_u32(header + 32) != CLX_RUNTIME_MAJOR || clx_u32(header + 36) > CLX_RUNTIME_MINOR) {
            reason = "incompatible runtime requirement (host is " CLX_STRING(
                CLX_RUNTIME_MAJOR) "." CLX_STRING(CLX_RUNTIME_MINOR) ")";
            goto close;
        }
        if (clx_u32(header + 40) & ~CLX_CAPABILITIES) {
            reason = "required runtime capabilities unavailable";
            goto close;
        }
    }
    header_time = TickCount() - phase;
    validation += header_time;
    phase = TickCount();

    if (!borrowed && !embedded && clx_record_path(native, receipt_path) &&
        clx_identity(ref, native, identity)) {
        eligible = 1;
        if (clx_receipt_read(receipt_path, receipt) && !memcmp(receipt + 8, identity, 32) &&
            !memcmp(receipt + 40, header, 48) && memchr(receipt + 88, 0, 256) &&
            !strcmp((char *)receipt + 88, native))
            matched = 1;
    }
    record_time += TickCount() - phase;
    phase = TickCount();

    const char *policy = env_get("CLX_VERIFY");
    fast = execute && matched && !clx_fast_blocked && (!*policy || !strcmp(policy, "installed"));
    int stream_check = !execute && !embedded;
    if (stream_check) {
        unsigned long *metadata_out = eligible && !matched ? &metadata_hash : NULL;
#ifdef CLARICE_OFFLINE_INSTALLER
        if (install_image.bytes) {
            if (install_image.length != (unsigned long)total)
                goto close;
            if (install_image.verified) {
                e = install_compare(ref, header, header_size, total, &metadata_hash);
                if (!e) {
                    /* If the file identity cannot be bound, retain the separate
                     * post-install CRC pass even for an exact comparison. */
                    if (!eligible)
                        install_image.crc_checked = 0;
                    goto verified;
                }
                if (e == userCanceledErr)
                    status = 130;
                goto close;
            }
            /* The source normally has no launch receipt. Compute the metadata
             * hash here so an exact destination copy can still receive one. */
            install_remember(header, header_size);
            metadata_out = &metadata_hash;
        }
#endif
        e = module_verify_payload(ref, size, nr, ni, clx_u32(header + 24), metadata_out, &reason);
#ifdef CLARICE_OFFLINE_INSTALLER
        if (!e && install_image.bytes && install_image.used == install_image.length) {
            install_image.metadata = metadata_hash;
            install_image.verified = 1;
        }
#endif
        if (e) {
            if (e == userCanceledErr)
                status = 130;
            goto close;
        }
        goto verified;
    }
    if (execute && cli_prepare_stdio()) {
        e = memFullErr;
        reason = "insufficient stdio memory";
        goto close;
    }
    /* Reserve the same recovery space as command allocations. The Memory
       Manager determines whether the individual blocks fit. */
    unsigned long extra = nr * 12 + ni * 64;
    unsigned long packed = nr * 8 + MODULE_CHUNK;
    int compact = 0;
    if (!embedded && !native_heap_room(size + (extra ? extra : 1), 32768L, 1)) {
        /* Only pay for streaming when normal admission would refuse. Keep
         * scratch in the same locked handle and leave the reserve intact. */
        if (!execute || packed >= extra || !native_heap_room(size + packed, 32768L, 1)) {
            e = memFullErr;
            reason = "insufficient loader recovery memory";
            goto close;
        }
        compact = 1;
        fast = 0;
        extra = packed;
    }
    /* Keep small images low so a resident service leaves one large free
       block. For images over 64 KiB, avoid long low-heap compaction by
       locking a suitable hole before deriving any pointers. */
    if (embedded)
        file = embedded + header_size;
    else if (size <= 65536UL)
        file = (unsigned char *)NewPtr(size);
    else {
        image = NewHandle(size);
        if (image) {
            HLock(image);
            if (MemError() == noErr)
                file = (unsigned char *)*image;
        }
    }
    if (!file) {
        e = memFullErr;
        reason = "insufficient application memory";
        goto close;
    }
    if (embedded)
        meta = file + size;
    else {
        metadata = NewHandle(extra ? extra : 1);
        /* FreeMem can cover the full table without a large enough hole for
         * it. Retry once before reading, with the image already allocated. */
        if (!metadata && execute && packed < extra && MemError() == memFullErr &&
            native_heap_room(packed, 32768L, 0)) {
            metadata = NewHandle(packed);
            compact = 1;
            fast = 0;
        }
        if (metadata) {
            HLock(metadata);
            if (MemError() == noErr)
                meta = (unsigned char *)*metadata;
        }
    }
    if (!meta) {
        e = memFullErr;
        reason = "insufficient relocation memory";
        goto close;
    }
    preparation += TickCount() - phase;
    phase = TickCount();

    void *imports[128];
    if (compact) {
        struct compact_load load = {file, meta, imports};
        unsigned long *hash = eligible && !matched ? &metadata_hash : NULL;
        e = module_stream_payload(ref, size, nr, ni, clx_u32(header + 24), hash, &reason,
                                  meta + nr * 8, &load);
        if (e) {
            if (e == userCanceledErr)
                status = 130;
            goto close;
        }
        /* Streaming verification includes reading and resolving imports. */
        payload_time = TickCount() - phase;
        validation += payload_time;
        phase = TickCount();
        for (unsigned long i = 0; i < nr; i++) {
            const unsigned char *patch = meta + i * 8;
            unsigned long tagged = clx_u32(patch);
            unsigned char *site = file + (tagged & ~1UL);
            unsigned long target = clx_u32(patch + 4);
            if (tagged & 1)
                clx_put32(site, (unsigned long)imports[target] + clx_u32(site));
            else
                clx_put32(site, (unsigned long)file + target);
        }
        relocations += TickCount() - phase;
        phase = TickCount();
        goto verified;
    }

    if (!embedded) {
        length = size;
        e = FSRead(ref, &length, file);
        if (e || length != (long)size)
            goto close;
        length = extra;
        if (extra) {
            e = FSRead(ref, &length, meta);
            if (e || length != (long)extra)
                goto close;
        }
    }
    reading += TickCount() - phase;
    phase = TickCount();

    if (!fast) {
        unsigned long checksum = 2166136261UL;
        for (int part = 0; part < 2; part++) {
            unsigned char *bytes = part ? meta : file;
            unsigned long count = part ? extra : size;
            for (unsigned long i = 0; i < count;) {
                unsigned long n = count - i;
                if (n > 4096)
                    n = 4096;
                checksum = clx_hash(checksum, bytes + i, n);
                i += n;
                if (module_poll()) {
                    status = 130;
                    goto close;
                }
            }
        }
        payload_time = TickCount() - phase;
        if (checksum != clx_u32(header + 24)) {
            reason = "CLX payload checksum mismatch";
            goto close;
        }
    }
    phase = TickCount();
    /* Installed-fast trusts matching identity/receipt for contents, including
    relocation metadata. Bounds/import checks below still run every time.
    Strict/check/install paths always verify the complete image. */
    if (fast && module_poll()) {
        status = 130;
        goto close;
    }
    if (eligible && !matched) {
        metadata_hash = 2166136261UL;
        for (unsigned long i = 0; i < extra;) {
            unsigned long n = extra - i;
            if (n > 4096)
                n = 4096;
            metadata_hash = clx_hash(metadata_hash, meta + i, n);
            i += n;
            if (module_poll()) {
                status = 130;
                goto close;
            }
        }
    }
    metadata_time = TickCount() - phase;
    validation += payload_time + metadata_time;
    phase = TickCount();

    unsigned char *records = meta, *names = records + nr * 12;
    for (unsigned long i = 0; i < ni; i++) {
        char *name = (char *)names + i * 64;
        if (!memchr(name, 0, 64) || !*name)
            goto close;
        imports[i] = clx_import(name);
        if (!imports[i]) {
            errsay("command: unavailable runtime symbol ");
            errsay(name);
            errsay("\n");
            reason = "incompatible runtime imports";
            goto close;
        }
    }
    imports_time += TickCount() - phase;
    phase = TickCount();

    /* Every destination must be word aligned and must follow the previous
    four-byte patch. Check the complete table before touching the image. */
    unsigned long next_offset = 0;
    for (const unsigned char *record = records; record != names; record += 12) {
        unsigned long offset = clx_u32(record);
        unsigned long kind = clx_u32(record + 4);
        unsigned long target = clx_u32(record + 8);
        if (offset < next_offset || offset > size - 4 || (offset & 1))
            goto close;
        next_offset = offset + 4;
        if (kind == 1) {
            if (target > size)
                goto close;
        } else if (kind == 2) {
            if (target >= ni)
                goto close;
        } else
            goto close;
    }
    structure_time = TickCount() - phase;
    if (execute) {
        for (const unsigned char *record = records; record != names; record += 12) {
            unsigned char *site = file + clx_u32(record);
            unsigned long kind = clx_u32(record + 4);
            unsigned long target = clx_u32(record + 8);
            if (kind == 1)
                clx_put32(site, (unsigned long)file + target);
            else
                clx_put32(site, (unsigned long)imports[target] + clx_u32(site));
        }
    }
    relocations += TickCount() - phase;
    phase = TickCount();
verified:
    if (eligible) {
        unsigned char current[32];
        if (!clx_identity(ref, native, current) || memcmp(identity, current, 32)) {
            reason = "installed command changed during validation";
            goto close;
        }
    }
    if (!embedded) {
        if (metadata)
            DisposeHandle(metadata);
        metadata = NULL;
        e = borrowed ? 0 : FSClose(ref);
        ref = -1;
        if (e) {
            reason = "command close failed";
            goto close;
        }
    }
    preparation += TickCount() - phase;
    phase = TickCount();

    if (eligible && !matched) {
        memset(receipt, 0, sizeof receipt);
        memcpy(receipt, "CLXV0001", 8);
        memcpy(receipt + 8, identity, 32);
        memcpy(receipt + 40, header, 48);
        strcpy((char *)receipt + 88, native);
        clx_put32(receipt + 344, metadata_hash);
        clx_put32(receipt + 348, clx_hash(2166136261UL, receipt, 348));
        clx_receipt_write(receipt_path, receipt);
    }
    record_time += TickCount() - phase;
    if (!execute) {
        status = 0;
        goto close;
    }
    /* Programs may reorder/replace argv entries (upstream awk does). Preserve
    the caller's pointer ownership; strings remain writable as required by C. */

    phase = TickCount();
    if (argc < 0 || (unsigned long)argc > 0x7fffffffUL / sizeof(char *) - 1) {
        reason = "invalid argument count";
        goto close;
    }
    if (!native_heap_room(((unsigned long)argc + 1) * sizeof(char *), 32768L, 1)) {
        e = memFullErr;
        reason = "insufficient loader recovery memory";
        goto close;
    }
    command_argv = (char **)NewPtr(((unsigned long)argc + 1) * sizeof(char *));
    if (!command_argv) {
        e = memFullErr;
        reason = "insufficient argument memory";
        goto close;
    }
    if (argc)
        memcpy(command_argv, argv, (unsigned long)argc * sizeof(char *));
    command_argv[argc] = 0;
    preparation += TickCount() - phase;
    /* Publish the complete load record only once we can enter the CLX. */
    executed = 1;
    port_peak = port_remaining = 0;
    module_bytes = size;
    module_load_ticks = TickCount() - started;
    module_read_ticks = reading;
    module_validate_ticks = validation;
    module_import_ticks = imports_time;
    module_reloc_ticks = relocations;
    module_prepare_ticks = preparation;
    module_fast = fast;
    module_header_ticks = header_time;
    module_record_ticks = record_time;
    module_payload_ticks = payload_time;
    module_metadata_ticks = metadata_time;
    module_structure_ticks = structure_time;

    service_loading = !embedded && !shell_session_active();
    service_registered = 0;
    /* Cancellation can longjmp out of a stream callback. Keep recovery
       inhibited until that command returns to its caller. */
    unsigned char saved_formatting = module_formatting;
    /* Instruction fetch can still see stale code or unpatched CLX operands
       on cached 68k CPUs. Publish the relocated image before entering it. */
    if (LMGetCPUFlag() >= 2 && GetOSTrapAddress(_FlushCodeCache) != GetToolTrapAddress(0xA89F))
        FlushCodeCache();
    status = ((int (*)(int, char **))(file + entry))(argc, command_argv) & 255;
    module_formatting = saved_formatting;
    service_loading = 0;
    if (service_registered) { /* Registration succeeds only after native setup completes. */
        service_images[service_registered - 1] = (Ptr)file;
        service_handles[service_registered - 1] = image;
        file = NULL;
        image = NULL;
        service_registered = 0;
    }
close:
    if (command_argv)
        DisposePtr((Ptr)command_argv);
    if (!borrowed && ref >= 0) {
        int closed = FSClose(ref);
        if (!e)
            e = closed;
    }
    if (metadata)
        DisposeHandle(metadata);
    if (image)
        DisposeHandle(image);
    else if (file && !embedded)
        DisposePtr((Ptr)file);
    if (status == 126 && e != memFullErr && !executed && !embedded && !borrowed &&
        !resolve(path, native)) {
        if (clx_receipt_forget(native)) {
            clx_fast_blocked = 1;
            errsay(
                "command: cannot revoke verification record; fast launch disabled for this session\n");
        }
    }
    if (status == 126 && !executed) {
        errsay("command: ");
        errsay(path);
        errsay(": ");
        errsay(reason);
        errsay("\n");
    }
    if (execute) {
        cli_replace_abort(active_save);
        app_screen_close();
        app_activity_interactive(0);
        app_serial_input(0);
    }
    if (executed)
        module_ticks = TickCount() - started;
    else
        module_poll_ticks = saved_poll_ticks;
    module_native_error = status == 130                ? userCanceledErr
                          : status == 126 && !executed ? (e ? e : paramErr)
                                                       : 0;
    return status;
}
/* Selection and loading are synchronous: no event yield separates them.
   Keep legacy internal callers and embedded loading on their existing path. */
static int module_load_source(const char *path, int argc, char **argv, int execute,
                              unsigned char *embedded, long embedded_size) {
    return module_load_selected_source(path, argc, argv, execute, embedded, embedded_size, 0, -1);
}

/* Consume the selected read reference, if any, even when validation fails. */
static int module_load_selected(const char *path, int argc, char **argv, const char *native,
                                short ref) {
    return module_load_selected_source(path, argc, argv, 1, 0, 0, native, ref);
}

static int module_load(const char *path, int argc, char **argv, int execute) {
    return module_load_source(path, argc, argv, execute, 0, 0);
}
#include "command-install.inc"
