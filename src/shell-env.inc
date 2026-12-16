/* Invocation-visible shell variables. One allocation per value, no spare slots.
 * Growing replacement is staged before unlinking the old value; restoration transfers
 * owned nodes and cannot fail while unwinding an execution scope. */
enum { SH_ENV_SET = 1, SH_ENV_EXPORT = 2, SH_ENV_READONLY = 4 };
struct sh_env {
    struct sh_env *next;
    char *value;
    unsigned char flags;
    char name[];
};
static struct sh_env *sh_env;
static const char *env_get(const char *key);
/* Offset within the most recently consumed option cluster. Never retain
 * pointers into argv. A fresh shell starts at OPTIND=1 without allocating. */
static size_t sh_optoff;
#define OPTIND_UNSET ((size_t)-1)

/* Scopes and session switches save the mask, never a stale window size. */
static const char *const default_names[] = {"HOME", "PWD", "TERM", "COLUMNS", "LINES"};
enum { DEFAULT_TERM = 2, DEFAULT_COUNT = sizeof default_names / sizeof default_names[0] };
static int sh_env_defaults = (1 << DEFAULT_COUNT) - 1;

static int env_default_mask(const char *name) {
    for (int i = 0; i < DEFAULT_COUNT; ++i)
        if (*name == *default_names[i] && !strcmp(name, default_names[i]))
            return 1 << i;
    return 0;
}

static int env_terminal_default(const char *name) {
    return sh_env_defaults & env_default_mask(name) & ~((1 << DEFAULT_TERM) - 1);
}

static struct sh_env *env_find(struct sh_env *list, const char *name) {
    for (; list; list = list->next)
        if (!strcmp(list->name, name))
            return list;
    return 0;
}

static int env_readonly(const char *name) {
    struct sh_env *e = env_find(sh_env, name);
    return e && (e->flags & SH_ENV_READONLY);
}

static int env_name(const char *s, size_t n) {
    if (!n)
        return 0;
    for (size_t i = 0; i < n; i++)
        if (!(isalnum((unsigned char)s[i]) || s[i] == '_') || (!i && isdigit((unsigned char)s[i])))
            return 0;
    return 1;
}

static struct sh_env *env_new(const char *name, size_t n, const char *value) {
    size_t v = strlen(value);
    struct sh_env *e;
    if (!env_name(name, n) || n > (size_t)-1 - sizeof *e - 2 || v > (size_t)-1 - sizeof *e - n - 2)
        return 0;
    e = malloc(sizeof *e + n + v + 2);
    if (!e)
        return 0;
    e->next = 0;
    e->flags = SH_ENV_SET;
    memcpy(e->name, name, n);
    e->name[n] = 0;
    e->value = e->name + n + 1;
    memcpy(e->value, value, v + 1);
    return e;
}

static struct sh_env *env_take(struct sh_env **list, const char *name) {
    while (*list) {
        struct sh_env *e = *list;
        if (!strcmp(e->name, name)) {
            *list = e->next;
            e->next = 0;
            return e;
        }
        list = &e->next;
    }
    return 0;
}

static void env_put(struct sh_env **list, struct sh_env *e) {
    struct sh_env *old = env_take(list, e->name);
    if (list == &sh_env && !strcmp(e->name, "OPTIND"))
        sh_optoff = 0;
    if (old)
        e->flags |= old->flags & SH_ENV_EXPORT;
    free(old);
    e->next = *list;
    *list = e;
}

static void env_free(struct sh_env *list) {
    while (list) {
        struct sh_env *next = list->next;
        free(list);
        list = next;
    }
}

static int env_clone(struct sh_env *list, struct sh_env **out) {
    struct sh_env **tail = out;
    *out = 0;
    for (; list; list = list->next) {
        *tail = env_new(list->name, strlen(list->name), list->value);
        if (!*tail) {
            env_free(*out);
            *out = 0;
            return -1;
        }
        (*tail)->flags = list->flags;
        tail = &(*tail)->next;
    }
    return 0;
}

static int env_assign(const char *name, const char *value) {
    struct sh_env **link = &sh_env;
    while (*link && strcmp((*link)->name, name))
        link = &(*link)->next;
    struct sh_env *e = *link;
    if (e && (e->flags & SH_ENV_READONLY))
        return -2;
    /* Reuse equal-sized values only: shrinking must release the old allocation
    rather than retaining a former large value. memmove permits self-assignment.
    Keep the existing most-recent-assignment order and export attribute. */
    if (e && strlen(value) == strlen(e->value)) {
        if (!strcmp(name, "OPTIND"))
            sh_optoff = 0;
        memmove(e->value, value, strlen(value) + 1);
        e->flags |= SH_ENV_SET;
        *link = e->next;
        e->next = sh_env;
        sh_env = e;
        return 0;
    }
    e = env_new(name, strlen(name), value);
    if (!e)
        return -1;
    if (env_terminal_default(name))
        e->flags |= SH_ENV_EXPORT;
    env_put(&sh_env, e);
    return 0;
}

static int env_declare(const char *s, int attr) {
    const char *eq = strchr(s, '=');
    size_t n = eq ? (size_t)(eq - s) : strlen(s);
    if (!env_name(s, n))
        return -1;
    struct sh_env *e;
    if (!eq && (e = env_find(sh_env, s))) {
        e->flags |= attr;
        return 0;
    }
    /* A bare export must not freeze the current dimensions. A readonly
     * declaration captures a dynamic default at declaration time. */
    int terminal = !eq && env_terminal_default(s);
    if (terminal && attr == SH_ENV_EXPORT)
        return 0;
    int present = eq || terminal || !strcmp(s, "HOME") || !strcmp(s, "PWD") ||
                  (!strcmp(s, "OPTIND") && sh_optoff != OPTIND_UNSET);
    e = env_new(s, n, eq ? eq + 1 : present ? env_get(s) : "");
    if (!e)
        return -1;
    if (eq && env_readonly(e->name)) {
        free(e);
        return -2;
    }
    e->flags = attr | (present ? SH_ENV_SET : 0) | (terminal ? SH_ENV_EXPORT : 0);
    env_put(&sh_env, e);
    return 0;
}

static int env_set(const char *s) {
    return env_declare(s, SH_ENV_EXPORT);
}
