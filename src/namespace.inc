/* Bounded Unix namespace backed by ordinary HFS folders and mounted volumes. */
#include "mount-spelling.h"
static int info(const char *path, CInfoPBRec *pb);
static int catalog_info(const char *, CInfoPBRec *, short, long);
static int same_name(const char *a, const char *b) {
    while (*a && *b)
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++))
            return 0;
    return !*a && !*b;
}
static int encode_name(const char *s, char *out, size_t cap) {
    /* Syntax is interpreted before percent decoding. Quote whole dot names so a
    native catalog child cannot become Unix self/parent traversal on re-entry. */
    if (s[0] == '.' && (!s[1] || (s[1] == '.' && !s[2]))) {
        size_t n = s[1] ? 6 : 3;
        if (cap <= n)
            return bdNamErr;
        memcpy(out, "%2E%2E", n);
        out[n] = 0;
        return 0;
    }
    size_t n = 0;
    while (*s) {
        unsigned char c = *s++;
        if (n + 4 >= cap)
            return bdNamErr;
        if (c == '/' || c == '%') {
            out[n++] = '%';
            out[n++] = '2';
            out[n++] = c == '/' ? 'F' : '5';
        } else
            out[n++] = c;
    }
    out[n] = 0;
    return 0;
}
#include "mount-name.h"
static int decode_name(const char *s, size_t n, char *out) {
    size_t i, j = 0;
    for (i = 0; i < n; i++) {
        unsigned char c = s[i];
        if (c == '%' && i + 2 < n && isxdigit((unsigned char)s[i + 1]) &&
            isxdigit((unsigned char)s[i + 2])) {
            char h[3] = {s[i + 1], s[i + 2], 0};
            c = strtol(h, 0, 16);
            i += 2;
        }
        if (!c || c == ':' || j >= 31)
            return bdNamErr;
        out[j++] = c;
    }
    out[j] = 0;
    return 0;
}
static int volume_name(int index, char *name) {
    HParamBlockRec pb;
    unsigned char n[256];
    memset(&pb, 0, sizeof pb);
    pb.volumeParam.ioNamePtr = n;
    pb.volumeParam.ioVolIndex = index;
    int e = PBHGetVInfoSync(&pb);
    if (e)
        return e;
    if (!n[0] || n[0] > 31)
        return bdNamErr;
    memcpy(name, n + 1, n[0]);
    name[n[0]] = 0;
    return 0;
}
/* Volume labels are never silently resolved to the wrong duplicate volume. */
static int volume_lookup(const char *name, short *ref) {
    int hits = 0, e;
    short found = 0;
    for (int i = 1;; i++) {
        HParamBlockRec pb;
        unsigned char label[256];
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioNamePtr = label;
        pb.volumeParam.ioVolIndex = i;
        e = PBHGetVInfoSync(&pb);
        if (e)
            break;
        label[label[0] + 1] = 0;
        if (same_name(name, (char *)label + 1)) {
            hits++;
            found = pb.volumeParam.ioVRefNum;
        }
    }
    if (e != nsvErr)
        return e;
    if (hits != 1)
        return hits ? dupFNErr : nsvErr;
    if (!found)
        return nsvErr; /* Never return the default-volume selector. */
    if (ref)
        *ref = found;
    return 0;
}
static int volume_unique(const char *name) {
    return volume_lookup(name, 0);
}
static int cli_native_volume(const char *path, short *ref) {
    char volume[32];
    const char *end = strchr(path, ':');
    if (!end || end == path || end - path > 31)
        return bdNamErr;
    memcpy(volume, path, end - path);
    volume[end - path] = 0;
    return volume_lookup(volume, ref);
}
/* Decode each Unix component only after splitting it. A decoded slash belongs
 * to an HFS name; decoding the whole path first would invent a directory edge.
 * The File Manager's native path and component limits apply independently. */
