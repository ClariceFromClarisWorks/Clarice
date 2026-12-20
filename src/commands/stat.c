/* Inspect catalog records without opening either fork. */
#include "catalog-object.h"
#include "finder-code.h"
#include "../help-output.h"
#include <stdio.h>

extern int encode_name(const char *, char *, size_t);
extern int is_link(const CInfoPBRec *);

static long parent_id(const CInfoPBRec *item) {
    return catalog_folder(item) ? item->dirInfo.ioDrParID : item->hFileInfo.ioFlParID;
}

/* A case-insensitive lookup does not give us the stored spelling. Directories
   support lookup by ID. For files, only scan the parent when name is requested. */
static int stored_name(const CInfoPBRec *item, char *out) {
    unsigned char leaf[256];
    int folder = catalog_folder(item);
    for (int i = 1; i <= 32767; i++) {
        CInfoPBRec found;
        memset(&found, 0, sizeof found);
        found.hFileInfo.ioNamePtr = leaf;
        found.hFileInfo.ioVRefNum = item->hFileInfo.ioVRefNum;
        found.hFileInfo.ioDirID = folder ? catalog_id(item) : parent_id(item);
        found.hFileInfo.ioFDirIndex = folder ? -1 : i;
        int e = PBGetCatInfoSync(&found);
        if (e)
            return e;
        if (catalog_id(&found) == catalog_id(item) && catalog_folder(&found) == folder) {
            if (!leaf[0] || leaf[0] > 31)
                return bdNamErr;
            leaf[leaf[0] + 1] = 0;
            if (strpbrk((char *)leaf + 1, "\r\n"))
                return bdNamErr;
            return encode_name((char *)leaf + 1, out, 100);
        }
        if (folder)
            return fnfErr;
        if (!(i % 16) && app_yield())
            return 130;
    }
    return fnfErr;
}

enum {
    NAME,
    KIND,
    VOLUME,
    REF,
    ID,
    PARENT,
    DATA,
    RESOURCE,
    DATA_ALLOC,
    RESOURCE_ALLOC,
    TYPE,
    CREATOR,
    FLAGS,
    LOCKED,
    CREATED,
    MODIFIED,
    BACKUP,
    COUNT
};
static const char *const fields[COUNT] = {
    "name",     "kind",       "volume",         "ref",  "id",      "parent", "data",
    "resource", "data-alloc", "resource-alloc", "type", "creator", "flags",  "locked",
    "created",  "modified",   "backup"};

static int field_value(const CInfoPBRec *item, char *native, int field, char out[100]) {
    int dir = catalog_folder(item);
    const HFileInfo *f = &item->hFileInfo;
    const DirInfo *d = &item->dirInfo;
    unsigned long number = 0;
    strcpy(out, "-");
    if (dir && ((field >= DATA && field <= CREATOR) || field == LOCKED))
        return 0;
    switch (field) {
        case NAME:
            return stored_name(item, out);
        case KIND:
            strcpy(out, dir ? "folder" : is_link(item) ? "link" : "file");
            return 0;
        case VOLUME: {
            char *sep = strchr(native, ':');
            if (!sep)
                return bdNamErr;
            *sep = 0;
            int e = encode_name(native, out, 100);
            *sep = ':';
            return e;
        }
        case REF:
            if (f->ioVRefNum)
                snprintf(out, 100, "%d", f->ioVRefNum);
            return 0;
        case ID:
            number = catalog_id(item);
            break;
        case PARENT:
            number = parent_id(item);
            break;
        case DATA:
            number = f->ioFlLgLen;
            break;
        case RESOURCE:
            number = f->ioFlRLgLen;
            break;
        case DATA_ALLOC:
            number = f->ioFlPyLen;
            break;
        case RESOURCE_ALLOC:
            number = f->ioFlRPyLen;
            break;
        case TYPE:
            code4(f->ioFlFndrInfo.fdType, out);
            return 0;
        case CREATOR:
            code4(f->ioFlFndrInfo.fdCreator, out);
            return 0;
        case FLAGS:
            snprintf(out, 100, "%04x",
                     (unsigned short)(dir ? d->ioDrUsrWds.frFlags : f->ioFlFndrInfo.fdFlags));
            return 0;
        case LOCKED:
            strcpy(out, f->ioFlAttrib & 1 ? "on" : "off");
            return 0;
        case CREATED:
            number = dir ? d->ioDrCrDat : f->ioFlCrDat;
            break;
        case MODIFIED:
            number = dir ? d->ioDrMdDat : f->ioFlMdDat;
            break;
        case BACKUP:
            number = dir ? d->ioDrBkDat : f->ioFlBkDat;
            break;
    }
    if (number || (field >= DATA && field <= RESOURCE_ALLOC))
        snprintf(out, 100, "%lu", number);
    return 0;
}

static int show(const char *path, int field) {
    char native[PATH_CAP], canonical[PATH_CAP], value[100];
    CInfoPBRec item;
    int e = catalog_object(path, native, canonical, &item);
    if (e)
        return e;
    /* After lookup the Unix path is no longer needed. Reuse its space to
       write complete fields together without allocating an output buffer. */
    size_t used = 0;
    for (int i = 0; i < COUNT; i++) {
        if (field != COUNT && field != i)
            continue;
        e = field_value(&item, native, i, value);
        if (e)
            break;
        size_t label = field == COUNT ? strlen(fields[i]) : 0;
        size_t length = strlen(value);
        if (used + label + length + 3 > sizeof canonical) {
            if (cli_write(1, canonical, used) != (long)used)
                return ioErr;
            used = 0;
        }
        if (label) {
            memcpy(canonical + used, fields[i], label);
            used += label;
            canonical[used++] = ':';
            canonical[used++] = ' ';
        }
        memcpy(canonical + used, value, length);
        used += length;
        canonical[used++] = '\n';
    }
    if (used && cli_write(1, canonical, used) != (long)used)
        return ioErr;
    return e;
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: stat [-f FIELD] [--] PATH ...\n"
               "Show HFS catalog values for each item, without following the final link.\n"
               "  -f FIELD\tOne value per path. Missing values print -.\n"
               "  Identity\tname kind volume ref id parent\n"
               "  Bytes\tdata resource data-alloc resource-alloc\n"
               "  Finder\ttype creator flags (hex) locked\n"
               "  Dates\tcreated modified backup (local seconds since 1904)\n"
               "Example: stat -f resource /bin/ls\n");
    int i = 1, selected = COUNT, status = 0;
    if (i < argc && !strcmp(argv[i], "-f")) {
        if (++i == argc)
            goto usage;
        for (selected = 0; selected < COUNT; selected++)
            if (!strcmp(argv[i], fields[selected]))
                break;
        if (selected == COUNT)
            goto usage;
        i++;
    }
    if (i < argc && !strcmp(argv[i], "--"))
        i++;
    else if (i < argc && argv[i][0] == '-')
        goto usage;
    if (i == argc)
        goto usage;
    for (; i < argc; i++) {
        int e = show(argv[i], selected);
        if (e == 130 || app_yield())
            return 130;
        if (e) {
            if (e == permErr || e == paramErr) {
                help_output(2, "stat: virtual or inaccessible path: ");
                help_output(2, argv[i]);
                help_output(2, "\n");
            } else
                error(argv[i], e);
            status = 1;
        }
    }
    return status;
usage:
    help_output(2, "Usage: stat [-f FIELD] [--] PATH ...\n");
    return 2;
}
