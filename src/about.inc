/* One native window, owned by the outer event loop. There is no nested command
 * dispatcher or timer, and all optional storage is released on close. */
#include "about/portrait.h"
#include "../work/about/credits.h"

typedef struct {
    const char *text;
    short length;
} AboutCreditRow;

typedef struct {
    WindowRecord record;
    WindowPtr window;
    ControlHandle okay, bar;
    RgnHandle clip, exposed;
    Rect panel, credits;
    AboutCreditRow *rows;
    short row_count, row_height, ascent, text_font, text_size;
    long offset;
    unsigned long next_tick;
} AboutWindow;

static AboutWindow *about_window;

static void about_text(short x, short y, const char *s) {
    MoveTo(x, y);
    /* Classic Toolbox Ptr parameters do not express their read-only input. */
    DrawText((Ptr)s, 0, (short)strlen(s));
}

/* Wrap the small generated display strings once at the actual native font
 * metrics. This also keeps the system-font fallback readable. */
static short about_row_length(const char *text, short width) {
    short length = (short)strlen(text), fit = length;
    while (fit > 1 && TextWidth((Ptr)text, 0, fit) > width)
        fit--;
    if (fit < length) {
        short word = fit;
        while (word && text[word] != ' ')
            word--;
        if (word)
            fit = word;
    }
    return fit;
}

static int about_prepare_credits(AboutWindow *about) {
    short count = 0, width = about->credits.right - about->credits.left;
    for (int pass = 0; pass < 2; pass++) {
        count = 0;
        for (int line = 0; line < ABOUT_CREDIT_LINE_COUNT; line++) {
            const char *text = about_credit_lines[line];
            do {
                short length = about_row_length(text, width);
                if (pass) {
                    about->rows[count].text = text;
                    about->rows[count].length = length;
                }
                count++;
                text += length;
                while (*text == ' ')
                    text++;
            } while (*text);
        }
        if (!pass) {
            about->rows = (AboutCreditRow *)NewPtr((Size)count * sizeof *about->rows);
            if (!about->rows)
                return 0;
        }
    }
    about->row_count = count;
    return 1;
}

/* The caller owns the window port and the credits clip. Only rows touching
 * the damage bounds need a text call during each narrow scroll. */
static void about_draw_credits(AboutWindow *about, const Rect *damage) {
    TextFont(about->text_font);
    TextSize(about->text_size);
    TextFace(0);
    TextMode(srcCopy);
    EraseRect(damage);
    int cycle = about->row_count + 3;
    int first = about->offset / about->row_height;
    int top = about->credits.top - about->offset % about->row_height;
    for (int row = first; top < damage->bottom; row++, top += about->row_height) {
        int index = row % cycle;
        if (top + about->row_height > damage->top && index < about->row_count) {
            AboutCreditRow *line = &about->rows[index];
            MoveTo(about->credits.left, top + about->ascent);
            DrawText((Ptr)line->text, 0, line->length);
        }
    }
}

/* Keep the same text width when the scroll bar appears. Pausing must not
 * rewrap the line the reader just clicked. The window port is current. */
static void about_redraw_text(AboutWindow *about) {
    GetClip(about->clip);
    ClipRect(&about->credits);
    SectRgn(about->window->clipRgn, about->clip, about->window->clipRgn);
    about_draw_credits(about, &about->credits);
    SetClip(about->clip);
}

static void about_panel(AboutWindow *about) {
    Rect hint;
    FrameRect(&about->panel);
    about_redraw_text(about);
    SetRect(&hint, 16, 212, 360, 238);
    EraseRect(&hint);
    about_text(16, 230,
               about->bar ? "Click the credits to resume."
                          : "Click the credits to pause and scroll.");
}