static int native_path(const char *u, char *out) {
    const char *p = u;
    char part[32];
    size_t len;
    if (!strncmp(p, "/mnt/", 5)) {
        p += 5;
        const char *end = strchr(p, '/');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        int e = decode_name(p, n, part);
        if (e)
            return e;
        if ((e = volume_unique(part)))
            return e;
        strcpy(out, part);
        strcat(out, ":");
        p += n;
        if (*p == '/')
            p++;
    } else {
        strcpy(out, root_path);
        if (*p == '/')
            p++;
    }
    len = strlen(out);
    while (*p) {
        const char *end = strchr(p, '/');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        int e = decode_name(p, n, part);
        if (e)
            return e;
        size_t k = strlen(part);
        if (len + k + 1 > 255)
            return bdNamErr;
        memcpy(out + len, part, k);
        len += k;
        p += n;
        if (*p == '/') {
            out[len++] = ':';
            p++;
        }
        out[len] = 0;
    }
    return 0;
}
static int serial_directory(const char *native) {
    size_t root = strlen(root_path);
    return !strncasecmp(native, root_path, root) && same_name(native + root, "dev");
}
static int unix_from_native(const char *native, char *out) {
    char copy[PATH_CAP], encoded[100];
    const char *p = native;
    size_t base = strlen(root_path);
    if (!strncmp(native, root_path, base)) {
        strcpy(out, "/");
        p += base;
    } else
        strcpy(out, "/mnt/");
    if (strlen(p) >= sizeof copy)
        return bdNamErr;
    strcpy(copy, p);
    char *part = copy;
    while (*part) {
        char *colon = strchr(part, ':');
        if (colon)
            *colon = 0;
        int e = part == copy && !strcmp(out, "/mnt/") ? volume_key(part, encoded)
                                                      : encode_name(part, encoded, sizeof encoded);
        if (e || strlen(out) + strlen(encoded) + 2 >= PATH_CAP)
            return bdNamErr;
        strcat(out, encoded);
        if (!colon)
            break;
        part = colon + 1;
        if (*part)
            strcat(out, "/");
    }
    return 0;
}
/* S6LK/S6UX is the persisted link format, not the creator default for text. */
static int is_link(const CInfoPBRec *pb) {
    return !(pb->hFileInfo.ioFlAttrib & 16) && pb->hFileInfo.ioFlFndrInfo.fdType == 'S6LK' &&
           pb->hFileInfo.ioFlFndrInfo.fdCreator == 'S6UX';
}
static int link_target(const char *native, char *target) {
    unsigned char p[256];
    char b[PATH_CAP + 5];
    short ref;
    long n = sizeof b;
    CInfoPBRec pb;
    int e = info(native, &pb);
    if (e)
        return e;
    if (!is_link(&pb))
        return paramErr;
    pstr(p, native);
    e = HOpen(0, 0, p, fsRdPerm, &ref);
    if (e)
        return e;
    e = FSRead(ref, &n, b);
    FSClose(ref);
    if ((e && e != eofErr) || n <= 5 || n > PATH_CAP + 4 || memcmp(b, "S6L1\n", 5) ||
        memchr(b + 5, 0, n - 5))
        return paramErr;
    memcpy(target, b + 5, n - 5);
    target[n - 5] = 0;
    return 0;
}
static void parent_path(char *s) {
    char *p = strrchr(s, '/');
    if (p == s)
        s[1] = 0;
    else if (p)
        *p = 0;
}
/* A stream can use its final HFS lookup for an immediate open or create.
   A zero volume means to use the full path. Never retain this across a yield. */
typedef struct {
    short volume;
    long parent;
    int resource, missing;
} StreamTarget;

/* Follow links one component at a time so link/.. uses the target's parent.
 * Use fixed buffers and allow at most 16 link traversals.
 *
 * An ordinary missing leaf can still yield a path for creation. Catalog
 * callers requesting a result normally need a real entry. Non-following
 * callers requesting both result and canonical path must also inspect
 * ioResult for fnfErr, even on success. select_program uses that distinction
 * to separate a missing /bin entry from a broken link. */
