/* Native rendering can stage complete ASCII history rows on the 512 x 342
 * monochrome display. Compose only the requested rows in a discardable bitmap.
 * Return zero for unsuitable views, sparse changes or insufficient memory so
 * paint_window draws those rows normally. Cached drawing is a separate path. */
#include "direct-invert.h"
#include "direct-gate.h"
#define DIRECT_STAGE_BYTES (64L*342L)
static Handle direct_stage_handle;
static int direct_live_enabled = 1;
static int direct_stage_enabled = 1, direct_stage_fail_alloc, direct_stage_invert_ram = 1;
static unsigned long direct_stage_frames, direct_stage_fallbacks, direct_stage_compose_ticks,
    direct_stage_present_ticks, direct_stage_allocate_ticks, direct_stage_invert_ticks;
static void direct_stage_dispose(void) {
    if (direct_stage_handle) {
        DisposeHandle(direct_stage_handle);
        direct_stage_handle = 0;
    }
}
static int direct_stage_supported(void) {
    BitMap *b = &win->portBits;
    return !(b->rowBytes & 0xc000) && (b->rowBytes & 0x3fff) == 64 &&
           b->bounds.right - b->bounds.left == 512 && b->bounds.bottom - b->bounds.top == 342;
}
/* Empty output/input cannot wrap the capped prompt at four or more columns.
   Avoid formatting it merely to reject sparse history; all other states use
   the shared viewport calculation, including tiny diagnostic widths. */
