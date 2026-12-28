/* USTAR header and checksum adapted from rxi/microtar
 * 27076e1b9290e9c7842bb7890a54fcf172406c84, Copyright (c) 2017 rxi.
 * MIT terms in licenses/microtar.txt. HFS I/O and transaction policy are local. */
#include "compat.h"
#include "safe-save.h"
#include <stddef.h>
#include "../../commands/mac-files.h"
typedef struct {
    char name[100];
    char mode[8];
    char owner[8];
    char group[8];
    char size[12];
    char mtime[12];
    char checksum[8];
    char type;
    char linkname[100];
    char _padding[255];
} mtar_raw_header_t;

static unsigned checksum(const mtar_raw_header_t *rh) {
    unsigned i;
    unsigned char *p = (unsigned char *)rh;
    unsigned res = 256;
    for (i = 0; i < offsetof(mtar_raw_header_t, checksum); i++) {
        res += p[i];
    }
    for (i = offsetof(mtar_raw_header_t, type); i < sizeof(*rh); i++) {
        res += p[i];
    }
    return res;
}

static int zero(const unsigned char *buf) {
    for (int n = 0; n < 512; n++)
        if (buf[n])
            return 0;
    return 1;
}
static int oct(const char *p, int n, unsigned *v) {
    int seen = 0;
    *v = 0;
    while (n && *p == ' ') {
        n--;
        p++;
    }
    while (n && *p >= '0' && *p <= '7') {
        if (*v > 0x1fffffff)
            return 0;
        *v = *v * 8 + *p++ - '0';
        n--;
        seen = 1;
    }
    while (n--) {
        if (*p != ' ' && *p != 0)
            return 0;
        p++;
    }
    return seen;
}
static FILE *archive;
static int extract, list, matched;
static const char *wanted;

/* One fresh directory. The journal only owns entities created here. */
typedef struct Entry {
    struct Entry *previous;
    int directory, implicit;
    char path[];
} Entry;
static Entry *journal;
static char stage[PATH_CAP], target[PATH_CAP], path[PATH_CAP];
static short output;
static int opened, published;

void tree_cleanup(int status) {
    (void)status;
    int failed = 0;
    if (opened)
        failed = cli_native_close(output) != 0;
    if (!published) {
        for (Entry *p = journal; p; p = p->previous)
            if (cli_native_delete(p->path))
                failed = 1;
    }
    if (failed) {
        errsay("tar: check staging folder ");
        errsay(stage);
        errsay("\n");
    }
    return;
}

static int missing(const char *native) {
    CInfoPBRec pb;
    return info(native, &pb) == fnfErr;
}

static int create_entry(int directory, int implicit) {
    if (!missing(path)) {
        if (!directory)
            return 1;
        /* Exact spelling only. HFS may have matched a case variant. */
        for (Entry *p = journal; p; p = p->previous) {
            if (!strcmp(p->path, path) && p->directory && (implicit || p->implicit)) {
                if (!implicit)
                    p->implicit = 0;
                return 0;
            }
        }
        return 1;
    }
    Entry *p = malloc(sizeof *p + strlen(path) + 1);
    if (!p)
        return 1;
    strcpy(p->path, path);
    p->directory = directory;
    p->implicit = implicit;
    if (directory ? cli_native_mkdir(path) : cli_native_create(path, 0, 0))
        return 1;
    p->previous = journal;
    journal = p;
    return 0;
}

static int component(const char *s, size_t n) {
    if (!n || n > 31 || (n == 1 && *s == '.') || (n == 2 && !memcmp(s, "..", 2)))
        return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = s[i];
        if (c < 32 || c > 126 || c == ':' || c == '%' || c == '\\' || c == '/')
            return 0;
    }
    return 1;
}

static int member(char *s, int directory) {
    strcpy(path, stage);
    while (!strncmp(s, "./", 2))
        s += 2;
    if (!*s)
        return directory ? 0 : 1;
    for (;;) {
        char *slash = strchr(s, '/');
        size_t n = slash ? (size_t)(slash - s) : strlen(s);
        size_t used = strlen(path);
        if (!component(s, n) || used + 1 + n > 255 || used + 1 + n >= sizeof path)
            return 1;
        path[used++] = ':';
        memcpy(path + used, s, n);
        path[used + n] = 0;
        if (!slash || !slash[1]) {
            if (slash && !directory)
                return 1;
            return create_entry(directory, 0);
        }
        if (create_entry(1, 1))
            return 1;
        s = slash + 1;
    }
}

