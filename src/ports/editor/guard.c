#include "compat.h"
#include "safe-save.h"
#include "../commands/mac-files.h"

/* Use the same path resolution as Core, including a final symbolic link. */
static char destination[PATH_CAP];
static int available(void) {
    CInfoPBRec pb;
    int e = info(destination, &pb);
    if (e == fnfErr)
        return 1;
    if (e || (pb.hFileInfo.ioFlAttrib & 0x80)) {
        errno = EBUSY;
        return 0;
    }
    return 1;
}
void *begin_checked(const char *name, char *stage, unsigned long n) {
    if (resolve(name, destination) || !available())
        return NULL;
    return cli_replace_begin(name, stage, n);
}
int finish_checked(void *token) {
    if (!available()) {
        cli_replace_abort(token);
        return 1;
    }
    return cli_replace_commit(token);
}