static long direct_stage_live_first(void) {
    if (columns >= 4 && !input[0] && !text[current_line & history_mask][0]) {
        long first = current_line - visible;
        return first < oldest_line ? oldest_line : first;
    }
    return viewport_live_first();
}
static int direct_stage_draw_rows(int first_row, int end_row) {
    int partial = first_row || end_row != visible + 1;
    /* A clean exposure may reuse existing working storage. Tiny or cold
    exposures retain the bounded native path, without preparing new caches. */
    if (partial && (end_row - first_row < 4 || !native_glyph_valid || !direct_stage_handle ||
                    !*direct_stage_handle))
        return 0;
    if (partial && planes_enabled) {
        int bits = (TEXT_LEFT - win->portBits.bounds.left) & 7;
        if (bits && (!glyph_planes_handle || !*glyph_planes_handle || glyph_planes_phase != bits))
            return 0;
    }
    /* Live editing necessarily includes the prompt. Dense history staging
    cannot accept it; avoid calculating its wrapped layout just to reject it. */
    if (!scrollback && !busy)
        return 0;
    if (!direct_stage_enabled || !direct_stage_supported() || select_start >= 0 || !mono ||
        font_id != 4 || font_size != 9 || cell_w != 6 || line_h != 11 || font_ascent != 9 ||
        columns < 1 || columns > 85)
        return 0;
    long first = direct_stage_live_first() - scrollback;
    if (first < oldest_line)
        first = oldest_line;
    if (!force_draw && (drawn_first < 0 || labs(first - drawn_first) < 4))
        return 0;
    /* Cheap conservative rejection before building/scanning a second viewport.
    A sparse first row may miss an otherwise useful candidate, never correctness. */
    /* Only completed, noninteractive bulk output may include the current empty
    output row. Keep useful incremental pixel scrolling for overlapping views. */
    int live = direct_live_enabled && busy && !tty_reading && !searching && !paging && !out_col;
    if (first + visible > current_line || (first + visible == current_line && !live))
        return 0;
    if (live && !scrollback && !force_draw && first - drawn_first < visible)
        return 0;
    if (!force_draw &&
        direct_stage_sparse_first(text[first & history_mask], last_screen[0], columns))
        return 0;
    char screen[40][COLS] __attribute__((aligned(2)));
    int prompt, changed = 0;
    const char (*view)[COLS] = screen;
    if (partial) {
        /* Only clean update events reach this interval path. Reuse their committed
     model; rebuilding it before a native fallback would duplicate layout. */
        if (first != drawn_first)
            return 0;
        view = last_screen;
        prompt = drawn_prompt;
    } else
        compose_input(screen, &first, &prompt);
    /* No editable rows, even when an inactive window suppresses its caret. */
    if (prompt <= visible && !live)
        return 0;
    unsigned char needs_padding[40] = {0};
    for (int row = first_row; row < end_row; row++) {
        if (view[row][COLS - 1])
            return 0;
        if (!partial && !force_draw) {
            int left = 0, right = columns;
            while (left < right && view[row][left] == last_screen[row][left])
                left++;
            while (right > left && view[row][right - 1] == last_screen[row][right - 1])
                right--;
            changed += right - left;
        }
        /* Even-aligned model rows. Printable ASCII causes no inter-byte
           carry or borrow. The low invalid lane or any high bit triggers
           the exact scalar check, including embedded NUL padding. */
        int x = 0;
        for (; x + 4 <= columns; x += 4) {
            uint32_t word = *(const DirectGateWord *)(view[row] + x);
            if ((word | (word - 0x20202020UL) | (word + 0x01010101UL)) & 0x80808080UL)
                break;
        }
        for (; x < columns; x++) {
            unsigned char c = view[row][x];
            if (c < 32 || c > 126) {
                if (c)
                    return 0;
                needs_padding[row] = 1;
            }
        }
    }
    /* Keep accepted partial-span rendering for mostly identical directory rows. */
    if (!force_draw && changed * 4 < columns * (visible + 1) * 3)
        return 0;
    BitMap stage = win->portBits;
    int px = TEXT_LEFT - stage.bounds.left, py = TEXT_TOP - stage.bounds.top;
    if (px < 0 || py < 0 || px + columns * 6 > 512 || py + (visible + 1) * 11 > 342)
        return 0;
    int phase = px & 15;
    if (phase + columns * 6 > 512)
        return 0;
    unsigned long t;
    if (partial) {
        if (!direct_stage_handle || !*direct_stage_handle)
            return 0;
        /* Lock existing shifted glyphs before Toolbox work can purge them. Do not
     allocate/rebuild planes merely to repair an exposed rectangle. */
        int bits = phase & 7;
        if (bits && planes_enabled) {
            if (!glyph_planes_handle || !*glyph_planes_handle || glyph_planes_phase != bits)
                return 0;
            if (!glyph_planes_data && !glyph_planes_begin(bits))
                return 0;
        }
    } else {
        if (direct_stage_handle && !*direct_stage_handle) {
            DisposeHandle(direct_stage_handle);
            direct_stage_handle = 0;
        }
        if (!direct_stage_handle) {
            t = TickCount();
            direct_stage_handle =
                direct_stage_fail_alloc || !native_heap_room(DIRECT_STAGE_BYTES, 32768L, 0)
                    ? 0
                    : NewHandle(DIRECT_STAGE_BYTES);
            direct_stage_allocate_ticks += TickCount() - t;
        }
        if (!direct_stage_handle) {
            direct_stage_fallbacks++;
            return 0;
        }
    }
    /* A live thumb drag can move only a few rows. Keep the single
       clipped presentation and reuse visible, verified history inside
       the existing stage. A covered or pending update needs fresh glyphs. */
    int begin = first_row, end = end_row;
    Rect retained, moved;
    int shift = first - drawn_first;
    int reuse = !partial && !force_draw && !busy && scrollback > 0 && labs(shift) >= 4 &&
                labs(shift) <= visible / 2 && (!inverse || direct_stage_invert_ram) &&
                FrontWindow() == win && EmptyRgn(((WindowPeek)win)->updateRgn);
    if (reuse) {
        int top = shift < 0 ? -shift : 0;
        int bottom = end_row - (shift > 0 ? shift : 0);
        SetRect(&moved, TEXT_LEFT, TEXT_TOP + top * 11, TEXT_LEFT + columns * 6,
                TEXT_TOP + bottom * 11);
        retained = moved;
        OffsetRect(&retained, 0, shift * 11);
        reuse = region_contains(win->visRgn, &retained) &&
                region_contains(win->clipRgn, &retained) && region_contains(win->visRgn, &moved) &&
                region_contains(win->clipRgn, &moved);
        for (int row = top; reuse && row < bottom; row++)
            if (asm_terminal_row_changed(view[row], last_screen[row + shift]))
                reuse = 0;
        if (reuse) {
            if (shift < 0)
                end = top;
            else
                begin = bottom;
        }
    }
    HNoPurge(direct_stage_handle);
    HLock(direct_stage_handle);
    stage.baseAddr = *direct_stage_handle;
    if (!stage.baseAddr) {
        HUnlock(direct_stage_handle);
        HPurge(direct_stage_handle);
        glyph_planes_end();
        direct_stage_fallbacks++;
        return 0;
    }
    t = TickCount();
    SetPort(&prompt_port);
    TextFont(font_id);
    TextSize(font_size);
    TextFace(0);
    TextMode(srcCopy);
    int complete = 1;
    for (int row = begin; row < end; row++) {
        /* Full ASCII rows can feed the glyph routine directly. Only a row
     containing NUL padding needs a separate space-filled glyph string. */
        const char *chars = view[row];
        char padded[COLS];
        if (needs_padding[row]) {
            for (int x = 0; x < columns; x++)
                padded[x] = chars[x] ? chars[x] : ' ';
            chars = padded;
        }
        unsigned char *output =
            (unsigned char *)stage.baseAddr + (py + row * 11) * 64 + ((px & ~15) >> 3);
        /* Every row was validated before painting, and no event can change the
     font or viewport here. The first checked row initialises glyphs/planes;
     subsequent nonzero-phase rows need only composition. */
        if (row > begin && phase)
            native_glyph_compose_at(output, chars, columns, phase);
        else if (!native_glyph_row_to(output, chars, columns, phase)) {
            complete = 0;
            break;
        }
    }
    direct_stage_compose_ticks += TickCount() - t;
    glyph_planes_end();
    SetPort(win);
    if (complete) {
        if (inverse && direct_stage_invert_ram) {
            t = TickCount();
            direct_stage_invert((unsigned char *)stage.baseAddr, px, py + begin * 11, columns * 6,
                                (end - begin) * 11);
            direct_stage_invert_ticks += TickCount() - t;
        }
        Rect area;
        SetRect(&area, TEXT_LEFT, TEXT_TOP + first_row * 11, TEXT_LEFT + columns * 6,
                TEXT_TOP + end_row * 11);
        /* Only the fully overwritten text rectangle is published. Boundary bits,
     margins, controls and occluded areas remain under native clipping. */
        if (force_draw) {
            ForeColor(inverse ? whiteColor : blackColor);
            BackColor(inverse ? blackColor : whiteColor);
            erase_margins();
        }
        long fg = win->fgColor, bg = win->bkColor;
        ForeColor(blackColor);
        BackColor(whiteColor);
        t = TickCount();
        if (reuse) {
            HideCursor();
            CopyBits(&win->portBits, &stage, &retained, &moved, srcCopy, 0);
            ShowCursor();
        }
        CopyBits(&stage, &win->portBits, &area, &area,
                 inverse && !direct_stage_invert_ram ? notSrcCopy : srcCopy, 0);
        direct_stage_present_ticks += TickCount() - t;
        ForeColor(fg);
        BackColor(bg);
        if (force_draw)
            draw_grow_icon();
        if (!partial)
            memcpy(last_screen, screen, (visible + 1) * COLS);
        drawn_first = first;
        drawn_prompt = prompt;
        drawn_rows = visible + 1;
        dirty = force_draw = 0;
        last_paint = TickCount();
        direct_stage_frames++;
    }
    HUnlock(direct_stage_handle);
    HPurge(direct_stage_handle);
    return complete;
}
#include "prepared-scroll.inc"