static int data_fork(unsigned left, int selected) {
    unsigned char buf[512];
    if (extract && cli_native_open(path, 0, 1, &output))
        return 1;
    opened = extract;
    while (left) {
        port_poll();
        unsigned n = left < sizeof buf ? left : sizeof buf;
        long wrote = n;
        if (fread(buf, 1, sizeof buf, archive) != sizeof buf ||
            (extract && (cli_native_write(output, buf, &wrote) || wrote != (long)n)) ||
            (selected && fwrite(buf, 1, n, stdout) != n))
            return 1;
        for (unsigned i = n; i < sizeof buf; ++i)
            if (buf[i])
                return 1;
        left -= n;
    }
    if (!extract)
        return 0;
    int e = cli_native_close(output);
    opened = 0;
    return e != 0;
}

static int walk(void) {
    mtar_raw_header_t h;
    char name[257];
    for (;;) {
        port_poll();
        if (fread(&h, 1, 512, archive) != 512)
            return 1;
        if (zero((unsigned char *)&h))
            break;
        unsigned sum, length;
        int directory = h.type == '5';
        if (!oct(h.checksum, 8, &sum) || sum != checksum(&h) ||
            memcmp(h._padding,
                   "ustar\0"
                   "00",
                   8) ||
            h.linkname[0] || !oct(h.size, 12, &length) || length > 0x7fffffff ||
            (directory ? length != 0 : (h.type && h.type != '0')))
            return 1;
        char *prefix = h._padding + 88;
        unsigned n = 0;
        while (n < 155 && prefix[n]) {
            name[n] = prefix[n];
            ++n;
        }
        unsigned prefix_len = n;
        for (unsigned i = n; i < 155; ++i)
            if (prefix[i])
                return 1;
        if (prefix_len)
            name[n++] = '/';
        if (!h.name[0])
            return 1;
        unsigned i = 0;
        while (i < 100 && h.name[i])
            name[n++] = h.name[i++];
        while (i < 100)
            if (h.name[i++])
                return 1;
        name[n] = 0;
        if (extract && member(name, directory))
            return 1;
        if (!extract) {
            for (const unsigned char *c = (unsigned char *)name; *c; c++)
                if (*c < 32 || *c > 126)
                    return 1;
        }
        if (list && fprintf(stdout, "%s\n", name) < 0)
            return 1;
        int selected = wanted && !directory && !strcmp(wanted, name);
        if (selected && matched++)
            return 1;
        if (!directory && data_fork(length, selected))
            return 1;
    }
    if (fread(&h, 1, 512, archive) != 512 || !zero((unsigned char *)&h))
        return 1;
    for (;;) {
        port_poll();
        size_t n = fread(&h, 1, 512, archive);
        if (!n)
            return ferror(archive) || !feof(archive);
        if (n != 512 || !zero((unsigned char *)&h))
            return 1;
    }
}

/* Write complete blocks. The prefix field permits paths longer than 100 bytes. */
static int write_entry(const char *name, const CInfoPBRec *pb) {
    mtar_raw_header_t h;
    memset(&h, 0, sizeof h);
    size_t n = strlen(name);
    if (n > sizeof h.name) {
        const char *split = strchr(name + n - sizeof h.name - 1, '/');
        if (!split || split - name > 155)
            return 1;
        memcpy(h._padding + 88, name, split - name);
        name = split + 1;
    }
    memcpy(h.name, name, strlen(name));
    int dir = isdir(pb);
    h.type = dir ? '5' : '0';
    strcpy(h.mode, dir ? "0000755" : "0000644");
    strcpy(h.owner, "0000000");
    strcpy(h.group, "0000000");
    unsigned long length = dir ? 0 : pb->hFileInfo.ioFlLgLen;
    sprintf(h.size, "%011lo", length);
    strcpy(h.mtime, "00000000000");
    memcpy(h._padding,
           "ustar\0"
           "00",
           8);
    sprintf(h.checksum, "%06o", checksum(&h));
    h.checksum[7] = ' ';
    if (fwrite(&h, 1, 512, archive) != 512)
        return 1;
    if (dir)
        return 0;
    if (cli_native_open(path, 0, 0, &output))
        return 1;
    opened = 1;
    unsigned char bytes[512];
    while (length) {
        long read_count = length > 512 ? 512 : length;
        long request = read_count;
        memset(bytes, 0, 512);
        if (cli_native_read(output, bytes, &read_count) || read_count != request ||
            fwrite(bytes, 1, 512, archive) != 512)
            return 1;
        length -= read_count;
    }
    int e = cli_native_close(output);
    opened = 0;
    return e != 0;
}

