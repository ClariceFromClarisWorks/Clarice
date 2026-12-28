/* Completion query state retains no catalog entries or executable images. */
#include "name-columns.h"
#define COMPLETION_PAGE 16
#define COMPLETION_SCAN_BATCH 8
#define COMPLETION_SPAN 24
typedef struct {
    const char *prefix;
    char common[PATH_CAP];
    int count, show, shown, stop, page_count, page_chars;
    int root, listing, mode, limit, longest, columns, width, cell, resume, next_index, error,
        mounts, devices, ambiguous_mount;
    short volume;
    long parent;
    unsigned long modified;
} Completion;
/* Command names retain common-prefix completion. Filename queries enumerate
 * the live catalog, retaining only a prefix and a validated resume position. */
/* Completion streams the live File Manager catalog instead of retaining an
 * index of matches. Display pages are bounded; a later Tab must still observe
 * Finder-side catalog changes and validate its saved resume position. */
static int completion_prefix(const char *s, const char *p) {
    for (; *p; s++, p++)
        if (!*s || tolower((unsigned char)*s) != tolower((unsigned char)*p))
            return 0;
    return 1;
}
static void completion_item(Completion *c, const char *name) {
    if (c->stop || strlen(name) >= PATH_CAP || !completion_prefix(name, c->prefix))
        return;
    if (c->listing) {
        say(name);
        say("\n");
        if (output_error)
            c->stop = 1;
        return;
    }
    if (c->mode) {
        c->count++;
        if (c->mode == 3) {
            strcpy(c->common, name);
            c->stop = 1;
        } else if (c->mode == 1) {
            if (c->limit && c->count > c->limit) {
                c->stop = 1;
                return;
            }
            int n = strlen(name);
            if (n > c->longest)
                c->longest = n;
        } else {
            if (!c->shown)
                term_puts("\n");
            int length = strlen(name), width = app_columns();
            /* A live catalog change can widen a name between the two passes. */
            if (length > c->longest) {
                if (c->page_count) {
                    term_puts("\n");
                    c->page_count = 0;
                }
                c->longest = length;
                c->cell = length + 2;
                memset(c->common, ' ', c->cell);
                c->common[c->cell] = 0;
                c->width = 0;
            }
            if (width != c->width) {
                if (c->page_count) {
                    term_puts("\n");
                    c->page_count = 0;
                }
                c->width = width;
                c->columns = name_columns(c->longest, width);
            }
            if (c->page_count) {
                term_puts(c->common + c->page_chars);
            }
            term_puts(name);
            c->page_chars = length;
            c->shown++;
            if (++c->page_count == c->columns) {
                term_puts("\n");
                c->page_count = 0;
            }
            if (c->limit && c->shown == c->limit)
                c->stop = 1;
        }
        return;
    }
    if (!c->count)
        strcpy(c->common, name);
    else {
        int i = 0;
        while (c->common[i] && name[i] &&
               tolower((unsigned char)c->common[i]) == tolower((unsigned char)name[i]))
            i++;
        c->common[i] = 0;
    }
    c->count++;
    if (!c->show) {
        if (c->count > 1 && strlen(c->common) <= strlen(c->prefix))
            c->stop = 1;
        return;
    }
    if (c->shown && (c->page_count == COMPLETION_PAGE ||
                     c->page_chars + (int)strlen(name) + 2 > app_columns() * 4)) {
        /* A remote query must never ask the local keyboard for a page. */
        if (shell_session_remote_io()) {
            term_puts("\nMore matches - type a longer prefix");
            c->stop = 1;
            return;
        }
        if (!app_completion_more()) {
            c->stop = app_completion_poll() ? 2 : 1;
            return;
        }
        c->page_count = c->page_chars = 0;
    }
    if (!c->shown)
        term_puts("\n");
    term_puts(name);
    term_puts("  ");
    c->shown++;
    c->page_count++;
    c->page_chars += strlen(name) + 2;
}
/* Use the real prefix matcher with only the builtin table. User functions,
 * PATH entries and pending keystrokes must not affect installation checks. */
static int selftest_completion(void) {
    Completion query = {.prefix = "ec"};
    for (int i = 0; builtins[i].name[0] && !query.stop; i++)
        completion_item(&query, builtins[i].name);
    return query.count == 1 && !strcmp(query.common, "echo");
}