static int resolve_full(const char *s, char *native, char *canonical, int follow,
                        CInfoPBRec *result, StreamTarget *stream) {
    char pending[PATH_CAP], done[PATH_CAP] = "/", part[100], target[PATH_CAP];
    int links = 0, have_info = 0;
    if (result)
        result->hFileInfo.ioVRefNum = 0;
    if (stream)
        *stream = (StreamTarget){0};
    CInfoPBRec pb;
    if (!*s)
        return bdNamErr; /* An empty operand is not the working directory. */
    if (!strncmp(s, "native:", 7)) {
        int e = unix_from_native(s + 7, pending);
        if (e)
            return e;
    } else if (*s == '/') {
        if (strlen(s) >= PATH_CAP)
            return bdNamErr;
        strcpy(pending, s);
    } else {
        if (strlen(unix_cwd) + strlen(s) + 2 >= PATH_CAP)
            return bdNamErr;
        strcpy(pending, unix_cwd);
        if (strcmp(pending, "/"))
            strcat(pending, "/");
        strcat(pending, s);
    }
    while (*pending) {
        while (*pending == '/')
            memmove(pending, pending + 1, strlen(pending));
        if (!*pending)
            break;
        size_t n;
        if (!strcmp(done, "/mnt")) {
            n = (size_t)(mount_end(pending) - pending);
            if (mount_key(pending, n, part))
                return bdNamErr;
        } else {
            char *slash = strchr(pending, '/');
            n = slash ? (size_t)(slash - pending) : strlen(pending);
            if (n >= sizeof part)
                return bdNamErr;
            memcpy(part, pending, n);
            part[n] = 0;
        }
        memmove(pending, pending + n, strlen(pending + n) + 1);
        if (!strcmp(part, "."))
            continue;
        if (!strcmp(part, "..")) {
            parent_path(done);
            have_info = 0;
            continue;
        }
        size_t old = strlen(done);
        if (old + strlen(part) + 2 >= PATH_CAP)
            return bdNamErr;
        if (old > 1)
            strcat(done, "/");
        strcat(done, part);
        int e = native_path(done, native);
        if (e)
            return e;
        int slot = device_slot(native);
        if (slot == SLOT_BUILTIN) {
            /* Identify the virtual directory for diagnostics without exposing
             * a shadowing HFS entry or treating a child as the directory. */
            if (result && canonical && !pending[strspn(pending, "/")])
                strcpy(canonical, "/builtin");
            return permErr;
        }
        if (slot >= 0) {
            have_info = 0;
            /* Stop before catalog lookup, including for a preexisting HFS
             * file or link of the same name. Only stream opens may use it. */
            /* Informational nodes never provide a stream. */
            if (*pending || !stream || slot == SLOT_INFO) {
                /* Read-only listing can recognize a reserved final name.
                 * A descendant or failed traversal never identifies a device. */
                if (!*pending && canonical)
                    strcpy(canonical, done);
                return *pending ? dirNFErr : permErr;
            }
            break;
        }
        /* Streams have already handled virtual nodes. Never carry a parent across .., a link,
         * /mnt, an event yield or an independent request. The decoded HFS
         * leaf may contain slashes, so split only on the native colon. */
        const char *leaf = have_info ? strrchr(native, ':') : NULL;
        if (leaf && strncmp(done, "/mnt/", 5) && pb.dirInfo.ioDrDirID >= 2 &&
            pb.dirInfo.ioVRefNum < 0) {
            short volume = pb.dirInfo.ioVRefNum;
            long parent = pb.dirInfo.ioDrDirID;
            e = catalog_info(leaf + 1, &pb, volume, parent);
            /* Preserve the parent inputs, never the failed call's output. */
            if (e == fnfErr && result && !links) {
                result->hFileInfo.ioVRefNum = volume;
                result->hFileInfo.ioFlParID = parent;
            }
            if (stream && !*pending && !links &&
                (e == fnfErr || (!e && !(pb.hFileInfo.ioFlAttrib & 16) && !is_link(&pb)))) {
                stream->volume = volume;
                stream->parent = parent;
                stream->missing = e == fnfErr;
            }
        } else
            e = info(native, &pb);
        if (e) {
            have_info = 0;
            /* Reserve only a missing sys name directly under the active root.
             * An existing HFS entry always takes precedence, even when locked. */
            if (e == fnfErr && !*pending) {
                size_t root_len = strlen(root_path);
                if (!strncasecmp(native, root_path, root_len) &&
                    same_name(native + root_len, "sys")) {
                    if (canonical)
                        strcpy(canonical, "/sys");
                    return permErr;
                }
                /* Report the missing leaf separately from a lookup failure. */
                if (!follow && result && canonical) {
                    result->hFileInfo.ioResult = fnfErr;
                    if (canonical)
                        strcpy(canonical, done);
                    return 0;
                }
                break;
            }
            return e;
        }
        have_info = 1;
        if (is_link(&pb) && (*pending || follow)) {
            have_info = 0;
            if (++links > 16)
                return paramErr;
            e = link_target(native, target);
            if (e)
                return e;
            if (strlen(target) + strlen(pending) >= PATH_CAP)
                return bdNamErr;
            strcat(target, pending);
            strcpy(pending, target);
            done[old] = 0;
            if (*target == '/')
                strcpy(done, "/");
            continue;
        }
        if (*pending && !(pb.hFileInfo.ioFlAttrib & 16)) {
            /* Recognize the suffix only after a real non-directory lookup.
             * Directories keep their literal children, including ..namedfork.
             * Never expose the underlying native path to a mutating caller. */
            if (stream && !strcmp(pending, "/..namedfork/rsrc")) {
                stream->resource = 1;
                return 0;
            }
            return dirNFErr;
        }
    }
    /* A successful final lookup already produced this native path. */
    int e = have_info ? 0 : native_path(done, native);
    if (!e && result) {
        if (have_info)
            *result = pb;
        else
            e = info(native, result);
    }
    if (!e && canonical)
        strcpy(canonical, done);
    return e;
}
static int resolve_ex(const char *s, char *native, char *canonical, int follow) {
    return resolve_full(s, native, canonical, follow, 0, 0);
}
/* Only a reader can accept a separate fork selector. */
static int stream_target(const char *s, char *native, int *resource, StreamTarget *stream) {
    int e = resolve_full(s, native, NULL, 1, NULL, stream);
    if (!e && resource)
        *resource = stream->resource;
    else if (!e && stream->resource)
        return permErr;
    return e;
}
static int stream_resolve(const char *s, char *native, int *resource) {
    StreamTarget stream;
    return stream_target(s, native, resource, &stream);
}
/* Same-operation metadata only: no retained pathname/catalog cache. */
static int cli_resolve_info(const char *s, char *native, char *canonical, CInfoPBRec *result) {
    if (!result)
        return paramErr;
    return resolve_full(s, native, canonical, 1, result, 0);
}
static int resolve(const char *s, char *out) {
    return resolve_ex(s, out, 0, 1);
}
static int protected_path(const char *canonical) {
    if (!strcmp(canonical, "/") || !strcmp(canonical, "/mnt"))
        return 1;
    if (!strncmp(canonical, "/mnt/", 5) && !strchr(canonical + 5, '/'))
        return 1;
    const char *leaf = strrchr(canonical, '/');
    if (leaf) {
        char native[PATH_CAP];
        if ((same_name(leaf + 1, "dev") || strchr(leaf, '%')) && !native_path(canonical, native) &&
            serial_directory(native))
            return 1;
    }
    return 0;
}
static int create_dir(const unsigned char *name, long *id) {
    HParamBlockRec pb;
    memset(&pb, 0, sizeof pb);
    pb.fileParam.ioNamePtr = (unsigned char *)name;
    int e = PBDirCreateSync(&pb);
    if (!e)
        *id = pb.fileParam.ioDirID;
    return e;
}
char prompt_format[PROMPT_FORMAT_CAP] = PROMPT_DEFAULT;
int prompt_dirty = 1;

