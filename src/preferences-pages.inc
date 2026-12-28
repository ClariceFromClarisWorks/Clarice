/* DITL 140. One dialog owns the pending edits, even when its items are hidden.
 * The window refCon identifies the selected category by its item number. */
enum {
    prefOK = 1,
    prefTerminal = 3,
    prefShell,
    prefServices,
    prefFrame,
    prefFontLabel = 7,
    prefFont,
    prefSize = 10,
    prefCols = 13,
    prefRows = 15,
    prefScroll = 17,
    prefReverse,
    prefFill,
    prefDrag,
    prefKeyLabel = 21,
    prefKey,
    prefEdit = 24,
    prefChange = 26,
    prefPath,
    prefPrompt = 29,
    prefTelnetLabel = 30,
    prefTelnetState,
    prefTelnet,
    prefSerialState = 34,
    prefSerial,
    prefFTPState = 37,
    prefFTP,
    prefNotice
};

static const char *const pref_labels[] = {"Terminal", "Shell", "Services"};
static const char *const pref_headings[] = {"Terminal display", "Keyboard and startup", "Servers"};
static void pref_text(int x, int y, const char *s) {
    MoveTo(x, y);
    DrawText((Ptr)s, 0, strlen(s));
}
static void pref_box(short l, short t, short r, short b, short filled) {
    Rect a = {t, l, b, r};
    if (filled)
        PaintRect(&a);
    else
        FrameRect(&a);
}
static void pref_rule(int x, int y, int x2, int y2) {
    MoveTo(x, y);
    LineTo(x2, y2);
}
/* Original one-bit icons, drawn in the current port. */
static void pref_icon(int section, int x, int y) {
    if (section == 0) {
        pref_box(x, y, x + 31, y + 22, 0);
        pref_box(x + 2, y + 2, x + 29, y + 19, 0);
        pref_rule(x + 6, y + 6, x + 10, y + 10);
        pref_rule(x + 10, y + 10, x + 6, y + 14);
        pref_rule(x + 12, y + 14, x + 18, y + 14);
        pref_box(x + 12, y + 22, x + 19, y + 25, 1);
        pref_box(x + 7, y + 25, x + 24, y + 27, 1);
    } else if (section == 1) {
        pref_box(x + 4, y, x + 27, y + 16, 0);
        pref_rule(x + 4, y + 4, x + 26, y + 4);
        pref_rule(x + 7, y + 7, x + 10, y + 10);
        pref_rule(x + 10, y + 10, x + 7, y + 13);
        pref_box(x + 12, y + 12, x + 18, y + 14, 1);
        pref_box(x, y + 17, x + 31, y + 28, 0);
        for (int i = 2; i < 29; i += 4) {
            pref_box(x + i, y + 19, x + i + 3, y + 21, 1);
            pref_box(x + i, y + 22, x + i + 3, y + 24, 1);
        }
        pref_box(x + 8, y + 25, x + 23, y + 26, 1);
    } else {
        for (int i = 0; i < 3; i++) {
            int a = x + (i == 0 ? 10 : i == 1 ? 0 : 20), b = y + (i ? 17 : 0);
            pref_box(a, b, a + 12, b + 9, 0);
            pref_box(a + 2, b + 2, a + 10, b + 7, 0);
            pref_box(a + 3, b + 9, a + 9, b + 11, 1);
        }
        pref_rule(x + 5, y + 14, x + 25, y + 14);
        pref_rule(x + 15, y + 10, x + 15, y + 14);
        pref_rule(x + 5, y + 14, x + 5, y + 16);
        pref_rule(x + 25, y + 14, x + 25, y + 16);
    }
}
static pascal void pref_draw_page(DialogPtr d, short item) {
    short type;
    Handle h;
    Rect r;
    GrafPtr old;
    GetPort(&old);
    SetPort(d);
    GetDialogItem(d, item, &type, &h, &r);
    int page = GetWRefCon(d) - prefTerminal;
    if (item == prefFrame) {
        pref_box(13, 13, 105, 212, 0);
        pref_rule(14, 220, 432, 220);
        pref_text(122, 26, pref_headings[page]);
        pref_rule(122 + TextWidth((Ptr)pref_headings[page], 0, strlen(pref_headings[page])) + 10,
                  21, 427, 21);
        /* Follow the actual default button when the resource moves. */
        GetDialogItem(d, prefOK, &type, &h, &r);
        PenSize(3, 3);
        InsetRect(&r, -4, -4);
        FrameRoundRect(&r, 16, 16);
        PenNormal();
    } else {
        int i = item - prefTerminal;
        EraseRect(&r);
        pref_icon(i, 44, r.top + 9);
        TextFont(3);
        TextSize(9);
        int w = TextWidth((Ptr)pref_labels[i], 0, strlen(pref_labels[i]));
        int x = 59 - w / 2;
        pref_text(x, r.top + 51, pref_labels[i]);
        if (page == i) {
            Rect a = {r.top + 40, x - 3, r.top + 55, x + w + 3};
            InvertRect(&a);
        }
        TextFont(0);
        TextSize(12);
    }
    SetPort(old);
}

