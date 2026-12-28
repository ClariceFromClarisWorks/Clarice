/*
 * $OpenBSD: pch.c,v 1.37 2007/09/02 15:19:33 deraadt Exp $
 * $DragonFly: src/usr.bin/patch/pch.c,v 1.6 2008/08/10 23:35:40 joerg Exp $
 * $NetBSD: pch.c,v 1.34 2024/07/12 15:48:39 manu Exp $
 */

/*
 * patch - a program to apply diffs to original files
 *
 * Copyright 1986, Larry Wall
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following condition is met:
 * 1. Redistributions of source code must retain the above copyright notice,
 * this condition and the following disclaimer.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 * -C option added in 1998, original code by Marc Espie, based on FreeBSD
 * behaviour
 */
/* Clarice adaptation, 2026-12-23, NetBSD usr.bin/patch at
 * 2d14a5ac52347c15248c19373f50b36d52ef8cf4 (pch.c 1.34, patch.c 1.35).
 * Stream the unified hunk reader, exact match and copy loop together.
 * Keep only the current lines in memory. No implicit names or reject files. */
#include <limits.h>
#include <stdbool.h>
#include "../compat.h"
#include "../../help-output.h"
#include "../safe-save.h"
#ifdef __m68k__
#include "../../commands/mac-files.h"
#endif

typedef struct {
    char *data;
    size_t capacity, len;
} PatchLine;

typedef struct {
    long first, count;
} Range;

static FILE *ifp, *pfp, *ofp;
static PatchLine input, patch;
static long last_frozen_line, written, hunk;
static bool reverse, dry_run, ended;

static void fail(int code, const char *message) __attribute__((noreturn));
static void fail(int code, const char *message) {
    if (hunk)
        fprintf(stderr, "patch: hunk %ld: %s\n", hunk, message);
    else
        fprintf(stderr, "patch: %s\n", message);
    /* The runtime closes streams before the Core aborts any outstanding save. */
    exit(code);
}

static void malformed(void) __attribute__((noreturn));
static void malformed(void) {
    fail(2, "invalid or incomplete unified diff");
}

static bool read_line(FILE *fp, PatchLine *line) {
    ssize_t n = getline(&line->data, &line->capacity, fp);
    if (ferror(fp))
        fail(2, "read failed");
    if (n < 0)
        return false;
    line->len = n;
    if (memchr(line->data, 0, line->len))
        fail(2, "binary input");
    if (fp == pfp && line->data[n - 1] != '\n')
        malformed();
    return true;
}

static long getskiplinenum(char **s) {
    long n = 0;
    if (**s < '0' || **s > '9')
        malformed();
    do {
        int digit = *(*s)++ - '0';
        if (n > (LONG_MAX - digit) / 10)
            malformed();
        n = n * 10 + digit;
    } while (**s >= '0' && **s <= '9');
    return n;
}

/* Unified ranges in another_hunk(). A zero-length range describes the
 * position after its line, including position zero in an empty file. */
static Range range(char **s) {
    Range r = {getskiplinenum(s), 1};
    if (**s == ',') {
        (*s)++;
        r.count = getskiplinenum(s);
    }
    if ((!r.first && r.count) || r.first >= LONG_MAX - r.count)
        malformed();
    if (!r.count)
        r.first++;
    return r;
}

static void dump_line(const char *bytes, size_t len) {
    if (!len || ended)
        fail(1, "text after missing final newline");
    if (!dry_run && fwrite(bytes, 1, len, ofp) != len)
        fail(2, "write failed");
    ended = bytes[len - 1] != '\n';
    written++;
}

static void copy_till(long lastline) {
    if (last_frozen_line > lastline)
        fail(1, "misordered hunks");
    while (last_frozen_line < lastline) {
        if (!read_line(ifp, &input))
            fail(1, "target too short");
        dump_line(input.data, input.len);
        last_frozen_line++;
    }
}

/* A missing-newline marker belongs to the preceding line, including a
 * context line. Check it before consuming either side of the hunk. */
static size_t payload_length(void) {
    size_t n = patch.len - 1;
    int c = fgetc(pfp);
    if (c == '\\') {
        static const char marker[] = " No newline at end of file\n";
        for (size_t i = 0; i < sizeof marker - 1; i++)
            if (fgetc(pfp) != marker[i])
                malformed();
        if (n < 2)
            malformed();
        n--;
    } else if ((c != EOF && ungetc(c, pfp) == EOF) || ferror(pfp))
        fail(2, "cannot read patch");
    return n;
}

