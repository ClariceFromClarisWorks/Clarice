/* Clarice shell execution adapter. The parser/AST in vendor/mrsh is MIT
 * licensed, copyright 2018 emersion. This adapter is original project code.
 * Adapter storage grows on demand; parser/stack safeguards remain explicit. */
#include <mrsh/parser.h>
#include <mrsh/buffer.h>
#include <mrsh/arithm.h>
#include <limits.h>
#define SH_DEPTH 16
/* sh_flow steers the enclosing loop, call or script. sh_flow_status carries
 * the separate shell result. Exit, errors and cancellation all use SH_STOP. */
enum { SH_NORMAL, SH_BREAK, SH_CONTINUE, SH_RETURN, SH_STOP };
static int sh_source_depth, sh_depth, sh_flow, sh_flow_status, sh_loop, sh_functions_active;
enum {
    SH_NOGLOB = 1,
    SH_NOUNSET = 2,
    SH_NOCLOBBER = 4,
    SH_ERREXIT = 8,
    SH_XTRACE = 16,
    /* Internal: a condition consumes this command's status. This bit follows
     * functions and groups but is cleared by a fresh sh. */
    SH_TESTED = 32
};
static unsigned char sh_options;
static struct sh_env *sh_aliases;
static int sh_argc = 1;
static unsigned long sh_substitutions;
static int sh_substatus;
static char *sh_owned_args;
static char *sh_initial_argv[] = {"sh", 0};
static char **sh_argv = sh_initial_argv;
struct sh_function {
    struct sh_function *next;
    struct mrsh_command *body;
    char name[1];
};
static struct sh_function *sh_functions;
static void sh_functions_free(struct sh_function *f) {
    while (f) {
        struct sh_function *next = f->next;
        mrsh_command_destroy(f->body);
        free(f);
        f = next;
    }
}

static struct sh_function *sh_function_new(const char *name, const struct mrsh_command *body) {
    size_t len = strlen(name);
    if (len > (size_t)-1 - sizeof(struct sh_function))
        return 0;
    struct sh_function *f = malloc(sizeof *f + len);
    if (!f)
        return 0;
    f->body = mrsh_command_copy(body);
    if (!f->body) {
        free(f);
        return 0;
    }
    f->next = 0;
    strcpy(f->name, name);
    return f;
}

static int sh_functions_clone(struct sh_function *src, struct sh_function **out) {
    struct sh_function **tail = out;
    *out = 0;
    for (; src; src = src->next) {
        struct sh_function *f = sh_function_new(src->name, src->body);
        if (!f) {
            sh_functions_free(*out);
            *out = 0;
            return -1;
        }
        *tail = f;
        tail = &f->next;
    }
    return 0;
}

static int sh_array(struct mrsh_array *a);
static int sh_command(struct mrsh_command *cmd);
static int sh_command_body(struct mrsh_command *cmd);
static int sh_source_input(const char *source, struct mrsh_buffer *file);
static int sh_source(const char *source) {
    return sh_source_input(source, NULL);
}
static int sh_fail(const char *s) {
    errsay("sh: ");
    errsay(s);
    errsay("\n");
    return 2;
}

/* A fatal error ends the current script through the same cleanup as exit.
 * Ordinary nonzero command statuses remain available to &&, || and tests. */
static int sh_stop_script(int status) {
    if (script_depth) {
        sh_flow = SH_STOP;
        sh_flow_status = status;
    }
    return status;
}

/* A condition which could not be built has no true/false result. Stop
 * this source before a loop tail, else or || branch can run by mistake.
 * The prompt also evaluates compound commands outside script_depth. */
static int sh_no_memory(void) {
    sh_flow = SH_STOP;
    sh_flow_status = 2;
    return sh_fail("out of memory preparing command");
}

static int sh_set(const char *name, const char *value) {
    int rc = env_assign(name, value);
    if (rc == -2)
        return sh_stop_script(sh_fail("readonly variable"));
    return rc ? sh_stop_script(sh_fail("invalid variable name or out of memory")) : 0;
}

/* A child can exit 130 without a keyboard or session interrupt. Only a
 * pending cancellation must also stop its caller, pipeline and &&/|| list. */
static int sh_cancelled(int rc) {
    if (rc != 130 || !app_yield())
        return 0;
    sh_flow = SH_STOP;
    sh_flow_status = 130;
    return 1;
}

static int sh_position_index(const char *name) {
    unsigned int n = 0;
    if (!*name)
        return -1;
    for (; *name; name++) {
        unsigned char c = *name;
        if (c < '0' || c > '9' || n > ((unsigned int)INT_MAX - (c - '0')) / 10)
            return -1;
        n = n * 10 + c - '0';
    }
    return (int)n;
}

/* Parse before changing arguments or control flow. atoi accepts partial input
 * and cannot report overflow; signed status values retain the native int range. */
static int sh_integer(const char *text, int *value) {
    int negative = *text == '-';
    if (*text == '-' || *text == '+')
        text++;
    if (!*text)
        return 0;
    unsigned int number = 0;
    unsigned int limit = (unsigned int)INT_MAX + (negative ? 1u : 0u);
    for (; *text; text++) {
        unsigned char c = *text;
        if (c < '0' || c > '9' || number > (limit - (c - '0')) / 10)
            return 0;
        number = number * 10 + c - '0';
    }
    /* Form INT_MIN without either an overflowing signed cast or negation. */
    *value = negative && number ? -(int)(number - 1) - 1 : (int)number;
    return 1;
}

static const char *sh_get(const char *name, char *num) {
    if (!strcmp(name, "?")) {
        snprintf(num, 32, "%d", shell_status);
        return num;
    }
    if (!strcmp(name, "#")) {
        snprintf(num, 32, "%d", sh_argc - 1);
        return num;
    }
    if (*name == '-') {
        char *end = num;
        if (sh_options & SH_ERREXIT)
            *end++ = 'e';
        if (sh_options & SH_NOGLOB)
            *end++ = 'f';
        if (sh_options & SH_NOUNSET)
            *end++ = 'u';
        if (sh_options & SH_XTRACE)
            *end++ = 'x';
        if (sh_options & SH_NOCLOBBER)
            *end++ = 'C';
        *end = 0;
        return num;
    }
    if (isdigit((unsigned char)name[0])) {
        int i = sh_position_index(name);
        return i >= 0 && i < sh_argc ? sh_argv[i] : "";
    }
    return env_get(name);
}

static int sh_isset(const char *name) {
    if (!strcmp(name, "HOME") || !strcmp(name, "PWD") || !strcmp(name, "?") || !strcmp(name, "#") ||
        !strcmp(name, "-"))
        return 1;
    if (isdigit((unsigned char)*name))
        return sh_position_index(name) >= 0 && sh_position_index(name) < sh_argc;
    struct sh_env *e = env_find(sh_env, name);
    return e ? (e->flags & SH_ENV_SET)
             : env_terminal_default(name) != 0 ||
                   (!strcmp(name, "OPTIND") && sh_optoff != OPTIND_UNSET);
}
/* A single owned block stores positional pointers and strings. */
static char *sh_positions_copy(int n, char **v, char ***out) {
    size_t bytes;
    if (n < 1 || (size_t)n > ((size_t)-1 / sizeof(char *)) - 1)
        return 0;
    bytes = ((size_t)n + 1) * sizeof(char *);
    for (int i = 0; i < n; i++) {
        size_t len = strlen(v[i]) + 1;
        if (len > (size_t)-1 - bytes)
            return 0;
        bytes += len;
    }
    char *storage = malloc(bytes);
    if (!storage)
        return 0;
    char **args = (char **)storage;
    char *p = storage + ((size_t)n + 1) * sizeof(char *);
    for (int i = 0; i < n; i++) {
        size_t len = strlen(v[i]) + 1;
        args[i] = p;
        memcpy(p, v[i], len);
        p += len;
    }
    args[n] = 0;
    *out = args;
    return storage;
}

static int sh_positions(int n, char **v) {
    char **args;
    char *storage = sh_positions_copy(n, v, &args);
    if (!storage)
        return sh_no_memory();
    free(sh_owned_args);
    sh_owned_args = storage;
    sh_argv = args;
    sh_argc = n;
    return 0;
}

/* Return the end of a complete bracket expression. A missing closing
 * bracket makes the opening bracket literal. Keep quoted '-' and ']' literal. */
static const char *sh_bracket(const char *p, unsigned char c, int *matched) {
    int invert = *p == '!' || *p == '^';
    if (invert)
        p++;
    int found = 0;
    do {
        if (!*p)
            return NULL;
        if (*p == '\\' && p[1])
            p++;
        unsigned char low = *p++, high = low;
        if (*p == '-' && p[1] && p[1] != ']') {
            p++;
            if (*p == '\\' && p[1])
                p++;
            high = *p++;
        }
        if (c >= low && c <= high)
            found = 1;
    } while (*p != ']');
    *matched = found != invert;
    return p + 1;
}

static int sh_pattern(const char *p, const char *s) {
    const char *star = NULL, *retry = NULL;
    while (*s) {
        if (*p == '*') {
            while (*p == '*')
                p++;
            if (!*p)
                return 1;
            star = p;
            retry = s;
            continue;
        }
        int matched = 0;
        const char *next = NULL;
        if (*p == '[')
            next = sh_bracket(p + 1, (unsigned char)*s, &matched);
        if (!next) {
            if (*p == '?')
                matched = 1;
            else {
                if (*p == '\\' && p[1])
                    p++;
                matched = *p == *s;
            }
            next = p + 1;
        }
        if (matched) {
            p = next;
            s++;
        } else if (star) {
            p = star;
            s = ++retry;
        } else
            return 0;
    }
    while (*p == '*')
        p++;
    return !*p;
}
/* Aliases share the native file mark. Only the original open owns a close,
 * including when a nested exec saves a reference beyond the opening command. */
struct sh_open {
    struct sh_open *next;
    short ref;
    unsigned char name[]; /* Pascal path only for a here-document. */
};
struct sh_fd_frame {
    struct sh_fd_frame *outer;
    unsigned mask;
    short saved[10];
};
struct sh_fd_state {
    struct sh_open *owned;
    struct sh_fd_frame *frame;
    short extra[7];
};
static struct sh_fd_state sh_files = {.extra = {-2, -2, -2, -2, -2, -2, -2}};

static short *sh_fd(int n) {
    return n == 0   ? &input_ref
           : n == 1 ? &output_ref
           : n == 2 ? &error_ref
                    : &sh_files.extra[n - 3];
}

static void sh_fd_push(struct sh_fd_frame *f, unsigned mask) {
    f->outer = sh_files.frame;
    f->mask = mask;
    for (int i = 0; i < 10; i++)
        f->saved[i] = *sh_fd(i);
    sh_files.frame = f;
}

/* Include suspended bindings, even if an inner command closed or reused
 * every visible descriptor for this reference. */
static int sh_fd_used(short ref) {
    for (int i = 0; i < 10; i++)
        if (*sh_fd(i) == ref)
            return 1;
    for (struct sh_fd_frame *f = sh_files.frame; f; f = f->outer)
        for (int i = 0; i < 10; i++)
            if ((f->mask & (1U << i)) && f->saved[i] == ref)
                return 1;
    return 0;
}

/* Restore only the slots redirected by this command. Rollback needs no
 * allocation. A child shell, unlike a brace group, restores every slot. */
static int sh_fd_pop(struct sh_fd_frame *f, int rc) {
    for (int i = 0; i < 10; i++)
        if (f->mask & (1U << i))
            *sh_fd(i) = f->saved[i];
    sh_files.frame = f->outer;
    struct sh_open **link = &sh_files.owned;
    while (*link) {
        struct sh_open *p = *link;
        if (sh_fd_used(p->ref)) {
            link = &p->next;
            continue;
        }
        *link = p->next;
        int code = vstream_code(p->ref);
        if (code >= SERIAL_STREAM_FIRST && code < SYS_FIRST && app_yield())
            rc = 130;
        int e = code >= SYS_FIRST             ? sys_close(code)
                : code >= SERIAL_STREAM_FIRST ? serial_stream_close(code)
                : code                        ? 0
                                              : FSClose(p->ref);
        if (p->name[0] && HDelete(0, 0, p->name))
            e = 1;
        free(p);
        if (e && !rc)
            rc = 1;
    }
    return rc;
}

struct sh_saved {
    struct sh_fd_frame files;
    struct sh_saved *saved_next;
    int session_exit;
    char *traps[2];
    unsigned char prefix, remote;
    struct sh_env *env, *aliases;
    char *args;
    char **argv;
    int argc, env_defaults;
    size_t optoff;
    unsigned char options;
    char cwd[PATH_CAP];
    char unixdir[PATH_CAP];
    struct sh_function *functions;
};
/* Each saved scope owns copies of the outer environment, arguments and
 * function bodies. Restore transfers those copies back without allocating;
 * error/cancellation unwinding must not depend on finding more memory. */
static struct sh_saved *sh_saved_frames;
static struct sh_saved *sh_save(void) {
    if (!native_heap_room(0, 65536L, 1))
        return 0;
    struct sh_saved *s = malloc(sizeof *s);
    if (!s)
        return 0;
    if (env_clone(sh_env, &s->env)) {
        free(s);
        return 0;
    }
    s->env_defaults = sh_env_defaults;
    s->optoff = sh_optoff;
    s->options = sh_options;
    s->argc = sh_argc;
    s->args = sh_positions_copy(sh_argc, sh_argv, &s->argv);
    if (!s->args) {
        env_free(s->env);
        free(s);
        return 0;
    }
    strcpy(s->cwd, shell_cwd);
    strcpy(s->unixdir, unix_cwd);
    if (!native_heap_room(0, 65536L, 1)) {
        env_free(s->env);
        free(s->args);
        free(s);
        return 0;
    }
    s->session_exit = session_exit_requested;
    if (sh_functions_clone(sh_functions, &s->functions)) {
        env_free(s->env);
        free(s->args);
        free(s);
        return 0;
    }
    if (env_clone(sh_aliases, &s->aliases)) {
        sh_functions_free(s->functions);
        env_free(s->env);
        free(s->args);
        free(s);
        return 0;
    }
    s->traps[0] = s->traps[1] = NULL;
    s->prefix = 0;
    s->remote = session_io != NULL;
    sh_fd_push(&s->files, ~0U);
    s->saved_next = sh_saved_frames;
    sh_saved_frames = s;
    return s;
}

/* Saved scopes own cloned environment/argument/function state until restoration.
 * Restore on error and cancellation too: an invocation must not leak its local
 * variables or positional arguments into the caller's next command. */
