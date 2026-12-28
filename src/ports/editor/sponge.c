/* Adapted from sbase sponge.c, c546c3a5724c81cee9a11d816a38ccdf17472129.
 * See LICENSE. Clarice keeps an HFS stage rather than unlinking an open file. */
#include "compat.h"
#include "safe-save.h"
void *begin_checked(const char *, char *, unsigned long);
int finish_checked(void *);

static int pump(FILE *in, FILE *out) {
    unsigned char buf[2048];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in))) {
        port_poll();
        if (fwrite(buf, 1, n, out) != n)
            return 1;
    }
    return ferror(in) || ferror(out);
}

int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        puts(
            "Usage: sponge [-a] [file]\nCopy input to a staged file, then replace. -a appends.\nUse cat file | sponge file. Open destinations are refused.\nCheck producer errors separately. Without a file, copy to stdout.");
        return 0;
    }
    int append = argc > 1 && !strcmp(argv[1], "-a");
    if (argc == 1 || (argc == 2 && !strcmp(argv[1], "-")))
        return pump(stdin, stdout) || fflush(stdout);
    if (argc != 2 + append || argv[1 + append][0] == '-')
        return 2;
    const char *name = argv[1 + append];
    char path[264];
    void *token = begin_checked(name, path, sizeof path);
    if (!token) {
        fputs("sponge: cannot stage output. Check for open files.\n", stderr);
        return 1;
    }
    FILE *out = fopen(path, "w");
    int failed = !out;
    if (out && append) {
        FILE *old = fopen(name, "r");
        if (old) {
            failed = pump(old, out);
            if (fclose(old))
                failed = 1;
        } else if (errno != ENOENT)
            failed = 1;
    }
    if (!failed)
        failed = pump(stdin, out);
    if (out && fclose(out))
        failed = 1;
    if (failed) {
        cli_replace_abort(token);
        return 1;
    }
    port_poll();
    return finish_checked(token) != 0;
}