/* Keep the right-hand end, including the input separator, for narrow displays. */
static void prompt_append(char *out, size_t cap, size_t *used, const char *text, size_t n) {
    if (n >= cap) {
        memcpy(out, text + n - cap + 1, cap - 1);
        *used = cap - 1;
    } else {
        if (*used + n >= cap) {
            *used = cap - 1 - n;
            memmove(out, out + strlen(out) - *used, *used);
        }
        memcpy(out + *used, text, n);
        *used += n;
    }
    out[*used] = 0;
}
static size_t prompt_hostname(char safe[33], const char *host) {
    size_t hn = 0;
    while (*host && hn < 32) {
        unsigned char c = *host++;
        if (isalnum(c) || c == '-' || c == '_' || c == '.')
            safe[hn++] = c;
    }
    safe[hn] = 0;
    return hn;
}
/* The final slash of an escaped volume name is part of the label. */
static const char *prompt_leaf(const char *path) {
    if (!strncmp(path, "/mnt/", 5) && path[5] && !*mount_end(path + 5))
        return path + 5;
    const char *leaf = strrchr(path, '/');
    return leaf && leaf[1] ? leaf + 1 : "/";
}

void shell_prompt(char *out, size_t cap) {
    if (!cap)
        return;
    const char *host = env_get("HOSTNAME"), *home = env_get("HOME");
    char safe[33];
    size_t used = 0, hn = prompt_hostname(safe, host), base = strlen(home);
    while (base > 1 && home[base - 1] == '/')
        --base;
    int inside = base && !strncmp(home, unix_cwd, base) &&
                 (!unix_cwd[base] || unix_cwd[base] == '/' || (base == 1 && *home == '/'));
    const char *leaf = prompt_leaf(unix_cwd);
    out[0] = 0;
    for (const char *p = prompt_format; *p; ++p) {
        const char *piece = p;
        size_t n = 1;
        if (*p == '%' && p[1]) {
            if (p[1] == 'm') {
                ++p;
                piece = safe;
                n = hn;
                if (!hn && !used && p[1] == ' ')
                    ++p;
            } else if (p[1] == '1' && p[2] == '~') {
                p += 2;
                piece = inside && !unix_cwd[base] ? "~" : leaf;
                n = strlen(piece);
            } else if (p[1] == '~' || p[1] == '/') {
                piece = unix_cwd;
                if (*++p == '~' && inside) {
                    prompt_append(out, cap, &used, "~", 1);
                    piece += base;
                    if (base == 1 && *piece)
                        prompt_append(out, cap, &used, "/", 1);
                }
                n = strlen(piece);
            } else if (p[1] == '%')
                ++p;
        }
        prompt_append(out, cap, &used, piece, n);
    }
    prompt_append(out, cap, &used, " ", 1);
}
/* First-run installer. Locate the running System's actual directory by WD ID,
   never by assuming its folder name or the application's launch volume. */