static void about_paint(AboutWindow *about) {
    GrafPtr previous;
    char identity[96];
    GetPort(&previous);
    SetPort(about->window);
    ForeColor(blackColor);
    BackColor(whiteColor);
    TextMode(srcCopy);
    EraseRect(&about->window->portRect);
    TextFont(0);
    TextSize(12);
    TextFace(0);
    about_text(16, 25, "Clarice");
    TextFont(about->text_font);
    TextSize(about->text_size);
#if CLARICE_IS_RELEASE
    snprintf(identity, sizeof identity, "Version %s   Build %lu", CLARICE_PUBLIC_VERSION,
             (unsigned long)CLARICE_UPDATE_BUILD);
#else
    snprintf(identity, sizeof identity, "Development build %lu",
             (unsigned long)CLARICE_UPDATE_BUILD);
#endif
    about_text(452 - TextWidth((Ptr)identity, 0, strlen(identity)), 25, identity);
    about_text(16, 42, "Unix-like tools for Macintosh System 6 and 7");
    MoveTo(16, 55);
    LineTo(451, 55);

    BitMap portrait;
    portrait.baseAddr = (Ptr)clarice_portrait_pixels;
    portrait.rowBytes = CLARICE_PORTRAIT_ROW_BYTES;
    SetRect(&portrait.bounds, 0, 0, CLARICE_PORTRAIT_WIDTH, CLARICE_PORTRAIT_HEIGHT);
    Rect image = portrait.bounds;
    OffsetRect(&image, 16, 70);
    CopyBits(&portrait, &about->window->portBits, &portrait.bounds, &image, srcCopy, 0);

    about_panel(about);
    TextFont(0);
    TextSize(12);
    DrawControls(about->window);
    Rect frame = (*about->okay)->contrlRect;
    InsetRect(&frame, -4, -4);
    PenSize(3, 3);
    FrameRoundRect(&frame, 16, 16);
    PenNormal();
    SetPort(previous);
}

static void about_scroll(AboutWindow *about) {
    GrafPtr previous;
    GetPort(&previous);
    SetPort(about->window);
    ForeColor(blackColor);
    BackColor(whiteColor);
    GetClip(about->clip);
    ClipRect(&about->credits);
    SectRgn(about->window->clipRgn, about->clip, about->window->clipRgn);
    ScrollRect(&about->credits, 0, -2, about->exposed);
    SectRgn(about->window->clipRgn, about->exposed, about->window->clipRgn);
    long cycle_height = (long)(about->row_count + 3) * about->row_height;
    about->offset += 2;
    if (about->offset >= cycle_height)
        about->offset -= cycle_height;
    Rect damage = (*about->exposed)->rgnBBox;
    about_draw_credits(about, &damage);
    SetClip(about->clip);
    SetPort(previous);
}

static void about_idle(void) {
    AboutWindow *about = about_window;
    if (!about)
        return;
    if (about->bar || background || FrontWindow() != about->window) {
        about->next_tick = 0;
        return;
    }
    unsigned long now = TickCount();
    if (!about->next_tick)
        about->next_tick = now + 60;
    if ((long)(now - about->next_tick) >= 0) {
        about_scroll(about);
        /* No catch-up loop after a drag, background period or slow event. */
        about->next_tick = now + 12;
    }
}

static void about_dispose(AboutWindow *about) {
    if (about->bar)
        DisposeControl(about->bar);
    if (about->okay)
        DisposeControl(about->okay);
    if (about->window)
        CloseWindow(about->window); /* The WindowRecord belongs to this allocation. */
    if (about->clip)
        DisposeRgn(about->clip);
    if (about->exposed)
        DisposeRgn(about->exposed);
    if (about->rows)
        DisposePtr((Ptr)about->rows);
    DisposePtr((Ptr)about);
}

static void about_window_close(void) {
    AboutWindow *about = about_window;
    GrafPtr previous;
    if (!about)
        return;
    GetPort(&previous);
    if (previous == about->window)
        previous = win;
    about_window = 0;
    about_dispose(about);
    EnableItem(GetMenuHandle(129), 0);
    EnableItem(GetMenuHandle(130), 0);
    EnableItem(GetMenuHandle(133), 0);
    DrawMenuBar();
    SetPort(previous);
    dirty = 1;
}