static void apply_hunk(void) {
    hunk++;
    if (strncmp(patch.data, "@@ -", 4))
        fail(2, "expected one unified file patch");
    char *s = patch.data + 4;
    Range old = range(&s);
    if (strncmp(s, " +", 2))
        malformed();
    s += 2;
    Range new = range(&s);
    if (strncmp(s, " @@", 3) || (s[3] != '\n' && s[3] != ' ') || (!old.count && !new.count))
        malformed();
    if (reverse) {
        Range temp = old;
        old = new;
        new = temp;
    }
    copy_till(old.first - 1);
    if (written != new.first - 1)
        fail(1, "inconsistent output line number");

    bool changed = false;
    while (old.count || new.count) {
        if (!read_line(pfp, &patch))
            malformed();
        char ch = patch.data[0];
        if (ch != '-' && ch != '+' && ch != ' ')
            malformed();
        if (reverse && ch != ' ')
            ch = ch == '+' ? '-' : '+';
        if (ch != ' ')
            changed = true;
        size_t len = payload_length();
        const char *text = patch.data + 1;
        if (ch != '+') {
            if (!old.count--)
                malformed();
            if (!read_line(ifp, &input) || input.len != len || memcmp(input.data, text, len))
                fail(1, "target does not match");
            last_frozen_line++;
        }
        if (ch != '-') {
            if (!new.count--)
                malformed();
            dump_line(text, len);
        }
    }
    if (!changed)
        malformed();
}

static void header(const char *prefix) {
    if (!read_line(pfp, &patch) || strncmp(patch.data, prefix, 4) || patch.len < 6)
        malformed();
    const char *label = patch.data + 4;
    if (!strncmp(label, "/dev/null", 9) && strchr(" \t\r\n", label[9]))
        fail(2, "creation and deletion patches unsupported");
    /* No header name is passed to a filesystem routine. */
}

static const char help[] =
    "Usage: patch [-uR] [-C | --dry-run] [-i DIFF] FILE [DIFF]\n\n"
    "Apply one unified diff to an existing file. Read stdin if DIFF is omitted or -.\n"
    "  -C, --dry-run\tCheck without writing.\n"
    "  -R\tApply in reverse.\n"
    "  -u\tUnified format (default).\n"
    "  -i DIFF\tRead the patch from DIFF.\n\n"
    "Example\n  patch -C notes changes\n  patch notes changes\n\n"
    "Only FILE is changed. Header names are labels. Text and positions must match exactly. "
    "No file creation, deletion, multiple files or fuzzy matching. "
    "Replaces the data fork and preserves the resource fork and Finder information.\n"
    "Exit codes are 0 success, 1 mismatch, 2 error, 130 cancelled.\n";

int upstream_main(int argc, char **argv) {
    const char *diff = NULL, *target = NULL;
    bool options = true;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (options && arg[0] == '-' && arg[1]) {
            if (!strcmp(arg, "--"))
                options = false;
            else if (!strcmp(arg, "--help") && argc == 2)
                return help_output(1, help);
            else if (!strcmp(arg, "--version") && argc == 2)
                return help_output(1, "Clarice patch (NetBSD 2d14a5ac)\n");
            else if (!strcmp(arg, "--dry-run"))
                dry_run = true;
            else if (!strcmp(arg, "--reverse"))
                reverse = true;
            else if (!strcmp(arg, "--input") || !strcmp(arg, "-i")) {
                if (diff || ++i == argc)
                    fail(2, "expected one patch file");
                diff = argv[i];
            } else {
                while (*++arg) {
                    if (*arg == 'R')
                        reverse = true;
                    else if (*arg == 'C')
                        dry_run = true;
                    else if (*arg != 'u')
                        fail(2, "invalid option (see --help)");
                }
            }
        } else if (!target)
            target = arg;
        else if (!diff)
            diff = arg;
        else
            fail(2, "too many files");
    }
    if (!target || !strcmp(target, "-"))
        fail(2, "supply one existing target (see --help)");
#ifdef __m68k__
    char native[PATH_CAP], canonical[PATH_CAP];
    CInfoPBRec pb;
    if (checked(target, native, canonical, 0) || info(native, &pb) || isdir(&pb) || is_link(&pb))
        fail(2, "expected an existing regular file");
#endif
    pfp = !diff || !strcmp(diff, "-") ? stdin : fopen(diff, "r");
    if (!pfp)
        fail(2, "cannot open patch");
    header("--- ");
    header("+++ ");
    ifp = fopen(target, "r");
    if (!ifp)
        fail(2, "cannot open target");
    void *token = NULL;
    if (!dry_run) {
        char stage[264];
        token = cli_replace_begin(target, stage, sizeof stage);
        if (!token)
            fail(errno == EINTR ? 130 : 2, "cannot stage replacement");
        ofp = fopen(stage, "w");
        if (!ofp)
            fail(2, "cannot open stage");
    }
    while (read_line(pfp, &patch))
        apply_hunk();
    if (!hunk)
        malformed();
    while (read_line(ifp, &input))
        dump_line(input.data, input.len);
    if (fclose(ifp) || (pfp != stdin && fclose(pfp)))
        fail(2, "cannot close input");
    if (!dry_run) {
        if (ferror(ofp) || fflush(ofp) || fclose(ofp))
            fail(2, "cannot finish staged output");
        if (cli_replace_commit(token))
            fail(errno == EINTR ? 130 : 2, "cannot commit replacement");
    }
    return 0;
}