static int sh_restore(struct sh_saved *s, int rc) {
    rc = sh_fd_pop(&s->files, rc);
    sh_saved_frames = s->saved_next;
    free(s->traps[0]);
    free(s->traps[1]);
    session_exit_requested = s->session_exit;
    sh_env_defaults = s->env_defaults;
    sh_optoff = s->optoff;
    sh_options = s->options;
    env_free(sh_aliases);
    sh_aliases = s->aliases;
    env_free(sh_env);
    sh_env = s->env;
    free(sh_owned_args);
    sh_owned_args = s->args;
    sh_argv = s->argv;
    sh_argc = s->argc;
    strcpy(shell_cwd, s->cwd);
    strcpy(unix_cwd, s->unixdir);
    sh_functions_free(sh_functions);
    sh_functions = s->functions;
    free(s);
    return rc;
}

enum { SH_EXIT, SH_INT };

/* Child shells start with no actions. Dot scripts and functions use their
 * caller's actions. Detach each action before parsing so it may reset or
 * replace itself without freeing the active source or running twice. */
static int sh_finish_traps(int rc) {
    struct sh_saved *s = sh_saved_frames;
    if (!s->traps[SH_EXIT] && !s->traps[SH_INT])
        return rc;
    int interrupted = app_trap_interrupt(1);
    if (interrupted)
        rc = 130;
    for (int i = interrupted ? SH_INT : SH_EXIT; i >= SH_EXIT; i--) {
        char *action = s->traps[i];
        if (!action)
            continue;
        s->traps[i] = NULL;
        sh_flow = SH_NORMAL;
        shell_status = rc;
        sh_source(action);
        free(action);
        if (!interrupted && sh_flow == SH_STOP)
            rc = sh_flow_status;
    }
    if (interrupted)
        app_trap_interrupt(0);
    return rc;
}

static unsigned long sh_temp_serial;
static int sh_temp(short *ref, unsigned char *name) {
    char path[PATH_CAP];
    CInfoPBRec folder;
    short volume = 0;
    long parent = 0;
    /* Keep the complete path for cleanup after the producer yields.
       Only the immediate create and open share this directory lookup. */
    int prefix = snprintf(path, sizeof path, "%.220stmp", root_path);
    if (prefix < 0 || prefix > 223)
        return bdNamErr;
    if (!info(path, &folder) && (folder.hFileInfo.ioFlAttrib & 16) &&
        folder.dirInfo.ioVRefNum < 0 && folder.dirInfo.ioDrDirID >= 2) {
        volume = folder.dirInfo.ioVRefNum;
        parent = folder.dirInfo.ioDrDirID;
    }
    for (int i = 0; i < 100; i++) {
        snprintf(path + prefix, sizeof path - prefix, ":clarice-pipe-%lu", ++sh_temp_serial);
        pstr(name, volume ? path + prefix + 1 : path);
        int e = HCreate(volume, parent, name, 'CLRC', 'TEXT');
        if (!e) {
            e = HOpen(volume, parent, name, fsRdWrPerm, ref);
            if (e)
                HDelete(volume, parent, name);
            else if (volume)
                pstr(name, path);
            return e;
        }
        if (e != dupFNErr)
            return e;
    }
    return dupFNErr;
}

static void sh_temp_close(short ref, unsigned char *name) {
    if (ref >= 0)
        FSClose(ref);
    HDelete(0, 0, name);
}

/* Stop this source through normal flow cleanup, without logging out. */
static int sh_unset_error(const char *name) {
    sh_flow = SH_STOP;
    sh_flow_status = 2;
    errsay("sh: ");
    errsay(name);
    errsay(": parameter not set\n");
    return 2;
}
static int sh_arith(struct mrsh_arithm_expr *e, long *v) {
    long a, b;
    char num[32];
    if (!e)
        return 0;
    switch (e->type) {
        case MRSH_ARITHM_LITERAL:
            *v = ((struct mrsh_arithm_literal *)e)->value;
            return 1;
        case MRSH_ARITHM_VARIABLE: {
            const char *name = ((struct mrsh_arithm_variable *)e)->name;
            if ((sh_options & SH_NOUNSET) && !sh_isset(name)) {
                sh_unset_error(name);
                return 0;
            }
            *v = strtol(env_get(name), 0, 0);
            return 1;
        }
        case MRSH_ARITHM_UNOP: {
            struct mrsh_arithm_unop *u = (void *)e;
            if (!sh_arith(u->body, &a))
                return 0;
            *v = u->type == MRSH_ARITHM_UNOP_PLUS    ? a
                 : u->type == MRSH_ARITHM_UNOP_MINUS ? (long)(0UL - (unsigned long)a)
                 : u->type == MRSH_ARITHM_UNOP_TILDE ? ~a
                                                     : !a;
            return 1;
        }
        case MRSH_ARITHM_COND: {
            struct mrsh_arithm_cond *c = (void *)e;
            return sh_arith(c->condition, &a) && sh_arith(a ? c->body : c->else_part, v);
        }
        case MRSH_ARITHM_ASSIGN: {
            struct mrsh_arithm_assign *x = (void *)e;
            if (x->op != MRSH_ARITHM_ASSIGN_NONE)
                return 0;
            if (!sh_arith(x->value, v))
                return 0;
            snprintf(num, sizeof num, "%ld", *v);
            return !sh_set(x->name, num);
        }
        case MRSH_ARITHM_BINOP: {
            struct mrsh_arithm_binop *x = (void *)e;
            if (!sh_arith(x->left, &a))
                return 0;
            if (x->type == MRSH_ARITHM_BINOP_DAND && !a) {
                *v = 0;
                return 1;
            }
            if (x->type == MRSH_ARITHM_BINOP_DOR && a) {
                *v = 1;
                return 1;
            }
            if (!sh_arith(x->right, &b))
                return 0;
            switch (x->type) {
                case MRSH_ARITHM_BINOP_ASTERISK:
                    *v = (unsigned long)a * (unsigned long)b;
                    break;
                case MRSH_ARITHM_BINOP_SLASH:
                    if (!b || (a == (-2147483647L - 1) && b == -1))
                        return 0;
                    *v = a / b;
                    break;
                case MRSH_ARITHM_BINOP_PERCENT:
                    if (!b || (a == (-2147483647L - 1) && b == -1))
                        return 0;
                    *v = a % b;
                    break;
                case MRSH_ARITHM_BINOP_PLUS:
                    *v = (unsigned long)a + (unsigned long)b;
                    break;
                case MRSH_ARITHM_BINOP_MINUS:
                    *v = (unsigned long)a - (unsigned long)b;
                    break;
                case MRSH_ARITHM_BINOP_DLESS:
                    if (b < 0 || b > 31)
                        return 0;
                    *v = (unsigned long)a << b;
                    break;
                case MRSH_ARITHM_BINOP_DGREAT:
                    if (b < 0 || b > 31)
                        return 0;
                    *v = a >> b;
                    break;
                case MRSH_ARITHM_BINOP_LESS:
                    *v = a < b;
                    break;
                case MRSH_ARITHM_BINOP_LESSEQ:
                    *v = a <= b;
                    break;
                case MRSH_ARITHM_BINOP_GREAT:
                    *v = a > b;
                    break;
                case MRSH_ARITHM_BINOP_GREATEQ:
                    *v = a >= b;
                    break;
                case MRSH_ARITHM_BINOP_DEQ:
                    *v = a == b;
                    break;
                case MRSH_ARITHM_BINOP_BANGEQ:
                    *v = a != b;
                    break;
                case MRSH_ARITHM_BINOP_AND:
                    *v = a & b;
                    break;
                case MRSH_ARITHM_BINOP_OR:
                    *v = a | b;
                    break;
                case MRSH_ARITHM_BINOP_CIRC:
                    *v = a ^ b;
                    break;
                case MRSH_ARITHM_BINOP_DAND:
                    *v = !!b;
                    break;
                case MRSH_ARITHM_BINOP_DOR:
                    *v = !!b;
                    break;
            }
            return 1;
        }
    }
    return 0;
}
/* Each byte carries quoting/field-splitting information until arguments form. */
struct sh_word {
    char *text;
    unsigned char *mode;
    int used, quoted, quote_end;
    size_t cap;
    char small[64];
    unsigned char flags[64];
};
static struct sh_word *sh_word_new(void) {
    struct sh_word *w = calloc(1, sizeof *w);
    if (w) {
        w->quote_end = -1;
        w->text = w->small;
        w->mode = w->flags;
        w->cap = sizeof w->small;
    }
    return w;
}

static void sh_word_reset(struct sh_word *w) {
    w->used = w->quoted = 0;
    w->quote_end = -1;
    w->text[0] = 0;
}

static void sh_word_free(struct sh_word *w) {
    if (w) {
        if (w->text != w->small)
            free(w->text);
        free(w);
    }
}

static int sh_append(struct sh_word *w, const char *s, int mode) {
    size_t n = strlen(s), need;
    if (n > (size_t)INT_MAX - 1 - (size_t)w->used)
        return sh_fail("expanded word too large");
    need = (size_t)w->used + n + 1;
    if (need > w->cap) {
        size_t cap = w->cap + w->cap / 2;
        if (cap < w->cap || cap < need)
            cap = need;
        if (cap > (size_t)-1 / 2)
            return sh_fail("expanded word too large");
        char *p = malloc(cap * 2);
        if (!p)
            return sh_no_memory();
        memcpy(p, w->text, w->used);
        memcpy(p + cap, w->mode, w->used);
        if (w->text != w->small)
            free(w->text);
        w->text = p;
        w->mode = (unsigned char *)p + cap;
        w->cap = cap;
    }
    memcpy(w->text + w->used, s, n);
    memset(w->mode + w->used, mode, n);
    w->used += (int)n;
    w->text[w->used] = 0;
    if (mode == 1) {
        w->quoted = 1;
        w->quote_end = w->used;
    }
    return 0;
}
/* Preserve lexical quoting when passing expanded words to the matcher. */
static int sh_quote_pattern(struct sh_word *w) {
    struct sh_word *p = sh_word_new();
    if (!p)
        return sh_no_memory();
    int rc = 0;
    for (int i = 0; !rc && i < w->used; i++) {
        char c[2] = {w->text[i], 0};
        if (w->mode[i] == 1 && strchr("*?[\\-", c[0]))
            rc = sh_append(p, "\\", 0);
        if (!rc)
            rc = sh_append(p, c, 0);
    }
    if (!rc) {
        sh_word_reset(w);
        rc = sh_append(w, p->text, 0);
    }
    sh_word_free(p);
    return rc;
}

