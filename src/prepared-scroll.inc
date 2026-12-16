/* Prepare the exposed row before a one-line history scroll moves pixels.
   Reuses the existing 704-byte row buffer and requires full visibility.
   Other shifts/geometry remain on their existing paths. */
static int prepared_scroll_enabled = 1;
static unsigned long prepared_scroll_frames, prepared_scroll_ticks;
/* Pointers address the first word of each starting scanline, at matching
   horizontal phases. Negative height copies forward. Both edges are masked. */
extern void asm_scroll_scanlines(const void *src, void *dst, long interior_words, long left_mask,
                                 long right_mask, long height);
static int prepared_scroll_draw(const char (*view)[COLS], long first) {
    if (!prepared_scroll_enabled || force_draw || select_start >= 0 || (!view && scrollback <= 0) ||
        paging || FrontWindow() != win || !direct_stage_supported() || !mono || font_id != 4 ||
        font_size != 9 || cell_w != 6 || line_h != 11 || font_ascent != 9 || columns < 1 ||
        columns > 85)
        return 0;
    if (!view)
        first = direct_stage_live_first() - scrollback;
    if (first < oldest_line)
        first = oldest_line;
    int down = first == drawn_first + 1;
    if ((!down && first != drawn_first - 1) || (!view && first + visible >= current_line))
        return 0;
    Rect area;
    SetRect(&area, TEXT_LEFT, TEXT_TOP, TEXT_LEFT + columns * 6, TEXT_TOP + (visible + 1) * 11);
    if (!region_contains(win->visRgn, &area) || !region_contains(win->clipRgn, &area))
        return 0;
    char model[COLS] __attribute__((aligned(2)));
    const char (*old_rows)[COLS] = last_screen + down;
    if (view) {
        /* Only move an exactly matching viewport. A caret toggled by a
           transition to or from the live prompt is repaired by draw_native. */
        for (int row = 0; row < visible; row++) {
            const char *next = view[row + !down];
            if (old_rows[row][COLS - 1] != next[COLS - 1]) {
                memcpy(model, next, COLS);
                model[COLS - 1] = old_rows[row][COLS - 1];
                next = model;
            }
            if (asm_terminal_row_changed(next, old_rows[row]))
                return 0;
        }
        /* The new row must be completed history or empty space. */
        if (down && first + visible <= current_line)
            return 0;
        if (!down && first >= current_line)
            return 0;
        memcpy(model, view[down ? visible : 0], COLS);
        if (model[COLS - 1])
            return 0;
    } else {
        /* Completed history has no input overlay. Compare the entire
           normalized model including padding and line-ending markers. */
        memset(model, 0, sizeof model);
        for (int row = 0; row < visible; row++) {
            long line = first + row + !down;
            memcpy(model, text[line & history_mask], columns);
            model[COLS - 2] = !wrapped[line & history_mask];
            if (old_rows[row][COLS - 1] || asm_terminal_row_changed(model, old_rows[row]))
                return 0;
        }
        long incoming = first + (down ? visible : 0);
        memcpy(model, text[incoming & history_mask], columns);
        model[COLS - 2] = !wrapped[incoming & history_mask];
    }
    char rendered[COLS];
    for (int x = 0; x < columns; x++) {
        unsigned char c = model[x];
        if (c && ((view && down) || c < 32 || c > 126))
            return 0;
        rendered[x] = c ? c : ' ';
    }
    int px = TEXT_LEFT - win->portBits.bounds.left, py = TEXT_TOP - win->portBits.bounds.top,
        phase = px & 15;
    if (px < 0 || py < 0 || px + columns * 6 > 512 || py + (visible + 1) * 11 > 342 ||
        phase + columns * 6 > 512)
        return 0;
    unsigned long start = TickCount();
    SetPort(&prompt_port);
    TextFont(font_id);
    TextSize(font_size);
    TextFace(0);
    TextMode(srcCopy);
    ForeColor(inverse ? whiteColor : blackColor);
    BackColor(inverse ? blackColor : whiteColor);
    int ready = native_glyph_row(rendered, columns, phase);
    glyph_planes_end();
    SetPort(win);
    if (!ready)
        return 0;
    prepared_scroll_ticks += TickCount() - start;
    Rect source = area, destination = area, exposed = area, row_source;
    if (down) {
        source.top += 11;
        destination.bottom -= 11;
        exposed.top = exposed.bottom - 11;
    } else {
        source.bottom -= 11;
        destination.top += 11;
        exposed.bottom = exposed.top + 11;
    }
    SetRect(&row_source, phase, 0, phase + columns * 6, 11);
    int native_move = visible > 0 && columns * 6 >= 32;
    char (*dst_rows)[COLS] = last_screen + !down;
    if (native_move) {
        /* The filled, unaligned 480-pixel move takes almost a refresh.
           Do three quarters of the model work before the tick to keep the
           two transfers together. Both parts follow the overlap direction. */
        long when;
        int before = columns == 80 && phase ? visible * 3 / 4 : 0;
        int after = visible - before;
        if (before) {
            int start = down ? 0 : after;
            BlockMove(old_rows + start, dst_rows + start, before * COLS);
        }
        Delay(1, &when);
        int start = down ? before : 0;
        BlockMove(old_rows + start, dst_rows + start, after * COLS);
    }
    ForeColor(blackColor);
    BackColor(whiteColor);
    HideCursor();
    unsigned long moved;
    if (native_move) {
        int right = px + columns * 6 - 1;
        int interior_words = right / 16 - px / 16 - 1;
        unsigned long left_mask = 0xffffU >> phase;
        unsigned long right_mask = 0xffffU << (15 - (right & 15));
        unsigned char *top = (unsigned char *)win->portBits.baseAddr + py * 64 + (px / 16) * 2;
        int lines = visible * 11;
        if (down) {
            /* Advance towards newer history. Read from the top before each
               overlapping line is overwritten. The exposed row is last. */
            asm_scroll_scanlines(top + 11 * 64, top, interior_words, left_mask, right_mask, -lines);
            top += lines * 64;
        } else {
            unsigned char *bottom = top + (lines - 1) * 64;
            asm_scroll_scanlines(bottom, bottom + 11 * 64, interior_words, left_mask, right_mask,
                                 lines);
        }
        moved = TickCount();
        asm_scroll_scanlines(prompt_pixels + 10 * 64, top + 10 * 64, interior_words, left_mask,
                             right_mask, 11);
    } else {
        CopyBits(&win->portBits, &win->portBits, &source, &destination, srcCopy, 0);
        moved = TickCount();
        present_native_row(&row_source, &exposed);
    }
    unsigned long dt = TickCount() - moved;
    scroll_exposed_ticks += dt;
    if (dt > scroll_exposed_worst)
        scroll_exposed_worst = dt;
    ShowCursor();
    ForeColor(inverse ? whiteColor : blackColor);
    BackColor(inverse ? blackColor : whiteColor);
    if (!native_move)
        BlockMove(old_rows, dst_rows, visible * COLS);
    memcpy(last_screen[down ? visible : 0], model, COLS);
    drawn_first = first;
    drawn_prompt = (int)(current_line - first);
    drawn_rows = visible + 1;
    dirty = force_draw = 0;
    last_paint = TickCount();
    prepared_scroll_frames++;
    return 1;
}