static int namespace_install(void) {
    InstallLocations locations;
    int e = locations_load(&locations);
    if (e)
        return e;
    strcpy(root_path, locations.data);
    CInfoPBRec cat;
    unsigned char name[256];
    char part[PATH_CAP];
    long id;
    /* Existing directories need one read, not a failed create plus a read. */
    static const char *dirs[] = {"",    "bin", "etc", "etc:clarice", "tmp", "home",
                                 "dev", "mnt", "usr", "usr:bin",     0};
    /* The data directory and its immediate children are checked together.
       Use its verified ID only in this loop, never across an event yield.
       A newly created root and nested paths keep the full lookup. */
    short volume = 0;
    long parent = 0;
    for (int i = 0; dirs[i]; i++) {
        int child = volume && !strchr(dirs[i], ':');
        if (child)
            e = catalog_info(dirs[i], &cat, volume, parent);
        else {
            snprintf(part, sizeof part, "%s%s", root_path, dirs[i]);
            size_t n = strlen(part);
            if (part[n - 1] == ':')
                part[n - 1] = 0;
            e = info(part, &cat);
        }
        if (e == fnfErr) {
            if (child)
                snprintf(part, sizeof part, "%s%s", root_path, dirs[i]);
            pstr(name, part);
            e = create_dir(name, &id);
        } else if (!e && !(cat.hFileInfo.ioFlAttrib & 16))
            e = dirNFErr;
        else if (!e && !i && cat.dirInfo.ioVRefNum < 0 && cat.dirInfo.ioDrDirID >= 2) {
            volume = cat.dirInfo.ioVRefNum;
            parent = cat.dirInfo.ioDrDirID;
        }
        if (e)
            return e;
    }
    snprintf(part, sizeof part, "%.240setc:profile", root_path);
    pstr(name, part);
    e = HCreate(0, 0, name, 'CLRC', 'TEXT');
    if (e == dupFNErr)
        return 0;
    if (e)
        return e;
    short ref;
    e = HOpen(0, 0, name, fsWrPerm, &ref);
    if (!e) {
        static const char profile[] =
            "# Clarice startup profile; sourced once at launch.\nexport PATH=/bin:/usr/bin\n# Optional local hostname (no networking required):\n# export HOSTNAME=macplus\n";
        long n = sizeof profile - 1;
        e = FSWrite(ref, &n, profile);
        if (!e && n != sizeof profile - 1)
            e = ioErr;
        FSClose(ref);
    }
    if (e)
        HDelete(0, 0, name);
    FlushVol(0, 0);
    return e;
}

/* Rename within a catalog directory: System 6 rejects a full source path
   for this operation on some HFS drivers. Resolve volume and parent first. */
int shell_rename(const unsigned char *source, const unsigned char *newname) {
    char path[256];
    unsigned char leaf[256];
    CInfoPBRec cat;
    HParamBlockRec pb;
    memcpy(path, source + 1, source[0]);
    path[source[0]] = 0;
    char *colon = strchr(path, ':'), *last = strrchr(path, ':');
    if (!colon || !last || !last[1])
        return bdNamErr;
    int e = info(path, &cat);
    if (e)
        return e;
    pstr(leaf, last + 1);
    /* A named PBHGetVInfo with index zero ignores the name and selects the
    default volume. Bind the source explicitly before reusing its parent ID. */
    short vr;
    e = cli_native_volume(path, &vr);
    if (e)
        return e;
    long parent = cat.hFileInfo.ioFlParID;
    memset(&pb, 0, sizeof pb);
    pb.fileParam.ioVRefNum = vr;
    pb.fileParam.ioDirID = parent;
    pb.fileParam.ioNamePtr = leaf;
    pb.ioParam.ioMisc = (Ptr)newname;
    return PBHRenameSync(&pb);
}
/* Flush the file's volume, which need not be the application launch volume. */
int shell_flush_native(const char *path) {
    short volume;
    int e = cli_native_volume(path, &volume);
    return e ? e : FlushVol(0, volume);
}
void shell_temp_path(char *out, const char *file) {
    snprintf(out, PATH_CAP, "%.220stmp:%.31s", root_path, file);
}
/* Copy migration commits by rename, never overwrites an existing destination.
   Failure leaves the legacy file usable. Fixed 512-byte transfer buffer. */