static int sh_word(struct mrsh_word *node, struct sh_word *w, int quoted) {
    size_t i;
    char num[32];
    if (!node)
        return 0;
    switch (node->type) {
        case MRSH_WORD_STRING: {
            struct mrsh_word_string *s = (void *)node;
            return sh_append(w, s->str, quoted || s->single_quoted ? 1 : 0);
        }
        case MRSH_WORD_LIST: {
            struct mrsh_word_list *l = (void *)node;
            if (l->double_quoted)
                w->quoted = 1;
            for (i = 0; i < l->children.len; i++) {
                int rc = sh_word(l->children.data[i], w, quoted || l->double_quoted);
                if (rc)
                    return rc;
            }
            return 0;
        }
        case MRSH_WORD_PARAMETER: {
            struct mrsh_word_parameter *p = (void *)node;
            char *stable = 0;
            struct sh_word *arg;
            if (!strcmp(p->name, "@") || !strcmp(p->name, "*")) {
                if (p->op != MRSH_PARAM_NONE)
                    return sh_fail("parameter operation on $@/$* unsupported");
                for (i = 1; i < (size_t)sh_argc; i++) {
                    char sep[2] = {' ', 0};
                    if (quoted)
                        sep[0] = sh_isset("IFS") ? env_get("IFS")[0] : ' ';
                    if (i > 1 && sh_append(w, sep, quoted ? 1 : 2))
                        return 2;
                    if (sh_append(w, sh_argv[i], quoted ? 1 : 2))
                        return 2;
                }
                return 0;
            }
            const char *value = sh_get(p->name, num);
            if (p->op == MRSH_PARAM_NONE && !(sh_options & SH_NOUNSET))
                return sh_append(w, value, quoted ? 1 : 2);
            int unset = !sh_isset(p->name) || (p->colon && !*value);
            if (unset && (sh_options & SH_NOUNSET) && p->op != MRSH_PARAM_MINUS &&
                p->op != MRSH_PARAM_PLUS && p->op != MRSH_PARAM_EQUAL && p->op != MRSH_PARAM_QMARK)
                return sh_unset_error(p->name);
            if (p->op == MRSH_PARAM_LEADING_HASH) {
                snprintf(num, sizeof num, "%lu", (unsigned long)strlen(value));
                value = num;
            }
            if (p->op == MRSH_PARAM_NONE || p->op == MRSH_PARAM_LEADING_HASH)
                return sh_append(w, value, quoted ? 1 : 2);
            if (p->op == MRSH_PARAM_MINUS && !unset)
                return sh_append(w, value, quoted ? 1 : 2);
            if (p->op == MRSH_PARAM_EQUAL && !unset)
                return sh_append(w, value, quoted ? 1 : 2);
            if (p->op == MRSH_PARAM_QMARK && !unset)
                return sh_append(w, value, quoted ? 1 : 2);
            if (p->op == MRSH_PARAM_PLUS && unset)
                return 0;
            stable = malloc(strlen(value) + 1);
            if (!stable)
                return sh_no_memory();
            strcpy(stable, value);
            value = stable;
            arg = sh_word_new();
            if (!arg) {
                free(stable);
                return sh_no_memory();
            }
            int trimming = p->op == MRSH_PARAM_HASH || p->op == MRSH_PARAM_DHASH ||
                           p->op == MRSH_PARAM_PERCENT || p->op == MRSH_PARAM_DPERCENT;
            int rc = sh_word(p->arg, arg, trimming ? 0 : quoted);
            if (!rc && trimming)
                rc = sh_quote_pattern(arg);
            if (!rc) {
                if (p->op == MRSH_PARAM_QMARK)
                    rc = sh_stop_script(sh_fail(arg->used ? arg->text : "unset parameter"));
                else if (p->op == MRSH_PARAM_EQUAL) {
                    rc = sh_set(p->name, arg->text);
                    if (!rc)
                        rc = sh_append(w, arg->text, quoted ? 1 : 2);
                } else if (p->op == MRSH_PARAM_MINUS || p->op == MRSH_PARAM_PLUS)
                    rc = sh_append(w, arg->text, quoted ? 1 : 2);
                else {
                    char *copy = stable;
                    size_t n = strlen(value), j;
                    int match = -1;
                    {
                        for (j = 0; j <= n; j++) {
                            char save = copy[j];
                            int yes;
                            if (p->op == MRSH_PARAM_HASH || p->op == MRSH_PARAM_DHASH) {
                                copy[j] = 0;
                                yes = sh_pattern(arg->text, copy);
                                copy[j] = save;
                            } else
                                yes = sh_pattern(arg->text, copy + j);
                            if (yes) {
                                match = j;
                                if (p->op == MRSH_PARAM_HASH || p->op == MRSH_PARAM_DPERCENT)
                                    break;
                            }
                        }
                        if (match >= 0) {
                            if (p->op == MRSH_PARAM_HASH || p->op == MRSH_PARAM_DHASH)
                                memmove(copy, copy + match, n - match + 1);
                            else
                                copy[match] = 0;
                        }
                        rc = sh_append(w, copy, quoted ? 1 : 2);
                    }
                }
            }
            free(stable);
            sh_word_free(arg);
            return rc;
        }
        case MRSH_WORD_ARITHMETIC: {
            struct sh_word *arg = sh_word_new();
            long value;
            int rc;
            if (!arg)
                return sh_no_memory();
            rc = sh_word(((struct mrsh_word_arithmetic *)node)->body, arg, 1);
            if (!rc) {
                struct mrsh_parser *p = mrsh_parser_with_data(arg->text, arg->used);
                struct mrsh_arithm_expr *e = mrsh_parse_arithm_expr(p);
                const char *error = mrsh_parser_error(p, 0);
                if (!e || error || !sh_arith(e, &value)) {
                    if (sh_flow)
                        rc = sh_flow_status;
                    else
                        rc = sh_stop_script(
                            sh_fail(error ? error : "unsupported or invalid arithmetic"));
                } else {
                    snprintf(num, sizeof num, "%ld", value);
                    rc = sh_append(w, num, quoted ? 1 : 2);
                }
                mrsh_arithm_expr_destroy(e);
                mrsh_parser_destroy(p);
            }
            sh_word_free(arg);
            return rc;
        }
        case MRSH_WORD_COMMAND: {
            struct mrsh_word_command *c = (void *)node;
            short ref, old = output_ref;
            unsigned char name[256];
            struct sh_saved *saved = sh_save();
            char *value = 0;
            long n = 0, size = 0;
            int rc, flow = sh_flow, prior_status = shell_status;
            if (!saved)
                return sh_no_memory();
            if (sh_temp(&ref, name)) {
                sh_restore(saved, 0);
                return sh_fail("cannot create substitution spool");
            }
            output_ref = ref;
            /* A substitution runs its own list even inside a tested assignment. */
            sh_options &= ~SH_TESTED;
            script_depth++;
            rc = c->program ? sh_array(&c->program->body) : 0;
            rc = sh_finish_traps(rc);
            script_depth--;
            output_ref = old;
            rc = sh_restore(saved, rc);
            sh_flow = flow;
            shell_status = prior_status;
            int e = GetEOF(ref, &size);
            if (!e && (size < 0 || size >= INT_MAX))
                e = -1;
            if (!e) {
                value = malloc((size_t)size + 1);
                if (!value) {
                    sh_temp_close(ref, name);
                    return sh_no_memory();
                }
            }
            if (!e)
                e = SetFPos(ref, fsFromStart, 0);
            if (!e) {
                n = size;
                e = FSRead(ref, &n, value);
                if (e == eofErr && n == size)
                    e = 0;
                if (n != size)
                    e = -1;
            }
            sh_temp_close(ref, name);
            if (!e && memchr(value, 0, (size_t)n))
                e = -1;
            if (e) {
                free(value);
                return sh_fail("cannot read command substitution (I/O or binary data)");
            }
            while (n && (value[n - 1] == '\n' || value[n - 1] == '\r'))
                n--;
            value[n] = 0;
            sh_substatus = rc;
            sh_substitutions++;
            int result = sh_cancelled(rc) ? 130 : sh_append(w, value, quoted ? 1 : 2);
            free(value);
            return result;
        }
    }

    return sh_fail("unknown word");
}
struct sh_args {
    char **v, **initial;
    size_t cap;
    int n;
};
static void sh_args_clear(struct sh_args *a) {
    for (int i = 0; i < a->n; i++)
        free(a->v[i]);
    if (a->v != a->initial)
        free(a->v);
}

static void sh_args_free(struct sh_args *a) {
    if (a) {
        sh_args_clear(a);
        free(a);
    }
}

static int sh_arg(struct sh_args *a, const char *s) {
    if (a->n == INT_MAX)
        return sh_fail("too many arguments");
    if ((size_t)a->n + 2 > a->cap) {
        size_t cap = a->cap ? a->cap * 2 : 8;
        if (cap < a->cap || cap > (size_t)-1 / sizeof(char *))
            return sh_fail("argument storage overflow");
        char **v = realloc(a->v == a->initial ? NULL : a->v, cap * sizeof *v);
        if (!v)
            return sh_no_memory();
        if (a->v && a->v == a->initial)
            memcpy(v, a->v, a->n * sizeof *v);
        a->v = v;
        a->cap = cap;
    }
    size_t len = strlen(s) + 1;
    char *copy = malloc(len);
    if (!copy)
        return sh_no_memory();
    memcpy(copy, s, len);
    a->v[a->n++] = copy;
    a->v[a->n] = 0;
    return 0;
}

static int sh_path_order(const void *left, const void *right) {
    return strcmp(*(char *const *)left, *(char *const *)right);
}

/* prefix includes its trailing slash. For a wildcard component, bind its
 * parent once, then enumerate in the File Manager's signed index range. */
static int sh_glob_component(struct sh_args *out, const char *prefix, const char *part,
                             size_t length, const char *pattern, int more) {
    char candidate[PATH_CAP];
    size_t used = strlen(prefix);
    if (used + length + more >= sizeof candidate)
        return sh_fail("expanded pathname too long");
    memcpy(candidate, prefix, used);
    if (!pattern) {
        memcpy(candidate + used, part, length);
        candidate[used + length] = 0;
        char native[PATH_CAP];
        CInfoPBRec pb;
        int e = resolve_full(candidate, native, NULL, more, &pb, 0);
        if (e == fnfErr || e == dirNFErr || (!e && more && !(pb.hFileInfo.ioFlAttrib & 16)))
            return 0;
        if (e) {
            error("glob", e);
            return 2;
        }
        if (more)
            strcat(candidate, "/");
        return sh_arg(out, candidate);
    }
    char native[PATH_CAP], canonical[PATH_CAP];
    CInfoPBRec parent;
    const char *dir = *prefix ? prefix : ".";
    int e = cli_resolve_info(dir, native, canonical, &parent);
    if (e == fnfErr) {
        /* /mnt is a virtual directory even without a backing HFS folder. */
        e = resolve_ex(dir, native, canonical, 1);
        if (!e && strcmp(canonical, "/mnt"))
            return 0;
    }
    if (e == fnfErr || e == dirNFErr)
        return 0;
    if (e) {
        error("glob", e);
        return 2;
    }
    int mounts = !strcmp(canonical, "/mnt");
    if (!mounts && !(parent.hFileInfo.ioFlAttrib & 16))
        return 0;
    int devices = serial_directory(native);
    if (devices && !more) {
        for (int port = 0; port < 2; port++) {
            const char *node = serial_node_names[port];
            if (!sh_pattern(pattern, node))
                continue;
            if (used + strlen(node) >= sizeof candidate)
                return sh_fail("expanded pathname too long");
            strcpy(candidate + used, node);
            if (sh_arg(out, candidate))
                return 2;
        }
    }
    int ordered = 0;
    for (long index = 1; index <= 32767; index++) {
        if ((index & 7) == 1 && app_yield())
            return 130;
        CInfoPBRec pb = {0};
        unsigned char name[257];
        if (mounts) {
            e = volume_name(index, (char *)name + 1);
            if (e == nsvErr)
                return 0;
            pb.hFileInfo.ioFlAttrib = 16;
        } else {
            if (index == 9 && catalog_alnum((unsigned char)pattern[0]))
                ordered = classic_catalog_order(parent.dirInfo.ioVRefNum);
            pb.hFileInfo.ioNamePtr = name;
            pb.hFileInfo.ioVRefNum = parent.dirInfo.ioVRefNum;
            pb.hFileInfo.ioDirID = parent.dirInfo.ioDrDirID;
            pb.hFileInfo.ioFDirIndex = (short)index;
            e = PBGetCatInfoSync(&pb);
            if (e == fnfErr)
                return 0;
            if (!e)
                name[name[0] + 1] = 0;
        }
        if (e) {
            error("glob", e);
            return 2;
        }
        if (devices && serial_node_index((char *)name + 1) >= 0)
            continue;
        if (ordered && catalog_past_prefix(name + 1, pattern))
            return 0;
        if (name[1] == '.' && pattern[0] != '.' && strncmp(pattern, "%2E", 3))
            continue;
        if (more && !(pb.hFileInfo.ioFlAttrib & 16) && !is_link(&pb))
            continue;
        char encoded[100];
        if (mounts ? volume_label((char *)name + 1, encoded)
                   : encode_name((char *)name + 1, encoded, sizeof encoded))
            return sh_fail("expanded pathname too long");
        if (!sh_pattern(pattern, encoded))
            continue;
        if (mounts && (e = volume_unique((char *)name + 1))) {
            error("glob", e);
            return 2;
        }
        if (used + strlen(encoded) + more >= sizeof candidate)
            return sh_fail("expanded pathname too long");
        strcpy(candidate + used, encoded);
        if (more) {
            if (is_link(&pb)) {
                short volume;
                long child;
                e = directory(candidate, &volume, &child);
                if (e == fnfErr || e == dirNFErr)
                    continue;
                if (e) {
                    error("glob", e);
                    return 2;
                }
            }
            strcat(candidate, "/");
        }
        if (sh_arg(out, candidate))
            return 2;
    }
    return sh_fail("glob exceeds native catalog index range");
}

static int sh_glob(struct sh_args *a, char *s, unsigned char *mode) {
    /* A lone '[' cannot start a bracket expression. Scanning the current
       directory here made each [ ... ] test proportional to its size. */
    if (s[0] == '[' && !s[1])
        return sh_arg(a, s);
    size_t pos = 0, first = 0;
    while (s[pos] && (mode[pos] == 1 || !strchr("*?[", s[pos]))) {
        if (s[pos++] == '/')
            first = pos;
    }
    if (!s[pos] || (sh_options & SH_NOGLOB))
        return sh_arg(a, s);
    if (strlen(s) >= PATH_CAP)
        return sh_fail("glob pathname too long");
    /* Split a glob at real path separators, including a pattern in the
     * volume name. Ordinary arguments never enter this path. */
    const char *volume = strstr(s, "\\/") ? mount_argument(s, unix_cwd) : NULL;
    const char *end_volume = volume ? mount_end(volume) : NULL;
    if (volume && s + first > volume && s + first <= end_volume)
        first = (size_t)(volume - s);
    char prefix[PATH_CAP];
    memcpy(prefix, s, first);
    prefix[first] = 0;
    struct sh_args parents = {0};
    int start = a->n, rc = 0;
    pos = first;
    while (s[pos] && !rc) {
        size_t end = s + pos == volume ? (size_t)(end_volume - s) : pos + strcspn(s + pos, "/");
        int more = s[end] == '/', wild = 0;
        char pattern[2 * PATH_CAP];
        size_t used = 0;
        for (size_t i = pos; i < end; i++) {
            if (mode[i] != 1 && strchr("*?[", s[i]))
                wild = 1;
            if (mode[i] == 1 && strchr("*?[\\-]!^", s[i]))
                pattern[used++] = '\\';
            pattern[used++] = s[i];
        }
        pattern[used] = 0;
        size_t next = end;
        while (s[next] == '/')
            next++;
        struct sh_args children = {0};
        struct sh_args *out = s[next] ? &children : a;
        int count = pos == first ? 1 : parents.n;
        for (int i = 0; i < count && !rc; i++) {
            if (i && app_yield())
                rc = 130;
            else
                rc = sh_glob_component(out, pos == first ? prefix : parents.v[i], s + pos,
                                       end - pos, wild ? pattern : NULL, more);
        }
        sh_args_clear(&parents);
        parents = children;
        pos = next;
        if (!parents.n)
            break;
    }
    sh_args_clear(&parents);
    if (rc)
        return rc;
    if (a->n == start)
        return sh_arg(a, s);
    qsort(a->v + start, a->n - start, sizeof *a->v, sh_path_order);
    return app_yield() ? 130 : 0;
}

static int sh_expand_home(struct sh_word *w) {
    if (w->used && w->text[0] == '~' && w->mode[0] == 0 && (w->text[1] == '/' || !w->text[1])) {
        const char *home = env_get("HOME");
        /* Only the substituted home is quoted. Preserve the slash, wildcard
         * and quoting modes in the rest of the original word. */
        size_t skip = 1;
        size_t home_len = strlen(home);
        if (home_len && home[home_len - 1] == '/' && w->text[1] == '/')
            skip++;
        size_t tail_len = w->used - skip;
        if (home_len > INT_MAX - tail_len - 1)
            return sh_fail("expanded pathname too long");
        size_t size = (home_len + tail_len + 1) * 2;
        char *joined = malloc(size);
        if (!joined)
            return sh_no_memory();
        unsigned char *modes = (unsigned char *)joined + size / 2;
        memcpy(joined, home, home_len);
        memcpy(joined + home_len, w->text + skip, tail_len + 1);
        memset(modes, 1, home_len);
        memcpy(modes + home_len, w->mode + skip, tail_len);
        if (w->text != w->small)
            free(w->text);
        w->text = joined;
        w->mode = modes;
        w->cap = size / 2;
        w->used = home_len + tail_len;
        if (w->quote_end >= (int)skip)
            w->quote_end += (int)home_len - (int)skip;
    }
    return 0;
}