static void pref_server_state(DialogPtr d) {
    dialog_text(d, prefTelnetState, cli_service_enabled_slot(TELNET_SLOT) ? "On" : "Off");
    dialog_text(d, prefSerialState, cli_service_enabled_slot(SERIAL_SLOT) ? "On" : "Off");
    dialog_text(d, prefFTPState, cli_service_enabled_slot(FTP_SLOT) ? "On" : "Off");
}

/* Only shorten the preview. The editors always receive the complete value. */
static void pref_summary(DialogPtr d, short item, const char *value) {
    Handle h;
    short type;
    Rect r;
    GetDialogItem(d, item, &type, &h, &r);
    short n = strlen(value);
    int width = r.right - r.left - 2;
    if (TextWidth((Ptr)value, 0, n) <= width) {
        dialog_text(d, item, value);
        return;
    }
    char preview[256];
    width -= TextWidth((Ptr) "...", 0, 3);
    short len = 0;
    while (len < n && (width -= CharWidth(value[len])) >= 0)
        ++len;
    snprintf(preview, sizeof preview, "%.*s...", len, value);
    dialog_text(d, item, preview);
}

static void pref_shell_summary(DialogPtr d, const char *prompt, int mode, const char *path) {
    pref_summary(d, prefPrompt, prompt);
    pref_summary(d, prefPath, mode == PREFS_STARTUP_HOME ? "/home" : path);
}

static void pref_items(DialogPtr d, short page, Boolean show) {
    short first = page == prefTerminal ? prefFontLabel
                  : page == prefShell  ? prefKeyLabel
                                       : prefTelnetLabel;
    short last = page == prefTerminal ? prefDrag : page == prefShell ? prefPrompt : prefNotice;
    for (short i = first; i <= last; ++i) {
        if (show)
            ShowDialogItem(d, i);
        else
            HideDialogItem(d, i);
    }
}

static void pref_open(DialogPtr d) {
    SetPort(d);
    SetWRefCon(d, prefTerminal);
    for (short i = prefTerminal; i <= prefFrame; ++i) {
        Handle h;
        Rect r;
        short type;
        GetDialogItem(d, i, &type, &h, &r);
        SetDialogItem(d, i, type, (Handle)pref_draw_page, &r);
    }
    pref_items(d, prefShell, 0);
    pref_items(d, prefServices, 0);
    ShowWindow(d);
    SelectDialogItemText(d, prefCols, 0, 32767);
}

static void pref_switch(DialogPtr d, short page) {
    short previous = GetWRefCon(d);
    if (previous == page)
        return;
    SetPort(d);
    pref_items(d, previous, 0);
    SetWRefCon(d, page);
    pref_items(d, page, 1);
    if (page == prefTerminal)
        SelectDialogItemText(d, prefCols, 0, 32767);
    if (page == prefServices)
        pref_server_state(d);
    Rect pane = {10, 110, 218, 438};
    EraseRect(&pane);
    DrawDialog(d);
}

/* TextEdit belongs to the Terminal grid. Never dispatch typing or Tab to
 * those fields from another category. */
static pascal Boolean pref_key_filter(DialogPtr d, EventRecord *event, short *item) {
    if (script_dialog_key(d, event, item))
        return 1;
    if (GetWRefCon(d) != prefTerminal && (event->what == keyDown || event->what == autoKey)) {
        *item = 0;
        return 1;
    }
    return 0;
}