static int migrate_private_file(char *out, const char *folder, const char *file,
                                const char *legacy) {
    char old[PATH_CAP], temp[PATH_CAP];
    unsigned char dest[256], src[256], tmp[256], base[256];
    CInfoPBRec pb;
    short in = -1, to = -1;
    long size = 0;
    int e;
    if (strlen(root_path) + strlen(folder) + strlen(file) > 255) {
        out[0] = 0;
        return bdNamErr;
    }
    strcpy(out, root_path);
    strcat(out, folder);
    strcat(out, file);
    e = info(out, &pb);
    if (!e)
        return 0;
    if (e != fnfErr)
        return e;
    if (!legacy)
        return 0;
    snprintf(old, sizeof old, "%s%s", root_path, legacy);
    e = info(old, &pb);
    if (e == fnfErr)
        return 0;
    if (e)
        goto fail;
    if ((pb.hFileInfo.ioFlAttrib & 16) || pb.hFileInfo.ioFlRLgLen) {
        e = paramErr;
        goto fail;
    }
    pstr(src, old);
    pstr(dest, out);
    strcpy(temp, root_path);
    strcat(temp, folder);
    strcat(temp, "migrate.tmp");
    pstr(tmp, temp);
    pstr(base, file);
    e = HOpen(0, 0, src, fsRdPerm, &in);
    if (e)
        goto fail;
    e = GetEOF(in, &size);
    if (e || size > 132000) {
        e = paramErr;
        goto fail;
    }
    e = HCreate(0, 0, tmp, 'S6UX', 'DATA');
    if (e)
        goto fail;
    e = HOpen(0, 0, tmp, fsWrPerm, &to);
    if (!e) {
        char buffer[512];
        while (size && !e) {
            long n = size > 512 ? 512 : size, want = n;
            e = FSRead(in, &n, buffer);
            if (!e && n != want)
                e = ioErr;
            if (!e) {
                e = FSWrite(to, &n, buffer);
                if (!e && n != want)
                    e = ioErr;
            }
            size -= want;
        }
    }
    if (to >= 0) {
        int close = FSClose(to);
        to = -1;
        if (!e)
            e = close;
    }
    if (!e)
        e = FlushVol(0, 0);
    if (!e)
        e = shell_rename(tmp, base);
    if (e)
        HDelete(0, 0, tmp);
    if (in >= 0) {
        FSClose(in);
        in = -1;
    }
    if (!e) {
        HDelete(0, 0, src);
        FlushVol(0, 0);
        return 0;
    }
fail:
    if (in >= 0)
        FSClose(in);
    strcpy(out, old);
    {
        char msg[100];
        snprintf(msg, sizeof msg, "State migration deferred (%d); original file retained.\n", e);
        term_puts(msg);
    }
    return e;
}

int shell_state_path(char *out, const char *file, const char *legacy) {
    return migrate_private_file(out, "etc:clarice:", file, legacy);
}
static void migrate_reports(void) {
    static const char *old[] = {"Cached Scroll Report", "Native Scroll Report", "Scroll Report",
                                "Phase1 Report", "Drag Report"};
    static const char *names[] = {"legacy-cached-scroll.txt", "legacy-native-scroll.txt",
                                  "legacy-scroll.txt", "legacy-phase1.txt", "legacy-drag.txt"};
    /* Absent legacy reports need no destination lookup. Migration still owns
    collision/error handling and never overwrites an existing destination. */
    for (int i = 0; i < 5; i++) {
        char path[PATH_CAP];
        CInfoPBRec pb;
        snprintf(path, sizeof path, "%s%s", root_path, old[i]);
        if (info(path, &pb) != fnfErr)
            migrate_private_file(path, "tmp:", names[i], old[i]);
    }
}