static int sh_fields(struct sh_word *w, struct sh_args *a) {
    int rc = sh_expand_home(w), i, start, prior = a->n;
    const char *ifs;
    ifs = sh_isset("IFS") ? env_get("IFS") : " \t\n";

    if (!rc) {
        if (!w->used && w->quoted)
            rc = sh_arg(a, "");
        i = 0;
        while (i < w->used && w->mode[i] == 2 && strchr(ifs, w->text[i]) &&
               strchr(" \t\n", w->text[i]))
            i++;
        while (i < w->used && !rc) {
            start = i;
            while (i < w->used && !(w->mode[i] == 2 && strchr(ifs, w->text[i])))
                i++;
            int end = i, nonwhite = i < w->used && !strchr(" \t\n", w->text[i]);
            if (end > start || nonwhite) {
                char save = w->text[end];
                w->text[end] = 0;
                rc = sh_glob(a, w->text + start, w->mode + start);
                w->text[end] = save;
            }
            if (i < w->used) {
                if (nonwhite)
                    i++;
                else {
                    while (i < w->used && w->mode[i] == 2 && strchr(ifs, w->text[i]) &&
                           strchr(" \t\n", w->text[i]))
                        i++;
                    if (i < w->used && w->mode[i] == 2 && strchr(ifs, w->text[i]))
                        i++;
                }
                while (i < w->used && w->mode[i] == 2 && strchr(ifs, w->text[i]) &&
                       strchr(" \t\n", w->text[i]))
                    i++;
            }
        }
    }
    if (!rc && w->quoted &&
        (a->n == prior || (w->used && w->quote_end == w->used && w->mode[w->used - 1] == 2 &&
                           strchr(ifs, w->text[w->used - 1]))))
        rc = sh_arg(a, "");
    return rc;
}
/* Quoted $@ creates field boundaries, not a joined string. Flush only at
 * those boundaries so an adjacent prefix/suffix stays on the first/last field. */
static int sh_argument_word(struct mrsh_word *node, struct sh_word *w, struct sh_args *a,
                            int quoted) {
    if (!node)
        return 0;
    if (node->type == MRSH_WORD_LIST) {
        struct mrsh_word_list *l = (void *)node;
        /* A quoted group retains an empty field, except a sole quoted $@,
   * which expands to no fields when there are no positional parameters.
   * Keep the group boundary (as dash does), not just individual expansions. */
        struct mrsh_word *only = l->children.len == 1 ? l->children.data[0] : 0;
        int sole_at = only && only->type == MRSH_WORD_PARAMETER &&
                      !strcmp(((struct mrsh_word_parameter *)only)->name, "@") &&
                      ((struct mrsh_word_parameter *)only)->op == MRSH_PARAM_NONE;
        if (l->double_quoted && !sole_at) {
            w->quoted = 1;
            w->quote_end = w->used;
        }
        for (size_t i = 0; i < l->children.len; i++) {
            int rc = sh_argument_word(l->children.data[i], w, a, quoted || l->double_quoted);
            if (rc)
                return rc;
        }
        return 0;
    }
    if (node->type == MRSH_WORD_PARAMETER) {
        struct mrsh_word_parameter *p = (void *)node;
        if (p->op == MRSH_PARAM_MINUS || p->op == MRSH_PARAM_PLUS) {
            char num[32];
            const char *value = sh_get(p->name, num);
            int unset = !sh_isset(p->name) || (p->colon && !*value);
            if (p->op == MRSH_PARAM_MINUS ? unset : !unset)
                return sh_argument_word(p->arg, w, a, quoted);
            if (p->op == MRSH_PARAM_PLUS)
                return sh_append(w, "", quoted ? 1 : 2);
        }
    }
    if (node->type == MRSH_WORD_PARAMETER) {
        struct mrsh_word_parameter *p = (void *)node;
        if (!strcmp(p->name, "@") && p->op == MRSH_PARAM_NONE) {
            for (int i = 1; i < sh_argc; i++) {
                int rc = sh_append(w, sh_argv[i], quoted ? 1 : 2);
                if (rc)
                    return rc;
                if (i + 1 < sh_argc) {
                    rc = sh_fields(w, a);
                    if (rc)
                        return rc;
                    sh_word_reset(w);
                }
            }
            return 0;
        }
    }
    return sh_word(node, w, quoted);
}

static int sh_expand(struct mrsh_word *node, struct sh_args *a) {
    if (node && node->type == MRSH_WORD_STRING) {
        const struct mrsh_word_string *literal = (const struct mrsh_word_string *)node;
        if (*literal->str && literal->str[0] != '~' && !strpbrk(literal->str, "*?["))
            return sh_arg(a, literal->str);
    }
    if (node && node->type == MRSH_WORD_LIST) {
        const struct mrsh_word_list *list = (const struct mrsh_word_list *)node;
        if (list->double_quoted && list->children.len == 1) {
            const struct mrsh_word *only = list->children.data[0];
            if (only->type == MRSH_WORD_PARAMETER) {
                const struct mrsh_word_parameter *parameter = (const void *)only;
                if (parameter->op == MRSH_PARAM_NONE && strcmp(parameter->name, "@") &&
                    strcmp(parameter->name, "*")) {
                    /* A sole quoted scalar is one field, including empty values.
                     * sh_arg copies it; argv never borrows variable/AST storage. */
                    char number[32];
                    if ((sh_options & SH_NOUNSET) && !sh_isset(parameter->name))
                        return sh_unset_error(parameter->name);
                    return sh_arg(a, sh_get(parameter->name, number));
                }
            }
        }
    }
    struct sh_word *w = sh_word_new();
    if (!w)
        return sh_no_memory();
    int rc = sh_argument_word(node, w, a, 0);
    if (!rc)
        rc = sh_fields(w, a);
    sh_word_free(w);
    return rc;
}
/* Compare the two native catalog results, not path spellings. A catalog
 * ID is unique only on its own volume. Dates are unsigned Macintosh seconds. */
static int sh_compare_files(const char *left, const char *op, const char *right) {
    char path[PATH_CAP];
    CInfoPBRec a, b;
    int first = cli_resolve_info(left, path, NULL, &a);
    int second = cli_resolve_info(right, path, NULL, &b);
    if (first || second) {
        if (op[1] == 'n' && !first)
            return second == fnfErr || second == dirNFErr;
        if (op[1] == 'o' && !second)
            return first == fnfErr || first == dirNFErr;
        return 0;
    }
    int dir_a = a.hFileInfo.ioFlAttrib & 16, dir_b = b.hFileInfo.ioFlAttrib & 16;
    if (op[1] == 'e') {
        long aid = dir_a ? a.dirInfo.ioDrDirID : a.hFileInfo.ioDirID;
        long bid = dir_b ? b.dirInfo.ioDrDirID : b.hFileInfo.ioDirID;
        return dir_a == dir_b && aid && aid == bid && a.hFileInfo.ioVRefNum &&
               a.hFileInfo.ioVRefNum == b.hFileInfo.ioVRefNum;
    }
    unsigned long adate = dir_a ? a.dirInfo.ioDrMdDat : a.hFileInfo.ioFlMdDat;
    unsigned long bdate = dir_b ? b.dirInfo.ioDrMdDat : b.hFileInfo.ioFlMdDat;
    return op[1] == 'n' ? adate > bdate : adate < bdate;
}

/* Arity-sensitive POSIX test forms. Peel negation/grouping iteratively;
 * binary operators take precedence over treating an operand as syntax. */
static int sh_test(int n, char **v) {
    int negate = 0, result;
    for (;;) {
        if (n == 0) {
            result = 1;
            break;
        }
        if (n == 1) {
            result = !*v[0];
            break;
        }
        if (n == 3 && (!strcmp(v[1], "=") || !strcmp(v[1], "!="))) {
            result = !!strcmp(v[0], v[2]);
            if (v[1][0] == '!')
                result = !result;
            break;
        }
        if (n == 3 && (!strcmp(v[1], "<") || !strcmp(v[1], ">"))) {
            int cmp = strcmp(v[0], v[2]);
            result = v[1][0] == '<' ? cmp >= 0 : cmp <= 0;
            break;
        }
        if (n == 3 && (!strcmp(v[1], "-ef") || !strcmp(v[1], "-nt") || !strcmp(v[1], "-ot"))) {
            result = !sh_compare_files(v[0], v[1], v[2]);
            break;
        }
        if (n == 3 && (!strcmp(v[1], "-eq") || !strcmp(v[1], "-ne") || !strcmp(v[1], "-lt") ||
                       !strcmp(v[1], "-le") || !strcmp(v[1], "-gt") || !strcmp(v[1], "-ge"))) {
            long values[2];
            for (int i = 0; i < 2; i++) {
                const char *s = v[i * 2];
                char *end;
                errno = 0;
                values[i] = strtol(s, &end, 10);
                if (end == s || errno == ERANGE)
                    return sh_fail("test: integer expected");
                while (isspace((unsigned char)*end))
                    end++;
                if (*end)
                    return sh_fail("test: integer expected");
            }
            long a = values[0], b = values[1];
            const char *op = v[1];
            result = !strcmp(op, "-eq")   ? a != b
                     : !strcmp(op, "-ne") ? a == b
                     : !strcmp(op, "-lt") ? a >= b
                     : !strcmp(op, "-le") ? a > b
                     : !strcmp(op, "-gt") ? a <= b
                                          : a < b;
            break;
        }
        if (!strcmp(v[0], "!")) {
            negate = !negate;
            v++;
            n--;
            continue;
        }
        if (n >= 3 && !strcmp(v[0], "(") && !strcmp(v[n - 1], ")")) {
            v++;
            n -= 2;
            continue;
        }
        if (n != 2)
            return sh_fail("unsupported test expression; use shell && or ||");
        if (!strcmp(v[0], "-n")) {
            result = !*v[1];
            break;
        }
        if (!strcmp(v[0], "-z")) {
            result = !!*v[1];
            break;
        }
        if (!strcmp(v[0], "-t")) {
            int fd;
            if (!sh_integer(v[1], &fd))
                return sh_fail("test: integer descriptor expected");
            short ref = fd >= 0 && fd < 10 ? *sh_fd(fd) : -2;
            result = ref != -1 && ref != -3;
            break;
        }
        if (!strcmp(v[0], "-L") || !strcmp(v[0], "-h")) {
            char p[PATH_CAP];
            CInfoPBRec pb;
            result = resolve_full(v[1], p, NULL, 0, &pb, 0) || !is_link(&pb);
            break;
        }
        if (!strcmp(v[0], "-e") || !strcmp(v[0], "-f") || !strcmp(v[0], "-d") ||
            !strcmp(v[0], "-s") || !strcmp(v[0], "-c") || !strcmp(v[0], "-r") ||
            !strcmp(v[0], "-w")) {
            char p[PATH_CAP];
            CInfoPBRec pb;
            if (!strncmp(v[1], "/sys", 4)) {
                SysNode node;
                int kind = sys_lookup(v[1], &node);
                if (kind) {
                    char op = v[0][1];
                    result =
                        kind < 0 || !(op == 'e' || op == 'r' || (op == 'd' && kind != SYS_VALUE) ||
                                      ((op == 'f' || op == 's') && kind == SYS_VALUE));
                    break;
                }
            }
            /* Only -e and -c can match virtual streams. Other tests reuse the
             * final catalog lookup already performed while resolving the path. */
            if (v[0][1] == 'e' || v[0][1] == 'c') {
                result = stream_resolve(v[1], p, NULL);
                if (!result && device_slot(p) < 0)
                    result = v[0][1] == 'c' || info(p, &pb);
                result = !!result;
                break;
            }
            if (cli_resolve_info(v[1], p, NULL, &pb)) {
                result = 1;
                break;
            }
            int dir = !!(pb.hFileInfo.ioFlAttrib & 16);
            /* Use native HFS metadata. Never open a file for writing or
             * acquire a device merely to test access. */
            if (v[0][1] == 'r' || v[0][1] == 'w') {
                HParamBlockRec vol = {0};
                vol.volumeParam.ioVRefNum = pb.hFileInfo.ioVRefNum;
                result = PBHGetVInfoSync(&vol) || vol.volumeParam.ioVFSID ||
                         vol.volumeParam.ioVSigWord != 0x4244 ||
                         (v[0][1] == 'w' && ((vol.volumeParam.ioVAtrb & 0x8080) ||
                                             (!dir && (pb.hFileInfo.ioFlAttrib & 1))));
                break;
            }
            result = v[0][1] == 'd' ? !dir : v[0][1] == 'f' ? dir : !pb.hFileInfo.ioFlLgLen;
            break;
        }
        return sh_fail("unsupported test operator");
    }
    return negate ? !result : result;
}
/* A new sh invocation inherits exported values, not the parent's local
 * variables or function table. Subshell groups use the existing full snapshot. */
static void sh_export_scope(void) {
    sh_options = 0;
    sh_optoff = 0;
    env_free(sh_aliases);
    sh_aliases = NULL;
    struct sh_env **slot = &sh_env;
    while (*slot) {
        struct sh_env *e = *slot;
        if ((e->flags & (SH_ENV_SET | SH_ENV_EXPORT)) != (SH_ENV_SET | SH_ENV_EXPORT)) {
            *slot = e->next;
            free(e);
        } else {
            e->flags &= ~SH_ENV_READONLY;
            slot = &e->next;
        }
    }
    sh_functions_free(sh_functions);
    sh_functions = 0;
}

/* An explicit export reaches env and CLX. New sh invocations always
 * initialise their own option index, including when run through env. */
static void sh_child_scope(void) {
    sh_export_scope();
    free(env_take(&sh_env, "OPTIND"));
}

static void sh_quote_value(const char *s) {
    say("'");
    /* Preserve shell quoting without a separate write for every ordinary byte. */
    while (*s) {
        const char *start = s;
        while (*s && *s != '\'')
            s++;
        if (s != start)
            emit(start, s - start);
        if (*s) {
            say("'\\''");
            s++;
        }
    }
    say("'");
}

static int sh_trap(int n, char **v) {
    if (n == 2 && !strcmp(v[1], "--help"))
        return builtin_help("trap");
    struct sh_saved *s = sh_saved_frames;
    while (s && s->prefix)
        s = s->saved_next;
    /* Suspended directories still share the save chain for HFS moves.
     * Trap registrations must stay in the shell that owns this frame. */
    if (s && s->remote != (session_io != NULL))
        s = NULL;
    int at = 1 + (n > 1 && !strcmp(v[1], "--"));
    if (at == n) {
        for (int i = SH_EXIT; s && i <= SH_INT; i++)
            if (s->traps[i]) {
                say("trap -- ");
                sh_quote_value(s->traps[i]);
                say(i == SH_INT ? " INT\n" : " EXIT\n");
            }
        return 0;
    }
    if (!s)
        return sh_fail("trap: use inside a script or subshell");
    const char *action = !strcmp(v[at], "0") || !strcmp(v[at], "2") ? "-" : v[at++];
    if (at == n)
        return sh_fail("trap: expected action and EXIT or INT");
    int mask = 0;
    for (; at < n; at++) {
        if (!strcmp(v[at], "EXIT") || !strcmp(v[at], "0"))
            mask |= 1 << SH_EXIT;
        else if (!strcmp(v[at], "INT") || !strcmp(v[at], "2"))
            mask |= 1 << SH_INT;
        else
            return sh_fail("trap: supported conditions are EXIT (0) and INT (2)");
    }
    if (!*action && (mask & (1 << SH_INT)))
        return sh_fail("trap: keyboard cancellation cannot be ignored");

    /* Allocate both replacements before changing either registration. */
    char *next[2] = {0};
    if (strcmp(action, "-"))
        for (int i = SH_EXIT; i <= SH_INT; i++)
            if (mask & (1 << i)) {
                next[i] = malloc(strlen(action) + 1);
                if (!next[i]) {
                    free(next[0]);
                    return sh_no_memory();
                }
                strcpy(next[i], action);
            }
    for (int i = SH_EXIT; i <= SH_INT; i++)
        if (mask & (1 << i)) {
            free(s->traps[i]);
            s->traps[i] = next[i];
        }
    return 0;
}