static void complete_functions(Completion *);
static int function_named(const char *);
static int completion_poll(Completion *c) {
    return c->listing || shell_session_remote_io() ? app_yield() : app_completion_poll();
}
/* Volume order can change on every call. Scan the small live list and
 * preserve the original prefix only if another mounted disk also matches. */
static void complete_volumes(Completion *c) {
    char label[32], candidate[100], prefix[100];
    if (c->mode == 3 && mount_key(c->prefix, strlen(c->prefix), prefix))
        return;
    int matches = 0;
    for (int i = 1; !c->stop; ++i) {
        int e = volume_name(i, label);
        if (e) {
            if (e != nsvErr) {
                c->error = e;
                c->stop = 2;
            }
            break;
        }
        if (completion_poll(c)) {
            c->stop = 2;
            break;
        }
        if (volume_key(label, candidate))
            continue;
        if (c->mode == 3) {
            if (!completion_prefix(candidate, prefix))
                continue;
            ++matches;
            if (!c->count && i >= c->resume) {
                mount_display(candidate);
                strcpy(c->common, candidate);
                strcat(c->common, "/");
                c->count = 1;
                c->next_index = i + 1;
            }
            if (matches > 1 && c->count) {
                c->ambiguous_mount = 1;
                break;
            }
        } else {
            mount_display(candidate);
            strcat(candidate, "/");
            completion_item(c, candidate);
        }
    }
}