static int about_available(void) {
    return !busy && !editor_screen && !shell_session_active() && !serial_input && !tty_reading &&
           !paging && !searching && !completing && !remote_pending && !ahead_count;
}

static void about_window_open(void) {
    EventRecord queued;
    if (about_window) {
        SelectWindow(about_window->window);
        return;
    }
    /* Do not take input ownership from a command, remote transfer or queued
     * terminal edit. EventAvail observes queued keys without consuming them. */
    if (!about_available() || EventAvail(keyDownMask | autoKeyMask, &queued)) {
        SysBeep(1);
        return;
    }
    GrafPtr previous;
    GetPort(&previous);
    AboutWindow *about = (AboutWindow *)NewPtr(sizeof *about);
    if (!about) {
        SysBeep(1);
        return;
    }
    memset(about, 0, sizeof *about);
    Rect bounds = qd.screenBits.bounds;
    int left = bounds.left + (bounds.right - bounds.left - 468) / 2;
    int top = bounds.top + menu_bar_height() + 18;
    top += (bounds.bottom - top - 252) / 2;
    SetRect(&bounds, left, top, left + 468, top + 252);
    about->window = NewWindow(&about->record, &bounds, (const unsigned char *)"\pAbout Clarice", 0,
                              noGrowDocProc, (WindowPtr)-1, 1, 0);
    if (!about->window)
        goto fail;
    about->clip = NewRgn();
    about->exposed = NewRgn();
    if (!about->clip || !about->exposed)
        goto fail;
    SetPort(about->window);
    /* Reuse the terminal's usual native strike before loading another face. */
    about->text_font = RealFont(4, 9) ? 4 : RealFont(3, 9) ? 3 : 0;
    about->text_size = about->text_font ? 9 : 12;
    TextFont(about->text_font);
    TextSize(about->text_size);
    FontInfo metrics;
    GetFontInfo(&metrics);
    about->ascent = metrics.ascent;
    about->row_height = metrics.ascent + metrics.descent + metrics.leading;
    if (about->row_height < 1)
        goto fail;
    SetRect(&about->panel, 160, 70, 452, 198);
    SetRect(&about->credits, 166, 74, 430, 194);
    if (!about_prepare_credits(about))
        goto fail;
    TextFont(0);
    TextSize(12);
    SetRect(&bounds, 372, 216, 452, 236);
    about->okay = NewControl(about->window, &bounds, (const unsigned char *)"\pOK", 1, 0, 0, 1,
                             pushButProc, 0);
    if (!about->okay)
        goto fail;
    if (EventAvail(keyDownMask | autoKeyMask, &queued))
        goto fail;
    DisableItem(GetMenuHandle(129), 0);
    DisableItem(GetMenuHandle(130), 0);
    DisableItem(GetMenuHandle(133), 0);
    DrawMenuBar();
    about_window = about;
    ShowWindow(about->window);
    SelectWindow(about->window);
    BeginUpdate(about->window);
    about_paint(about);
    EndUpdate(about->window);
    SetPort(previous);
    dirty = 1; /* Remove the inactive terminal caret without changing its input. */
    return;
fail:
    about_dispose(about);
    SetPort(previous);
    SysBeep(1);
}

static short about_limit(const AboutWindow *about) {
    long end =
        (long)about->row_count * about->row_height - (about->credits.bottom - about->credits.top);
    return end > 0 ? (short)end : 0;
}

/* The control exists only while paused. Its range excludes the automatic
 * roll's wraparound gap, so End always shows the last acknowledgement. */
static void about_seek(AboutWindow *about, long offset) {
    short limit = about_limit(about);
    if (offset < 0)
        offset = 0;
    if (offset > limit)
        offset = limit;
    if (!about->bar) {
        Rect bounds = about->panel;
        bounds.left = bounds.right - 16;
        about->bar = NewControl(about->window, &bounds, (const unsigned char *)"\p", 1,
                                (short)offset, 0, limit, scrollBarProc, 0);
        if (!about->bar) {
            SysBeep(1);
            return;
        }
        about->offset = offset;
        about_panel(about);
    } else if (about->offset != offset) {
        about->offset = offset;
        SetControlValue(about->bar, (short)offset);
        about_redraw_text(about);
    }
}