static void sh_show_defaults(int first, int exported) {
    for (int i = first; i < DEFAULT_COUNT; ++i) {
        const char *name = default_names[i];
        if ((sh_env_defaults & (1 << i)) && !env_find(sh_env, name)) {
            if (exported)
                say("export ");
            say(name);
            say("=");
            if (exported)
                sh_quote_value(env_get(name));
            else
                say(env_get(name));
            say("\n");
        }
    }
}

static int sh_file(const char *path, int argc, char **argv, int dot, unsigned options) {
    short ref;
    long n, size;
    char *text;
    int rc, i, oldargc = sh_argc, oldflow = sh_flow;
    char *owned = sh_owned_args;
    char **oldargv = sh_argv;
    struct sh_saved *saved = dot ? 0 : sh_save();
    if (!dot && !saved)
        return sh_no_memory();
    if (open_path(path, fsRdPerm, &ref)) {
        if (saved)
            sh_restore(saved, 0);
        return sh_fail("cannot open script");
    }
    rc = GetEOF(ref, &size);
    if (rc || size < 0 || (unsigned long)size >= (size_t)-1) {
        FSClose(ref);
        if (saved)
            sh_restore(saved, 0);
        return sh_fail("cannot read script size");
    }
    text = malloc(size + 1);
    if (!text) {
        FSClose(ref);
        if (saved)
            sh_restore(saved, 0);
        return sh_no_memory();
    }
    n = size;
    rc = FSRead(ref, &n, text);
    FSClose(ref);
    if ((rc && rc != eofErr) || n != size || memchr(text, 0, (size_t)n)) {
        free(text);
        if (saved)
            sh_restore(saved, 0);
        return sh_fail("script read failed or contains NUL");
    }
    text[n] = 0;
    for (i = 0; i < n; i++)
        if (text[i] == '\r')
            text[i] = '\n';
    if (dot) {
        if (argc > 1)
            sh_owned_args = 0;
    } else {
        sh_child_scope();
        sh_options = options;
    }
    if (!dot || argc > 1)
        rc = sh_positions(argc, argv);
    else {
        sh_argv = oldargv;
        rc = 0;
    }
    if (!rc) {
        script_depth++;
        sh_flow = SH_NORMAL;
        /* The parser can take this file's allocation on its final pass.
         * If it never reads the buffer, the caller still owns the bytes. */
        struct mrsh_buffer file = {text, (size_t)n + 1, (size_t)n + 1};
        rc = sh_source_input(text, &file);
        text = file.data;
        if (!dot)
            rc = sh_finish_traps(rc);
        script_depth--;
    }
    /* Dot shares its caller's shell. Only a separate sh owns its own exit. */
    if (!dot || sh_flow != SH_STOP)
        sh_flow = oldflow;
    free(text);
    if (saved)
        rc = sh_restore(saved, rc);
    else if (argc > 1) {
        free(sh_owned_args);
        sh_owned_args = owned;
        sh_argc = oldargc;
        sh_argv = oldargv;
    }
    return rc;
}

#include "shell-read.inc"
#include "shell-printf.inc"
/* Keep grammar tokens out of the command list and PATH completion. */
static int sh_reserved(const char *name) {
    static const char words[][6] = {"if",   "then",  "else",  "elif", "fi",   "do",
                                    "done", "while", "until", "for",  "case", "esac",
                                    "in",   "!",     "{",     "}",    ""};
    for (int i = 0; words[i][0]; i++)
        if (!strcmp(name, words[i]))
            return 1;
    return 0;
}

/* Use the existing name/value nodes, on a private list that is never exported. */
static const char *sh_alias_value(const char *name, void *aliases) {
    struct sh_env *e = env_find(aliases, name);
    return e ? e->value : NULL;
}

static void sh_print_alias(const struct sh_env *e) {
    say("alias ");
    say(e->name);
    say("=");
    sh_quote_value(e->value);
    say("\n");
}

static int sh_alias(int n, char **v) {
    int remove = v[0][0] == 'u';
    int at = n > 1 && !strcmp(v[1], "--") ? 2 : 1;
    if (remove && n == 2 && !strcmp(v[1], "-a")) {
        env_free(sh_aliases);
        sh_aliases = NULL;
        return 0;
    }
    if (at == n) {
        if (remove)
            return sh_fail("usage: unalias name ... | unalias -a");
        for (struct sh_env *e = sh_aliases; e; e = e->next) {
            if (app_yield())
                return 130;
            sh_print_alias(e);
        }
    }
    int rc = 0;
    for (; at < n; at++) {
        char *name = v[at];
        char *equal = remove ? NULL : strchr(name, '=');
        if (equal) {
            size_t len = equal - name;
            if (!env_name(name, len))
                return sh_fail("alias: expected identifier=value");
            struct sh_env *e = env_new(name, len, equal + 1);
            if (!e)
                return sh_fail("alias: out of memory");
            if (sh_reserved(e->name)) {
                free(e);
                return sh_fail("alias: reserved word");
            }
            env_put(&sh_aliases, e);
            continue;
        }
        struct sh_env *e = remove ? env_take(&sh_aliases, name) : env_find(sh_aliases, name);
        if (!e) {
            errsay(name);
            errsay(": no such alias\n");
            rc = 1;
        } else if (remove)
            free(e);
        else
            sh_print_alias(e);
    }
    return output_error ? 1 : rc;
}

static int function_named(const char *name) {
    for (struct sh_function *f = sh_functions; f; f = f->next)
        if (!strcmp(name, f->name))
            return 1;
    return 0;
}

static const char *shell_kind(const char *name, int rank, int function) {
    if (sh_reserved(name))
        return "a reserved word";
    if (function && rank < BUILTIN_EARLY)
        return "a function";
    return rank ? "a shell builtin" : NULL;
}

static void identify(const char *name, const char *kind) {
    say(name);
    say(" is ");
    say(kind);
    say("\n");
}

static int describe(const char *name, int all, int external, int brief) {
    char path[PATH_CAP], native[256];
    int found = 0, selected;
    if (!external) {
        struct sh_env *alias = env_find(sh_aliases, name);
        if (alias) {
            sh_print_alias(alias);
            if (!all)
                return output_error ? 1 : 0;
            found = 1;
        }
        int explicit_name = !strncmp(name, "/builtin/", 9);
        int rank = builtin_rank(explicit_name ? name + 9 : name);
        if (!explicit_name && rank == BUILTIN_PATH)
            rank = 0;
        int function = !explicit_name && function_named(name);
        const char *kind = shell_kind(name, rank, function);
        if (kind) {
            if (brief) {
                say(name);
                say("\n");
                return output_error ? 1 : 0;
            }
            identify(name, kind);
            if (!all || explicit_name)
                return output_error ? 1 : 0;
            if (rank && function)
                identify(name, rank >= BUILTIN_EARLY ? "a function" : "a shell builtin");
            found = 1;
        }
        if (explicit_name)
            return 127;
    }
    if (!all || strchr(name, '/') || !strncmp(name, "native:", 7)) {
        if (command_path(name, path, &selected) > 0) {
            if (external || brief) {
                say(path);
                say("\n");
            } else
                identify(name, selected == PROGRAM_BUILTIN ? "a shell builtin" : path);
            found = 1;
        }
    } else {
        const char *start = env_get("PATH"), *p = start;
        int rejected = 0;
        while (next_program(&p, name, path, &selected, native, &rejected, start, NULL)) {
            if (app_yield())
                return 130;
            identify(name, selected == PROGRAM_BUILTIN ? "a shell builtin" : path);
            found = 1;
        }
    }
    return found ? (output_error ? 1 : 0) : 127;
}

static int sh_query(int n, char **v) {
    int external = !strcmp(v[0], "which"), brief = !strcmp(v[0], "command");
    int all = !brief && !external && n > 1 && !strcmp(v[1], "-a");
    if (brief && (n < 2 || strcmp(v[1], "-v")))
        return sh_fail("usage: command -v [--] name");
    int at = 1 + brief + all;
    if (at < n && !strcmp(v[at], "--"))
        at++;
    if (brief && n == at)
        return 0;
    if (at == n || (brief && n != at + 1))
        return sh_fail("expected command name");
    int status = 0;
    for (; at < n; at++) {
        int rc = describe(v[at], all, external, brief);
        if (rc == 130 || brief)
            return rc;
        if (rc) {
            status = 1;
            if (!external) {
                errsay(v[at]);
                errsay(": not found\n");
            }
        }
    }
    return status;
}

/* Only run --help from the known standard directory. A function or PATH
 * shadow must never be executed merely to discover its identity. */
static int shell_topic(const char *name) {
    if (!strcmp(name, "builtins") || !strcmp(name, "commands"))
        return show_commands(!strcmp(name, "commands"));
    if (!strncmp(name, "/builtin/", 9))
        return builtin_rank(name + 9) ? builtin_help(name + 9) : sh_fail("unknown builtin");
    int rank = builtin_rank(name), function = function_named(name);
    if (rank && rank != BUILTIN_PATH && (rank >= BUILTIN_EARLY || !function))
        return builtin_help(name);
    if (function || sh_reserved(name))
        return describe(name, 0, 0, 0);
    if (!strcmp(name, "paths") || !strcmp(name, "diagnostics"))
        return builtin_help(name);
    char path[PATH_CAP];
    int kind;
    if (command_path(name, path, &kind) > 0) {
        if (kind == PROGRAM_BUILTIN)
            return builtin_help(path + 5);
        if (kind == PROGRAM_FTP_ALIAS) {
            char *args[] = {path + 5, "--help", NULL};
            return module_load("/bin/ftp", 2, args, 1);
        }
        if (!strncmp(path, "/bin/", 5))
            for (int i = 0; standard_commands[i]; i++)
                if (same_name(path + 5, standard_commands[i])) {
                    char *args[] = {path + 5, "--help", NULL};
                    return module_load(path, 2, args, 1);
                }
        /* Unknown commands may ignore --help and act on files or devices. */
        identify(name, path);
        say("External command. If trusted, try the path\n"
            "above with --help for usage.\n");
        return output_error ? 1 : 0;
    }
    return builtin_help(name);
}

static int sh_dispatch(struct sh_args *a);
/* Utility wrappers live here to reuse scoped execution, not nest CLX runtimes. */
static int sh_scoped_utility(struct sh_args *a, int timed) {
    int n = a->n, at = 1, rc = 0, oldflow = sh_flow, oldstatus = sh_flow_status;
    char **v = a->v;
    if (n == 2 && !strcmp(v[1], "--help"))
        return builtin_help(timed ? "time" : "env");
    if (sh_depth >= SH_DEPTH)
        return sh_fail("execution nesting limit");
    struct sh_saved *saved = sh_save();
    if (!saved)
        return sh_no_memory();
    if (!timed) {
        sh_export_scope();
        while (at < n && v[at][0] == '-') {
            if (!strcmp(v[at], "--")) {
                at++;
                break;
            }
            if (!strcmp(v[at], "-i") || !strcmp(v[at], "-")) {
                env_free(sh_env);
                sh_env = 0;
                sh_env_defaults = 0;
                at++;
                continue;
            }
            if (!strcmp(v[at], "-u")) {
                if (++at >= n || !env_name(v[at], strlen(v[at]))) {
                    rc = sh_fail("env: -u needs a variable name");
                    goto done;
                }
                sh_env_defaults &= ~env_default_mask(v[at]);
                free(env_take(&sh_env, v[at++]));
                continue;
            }
            rc = sh_fail("env: unsupported option; use help env");
            goto done;
        }
        while (at < n && strchr(v[at], '=')) {
            if (env_set(v[at++])) {
                rc = sh_fail("env: invalid name or out of memory");
                goto done;
            }
        }
    } else if (at < n && !strcmp(v[at], "--"))
        at++;
    else if (at < n && v[at][0] == '-') {
        rc = sh_fail("time: only elapsed time is available; use help time");
        goto done;
    }
    if (at == n) {
        if (timed) {
            rc = sh_fail("time: command required");
            goto done;
        }
        sh_show_defaults(0, 0);
        for (struct sh_env *e = sh_env; e; e = e->next)
            if ((e->flags & (SH_ENV_SET | SH_ENV_EXPORT)) == (SH_ENV_SET | SH_ENV_EXPORT)) {
                say(e->name);
                say("=");
                say(e->value);
                say("\n");
                if (app_yield()) {
                    rc = 130;
                    goto done;
                }
            }
        rc = output_error ? 1 : 0;
        goto done;
    }
    {
        struct sh_args child = *a;
        child.n = n - at;
        child.v = v + at;
        unsigned long started = TickCount();
        sh_depth++;
        script_depth++;
        sh_flow = SH_NORMAL;
        rc = sh_dispatch(&child);
        rc = sh_finish_traps(rc);
        script_depth--;
        sh_depth--;
        if (timed) {
            unsigned long ticks = TickCount() - started;
            char b[64];
            snprintf(b, sizeof b, "real %lu.%02lu s\n", ticks / 60, (ticks % 60) * 100 / 60);
            errsay(b);
        }
    }
done:
    rc = sh_restore(saved, rc);
    sh_flow = oldflow;
    sh_flow_status = oldstatus;
    return rc;
}

/* Validate before installing options or changing positional arguments. */
static unsigned sh_option(char c) {
    return c == 'u'   ? SH_NOUNSET
           : c == 'f' ? SH_NOGLOB
           : c == 'C' ? SH_NOCLOBBER
           : c == 'e' ? SH_ERREXIT
           : c == 'x' ? SH_XTRACE
                      : 0;
}

