/* Local TEXT scrap uses MacRoman like the terminal, with CR line endings.
   Keep the previous clipboard intact until the whole input is available. */
static int clipboard_copy(Handle text) {
    char block[1024];
    long used = 0, capacity = 0;
    int previous_cr = 0;
    for (;;) {
        if (app_yield())
            return 130;
        long count = cli_read(0, block, sizeof block);
        if (count < 0) {
            if (app_yield())
                return 130;
            errsay("pbcopy: input failed\n");
            return 1;
        }
        if (!count)
            break;
        if (used + count > capacity) {
            capacity = (used + count + 4095L) & ~4095L;
            SetHandleSize(text, capacity);
            if (GetHandleSize(text) < capacity) {
                errsay("pbcopy: insufficient memory\n");
                return 1;
            }
        }
        for (long i = 0; i < count; ++i) {
            char c = block[i];
            if (c != '\n' || !previous_cr)
                (*text)[used++] = c == '\n' ? '\r' : c;
            previous_cr = c == '\r';
        }
    }
    if (app_yield())
        return 130;
    HLock(text);
    int e = ZeroScrap();
    if (!e)
        e = PutScrap(used, 'TEXT', used ? *text : "");
    HUnlock(text);
    if (e)
        error("pbcopy", e);
    return e != 0;
}

static int clipboard_paste(Handle text) {
    long offset;
    long length = GetScrap(text, 'TEXT', &offset);
    if (length < 0) {
        errsay("pbpaste: clipboard text unavailable\n");
        return 1;
    }
    long start = 0;
    int previous_cr = 0;
    while (start < length) {
        if (app_yield())
            return 130;
        long count = length - start;
        if (count > 1024)
            count = 1024;
        HLock(text);
        char *block = *text + start;
        long used = 0;
        for (long i = 0; i < count; ++i) {
            char c = block[i];
            if (c != '\n' || !previous_cr)
                block[used++] = c == '\r' ? '\n' : c;
            previous_cr = c == '\r';
        }
        long written = cli_write(1, block, used);
        HUnlock(text);
        if (written != used)
            return app_yield() ? 130 : 1;
        start += count;
    }
    return 0;
}

static int clipboard_command(int argc, char **av) {
    if (argc == 2 && !strcmp(av[1], "--help"))
        return builtin_help(av[0]);
    if (session_io || argc != 1) {
        errsay("pbcopy and pbpaste require a local session and take no arguments\n");
        return 2;
    }
    Handle text = NewHandle(0);
    if (!text) {
        errsay("clipboard allocation failed\n");
        return 1;
    }
    int result = !strcmp(av[0], "pbcopy") ? clipboard_copy(text) : clipboard_paste(text);
    DisposeHandle(text);
    return result;
}