static void complete_directory(const char *dir, Completion *c, int command) {
    char native[PATH_CAP], canonical[PATH_CAP], candidate[100], full[PATH_CAP];
    CInfoPBRec pb;
    unsigned char name[256];
    int index = 1, e, ordered = 0;
    size_t dir_length = strlen(dir);
    if (c->stop)
        return;
    if (!strncmp(dir, "/sys", 4)) {
        SysNode node;
        int kind = sys_lookup(dir, &node);
        if (kind) {
            if (command || kind < 0 || kind == SYS_VALUE)
                return;
            if (kind == SYS_VOLUMES) {
                complete_volumes(c);
                return;
            }
            for (int i = c->mode == 3 && c->resume > 0 ? c->resume - 1 : 0; !c->stop; i++) {
                int type;
                e = sys_child(kind, i, candidate, &type);
                if (e)
                    break;
                if (type != SYS_VALUE)
                    strcat(candidate, "/");
                c->next_index = i + 2;
                completion_item(c, candidate);
            }
            return;
        }
    }
    if (builtin_directory(dir)) {
        if (!command) {
            int i = c->mode == 3 && c->resume > 0 ? c->resume - 1 : 0;
            for (; builtins[i].name[0] && !c->stop; i++) {
                if (i && !(i % COMPLETION_SCAN_BATCH) && completion_poll(c)) {
                    c->stop = 2;
                    break;
                }
                c->next_index = i + 2;
                if (!strncmp(builtins[i].name, c->prefix, strlen(c->prefix)))
                    completion_item(c, builtins[i].name);
            }
        }
        return;
    }
    if (c->mode == 2) {
        /* The width and display passes share this invocation's resolved parent. */
        memset(&pb, 0, sizeof pb);
        pb.hFileInfo.ioFlAttrib = 16;
        pb.dirInfo.ioVRefNum = c->volume;
        pb.dirInfo.ioDrDirID = c->parent;
        pb.dirInfo.ioDrMdDat = c->modified;
        native[0] = canonical[0] = 0;
        if (c->mounts)
            strcpy(canonical, "/mnt");
        e = 0;
    } else
        e = cli_resolve_info(dir, native, canonical, &pb);
    if (e && (e != fnfErr || resolve_ex(dir, native, canonical, 1) || strcmp(canonical, "/mnt"))) {
        if (c->mode) {
            c->error = e;
            c->stop = 2;
        }
        return;
    }
    if (!strcmp(canonical, "/mnt")) {
        c->mounts = 1;
        complete_volumes(c);
        return;
    }
    if (!(pb.hFileInfo.ioFlAttrib & 16))
        return;
    short vol = pb.dirInfo.ioVRefNum;
    long id = pb.dirInfo.ioDrDirID;
    if (c->mode == 3 && c->volume == vol && c->parent == id &&
        c->modified == (unsigned long)pb.dirInfo.ioDrMdDat && c->resume > 0)
        index = c->resume;
    else
        c->resume = 1; /* A fresh scan already covers the portion before the old cursor. */
    if (c->mode != 2) {
        c->devices = serial_directory(native);
        c->root = !strcmp(canonical, "/") ? (sys_available() ? 2 : 1) : 0;
    }
    /* The synthetic entry occupies the first slot for root completion. */
    if (c->root && !command) {
        if (index == 1) {
            c->next_index = 2;
            completion_item(c, "builtin/");
        }
        if (c->root == 2 && index <= 2 && !c->stop) {
            c->next_index = 3;
            completion_item(c, "sys/");
        }
        index = index > c->root ? index - c->root : 1;
    }
    if (c->devices && c->mode != 2 && !command)
        c->devices |= adb_devices(NULL) | sound_device() | slot_devices();
    /* Native catalog probes always stay in File Manager coordinates. */
    int slots = 0;
    if (c->devices && !command) {
        slots = DEVICE_SLOTS + storage_slots();
        for (; index <= slots && !c->stop; index++) {
            char node[12];
            const char *device = device_name(index, c->devices, node);
            if (!device)
                continue;
            c->next_index = index + 1;
            completion_item(c, device);
        }
        index -= slots;
    }
    c->volume = vol;
    c->parent = id;
    c->modified = (unsigned long)pb.dirInfo.ioDrMdDat;
    unsigned items = (unsigned short)pb.dirInfo.ioDrNmFls;
    int next_probe = COMPLETION_SCAN_BATCH + 1, preceding = 0;
    size_t native_length = strlen(native);
    if (native_length && native[native_length - 1] != ':')
        native_length++;
    memset(&pb, 0, sizeof pb);
    while (!c->stop) {
        if (index > 1 && !((index - 1) % COMPLETION_SCAN_BATCH) && completion_poll(c)) {
            c->stop = 2;
            break;
        }
        if (index == 9 && catalog_alnum((unsigned char)c->prefix[0]))
            ordered = classic_catalog_order(vol);
        /* A forward index jump on classic HFS traverses the intervening records
     inside the File Manager. Limit each jump and poll between them. */
        if (index > 32767) {
            c->error = paramErr;
            c->stop = 2;
            break;
        }
        if (ordered && !c->devices && !command && !c->show && (preceding || c->count >= 2) &&
            index >= next_probe && items >= 4 * COMPLETION_SPAN &&
            index <= 32768 - COMPLETION_SPAN && (unsigned)index + COMPLETION_SPAN - 1 <= items &&
            dir_length + 96 < sizeof full) {
            int last = index + COMPLETION_SPAN - 1;
            pb.hFileInfo.ioNamePtr = name;
            pb.hFileInfo.ioVRefNum = vol;
            pb.hFileInfo.ioDirID = id;
            pb.hFileInfo.ioFDirIndex = last;
            e = PBGetCatInfoSync(&pb);
            if (e && e != fnfErr) {
                c->error = e;
                c->stop = 2;
                break;
            }
            if (!e && name[0] > 31) {
                c->error = bdNamErr;
                c->stop = 2;
                break;
            }
            if (!e) {
                name[name[0] + 1] = 0;
                /* If even the far end precedes the prefix, none can match. If we've
       already seen two matches, a complete ASCII common prefix on both
       boundaries cannot be shortened by any name sorted between them. */
                int before =
                    catalog_past_prefix((const unsigned char *)c->prefix, (const char *)name + 1);
                int inside = c->count >= 2 && completion_prefix((char *)name + 1, c->common);
                if (inside) {
                    for (const char *q = c->common; *q; q++)
                        if (!catalog_alnum((unsigned char)*q)) {
                            inside = 0;
                            break;
                        }
                }
                if (before || inside) {
                    if (inside)
                        c->count += last - index + 1;
                    index = last + 1;
                    next_probe = index;
                    if (completion_poll(c)) {
                        c->stop = 2;
                        break;
                    }
                    continue;
                }
            }
            next_probe = last + 1;
        }
        pb.hFileInfo.ioNamePtr = name;
        pb.hFileInfo.ioVRefNum = vol;
        pb.hFileInfo.ioDirID = id;
        pb.hFileInfo.ioFDirIndex = index++;
        e = PBGetCatInfoSync(&pb);
        if (e) {
            if (e != fnfErr) {
                c->error = e;
                c->stop = 2;
            }
            break;
        }
        if (name[0] > 31) {
            c->error = bdNamErr;
            c->stop = 2;
            break;
        }
        name[name[0] + 1] = 0;
        if (c->root && same_name((char *)name + 1, "builtin"))
            continue;
        if (c->devices && device_present((char *)name + 1, c->devices))
            continue;
        if (ordered && catalog_past_prefix(name + 1, c->prefix))
            break;
        preceding = ordered &&
                    catalog_past_prefix((const unsigned char *)c->prefix, (const char *)name + 1);
        if (encode_name((char *)name + 1, candidate, sizeof candidate) ||
            !completion_prefix(candidate, c->prefix))
            continue;
        size_t length = strlen(candidate);
        int folder = pb.hFileInfo.ioFlAttrib & 16, link = is_link(&pb);
        if ((link || command > 1) && dir_length + length + 2 >= sizeof full) {
            if (c->mode) {
                c->error = bdNamErr;
                c->stop = 2;
                break;
            }
            continue;
        }
        if (link || command > 1) {
            /* Match the execution lookup when PATH already ends in a slash. */
            size_t end = dir_length;
            memcpy(full, dir, end);
            if (!end || full[end - 1] != '/')
                full[end++] = '/';
            memcpy(full + end, candidate, length + 1);
        }
        if (command) {
            if (folder || builtin_rank(candidate) || function_named(candidate) ||
                (!link && native_length + name[0] >= 255))
                continue;
            /* The first PATH directory has no earlier executable to shadow this entry.
      Open its catalog leaf directly; Clarice links still use normal resolution. */
            if (!(link ? program_kind(full) : program_kind_at(candidate, vol, id, name)))
                continue;
            if (command > 1) {
                char selected[PATH_CAP];
                if (command_path(candidate, selected, 0) != 1 || strcmp(selected, full))
                    continue;
            }
        } else {
            if (link) {
                short v;
                long d;
                folder = !directory(full, &v, &d);
            }
            if (folder)
                strcat(candidate, "/");
        }
        c->next_index = index + (command ? 0 : c->root) + slots;
        completion_item(c, candidate);
    }
}
static void complete_commands(Completion *c, int include_path) {
    for (int i = 0; builtins[i].name[0] && !c->stop; i++) {
        if (i && !(i % COMPLETION_SCAN_BATCH) && completion_poll(c)) {
            c->stop = 2;
            return;
        }
        /* A PATH tool is always available through /builtin, but offer
           the bare name only when it can actually be selected. */
        if (include_path && builtins[i].rank == BUILTIN_PATH && !function_named(builtins[i].name)) {
            char selected[PATH_CAP];
            if (!completion_prefix(builtins[i].name, c->prefix) ||
                command_path(builtins[i].name, selected, NULL) != 1)
                continue;
        }
        completion_item(c, builtins[i].name);
    }
    if (!include_path || c->stop)
        return;
    complete_functions(c);
    for (int i = 0; ftp_aliases[i] && !c->stop; i++) {
        const char *name = ftp_aliases[i];
        char selected[PATH_CAP];
        int kind;
        if (completion_prefix(name, c->prefix) && !function_named(name) &&
            command_path(name, selected, &kind) == 1 && kind == PROGRAM_FTP_ALIAS)
            completion_item(c, name);
    }
    const char *start = env_get("PATH"), *path = start;
    int position = 1;
    char dir[PATH_CAP];
    while (!c->stop && path) {
        const char *last = path;
        if (!path_entry(&path, dir))
            break;
        if (builtin_directory(dir) || repeated_directory(start, last))
            continue;
        complete_directory(dir, c, position);
        position = 2;
    }
}