static int sh_invoke(int n, char **v) {
    int first = 1, command = 0, stream = 0;
    unsigned options = 0;
    while (first < n && (*v[first] == '-' || *v[first] == '+')) {
        const char *word = v[first++];
        if (!strcmp(word, "--") || !strcmp(word, "-"))
            break;
        for (const char *p = word + 1; *p; ++p) {
            unsigned bit = sh_option(*p);
            if (bit)
                options = *word == '-' ? options | bit : options & ~bit;
            else if (*word == '-' && *p == 'c')
                command = 1;
            else if (*word == '-' && *p == 's')
                stream = 1;
            else
                return sh_fail("unsupported sh option");
        }
        if (command)
            break;
    }
    if (command && (stream || first == n))
        return sh_fail("usage: sh -c command [name [args ...]]");
    if (!command && !stream && first < n)
        return sh_file(v[first], n - first, v + first, 0, options);

    const char *source = command ? v[first++] : NULL;
    struct sh_saved *saved = sh_save();
    int oldflow = sh_flow;
    if (!saved)
        return sh_no_memory();
    sh_child_scope();
    sh_options = options;
    int rc;
    if (command)
        rc = sh_positions(first < n ? n - first : 1, first < n ? v + first : v);
    else {
        char *prior = v[first - 1];
        v[first - 1] = v[0];
        rc = sh_positions(n - first + 1, v + first - 1);
        v[first - 1] = prior;
    }
    if (!rc) {
        script_depth++;
        sh_flow = SH_NORMAL;
        rc = sh_source(source);
        rc = sh_finish_traps(rc);
        script_depth--;
    }
    rc = sh_restore(saved, rc);
    sh_flow = oldflow;
    return rc;
}

static int sh_eval(int n, char **v) {
    if (n < 2)
        return 0;
    struct sh_word *text = sh_word_new();
    if (!text)
        return sh_no_memory();
    int rc = 0;
    for (int i = 1; !rc && i < n; i++) {
        if (i > 1)
            rc = sh_append(text, " ", 0);
        if (!rc)
            rc = sh_append(text, v[i], 0);
    }
    if (!rc)
        rc = sh_source(text->text);
    sh_word_free(text);
    return rc;
}

/* OPTIND names the next word, even part-way through a cluster. Arguments
 * may be rebuilt at every invocation, so validate the byte offset anew. */
static int sh_getopts(int n, char **v) {
    if (n < 3 || !env_name(v[2], strlen(v[2])) || !strcmp(v[2], "OPTARG") ||
        !strcmp(v[2], "OPTIND"))
        return sh_fail("getopts: expected optstring name [args]");
    if (env_readonly("OPTIND") || env_readonly("OPTARG") || env_readonly(v[2]))
        return sh_fail("getopts: readonly variable");
    char **args = n == 3 ? sh_argv : v + 2;
    int count = n == 3 ? sh_argc : n - 2;
    int index = sh_position_index(env_get("OPTIND"));
    size_t off = sh_optoff;
    if (index < 1 || index > count) {
        index = 1;
        off = 0;
    }
    const char *word = index > 1 ? args[index - 1] : "";
    if (!off || off >= strlen(word)) {
        word = index < count ? args[index] : "";
        off = 0;
        if (word[0] == '-' && word[1]) {
            index++;
            if (strcmp(word, "--"))
                off = 1;
        }
    }
    const char *arg = NULL;
    char key[2] = "?", bad[2] = {0}, num[16];
    int done = !off;
    if (off) {
        key[0] = word[off++];
        const char *spec = key[0] == ':' ? NULL : strchr(v[1], key[0]);
        if (spec && spec[1] == ':') {
            if (word[off])
                arg = word + off;
            else if (index < count)
                arg = args[index++];
            off = 0;
        } else if (spec)
            arg = "";
        if (!arg) {
            bad[0] = key[0];
            key[0] = '?';
            if (*v[1] == ':') {
                arg = bad;
                if (spec)
                    key[0] = ':';
            } else {
                errsay(spec ? "getopts: argument required for -" : "getopts: unknown option -");
                errsay(bad);
                errsay("\n");
            }
        }
    }
    snprintf(num, sizeof num, "%d", index);
    if (sh_set("OPTIND", num) || sh_set(v[2], key) || (arg && sh_set("OPTARG", arg)))
        return 2;
    if (!arg)
        free(env_take(&sh_env, "OPTARG"));
    sh_optoff = off;
    return done;
}

static int sh_early(struct sh_args *a) {
    int i, n = a->n;
    char **v = a->v;
    if (!n)
        return 0;

    if (!strcmp(v[0], ":") || !strcmp(v[0], "true"))
        return 0;
    if (n == 2 && !strcmp(v[1], "--help") &&
        (!strcmp(v[0], "eval") || !strcmp(v[0], "exec") || !strcmp(v[0], "getopts") ||
         !strcmp(v[0], "readonly") || !strcmp(v[0], "sh")))
        return builtin_help(v[0]);
    if (!strcmp(v[0], "trap"))
        return sh_trap(n, v);
    if (!strcmp(v[0], "exec"))
        return n == 1 ? 0 : sh_stop_script(sh_fail("exec: redirections only"));
    if (!strcmp(v[0], "env"))
        return sh_scoped_utility(a, 0);
    if (!strcmp(v[0], "time"))
        return sh_scoped_utility(a, 1);
    if (!strcmp(v[0], "command"))
        return sh_query(n, v);
    if (!strcmp(v[0], "false"))
        return 1;
    if (!strcmp(v[0], "test") || !strcmp(v[0], "[")) {
        if (v[0][0] == '[') {
            if (n < 2 || strcmp(v[n - 1], "]"))
                return sh_fail("missing ]");
            n--;
        }
        return sh_test(n - 1, v + 1);
    }
    if (!strcmp(v[0], "break") || !strcmp(v[0], "continue")) {
        if (!sh_loop || n > 1)
            return sh_fail("break/continue requires a loop; numeric levels unsupported");
        sh_flow = v[0][0] == 'b' ? SH_BREAK : SH_CONTINUE;
        return 0;
    }
    if (!strcmp(v[0], "return") || !strcmp(v[0], "exit")) {
        int rc = shell_status;
        if (n > 2 || (n == 2 && !sh_integer(v[1], &rc))) {
            rc = sh_fail(
                "return/exit: expected at most one signed decimal status in native int range");
            return v[0][0] == 'e' ? sh_stop_script(rc) : rc;
        }
        if (session_io && v[0][0] == 'e') {
            session_exit_requested = 1;
            sh_flow = SH_STOP;
            sh_flow_status = rc;
            return rc;
        }
        if (!script_depth && !sh_functions_active && v[0][0] == 'r')
            return sh_fail("return outside script/function");
        if (!script_depth && !sh_functions_active && v[0][0] == 'e') {
            app_quit();
            return rc;
        }
        sh_flow = v[0][0] == 'r' ? SH_RETURN : SH_STOP;
        sh_flow_status = rc;
        return rc;
    }
    if (!strcmp(v[0], "getopts"))
        return sh_getopts(n, v);
    if (!strcmp(v[0], "export") || !strcmp(v[0], "readonly")) {
        int attr = *v[0] == 'r' ? SH_ENV_READONLY : SH_ENV_EXPORT;
        if (n == 1 || (n == 2 && !strcmp(v[1], "-p"))) {
            if (attr == SH_ENV_EXPORT)
                sh_show_defaults(DEFAULT_TERM, 1);
            for (struct sh_env *e = sh_env; e; e = e->next)
                if (e->flags & attr) {
                    say(v[0]);
                    say(" ");
                    say(e->name);
                    if (e->flags & SH_ENV_SET) {
                        say("=");
                        sh_quote_value(e->value);
                    }
                    say("\n");
                }
            return output_error ? 1 : 0;
        }
        for (i = !strcmp(v[1], "--") ? 2 : 1; i < n; i++) {
            int rc = env_declare(v[i], attr);
            if (rc)
                return sh_stop_script(sh_fail(rc == -2 ? "readonly variable"
                                                       : "invalid variable name or out of memory"));
        }
        return 0;
    }
    if (!strcmp(v[0], "unset")) {
        int funcs = n > 1 && !strcmp(v[1], "-f");
        i = n > 1 && (!strcmp(v[1], "-v") || funcs) ? 2 : 1;
        for (; i < n; i++) {
            if (!env_name(v[i], strlen(v[i])))
                return sh_fail("unset: invalid name");
            if (funcs) {
                struct sh_function **slot = &sh_functions;
                while (*slot && strcmp((*slot)->name, v[i]))
                    slot = &(*slot)->next;
                if (*slot) {
                    struct sh_function *old = *slot;
                    *slot = old->next;
                    old->next = 0;
                    sh_functions_free(old);
                }
            } else {
                if (env_readonly(v[i]))
                    return sh_stop_script(sh_fail("readonly variable"));
                if (!strcmp(v[i], "OPTIND"))
                    sh_optoff = OPTIND_UNSET;
                sh_env_defaults &= ~env_terminal_default(v[i]);
                free(env_take(&sh_env, v[i]));
            }
        }
        return 0;
    }
    if (!strcmp(v[0], "shift")) {
        int count = 1;
        if (n > 2 || (n == 2 && !sh_integer(v[1], &count)))
            return sh_fail("shift: expected at most one decimal count in native int range");
        if (count < 0 || count >= sh_argc)
            return 1;
        memmove(sh_argv + 1, sh_argv + 1 + count, (sh_argc - count - 1) * sizeof(char *));
        sh_argc -= count;
        return 0;
    }
    if (!strcmp(v[0], "set")) {
        if (n == 1) {
            sh_show_defaults(DEFAULT_TERM, 0);
            if (!env_find(sh_env, "OPTIND") && sh_optoff != OPTIND_UNSET)
                say("OPTIND=1\n");
            for (struct sh_env *e = sh_env; e; e = e->next)
                if (e->flags & SH_ENV_SET) {
                    say(e->name);
                    say("=");
                    say(e->value);
                    say("\n");
                }
            return 0;
        }
        /* Validate the whole group before changing flags or positional arguments. */
        int first = 1, replace = 0;
        unsigned options = sh_options;
        while (first < n && (v[first][0] == '-' || v[first][0] == '+')) {
            const char *word = v[first++];
            if (!strcmp(word, "--") || !strcmp(word, "-")) {
                replace = word[1] != 0;
                if (!replace)
                    options &= ~SH_XTRACE;
                break;
            }
            const char *p = word + 1;
            do {
                unsigned bit = sh_option(*p);
                if (!bit) {
                    errsay("sh: set: unsupported shell option: ");
                    errsay(word);
                    errsay("\n");
                    return sh_stop_script(2);
                }
                options = *word == '-' ? options | bit : options & ~bit;
            } while (*++p);
        }
        if (!replace && first == n) {
            sh_options = options;
            return 0;
        }
        char *prior = v[first - 1];
        v[first - 1] = sh_argv[0];
        int rc = sh_positions(n - first + 1, v + first - 1);
        v[first - 1] = prior;
        if (rc)
            return sh_stop_script(rc);
        sh_options = options;
        return 0;
    }

    if (!strcmp(v[0], "printf"))
        return sh_printf(n, v);
    if (!strcmp(v[0], "read"))
        return sh_read(n, v);
    if (!strcmp(v[0], "sh"))
        return sh_invoke(n, v);
    if (!strcmp(v[0], "eval"))
        return sh_eval(n, v);
    if (!strcmp(v[0], ".")) {
        if (n < 2)
            return 2;
        return sh_file(v[1], n - 1, v + 1, 1, 0);
    }
    return sh_fail("unknown builtin");
}

static int local_input_required(const char *name, int remote) {
    if (same_name(name, "serial"))
        return 1;
    if (!remote)
        return same_name(name, "kermit");
    return same_name(name, "clarice") || same_name(name, "telnet") || same_name(name, "nano") ||
           same_name(name, "nano-profile");
}

/* The script has already passed the session ownership checks. Dispatch the
 * pinned AWK image using the normal CLX loader and literal argument pointers. */
static int sh_awk_script(char *script, int n, char **v, short ref) {
    char native[PATH_CAP];
    if (native_path("/bin/awk", native) || ref < 0) {
        if (ref >= 0)
            FSClose(ref);
        errsay("cannot open /bin/awk\n");
        return 126;
    }
    if (n > INT_MAX - 2 || (size_t)n > SIZE_MAX / sizeof(char *) - 3) {
        FSClose(ref);
        return sh_fail("too many arguments");
    }
    char **args = malloc(((size_t)n + 3) * sizeof *args);
    if (!args) {
        FSClose(ref);
        return sh_no_memory();
    }
    args[0] = "/bin/awk";
    args[1] = "-f";
    args[2] = script;
    memcpy(args + 3, v + 1, (n - 1) * sizeof *args);
    args[n + 2] = NULL;
    int status = module_load_selected("/bin/awk", n + 2, args, native, ref);
    free(args);
    return status;
}

static int sh_selected(struct sh_args *a, int rank, int forced) {
    char **v = a->v;
    int n = a->n;
    if (rank >= BUILTIN_EARLY)
        return sh_early(a);
    for (struct sh_function *f = forced ? NULL : sh_functions; f; f = f->next)
        if (!strcmp(f->name, v[0])) {
            char **saved = sh_argv;
            int count = sh_argc, rc;
            char *owned = sh_owned_args;
            sh_owned_args = 0;
            char *name = v[0];
            v[0] = saved[0];
            rc = sh_positions(n, v);
            v[0] = name;
            struct mrsh_command *body = rc ? 0 : mrsh_command_copy(f->body);
            sh_functions_active++;
            rc = rc ? rc : body ? sh_command(body) : sh_no_memory();
            sh_functions_active--;
            mrsh_command_destroy(body);
            free(sh_owned_args);
            sh_owned_args = owned;
            sh_argc = count;
            sh_argv = saved;
            if (sh_flow == SH_RETURN)
                sh_flow = SH_NORMAL;
            return rc;
        }

    if (rank) {
        if (!strcmp(v[0], "alias") || !strcmp(v[0], "unalias"))
            return sh_alias(n, v);
        if (!strcmp(v[0], "type") || !strcmp(v[0], "which"))
            return sh_query(n, v);
        return run_args(n, v);
    }
    /* Native HFS paths are bounded to 255 bytes by resolve_full. */
    char candidate[PATH_CAP], selected_native[256];
    int kind = 0;
    short selected_ref = -1;
    int found = command_path_native(v[0], candidate, &kind, selected_native, &selected_ref);
    if (found > 0 && kind == PROGRAM_BUILTIN) {
        char *saved = v[0];
        v[0] = candidate + 5;
        int rc = run_args(n, v);
        v[0] = saved;
        return rc;
    }
    if (found < 0)
        return 126;
    if (found) {
        if (session_io || service_images[1]) {
            /* Preserve restrictions on the requested name and on the actual
             * catalog target selected through a link or alternate spelling. */
            const char *requested = strrchr(candidate, '/');
            const char *target = strrchr(selected_native, ':');
            int remote = session_io != NULL;
            if ((!remote || !(n == 2 && !strcmp(v[1], "--help"))) &&
                (local_input_required(requested ? requested + 1 : candidate, remote) ||
                 local_input_required(target ? target + 1 : selected_native, remote))) {
                if (selected_ref >= 0)
                    FSClose(selected_ref);
                errsay(
                    remote
                        ? "command currently requires local input ownership\n"
                        : "serial remote service owns the port; disable it before local serial/Kermit use\n");
                return 2;
            }
        }
        shell_commands++;
#ifdef CLARICE_AWK_CLIENT
        if (kind == PROGRAM_CLX && n > 1 && !strcmp(candidate, "/bin/awk") &&
            !strcmp(v[1], "--worker"))
            return awk_dispatch(n, v, selected_native, selected_ref);
#endif
        if (kind == PROGRAM_AWK)
            return sh_awk_script(candidate, n, v, selected_ref);
        if (kind == PROGRAM_FTP_ALIAS)
            return module_load_selected("/bin/ftp", n, v, selected_native, selected_ref);
        return kind == PROGRAM_CLX
                   ? module_load_selected(candidate, n, v, selected_native, selected_ref)
                   : sh_file(candidate, n, v, 0, 0);
    }
    if (!strcmp(v[0], "chmod")) {
        errsay("chmod: command not found; did you mean hfsattrib?\n");
        return 127;
    }
    errsay("command not found: ");
    errsay(v[0]);
    errsay("\n");
    command_install_hint(v[0]);
    return 127;
}

