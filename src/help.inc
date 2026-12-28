/* Explicit topics preserve argument-sensitive builtins such as echo and test. */
#include "help-output.h"

#ifdef __m68k__
/* Cold pages live in the application resource fork. The handle stays
 * locked across paging and cooperative yields until the last byte is sent. */
static int resource_help(short id) {
    short prior = CurResFile();
    UseResFile(self_update_resources);
    Handle page = ResError() ? NULL : Get1Resource('CLhp', id);
    UseResFile(prior);
    if (!page) {
        errsay("help: cannot load this page\n");
        return 1;
    }
    HLock(page);
    long size = GetHandleSize(page);
    int result = 1;
    if (*page && size > 0 && !(*page)[size - 1])
        result = help_output(1, *page);
    else
        errsay("help: page unavailable\n");
    HUnlock(page);
    ReleaseResource(page);
    return result;
}

#endif

/* Keep host and Macintosh topic lookup identical. Only the Macintosh
 * loads the body from the application resource fork on demand. */
static int resident_cat(int, char **), ls_command(int, char **), resident_files(int, char **);
static int builtin_help(const char *topic) {
    char *args[] = {(char *)topic, "--help", NULL};
    if (topic && !strcmp(topic, "cat"))
        return resident_cat(2, args);
    if (topic && !strcmp(topic, "ls"))
        return ls_command(2, args);
    if (topic && (!strcmp(topic, "cp") || !strcmp(topic, "mv") || !strcmp(topic, "rm")))
        return resident_files(2, args);
#ifdef __m68k__
#define HELP_PAGE(name, id, content) {name, id},
    static const struct {
        const char *topic;
        short page;
    } pages[] = {
#else
#define HELP_BACKSLASH "\\"
#define HELP_PAGE(name, id, content) {name, content},
    static const struct {
        const char *topic, *text;
    } pages[] = {
#endif
#include "shell-help.inc"
    };
#undef HELP_PAGE
#undef HELP_BACKSLASH
    for (unsigned i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        const char *name = pages[i].topic;
        /* NULL selects the overview. An empty argument is still a lookup. */
        if (topic ? name && !strcmp(topic, name) : !name) {
#ifdef __m68k__
            return resource_help(pages[i].page);
#else
            return help_output(1, pages[i].text);
#endif
        }
    }
    errsay("help: unknown topic. Try help commands or help builtins.\n");
    return 1;
}

static int help_command(int argc, char **av) {
    if (argc > 2)
        return 2;
    if (argc == 2)
        return shell_topic(!strcmp(av[1], "--help") ? "help" : av[1]);
    return builtin_help(NULL);
}
