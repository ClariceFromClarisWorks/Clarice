/* Single text document only. Use the same HFS replacement token as vi.
   On a nonlocal exit the host closes command streams before aborting it. */
#undef hidden
#include "../commands/mac-files.h"
#include "safe-save.h"

static FILE *sed_output;
static int editing;
static char **options_left;

/* sbase opens w destinations at compile time. An -i following -e or -f
   must prevent this too. Scan only when a script tries to open a writer.
   A script argument can itself contain "-i". */
static int edit_pending(void) {
    char **v = options_left;
    if (editing)
        return 1;
    while (v && *v && **v == '-' && (*v)[1] && strcmp(*v, "--")) {
        const char *p = *v++ + 1;
        while (*p) {
            if (*p == 'i')
                return 1;
            if (*p == 'e' || *p == 'f') {
                if (!p[1] && *v)
                    v++;
                break;
            }
            p++;
        }
    }
    return 0;
}

static void edit_error(const char *path) {
    if (errno == EINTR)
        exit(130);
    eprintf("cannot replace %s:", path);
}

static void edit_document(char **args) {
    CInfoPBRec pb;
    char native[PATH_CAP], stage[264];
    if (!*args || args[1] || !strcmp(*args, "-"))
        eprintf("-i requires one named text file\n");
    if (resolve_ex(*args, native, NULL, 0) || info(native, &pb) || isdir(&pb) || is_link(&pb))
        eprintf("expected an existing regular file: %s\n", *args);
    void *token = cli_replace_begin(*args, stage, sizeof stage);
    if (!token)
        edit_error(*args);
    sed_output = fopen(stage, "w");
    if (!sed_output)
        edit_error(*args);
    run();
    /* q can leave the original open. Both closes must succeed first. */
    if (file)
        ret |= fshut(file, *args);
    ret |= fshut(sed_output, *args);
    if (ret)
        cli_replace_abort(token);
    else if (cli_replace_commit(token))
        edit_error(*args);
}