/* Peel explicit selectors without recursion. sh_args still owns every
 * original string and must see the exact same pointers on return. */
static int sh_dispatch(struct sh_args *args) {
    struct sh_args selected = *args;
    int forced = 0, skip_functions = 0;
    while (selected.n) {
        char *saved = selected.v[0], *name = saved;
        if (*name == '/' && !strncmp(name, "/builtin/", 9)) {
            name += 9;
            forced = 1;
        }
        /* The command selector permits PATH dispatch even after "builtin
         * command". Keep -v and invalid flags on the ordinary query path. */
        if (*name == 'c' && !strcmp(name, "command") && selected.n > 1 &&
            (*selected.v[1] != '-' || !strcmp(selected.v[1], "--"))) {
            int count = *selected.v[1] == '-' ? 2 : 1;
            selected.v += count;
            selected.n -= count;
            forced = 0;
            skip_functions = 1;
            continue;
        }
        if (*name == 'b' && !strcmp(name, "builtin")) {
            selected.v++;
            selected.n--;
            forced = 1;
            continue;
        }
        int rank = builtin_rank(name);
        if (!forced && rank == BUILTIN_PATH)
            rank = 0;
        if (forced && !rank) {
            errsay("builtin: no such builtin: ");
            errsay(name);
            errsay("\n");
            return 127;
        }
        selected.v[0] = name;
        int rc = sh_selected(&selected, rank, forced || skip_functions);
        selected.v[0] = saved;
        return rc;
    }
    if (forced)
        return sh_fail("usage: builtin NAME [args ...]");
    return skip_functions ? sh_fail("usage: command [--] NAME [args ...]") : 0;
}

/* Prefix assignments apply to command itself, but a redirection error
 * must also see the requested safeguard behind "command [--]". */
static const char *sh_builtin_lookup(const struct sh_args *a, int follow_command, int *argc) {
    for (int i = 0; i < a->n; i++) {
        const char *name = a->v[i];
        if (!strncmp(name, "/builtin/", 9))
            name += 9;
        if (follow_command && !strcmp(name, "command") && i + 1 < a->n) {
            if (!strcmp(a->v[i + 1], "--"))
                i++;
            continue;
        }
        if (strcmp(name, "builtin")) {
            if (argc)
                *argc = a->n - i;
            return name;
        }
    }
    return "";
}

static const char *sh_builtin_name(const struct sh_args *a, int follow_command) {
    return sh_builtin_lookup(a, follow_command, NULL);
}

static int sh_assignment_argument(struct mrsh_word *w) {
    if (w->type == MRSH_WORD_LIST) {
        struct mrsh_word_list *l = (void *)w;
        return l->children.len ? sh_assignment_argument(l->children.data[0]) : 0;
    }
    if (w->type != MRSH_WORD_STRING)
        return 0;
    const char *s = ((struct mrsh_word_string *)w)->str, *eq = strchr(s, '=');
    return eq && env_name(s, (size_t)(eq - s));
}

/* mrsh supplies these in source order. Save ownership before creating or
 * truncating a file so an allocation failure cannot strand its reference. */
static int sh_redirect(struct mrsh_io_redirect *r, struct sh_word *w, int *temps) {
    int op = r->op;
    int here = op == MRSH_IO_DLESS || op == MRSH_IO_DLESSDASH;
    int to = r->io_number;
    if (to < 0)
        to = !(here || op == MRSH_IO_LESS || op == MRSH_IO_LESSAND);
    if (to > 9)
        return sh_fail("descriptor must be 0 to 9");
    short ref = -2;
    if (op == MRSH_IO_GREATAND || op == MRSH_IO_LESSAND) {
        if (strcmp(w->text, "-")) {
            if (*w->text < '0' || *w->text > '9' || w->text[1])
                return sh_fail("invalid descriptor duplication");
            ref = *sh_fd(*w->text - '0');
            if (ref == -2) {
                sh_fail("source descriptor is closed");
                return 1;
            }
        }
    } else {
        struct sh_open *file = malloc(sizeof *file + (here ? 256 : 1));
        if (!file)
            return sh_no_memory();
        int borrowed = 0, rc = 0;
        file->name[0] = 0;
        if (op == MRSH_IO_LESS) {
            int e = stream_input_open(w->text, &ref, &borrowed);
            if (e) {
                error("input redirection", e);
                rc = 2;
            }
        } else if (op == MRSH_IO_GREAT || op == MRSH_IO_DGREAT || op == MRSH_IO_CLOBBER) {
            short prior = output_ref;
            int exclusive = op == MRSH_IO_GREAT && (sh_options & SH_NOCLOBBER);
            int e = redirect(w->text, op == MRSH_IO_DGREAT, exclusive, &borrowed);
            ref = output_ref;
            output_ref = prior;
            if (e) {
                if (exclusive && e == dupFNErr)
                    errsay("output redirection: file exists (set -C)\n");
                else
                    error("output redirection", e);
                rc = 2;
            }
        } else if (here) {
            if (++*temps > 8)
                rc = sh_fail("too many here-documents");
            else if (sh_temp(&ref, file->name))
                rc = sh_fail("cannot create here-document");
            else {
                short prior = output_ref;
                output_ref = ref;
                for (size_t j = 0; j < r->here_document.len && !rc; j++) {
                    sh_word_reset(w);
                    rc = sh_word(r->here_document.data[j], w, 1);
                    if (!rc) {
                        emit(w->text, w->used);
                        say("\n");
                        if (output_error)
                            rc = 1;
                    }
                }
                output_ref = prior;
                if (!rc && SetFPos(ref, fsFromStart, 0))
                    rc = sh_fail("cannot rewind here-document");
                if (rc)
                    sh_temp_close(ref, file->name);
            }
        } else
            rc = sh_fail("this redirection is not supported yet");
        /* Virtual null/zero tokens can be reopened with the same number.
         * They own neither storage nor a closeable native reference. */
        int code = vstream_code(ref);
        if (rc || borrowed || (code && code < SERIAL_STREAM_FIRST))
            free(file);
        else {
            file->ref = ref;
            file->next = sh_files.owned;
            sh_files.owned = file;
        }
        if (rc)
            return rc;
    }
    sh_files.frame->mask |= 1U << to;
    *sh_fd(to) = ref;
    return 0;
}

static void sh_errexit(int rc) {
    if (rc && !sh_flow && (sh_options & (SH_ERREXIT | SH_TESTED)) == SH_ERREXIT) {
        sh_flow = SH_STOP;
        sh_flow_status = rc;
    }
}

static int sh_simple(struct mrsh_simple_command *c, struct mrsh_command *compound) {
    char *first[8];
    struct sh_args local = {.v = first, .initial = first, .cap = 8};
    struct sh_args *a = &local;
    size_t i;
    struct sh_fd_frame files;
    int temp_count = 0, persist = 0, rc = 0;
    struct sh_saved *saved = 0;
    unsigned long substitutions_before = sh_substitutions;
    output_error = 0;
    pending_write_error = 0;
    if (c->name)
        rc = sh_expand(c->name, a);
    for (i = 0; !rc && i < c->arguments.len; i++) {
        struct mrsh_word *arg = c->arguments.data[i];
        if (a->n && sh_assignment_argument(arg) &&
            (!strcmp(sh_builtin_name(a, 0), "export") ||
             !strcmp(sh_builtin_name(a, 0), "readonly"))) {
            struct sh_word *w = sh_word_new();
            if (!w)
                rc = sh_no_memory();
            else {
                rc = sh_word(arg, w, 1);
                if (!rc)
                    rc = sh_arg(a, w->text);
                sh_word_free(w);
            }
        } else
            rc = sh_expand(arg, a);
    }
    if (!rc && a->n && c->assignments.len &&
        builtin_rank(sh_builtin_name(a, 0)) != BUILTIN_SPECIAL) {
        saved = sh_save();
        if (!saved)
            rc = sh_no_memory();
        else {
            saved->prefix = 1;
            /* A prefix assignment saves variables only, even for a function. */
            saved->files.mask = 0;
        }
    }
    for (i = 0; !rc && i < c->assignments.len; i++) {
        struct mrsh_assignment *x = c->assignments.data[i];
        /* A literal already has its final bytes. env_assign takes a copy. */
        if (x->value && x->value->type == MRSH_WORD_STRING)
            rc = sh_set(x->name, ((struct mrsh_word_string *)x->value)->str);
        else {
            struct sh_word *w = sh_word_new();
            if (!w) {
                rc = sh_no_memory();
                break;
            }
            rc = sh_word(x->value, w, 1);
            if (!rc)
                rc = sh_set(x->name, w->text);
            sh_word_free(w);
        }
        if (!rc && saved)
            env_find(sh_env, x->name)->flags |= SH_ENV_EXPORT;
    }
    /* Like dash, trace the expanded command before applying its own redirects.
     * Never let a closed diagnostic stream change the command's status. */
    if (!rc && (sh_options & SH_XTRACE) && (a->n || c->assignments.len)) {
        int prior = output_error;
        errsay("+");
        for (i = 0; i < c->assignments.len; i++) {
            struct mrsh_assignment *x = c->assignments.data[i];
            errsay(" ");
            errsay(x->name);
            errsay("=");
            errsay(env_get(x->name));
        }
        for (int j = 0; j < a->n; ++j) {
            errsay(" ");
            errsay(a->v[j]);
        }
        errsay("\n");
        output_error = prior;
    }
    if (c->io_redirects.len) {
        sh_fd_push(&files, 0);
        int n;
        if (!rc && !strcmp(sh_builtin_lookup(a, 1, &n), "exec")) {
            if (n != 1)
                rc = sh_fail("exec: redirections only");
            else
                persist = 1;
        }
        if (!rc && c->io_redirects.len > 16)
            rc = sh_fail("too many redirections");
    }
    for (i = 0; !rc && i < c->io_redirects.len; i++) {
        struct mrsh_io_redirect *r = c->io_redirects.data[i];
        struct sh_word *w = sh_word_new();
        if (!w) {
            rc = sh_no_memory();
            break;
        }
        rc = sh_word(r->name, w, 0);
        if (!rc)
            rc = sh_expand_home(w);
        if (!rc)
            rc = sh_redirect(r, w, &temp_count);
        sh_word_free(w);
    }
    if (!rc)
        rc = compound                                   ? sh_command_body(compound)
             : a->n                                     ? sh_dispatch(a)
             : sh_substitutions != substitutions_before ? sh_substatus
                                                        : 0;
    else if (compound)
        /* The body never ran, so it could not check its own status. */
        sh_errexit(rc);
    else if (a->n && script_depth && !sh_flow) {
        /* A failed redirection can prevent a requested safeguard from running. */
        const char *name = sh_builtin_name(a, 1);
        if (!strcmp(name, "set") || !strcmp(name, "exit") || !strcmp(name, "exec"))
            sh_stop_script(rc);
    }
    if (output_error) {
        /* Report before restoring stderr. A nested command or the tool
         * itself may already have supplied a diagnostic. */
        if (pending_write_error && error_ref != output_ref)
            error("write", pending_write_error);
        pending_write_error = 0;
        if (!rc)
            rc = 1;
    }
    if (c->io_redirects.len) {
        if (persist && !rc)
            files.mask = 0;
        rc = sh_fd_pop(&files, rc);
    }
    if (saved) {
        /* Restore only the prefix names. For example, IFS= read -r value
         * must keep the assignment made by read itself. */
        for (i = 0; i < c->assignments.len; i++) {
            struct mrsh_assignment *x = c->assignments.data[i];
            /* A function may unset a prefixed terminal variable. Restore its
             * default flag together with the assigned name only. */
            int mask = env_default_mask(x->name);
            sh_env_defaults = (sh_env_defaults & ~mask) | (saved->env_defaults & mask);
            free(env_take(&sh_env, x->name));
        }
        for (i = 0; i < c->assignments.len; i++) {
            struct mrsh_assignment *x = c->assignments.data[i];
            struct sh_env *e = env_take(&saved->env, x->name);
            if (e)
                env_put(&sh_env, e);
            if (!strcmp(x->name, "OPTIND"))
                sh_optoff = saved->optoff;
        }
        rc = sh_fd_pop(&saved->files, rc);
        sh_saved_frames = saved->saved_next;
        env_free(saved->aliases);
        env_free(saved->env);
        free(saved->args);
        sh_functions_free(saved->functions);
        free(saved);
    }
    sh_args_clear(a);
    return rc;
}
/* The existing simple-command redirect owner also scopes compound execution.
   This borrows the AST list; only its normal file/temp cleanup runs here. */
static int sh_command(struct mrsh_command *cmd) {
    if (cmd->redirects) {
        struct mrsh_simple_command scope = {0};
        scope.io_redirects = *cmd->redirects;
        return sh_simple(&scope, cmd);
    }
    return sh_command_body(cmd);
}

/* A condition can change user flags. Restore only the caller's test context. */
static int sh_condition(struct mrsh_array *body) {
    unsigned prior = sh_options & SH_TESTED;
    sh_options |= SH_TESTED;
    int rc = sh_array(body);
    sh_options = (sh_options & ~SH_TESTED) | prior;
    return rc;
}

