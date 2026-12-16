#include "font-choices.h"
/* Menus belong to the open Preferences dialog, never to the font renderer.
   Classification and strike discovery run only when configuring a font. */
static void font_measure_fixed(short id, int size, int *fixed) {
    GrafPtr port;
    GetPort(&port);
    short oldfont = port->txFont, oldsize = port->txSize;
    Style oldface = port->txFace;
    TextFont(id);
    TextSize(size);
    TextFace(0);
    int width = CharWidth('M');
    *fixed = width > 0;
    for (int c = 32; c < 127; c++)
        if (CharWidth(c) != width) {
            *fixed = 0;
            break;
        }
    TextFont(oldfont);
    TextSize(oldsize);
    TextFace(oldface);
}
enum FontScan { all_sizes, first_usable_size };

static unsigned long native_font_choices(short id, enum FontScan scan) {
    unsigned long sizes = 0;
    Handle h = GetResource('FOND', id);
    int fixed, valid = 0, locked = 0;
    signed char state = 0;
    if (h) {
        LoadResource(h);
        if (*h) {
            state = HGetState(h);
            HLock(h);
            locked = 1;
            valid = font_fond_choices((const unsigned char *)*h, GetHandleSize(h), &sizes, &fixed);
        }
    }
    if (valid) {
        /* A stale association is not an installed bitmap. Check this family's
           supported plain strikes before offering or selecting its sizes. */
        unsigned long present = 0;
        for (unsigned long i = 0; i < (unsigned long)font_word((unsigned char *)*h + 52) + 1; i++) {
            unsigned char *entry = (unsigned char *)*h + 54 + i * 6;
            int size = font_word(entry);
            short resource = (short)font_word(entry + 4);
            if (size < 6 || size > 24 || font_word(entry + 2))
                continue;
            Handle bitmap = GetResource('NFNT', resource);
            if (!bitmap)
                bitmap = GetResource('FONT', resource);
            if (!bitmap)
                continue;
            if (scan == first_usable_size && !fixed && !LMGetFractEnable() && *bitmap) {
                long length = GetHandleSize(bitmap);
                if (length > 0 && bitmap_is_proportional((const unsigned char *)*bitmap, length))
                    continue;
            }
            if (RealFont(id, size)) {
                int mono;
                font_measure_fixed(id, size, &mono);
                if (mono) {
                    present |= 1UL << (size - 6);
                    if (scan == first_usable_size)
                        break;
                }
            }
        }
        HSetState(h, state);
        return present;
    }
    if (locked)
        HSetState(h, state);
    /* Original FONT resources predate FOND. RealFont alone is not a bitmap test
    on outline-capable systems, so require the legacy resource as well. */
    unsigned long present = 0;
    if (id >= 0 && id <= 255)
        for (int size = 6; size <= 24; size++) {
            if (!GetResource('FONT', id * 128 + size) || !RealFont(id, size))
                continue;
            int mono;
            font_measure_fixed(id, size, &mono);
            if (mono) {
                present |= 1UL << (size - 6);
                if (scan == first_usable_size)
                    break;
            }
        }
    return present;
}

/* Resolve legacy/custom sizes once when configuring a font, never per glyph.
   Families without a supported bitmap fall back to Monaco, then another installed monospaced family. */
static int font_native_selection(short *id, int requested, unsigned long *available) {
    short choices[2] = {*id, 4};
    for (int i = 0; i < 2; i++) {
        unsigned long sizes = native_font_choices(choices[i], all_sizes);
        if (sizes) {
            *id = choices[i];
            if (available)
                *available = sizes;
            return font_nearest_size(sizes, i ? 9 : requested);
        }
    }
    MenuHandle all = GetMenuHandle(132);
    if (all)
        for (int i = 1; i <= CountMItems(all); i++) {
            unsigned char name[256];
            short other;
            GetMenuItemText(all, i, name);
            if (!installed_font(name, &other))
                continue;
            unsigned long sizes = native_font_choices(other, all_sizes);
            if (sizes) {
                *id = other;
                if (available)
                    *available = sizes;
                return font_nearest_size(sizes, 9);
            }
        }
    if (available)
        *available = 0;
    return 0;
}
static int font_menu_append(MenuHandle menu, const unsigned char *name) {
    int count = CountMItems(menu);
    AppendMenu(menu, (const unsigned char *)"\p ");
    if (CountMItems(menu) != count + 1)
        return 0;
    SetMenuItemText(menu, count + 1, name);
    return MemError() == noErr;
}
static void font_menu_dispose(MenuHandle menu) {
    if (menu)
        DisposeMenu(menu);
}
/* Build only after the current family has a valid size menu. */
static MenuHandle font_family_menu(short current, int *chosen) {
    MenuHandle all = GetMenuHandle(132), menu = NewMenu(210, (const unsigned char *)"\pFont");
    if (!menu)
        return 0;
    if (!all) {
        DisposeMenu(menu);
        return 0;
    }
    *chosen = 1;
    for (int i = 1; i <= CountMItems(all); i++) {
        unsigned char name[256];
        short id;
        GetMenuItemText(all, i, name);
        if (!installed_font(name, &id))
            continue;
        /* The size menu already validated the current family. For the others,
           one usable bitmap is enough to offer the family. */
        if (id != current && !native_font_choices(id, first_usable_size))
            continue;
        if (!font_menu_append(menu, name)) {
            font_menu_dispose(menu);
            return 0;
        }
        if (id == current)
            *chosen = CountMItems(menu);
    }
    if (!CountMItems(menu)) {
        font_menu_dispose(menu);
        return 0;
    }
    return menu;
}
static MenuHandle font_size_menu(short id, int old, int *chosen) {
    unsigned long sizes = native_font_choices(id, all_sizes);
    if (!sizes)
        return 0;
    int selected = font_nearest_size(sizes, old);
    MenuHandle menu = NewMenu(211, (const unsigned char *)"\pSize");
    if (!menu)
        return 0;
    *chosen = 1;
    for (int size = 6; size <= 24; size++) {
        int native = (sizes & (1UL << (size - 6))) != 0;
        if (!native)
            continue;
        char text[32];
        unsigned char name[32];
        snprintf(text, sizeof text, "%d", size);
        pstr(name, text);
        if (!font_menu_append(menu, name)) {
            font_menu_dispose(menu);
            return 0;
        }
        if (size == selected)
            *chosen = CountMItems(menu);
    }
    return menu;
}
static int font_menu_size(MenuHandle menu, int item) {
    unsigned char text[256];
    GetMenuItemText(menu, item, text);
    int n = 0;
    for (int i = 1; i <= text[0] && text[i] >= '0' && text[i] <= '9'; i++)
        n = n * 10 + text[i] - '0';
    return n;
}
static void font_dialog_dispose(DialogPtr d, MenuHandle fonts, MenuHandle sizes) {
    /* Remove only our inserted menu handles; never dispose the installed-font list. */
    DeleteMenu(210);
    DeleteMenu(211);
    font_menu_dispose(fonts);
    font_menu_dispose(sizes);
    memset(pref_popup_menus, 0, sizeof pref_popup_menus);
    DisposeDialog(d);
    SetPort(win);
}