/* Keep a traversal stack off the 68000 call stack. */
static int add_tree(const char *root) {
    char canonical[PATH_CAP], name[PATH_CAP], leaf[32];
    CInfoPBRec pb;
    if (!component(root, strlen(root)) || checked(root, path, canonical, 0) || info(path, &pb))
        return 1;
    strcpy(name, root);
    int indices[PATH_CAP / 2], depth = 0;
    for (;;) {
        port_poll();
        if (is_link(&pb) || (!isdir(&pb) && pb.hFileInfo.ioFlRLgLen)) {
            fputs("tar: use MacBinary first for resource forks. Links are unsupported.\n", stderr);
            return 1;
        }
        if (write_entry(name, &pb))
            return 1;
        if (isdir(&pb)) {
            if (depth >= PATH_CAP / 2)
                return 1;
            indices[depth++] = 1;
        } else if (depth) {
            *strrchr(path, ':') = 0;
            *strrchr(name, '/') = 0;
        }
        while (depth) {
            if (indices[depth - 1] > 32767)
                return 1;
            int e = cli_native_nth(path, indices[depth - 1]++, leaf, &pb);
            if (e == fnfErr) {
                if (--depth) {
                    *strrchr(path, ':') = 0;
                    *strrchr(name, '/') = 0;
                }
                continue;
            }
            if (e || !component(leaf, strlen(leaf)) || strlen(path) + strlen(leaf) + 1 > 255 ||
                strlen(path) + strlen(leaf) + 2 > sizeof path ||
                strlen(name) + strlen(leaf) + 2 > sizeof name)
                return 1;
            strcat(path, ":");
            strcat(path, leaf);
            strcat(name, "/");
            strcat(name, leaf);
            break;
        }
        if (!depth)
            return 0;
    }
}

static int create_archive(const char *file, int count, char **names) {
    char canonical[PATH_CAP], temp[264];
    void *save = NULL;
    if (strcmp(file, "-")) {
        if (!component(file, strlen(file)) || checked(file, target, canonical, 0) ||
            !missing(target))
            return 1;
        save = cli_replace_begin(file, temp, sizeof temp);
        if (!save)
            return 1;
        archive = fopen(temp, "w");
    } else
        archive = stdout;
    int failed = !archive;
    for (int i = 0; i < count && !failed; i++) {
        for (int j = 0; j < i; j++)
            if (same_name(names[j], names[i]))
                failed = 1;
        if (!failed)
            failed = add_tree(names[i]);
    }
    static const unsigned char zeros[1024];
    if (!failed && fwrite(zeros, 1, sizeof zeros, archive) != sizeof zeros)
        failed = 1;
    if (!save)
        return failed || fflush(stdout);
    if (archive && fclose(archive))
        failed = 1;
    if (failed || !missing(target)) {
        cli_replace_abort(save);
        return 1;
    }
    return cli_replace_commit(save) != 0;
}

static int run(int argc, char **argv) {
    if (argc < 3)
        return 2;
    const char *mode = argv[1];
    if (*mode == '-')
        mode++;
    if (!strcmp(mode, "cf"))
        return argc < 4 ? 2 : create_archive(argv[2], argc - 3, argv + 3);
    char canonical[PATH_CAP], temp[32];
    if (!strcmp(mode, "tf") && argc == 3)
        list = 1;
    else if ((!strcmp(mode, "xOf") || !strcmp(mode, "Oxf")) && argc == 4)
        wanted = argv[3];
    else if (!strcmp(mode, "xf") && argc == 5 && !strcmp(argv[3], "-C")) {
        if (!component(argv[4], strlen(argv[4])))
            return 2;
        if (checked(argv[4], target, canonical, 0) || !missing(target))
            return 1;
        sprintf(temp, ".untar-%08lx", cli_ticks());
        if (checked(temp, stage, canonical, 0) || !missing(stage))
            return 1;
        strcpy(path, stage);
        if (create_entry(1, 0))
            return 1;
        extract = 1;
    } else
        return 2;
    archive = !strcmp(argv[2], "-") ? stdin : fopen(argv[2], "r");
    if (!archive)
        return 1;
    int failed = walk();
    if (archive != stdin && fclose(archive))
        failed = 1;
    if (failed || (wanted && !matched))
        return 1;
    if (!extract)
        return fflush(stdout) != 0;
    if (!missing(target) || cli_native_rename(stage, target))
        return 1;
    published = 1;
    return 0;
}
static void usage(FILE *out) {
    fputs("Usage: tar -tf archive                list USTAR members\n"
          "       tar -xf archive -C newfolder  extract to a new folder\n"
          "       tar -xOf archive member       copy one file to stdout\n"
          "       tar -cf new.tar file folder   create from local names\n"
          "Use - for the archive stream. For example, tar -cf - src | gzip > src.tgz\n"
          "ASCII names, 31 bytes per component. No links or replacement.\n"
          "Data forks only. Encode complete Mac files as MacBinary first.\n",
          out);
}
int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        usage(stdout);
        return 0;
    }
    int rc = run(argc, argv);
    if (rc == 2)
        usage(stderr);
    else if (rc)
        fputs("tar: check archive, names, free space and destination. Use a new name.\n", stderr);
    return rc;
}