static int sh_command_body(struct mrsh_command *cmd) {
    int rc = 0;
    size_t i;
    if (++sh_depth > SH_DEPTH) {
        sh_depth--;
        return sh_fail("execution nesting limit");
    }
    if (app_yield()) {
        sh_depth--;
        sh_flow = SH_STOP;
        sh_flow_status = 130;
        return 130;
    }
    switch (cmd->type) {
        case MRSH_SIMPLE_COMMAND:
            rc = sh_simple((void *)cmd, 0);
            break;
        case MRSH_BRACE_GROUP:
            rc = sh_array(&((struct mrsh_brace_group *)cmd)->body);
            break;
        case MRSH_SUBSHELL: {
            struct sh_saved *s = sh_save();
            int flow = sh_flow;
            if (!s) {
                rc = sh_no_memory();
                break;
            }
            script_depth++;
            rc = sh_array(&((struct mrsh_subshell *)cmd)->body);
            rc = sh_finish_traps(rc);
            script_depth--;
            rc = sh_restore(s, rc);
            sh_flow = flow;
            break;
        }
        case MRSH_IF_CLAUSE: {
            struct mrsh_if_clause *c = (void *)cmd;
            rc = sh_condition(&c->condition);
            if (!sh_flow) {
                if (!rc)
                    rc = sh_array(&c->body);
                else
                    rc = c->else_part ? sh_command(c->else_part) : 0;
            }
            break;
        }
        case MRSH_FOR_CLAUSE: {
            struct mrsh_for_clause *c = (void *)cmd;
            struct sh_args *a = calloc(1, sizeof *a);
            if (!a) {
                rc = sh_no_memory();
                break;
            }
            if (c->in) {
                for (i = 0; !rc && i < c->word_list.len; i++)
                    rc = sh_expand(c->word_list.data[i], a);
            } else
                for (i = 1; !rc && i < (size_t)sh_argc; i++)
                    rc = sh_arg(a, sh_argv[i]);
            if (!rc) {
                sh_loop++;
                for (i = 0; i < (size_t)a->n; i++) {
                    if (sh_set(c->name, a->v[i])) {
                        rc = 2;
                        break;
                    }
                    rc = sh_array(&c->body);
                    if (sh_flow == SH_CONTINUE)
                        sh_flow = SH_NORMAL;
                    else if (sh_flow)
                        break;
                }
                sh_loop--;
                if (sh_flow == SH_BREAK)
                    sh_flow = SH_NORMAL;
            }
            sh_args_free(a);
            break;
        }
        case MRSH_LOOP_CLAUSE: {
            struct mrsh_loop_clause *c = (void *)cmd;
            sh_loop++;
            while (!sh_flow) {
                int cond = sh_condition(&c->condition);
                if (sh_flow || ((cond == 0) != (c->type == MRSH_LOOP_WHILE)))
                    break;
                rc = sh_array(&c->body);
                if (sh_flow == SH_CONTINUE)
                    sh_flow = SH_NORMAL;
                if (app_yield()) {
                    rc = 130;
                    sh_flow = SH_STOP;
                    sh_flow_status = 130;
                    break;
                }
            }
            sh_loop--;
            if (sh_flow == SH_BREAK)
                sh_flow = SH_NORMAL;
            break;
        }
        case MRSH_CASE_CLAUSE: {
            struct mrsh_case_clause *c = (void *)cmd;
            struct sh_word *word = sh_word_new(), *pat = sh_word_new();
            int matched = 0;
            if (!word || !pat) {
                sh_word_free(word);
                sh_word_free(pat);
                rc = sh_no_memory();
                break;
            }
            rc = sh_word(c->word, word, 1);
            for (i = 0; !rc && !matched && i < c->items.len; i++) {
                struct mrsh_case_item *item = c->items.data[i];
                size_t j;
                for (j = 0; !matched && j < item->patterns.len; j++) {
                    sh_word_reset(pat);
                    rc = sh_word(item->patterns.data[j], pat, 0);
                    if (!rc)
                        rc = sh_quote_pattern(pat);
                    if (rc)
                        break;
                    matched = sh_pattern(pat->text, word->text);
                }
                if (matched)
                    rc = sh_array(&item->body);
            }
            sh_word_free(word);
            sh_word_free(pat);
            break;
        }
        case MRSH_FUNCTION_DEFINITION: {
            struct mrsh_function_definition *c = (void *)cmd;
            if (c->io_redirects.len) {
                rc = sh_fail("function redirections unsupported");
                break;
            }
            struct sh_function *replacement = sh_function_new(c->name, c->body);
            if (!replacement) {
                rc = sh_no_memory();
                break;
            }
            struct sh_function **slot = &sh_functions;
            while (*slot && strcmp((*slot)->name, c->name))
                slot = &(*slot)->next;
            struct sh_function *old = *slot;
            replacement->next = old ? old->next : 0;
            *slot = replacement;
            if (old) {
                old->next = 0;
                sh_functions_free(old);
            }
            break;
        }
    }

    sh_depth--;
    shell_status = rc;
    return rc;
}

static int sh_andor(struct mrsh_and_or_list *node) {
    if (node->type == MRSH_AND_OR_LIST_BINOP) {
        struct mrsh_binop *b = (void *)node;
        unsigned prior = sh_options & SH_TESTED;
        sh_options |= SH_TESTED;
        int rc = sh_andor(b->left);
        sh_options = (sh_options & ~SH_TESTED) | prior;
        if (!sh_flow && ((b->type == MRSH_BINOP_AND && !rc) || (b->type == MRSH_BINOP_OR && rc)))
            rc = sh_andor(b->right);
        return rc;
    }
    struct mrsh_pipeline *p = (void *)node;
    size_t i;
    int rc = 0, spool_error = 0;
    unsigned prior = sh_options & SH_TESTED;
    if (p->bang)
        sh_options |= SH_TESTED;
    short oldin = input_ref, oldout = output_ref, previous = -1;
    unsigned char previous_name[256];
    for (i = 0; i < p->commands.len && !sh_flow; i++) {
        short next = -1;
        unsigned char name[256];
        struct sh_saved *saved = p->commands.len > 1 ? sh_save() : 0;
        if (p->commands.len > 1 && !saved) {
            rc = sh_no_memory();
            spool_error = 1;
            break;
        }
        if (i + 1 < p->commands.len && sh_temp(&next, name)) {
            if (saved)
                sh_restore(saved, 0);
            rc = sh_fail("cannot create pipeline spool");
            spool_error = 1;
            break;
        }
        struct pipeline_writer writer;
        if (next >= 0) {
            writer = (struct pipeline_writer){pipeline_writers, next, 0};
            pipeline_writers = &writer;
        }
        input_ref = previous >= 0 ? previous : oldin;
        output_ref = next >= 0 ? next : oldout;
        int flow = sh_flow, flow_status = sh_flow_status;
        if (saved)
            script_depth++;
        rc = sh_command(p->commands.data[i]);
        if (sh_flow == SH_STOP)
            rc = sh_flow_status;
        if (saved) {
            rc = sh_finish_traps(rc);
            script_depth--;
            rc = sh_restore(saved, rc);
            sh_flow = flow;
            sh_flow_status = flow_status;
        }
        if (next >= 0)
            pipeline_writers = writer.outer;
        if (previous >= 0)
            sh_temp_close(previous, previous_name);
        previous = next;
        if (next >= 0)
            memcpy(previous_name, name, sizeof name);
        if (sh_cancelled(rc))
            break;
        /* An ordinary producer failure still permits the consumer to run.
         * An incomplete spool must never reach it, even under negation. */
        if (next >= 0 && writer.failed) {
            rc = sh_fail("cannot write pipeline spool");
            spool_error = 1;
            break;
        }
        if (next >= 0 && SetFPos(next, fsFromStart, 0)) {
            rc = sh_fail("cannot rewind pipeline spool");
            spool_error = 1;
            break;
        }
    }
    if (previous >= 0)
        sh_temp_close(previous, previous_name);
    sh_options = (sh_options & ~SH_TESTED) | prior;
    /* Ordinary groups already checked their own body. A skipped final && or ||
     * in a group must not become a second, unguarded failure. */
    struct mrsh_command *first = p->commands.data[0];
    if (!p->bang && (spool_error || p->commands.len > 1 || first->type == MRSH_SIMPLE_COMMAND ||
                     first->type == MRSH_SUBSHELL))
        sh_errexit(rc);
    return sh_flow == SH_STOP || spool_error ? rc : p->bang ? !rc : rc;
}

static int sh_run_lists(struct mrsh_array *a, int consume) {
    size_t i;
    int rc = 0;
    for (i = 0; i < a->len && !sh_flow; i++) {
        struct mrsh_command_list *c = a->data[i];
        if (c->ampersand)
            return sh_fail("background jobs are not implemented");
        rc = sh_andor(c->and_or_list);
        if (consume) {
            a->data[i] = NULL;
            mrsh_command_list_destroy(c);
        }
        shell_status = rc;
    }
    return rc;
}

static int sh_array(struct mrsh_array *a) {
    return sh_run_lists(a, 0);
}

/* Let the parser free its partial tree before propagating the interrupt.
   No command from a cancelled parse may run. */
static int sh_parse_cancel(void) {
    if (!app_yield())
        return 0;
    sh_flow = SH_STOP;
    sh_flow_status = 130;
    return 1;
}

/* Stop at each line so read and nested sh can consume the next record.
 * Keep the original script reference even if exec redirects standard input. */
static long sh_input(int ref, char *data, size_t size) {
    if (sh_parse_cancel())
        return -1;
    size_t used = 0;
    while (used < size) {
        char c;
        long count = stream_read(ref, &c, 1);
        if (count <= 0 && sh_parse_cancel())
            return -1;
        if (!count)
            break;
        if (count < 0 || !c)
            return -1;
        data[used++] = c == '\r' ? '\n' : c;
        if (data[used - 1] == '\n')
            break;
    }
    return used;
}

static int sh_parse_source(const char *source, size_t n, int by_line, int check_only,
                           struct sh_env *aliases, struct mrsh_buffer *file) {
    int buffered_lines = by_line && source;
    struct mrsh_parser *parser = file     ? mrsh_parser_with_buffer(file)
                                 : source ? mrsh_parser_with_data(source, n)
                                          : mrsh_parser_with_reader(input_ref, sh_input);
    if (parser && (!source || n >= 256))
        mrsh_parser_set_cancel(parser, sh_parse_cancel);
    int rc = 0;
    unsigned lines = 0;
    /* A here-document may end a buffered program. Continue parsing until EOF.
     * On a stream, leave following records available to commands like read. */
    while (!sh_flow) {
        /* A fresh command list per line resets mrsh's list-length poll. */
        if (buffered_lines && !(++lines & 7) && sh_parse_cancel())
            break;
        struct sh_env *active = buffered_lines ? aliases : sh_aliases;
        if (parser)
            mrsh_parser_set_alias_func(parser, active ? sh_alias_value : NULL, active);
        struct mrsh_program *program =
            by_line ? mrsh_parse_line(parser) : mrsh_parse_program(parser);
        if (mrsh_parser_error(parser, 0)) {
            rc = sh_flow == SH_STOP ? sh_flow_status : sh_fail(mrsh_parser_error(parser, 0));
            mrsh_program_destroy(program);
            break;
        }
        if (!program) {
            if (by_line && mrsh_parser_eof(parser))
                break;
            rc = sh_fail("parser allocation failed");
            break;
        }
        int empty = !program->body.len;
        if (!empty && !check_only)
            rc = sh_run_lists(&program->body, program->body.len >= 32);
        mrsh_program_destroy(program);
        if (mrsh_parser_eof(parser))
            break;
        if (empty && !by_line) {
            rc = sh_fail("unconsumed source");
            break;
        }
    }
    mrsh_parser_destroy(parser);
    return rc;
}

static int sh_source_input(const char *source, struct mrsh_buffer *file) {
    size_t n = file ? file->len - 1 : source ? strlen(source) : 0;
    int rc;
    if (sh_depth >= SH_DEPTH || sh_source_depth >= 8)
        return sh_fail("source nesting limit");
    if (!native_heap_room(0, 16384L, 1))
        return sh_fail("insufficient parser working memory");
    sh_source_depth++;
    if (n >= 1024 && strchr(source, '\n')) {
        /* Keep only one complete command (including any compound body) live
         * during CLX admission. Check syntax before effects, using the same
         * initial aliases on both passes even if the script redefines them. */
        struct sh_env *aliases;
        if (env_clone(sh_aliases, &aliases))
            rc = sh_no_memory();
        else {
            /* Literal lines need no disposable syntax trees. Execution
             * still uses the ordinary parser and the initial alias set. */
            int literal = aliases ? 0 : mrsh_literal_lines(source, sh_parse_cancel);
            rc = literal < 0 ? sh_flow_status
                 : literal   ? 0
                             : sh_parse_source(source, n, 1, 1, aliases, NULL);
            if (!rc && !sh_flow)
                rc = sh_parse_source(source, n, 1, 0, aliases, file);
            env_free(aliases);
        }
    } else
        rc = sh_parse_source(source, n, !source, 0, NULL, file);
    sh_source_depth--;
    if (sh_flow == SH_RETURN || sh_flow == SH_STOP)
        rc = sh_flow_status;
    return rc;
}

int shell_run(const char *source) {
    history_add(source);
    return shell_run_unrecorded(source);
}

int shell_run_unrecorded(const char *source) {
    int rc;
    sh_flow = SH_NORMAL;
    output_error = 0;
    /* Persistent redirections end at the next interactive prompt. */
    struct sh_fd_frame files;
    sh_fd_push(&files, ~0U);
    rc = sh_source(source);
    rc = sh_fd_pop(&files, rc);
    terminal_restore();
    prompt_dirty = 1;
    if (sh_flow == SH_RETURN || sh_flow == SH_STOP)
        rc = sh_flow_status;
    sh_flow = SH_NORMAL;
    shell_status = rc;
    return rc;
}

void shell_profile(void) {
    char native[PATH_CAP];
    CInfoPBRec pb;
    if (resolve("/etc/profile", native) || info(native, &pb)) {
        term_puts("Profile unavailable; using built-in defaults.\n");
        return;
    }
    char *args[] = {"/etc/profile"};
    struct sh_fd_frame files;
    sh_fd_push(&files, ~0U);
    int rc = sh_file(args[0], 1, args, 1, 0);
    rc = sh_fd_pop(&files, rc);
    terminal_restore();
    prompt_dirty = 1;
    if (sh_cancelled(rc))
        term_puts("Profile interrupted; built-ins remain available.\n");
    else if (rc)
        term_puts("Profile returned an error; built-ins remain available.\n");
    sh_flow = SH_NORMAL;
    shell_status = rc;
}
