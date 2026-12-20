#ifndef CLARICE_CATALOG_OBJECT_H
#define CLARICE_CATALOG_OBJECT_H
#include "../sys6.h"
#include <Multiverse.h>
#include <string.h>
extern int info(const char *, CInfoPBRec *);
extern int resolve_ex(const char *, char *, char *, int);
extern long cli_write(int, const void *, unsigned long);
extern void error(const char *, int);

static inline int catalog_folder(const CInfoPBRec *pb) {
    return (pb->hFileInfo.ioFlAttrib & 16) != 0;
}
static inline long catalog_id(const CInfoPBRec *pb) {
    return catalog_folder(pb) ? pb->dirInfo.ioDrDirID : pb->hFileInfo.ioDirID;
}

/* Inspect the final catalog object itself, including a Clarice link or
   Finder alias. /mnt is a view of mounted volumes, not its backing folder. */
static inline int catalog_object(const char *path, char native[PATH_CAP], char unix_path[PATH_CAP],
                                 CInfoPBRec *pb) {
    int e = resolve_ex(path, native, unix_path, 0);
    if (!e && !strcmp(unix_path, "/mnt"))
        return paramErr;
    return e ? e : info(native, pb);
}
#endif
