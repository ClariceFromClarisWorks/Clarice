#ifndef CLARICE_MOUNT_SPELLING_H
#define CLARICE_MOUNT_SPELLING_H

/* Only the volume component has a readable slash escape. Keep the resolver's
 * internal components free of slashes so parent traversal remains unambiguous. */
static inline const char *mount_end(const char *s) {
    while (*s && *s != '/') {
        if (*s == '\\' && s[1] == '/')
            ++s;
        ++s;
    }
    return s;
}

/* Distinguish an escaped volume separator from a trailing backslash
 * in an ordinary HFS filename. */
static inline const char *mount_argument(const char *path, const char *cwd) {
    if (!strncmp(path, "/mnt/", 5))
        return path + 5;
    if (!strncmp(path, "/sys/volumes/", 13))
        return path + 13;
    if (*path != '/') {
        while (!strncmp(path, "./", 2))
            path += 2;
        if (!strcmp(cwd, "/mnt"))
            return path;
        if (!strcmp(cwd, "/") && !strncmp(path, "mnt/", 4))
            return path + 4;
    }
    return NULL;
}

/* Turn one display label into the original percent-encoded lookup key. */
static inline int mount_key(const char *s, size_t n, char out[100]) {
    size_t used = 0;
    while (n) {
        if (*s == '\\' && n > 1 && s[1] == '/') {
            if (used + 3 >= 100)
                return bdNamErr;
            memcpy(out + used, "%2F", 3);
            used += 3;
            s += 2;
            n -= 2;
        } else {
            if (used + 1 >= 100)
                return bdNamErr;
            out[used++] = *s++;
            --n;
        }
    }
    out[used] = 0;
    return 0;
}

/* Work in place on the first encoded component. Never decode %25 twice,
 * and leave any following HFS child names and separators untouched. */
static inline void mount_display(char *s) {
    char *dst = s;
    while (*s && *s != '/') {
        if (s[0] == '%' && s[1] == '2' && (s[2] == 'F' || s[2] == 'f')) {
            *dst++ = '\\';
            *dst++ = '/';
            s += 3;
        } else
            *dst++ = *s++;
    }
    if (dst != s)
        memmove(dst, s, strlen(s) + 1);
}

static inline void mount_path_display(char *path) {
    if (!strncmp(path, "/mnt/", 5))
        mount_display(path + 5);
}
#endif
