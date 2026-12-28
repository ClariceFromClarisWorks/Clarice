/* Only byte filters opt in. Keep stdout streaming unless the first option
   requests a new file. A shell redirect has its usual separate semantics. */
#include "safe-save.h"
#include "../commands/mac-files.h"

static FILE *byte_output;
static void *byte_save;

static int begin_byte_output(int *argc, char ***argv) {
    if (*argc < 2 || strcmp((*argv)[1], "--output"))
        return 0;
    if (*argc < 3 || !*(*argv)[2]) {
        fputs("--output requires a new file name\n", port_standard(2));
        return 2;
    }
    const char *path = (*argv)[2];
    for (const char *p = path; *p; ++p) {
        if (*p == ':' || *p == '%' ||
            ((p == path || p[-1] == '/') && p[0] == '.' && p[1] == '.' && (!p[2] || p[2] == '/'))) {
            fputs("Use a plain output path without parent traversal\n", port_standard(2));
            return 2;
        }
    }
    char native[PATH_CAP], canonical[PATH_CAP], stage[264];
    CInfoPBRec pb;
    if (checked(path, native, canonical, 0) || info(native, &pb) != fnfErr) {
        fputs("Output must be a new file\n", port_standard(2));
        return 1;
    }
    byte_save = cli_replace_begin(path, stage, sizeof stage);
    if (!byte_save || !(byte_output = port_fopen(stage, "w"))) {
        int status = errno == EINTR ? 130 : 1;
        fputs("Cannot stage output\n", port_standard(2));
        return status;
    }
    (*argv)[2] = (*argv)[0];
    *argv += 2;
    *argc -= 2;
    return 0;
}

/* The runtime has closed all streams before this point, including on exit()
   or Command-period. Never publish a prefix after a decoder or flush error. */
static int finish_byte_output(int status) {
    void *token = byte_save;
    byte_save = NULL;
    byte_output = NULL;
    if (token) {
        if (status)
            cli_replace_abort(token);
        else if (cli_replace_commit(token))
            return errno == EINTR ? 130 : 1;
    }
    return status;
}
