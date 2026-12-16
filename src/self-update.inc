#include "update/version.h"
#include "update/identity.h"
/* Local catalog inspection and updates share the on-demand repository resource.
 * Reuse the CLX validator/relocator directly on a locked native resource: no
 * installed updater dependency, extraction file, second image or idle cache.
 * Keep the resource clean; ReleaseResource discards the relocated in-memory copy. */
static int self_update_command(int argc, char **argv) {
    if (session_io && argc >= 2 && !strcmp(argv[1], "update")) {
        errsay("clarice update currently requires local input ownership\n");
        return 2;
    }
    short prior = CurResFile();
    UseResFile(self_update_resources);
    int e = ResError();
    Handle payload = NULL;
    if (!e) {
        payload = Get1Resource('CLXU', 128);
        e = ResError();
    }
    UseResFile(prior);
    if (!payload) {
        if (e == memFullErr)
            errsay("clarice: insufficient memory for built-in updater\n");
        else if (e && e != resNotFound)
            error("built-in updater", e);
        else
            errsay("clarice: built-in updater resource is missing\n");
        return 126;
    }
    HLock(payload);
    long size = GetHandleSize(payload);
    int result = 126;
    if (*payload)
        result =
            module_load_source("built-in clarice", argc, argv, 1, (unsigned char *)*payload, size);
    else
        errsay("clarice: insufficient memory for built-in updater\n");
    HUnlock(payload);
    ReleaseResource(payload);
    return result;
}

static const char local_actions[][8] = {"check",   "install", "replace", "repair",
                                        "recover", "setup",   ""};
static const char clarice_actions[][10] = {"--help", "--version", "info", "list",
                                           "verify", "update",    ""};

static int clarice_identity(int details) {
    char line[96], path[256];
#if CLARICE_IS_RELEASE
    snprintf(line, sizeof line, "Clarice %s (build %lu)\n", CLARICE_PUBLIC_VERSION,
             (unsigned long)CLARICE_UPDATE_BUILD);
#else
    snprintf(line, sizeof line, "Clarice development build %lu\n",
             (unsigned long)CLARICE_UPDATE_BUILD);
#endif
    say(line);
    if (details) {
        say("Application: ");
        say(update_application_path(path) ? "unavailable" : path);
        say("\nClarice Data: ");
        say(*root_path ? root_path : "unavailable");
        say("\n");
        app_hardware_summary(say);
        snprintf(line, sizeof line, "CLX runtime %d.%d | free heap %ld bytes\n", CLX_RUNTIME_MAJOR,
                 CLX_RUNTIME_MINOR, FreeMem());
        say(line);
    }
    return output_error ? 1 : 0;
}

/* The six file operations share the original Core implementation. Load the
 * repository resource only for its catalog reader or for update itself. */
static int clarice_command(int argc, char **av) {
    if (argc < 2)
        return builtin_help("clarice");
    if (!strcmp(av[1], "--help"))
        return argc == 2 ? builtin_help("clarice") : 2;
    if (!strcmp(av[1], "--version") || !strcmp(av[1], "info"))
        return argc == 2 ? clarice_identity(av[1][0] == 'i') : 2;
    for (int i = 0; local_actions[i][0]; i++)
        if (!strcmp(av[1], local_actions[i]))
            return appinstall_command(argc, av);
    if (!strcmp(av[1], "update") ||
        (argc == 2 && (!strcmp(av[1], "list") || !strcmp(av[1], "verify"))))
        return self_update_command(argc, av);
    errsay("usage: clarice --help\n");
    return 2;
}