static void about_toggle(AboutWindow *about) {
    if (about->bar) {
        DisposeControl(about->bar);
        about->bar = 0;
        about->next_tick = 0;
        about_panel(about);
    } else
        about_seek(about, about->offset);
}

static void about_step(AboutWindow *about, short part) {
    int page = about->credits.bottom - about->credits.top - about->row_height;
    int delta = part == inUpButton     ? -about->row_height
                : part == inDownButton ? about->row_height
                : part == inPageUp     ? -page
                : part == inPageDown   ? page
                                       : 0;
    if (delta)
        about_seek(about, about->offset + delta);
}

/* The Control Manager repeats held arrows and page clicks. Thumb tracking
 * returns its final value directly, without this action procedure. */
static pascal void about_action(ControlHandle control, short part) {
    if (about_window && control == about_window->bar)
        about_step(about_window, part);
}

static void about_key(AboutWindow *about, unsigned char key, int repeat) {
    GrafPtr previous;
    GetPort(&previous);
    SetPort(about->window);
    switch (key) {
        case ' ':
            if (!repeat)
                about_toggle(about);
            break;
        case 1: /* Home */
            about_seek(about, 0);
            break;
        case 4: /* End */
            about_seek(about, about_limit(about));
            break;
        case 11: /* Page Up */
        case 12: /* Page Down */
            about_step(about, key == 11 ? inPageUp : inPageDown);
            break;
        case 30: /* Up */
        case 31: /* Down */
            about_step(about, key == 30 ? inUpButton : inDownButton);
            break;
    }
    SetPort(previous);
}

static int about_event(EventRecord *event) {
    AboutWindow *about = about_window;
    if (!about)
        return 0;
    if (event->what == keyDown || event->what == autoKey) {
        unsigned char key = event->message & charCodeMask;
        if (key == 13 || key == 3 || key == 27 ||
            ((event->modifiers & cmdKey) && (key == 'w' || key == 'W' || key == '.')))
            about_window_close();
        else if (!(event->modifiers & (cmdKey | ControlKey)))
            about_key(about, key, event->what == autoKey);
        return 1;
    }
    if (event->what == updateEvt && (WindowPtr)event->message == about->window) {
        GrafPtr previous;
        GetPort(&previous);
        BeginUpdate(about->window);
        about_paint(about);
        EndUpdate(about->window);
        SetPort(previous);
        return 1;
    }
    if (event->what == activateEvt && (WindowPtr)event->message == about->window) {
        background = !(event->modifiers & activeFlag);
        about->next_tick = 0;
        return 1;
    }
    if (event->what == mouseDown) {
        WindowPtr clicked;
        short part = FindWindow(event->where, &clicked);
        if (clicked == win) {
            SelectWindow(about->window);
            return 1;
        }
        if (clicked != about->window)
            return 0;
        if (part == inGoAway) {
            if (TrackGoAway(about->window, event->where))
                about_window_close();
        } else if (part == inDrag) {
            Rect bounds = qd.screenBits.bounds;
            bounds.top += menu_bar_height();
            DragWindow(about->window, event->where, &bounds);
        } else if (part == inContent) {
            if (FrontWindow() != about->window)
                SelectWindow(about->window);
            else {
                GrafPtr previous;
                Point point = event->where;
                ControlHandle control;
                GetPort(&previous);
                SetPort(about->window);
                GlobalToLocal(&point);
                short part = FindControl(point, about->window, &control);
                int close = 0;
                if (part && control == about->okay)
                    close = TrackControl(control, point, 0);
                else if (part && control == about->bar) {
                    if (part == inThumb) {
                        if (TrackControl(control, point, 0))
                            about_seek(about, GetControlValue(control));
                    } else
                        TrackControl(control, point, about_action);
                } else if (PtInRect(point, &about->panel))
                    about_toggle(about);
                SetPort(previous);
                if (close)
                    about_window_close();
            }
        }
        return 1;
    }
    return 0;
}