static int show_commands(int all) {
    Completion c = {.prefix = "", .listing = 1};
    complete_commands(&c, all);
    return c.stop == 2 ? 130 : output_error ? 1 : 0;
}
/* Keep the catalog cursor with the shell that started the query. The local
 * editor stays resident. A remote shell allocates its state on the first Tab. */
typedef struct {
    char previous[LINE_CAP];
    int previous_cursor, previous_width, directory_stage;
    char cycle_prefix[100];
    int cycle_active, cycle_next;
    short cycle_volume;
    long cycle_parent;
    unsigned long cycle_modified;
} CompletionState;
static CompletionState local_completion = {.previous_cursor = -1};
static void reset_completion(CompletionState *state) {
    state->previous_cursor = -1;
    state->directory_stage = state->cycle_active = state->cycle_next = 0;
}
static int complete_line(CompletionState *state, char *line, int *cursor) {
    Completion c;
    memset(&c, 0, sizeof c);
    c.show = state->previous_cursor == *cursor && state->previous_width == app_columns() &&
             !strcmp(state->previous, line);
    if (!c.show)
        reset_completion(state);
    char token[PATH_CAP], dir[PATH_CAP], encoded[LINE_CAP];
    int start = 0, q = 0, j = 0, i, cmd = 1;
    const char *base;
    for (i = 0; i < *cursor; i++) {
        char ch = line[i];
        if (ch == '\\' && q != 1) {
            i++;
            continue;
        }
        if (ch == '\'' && q != 2) {
            q = q == 1 ? 0 : 1;
            continue;
        }
        if (ch == '"' && q != 1) {
            q = q == 2 ? 0 : 2;
            continue;
        }
        if (!q && (ch == ' ' || ch == '\t')) {
            start = i + 1;
            cmd = 0;
        }
    }
    q = 0;
    for (i = start; i < *cursor; i++) {
        char ch = line[i];
        if (ch == '\'' && q != 2) {
            q = q == 1 ? 0 : 1;
            continue;
        }
        if (ch == '"' && q != 1) {
            q = q == 2 ? 0 : 2;
            continue;
        }
        if (ch == '\\' && q != 1 && i + 1 < *cursor)
            ch = line[++i];
        if (j >= PATH_CAP - 2) {
            state->previous_cursor = -1;
            return 0;
        }
        token[j++] = ch;
    }
    token[j] = 0;
    /* Only a literal first argument can be a management action. */
    int local = start >= 11 && !strncmp(line, "appinstall", 10);
    int primary = start >= 8 && !strncmp(line, "clarice", 7);
    int first = primary ? 7 : 10;
    if ((primary || local) && (int)strspn(line + first, " \t") == start - first) {
        c.prefix = token;
        for (int n = 0; local_actions[n][0] && !c.stop; n++)
            completion_item(&c, local_actions[n]);
        if (primary)
            for (int n = 0; clarice_actions[n][0] && !c.stop; n++)
                completion_item(&c, clarice_actions[n]);
        else
            completion_item(&c, "--help");
    } else if (cmd && !strchr(token, '/')) {
        c.prefix = token;
        complete_commands(&c, 1);
        /* Do not change a resolvable spelling into another implementation.
         * A failed, partial prefix can still grow without losing its case. */
        if (!c.show && c.count && c.stop != 2 && *token && strcmp(token, c.common)) {
            size_t n = strlen(token);
            if (builtin_rank(token) || function_named(token) ||
                (strlen(c.common) == n && command_path(token, dir, NULL) > 0))
                strcpy(c.common, token);
            else if (c.count > 1)
                memcpy(c.common, token, n);
        }
    } else {
        /* Only ambiguous mount completions retain a terminal slash while
         * cycling. A new keystroke makes it a normal directory separator. */
        if (state->cycle_active && j && token[j - 1] == '/')
            token[--j] = 0;
        char *slash = strrchr(token, '/');
        if (slash && slash != token && slash[-1] == '\\') {
            const char *volume = mount_argument(token, unix_cwd);
            if (volume && slash < mount_end(volume))
                slash = volume == token ? NULL : token + (volume - token) - 1;
        }
        if (slash) {
            size_t n = (size_t)(slash - token) + 1;
            if (line[start] == '~' && token[0] == '~' && token[1] == '/') {
                const char *home = env_get("HOME");
                size_t h = strlen(home);
                if (h + n - 1 >= sizeof dir)
                    return 0;
                memcpy(dir, home, h);
                memcpy(dir + h, token + 1, n - 1);
                dir[h + n - 1] = 0;
            } else {
                memcpy(dir, token, n);
                dir[n] = 0;
            }
            base = slash + 1;
        } else {
            strcpy(dir, ".");
            base = token;
        }
        if (slash && !*base && !state->cycle_active) {
            if (c.show && state->directory_stage == 2)
                return 1;
            int limit = c.show && state->directory_stage == 1 ? 0 : COMPLETION_PAGE;
            c.prefix = base;
            c.mode = 1;
            c.show = 1;
            c.limit = limit;
            complete_directory(dir, &c, 0);
            if (c.stop == 2) {
                if (c.error)
                    error("completion", c.error);
                reset_completion(state);
                return -1;
            }
            int more = limit && c.count > limit;
            c.width = app_columns();
            c.columns = name_columns(c.longest, c.width);
            c.cell = c.longest + 2;
            memset(c.common, ' ', c.cell);
            c.common[c.cell] = 0;
            c.mode = 2;
            c.count = c.stop = 0;
            complete_directory(dir, &c, 0);
            if (c.page_count)
                term_puts("\n");
            if (c.stop == 2) {
                if (c.error)
                    error("completion", c.error);
                reset_completion(state);
                return -1;
            }
            if (more)
                term_puts("More matches - press Tab again to show all\n");
            state->directory_stage = more ? 1 : 2;
            strcpy(state->previous, line);
            state->previous_cursor = *cursor;
            state->previous_width = app_columns();
            return 1;
        }
        if (!slash && !*base) {
            /* An empty argument retains the existing common-prefix behaviour. */
            c.prefix = base;
            complete_directory(dir, &c, 0);
        } else {
            /* The original prefix survives replacement; catalog order is the cycle
             * order. Resume at the next index, with live parent identity validation. */
            if (!state->cycle_active) {
                if (strlen(base) >= sizeof state->cycle_prefix)
                    return 0;
                strcpy(state->cycle_prefix, base);
                state->cycle_next = 1;
                state->cycle_volume = 0;
                state->cycle_parent = 0;
                state->cycle_modified = 0;
            }
            c.prefix = state->cycle_prefix;
            c.mode = 3;
            c.show = 1;
            c.resume = state->cycle_next;
            c.volume = state->cycle_volume;
            c.parent = state->cycle_parent;
            c.modified = state->cycle_modified;
            complete_directory(dir, &c, 0);
            if (!c.count && c.stop != 2 && c.resume > 1) {
                c.resume = 1;
                complete_directory(dir, &c, 0);
            }
            if (c.count) {
                state->cycle_next = c.next_index;
                state->cycle_volume = c.volume;
                state->cycle_parent = c.parent;
                state->cycle_modified = c.modified;
                state->cycle_active = 1;
            }
            c.show = 0;
        }
        if (c.count && slash) {
            size_t n = (size_t)(slash - token) + 1;
            if (n + strlen(c.common) >= PATH_CAP) {
                state->previous_cursor = -1;
                return 0;
            }
            memmove(c.common + n, c.common, strlen(c.common) + 1);
            memcpy(c.common, token, n);
        }
    }
    if (c.shown)
        term_puts("\n");
    if (c.stop == 2) {
        if (c.error)
            error("completion", c.error);
        reset_completion(state);
        return -1;
    }
    if (!c.count) {
        state->previous_cursor = -1;
        return 0;
    }
    if (c.show)
        return c.count;
    /* Normalize mixed quoting to safe unquoted escapes. If the cursor is inside
    a quote, retain that quote so the unchanged suffix remains meaningful. */
    j = 0;
    if (q)
        encoded[j++] = q == 1 ? '\'' : '"';
    for (i = 0; c.common[i]; i++) {
        unsigned char ch = c.common[i];
        const char *escape = q == 2 ? "\\\"$`" : q == 1 ? "" : " \t\\'\"$`><&;|()*?[]{}";
        if (j + 7 >= LINE_CAP) {
            state->previous_cursor = -1;
            return 0;
        }
        if (q == 1 && ch == '\'') {
            encoded[j++] = '\'';
            encoded[j++] = '\\';
            encoded[j++] = '\'';
            encoded[j++] = '\'';
        } else {
            if (strchr(escape, ch) || (!q && !i && ch == '~' && line[start] != '~'))
                encoded[j++] = '\\';
            encoded[j++] = ch;
        }
    }
    int tail = *cursor;
    if (!c.mode && c.count == 1 && j && encoded[j - 1] != '/') {
        if (q) {
            encoded[j++] = q == 1 ? '\'' : '"';
            if (line[tail] == encoded[j - 1])
                tail++;
        }
        encoded[j++] = ' ';
    }
    encoded[j] = 0;
    if (start + j + (int)strlen(line + tail) >= LINE_CAP) {
        state->previous_cursor = -1;
        return 0;
    }
    memmove(line + start + j, line + tail, strlen(line + tail) + 1);
    memcpy(line + start, encoded, j);
    *cursor = start + j;
    strcpy(state->previous, line);
    state->previous_cursor = *cursor;
    state->previous_width = app_columns();
    /* A unique directory starts a fresh listing on the next Tab. */
    if (c.mode == 3 && !c.ambiguous_mount && j && encoded[j - 1] == '/')
        state->cycle_active = 0;
    return c.count;
}

void shell_completion_reset(void) {
    reset_completion(&local_completion);
}
int shell_complete(char *line, int *cursor) {
    return complete_line(&local_completion, line, cursor);
}
