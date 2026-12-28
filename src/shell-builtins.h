#pragma once
/* A compact shared registry, also used by ls. No runtime directory or handles.
 * Special commands retain prefix assignments. Early commands also precede functions. */
enum { BUILTIN_NORMAL = 1, BUILTIN_PATH, BUILTIN_EARLY, BUILTIN_SPECIAL };
static const struct {
    const char *name;
    unsigned char rank;
} builtins[] = {
    {".", BUILTIN_SPECIAL},
    {":", BUILTIN_SPECIAL},
    {"[", BUILTIN_EARLY},
    {"alias", BUILTIN_NORMAL},
    {"appinstall", BUILTIN_NORMAL},
    {"break", BUILTIN_SPECIAL},
    {"builtin", BUILTIN_EARLY},
    {"cat", BUILTIN_PATH},
    {"cd", BUILTIN_NORMAL},
    {"checks", BUILTIN_NORMAL},
    {"choose", BUILTIN_NORMAL},
    {"clarice", BUILTIN_NORMAL},
    {"clear", BUILTIN_NORMAL},
    {"command", BUILTIN_EARLY},
    {"confirm", BUILTIN_NORMAL},
    {"continue", BUILTIN_SPECIAL},
    {"cp", BUILTIN_PATH},
    {"echo", BUILTIN_NORMAL},
    {"eject", BUILTIN_NORMAL},
    {"env", BUILTIN_EARLY},
    {"eval", BUILTIN_SPECIAL},
    {"exec", BUILTIN_SPECIAL},
    {"exit", BUILTIN_SPECIAL},
    {"export", BUILTIN_SPECIAL},
    {"false", BUILTIN_EARLY},
    {"getopts", BUILTIN_EARLY},
    {"help", BUILTIN_NORMAL},
    {"history", BUILTIN_NORMAL},
    {"ls", BUILTIN_PATH},
    {"mv", BUILTIN_PATH},
    {"open", BUILTIN_NORMAL},
    {"pbcopy", BUILTIN_NORMAL},
    {"pbpaste", BUILTIN_NORMAL},
    {"prefs", BUILTIN_NORMAL},
    {"printf", BUILTIN_EARLY},
    {"prompt", BUILTIN_NORMAL},
    {"pwd", BUILTIN_NORMAL},
    {"read", BUILTIN_EARLY},
    {"readonly", BUILTIN_SPECIAL},
    {"remote", BUILTIN_NORMAL},
    {"reset", BUILTIN_NORMAL},
    {"return", BUILTIN_SPECIAL},
    {"rm", BUILTIN_PATH},
    {"scrollbench", BUILTIN_NORMAL},
    {"selftest", BUILTIN_NORMAL},
    {"set", BUILTIN_SPECIAL},
    {"sh", BUILTIN_EARLY},
    {"shift", BUILTIN_SPECIAL},
    {"status", BUILTIN_NORMAL},
    {"stty", BUILTIN_NORMAL},
    {"system-info", BUILTIN_NORMAL},
    {"test", BUILTIN_EARLY},
    {"time", BUILTIN_EARLY},
    {"tput", BUILTIN_NORMAL},
    {"trap", BUILTIN_SPECIAL},
    {"true", BUILTIN_EARLY},
    {"tty", BUILTIN_NORMAL},
    {"type", BUILTIN_NORMAL},
    {"umount", BUILTIN_NORMAL},
    {"unalias", BUILTIN_NORMAL},
    {"unset", BUILTIN_SPECIAL},
    {"which", BUILTIN_NORMAL},
    {"", 0},
};
static int builtin_rank(const char *name) {
    for (int i = 0; builtins[i].name[0]; i++)
        if (*name == builtins[i].name[0] && !strcmp(name, builtins[i].name))
            return builtins[i].rank;
    return 0;
}
static int builtin_directory(const char *path) {
    return !strcmp(path, "/builtin") || !strcmp(path, "/builtin/");
}
