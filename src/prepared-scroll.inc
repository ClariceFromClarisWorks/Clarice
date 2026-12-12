/* Prepare the exposed row before a one-line history scroll moves pixels.
   Reuses the existing 704-byte row buffer and clipped QuickDraw presentation.
   Other shifts/geometry remain on their existing paths. */
static int prepared_scroll_enabled = 1;
static unsigned long prepared_scroll_frames, prepared_scroll_ticks;
/* Pointers address the first word of each bottom scanline, at matching
   horizontal phases. The two edge masks protect adjacent window pixels. */
extern void asm_scroll_scanlines(const void *src, void *dst, long interior_words, long left_mask,
                                 long right_mask, long height);
static int prepared_scroll_draw(void) {
    if (!prepared_scroll_enabled || force_draw || select_start >= 0 || !scrollback || paging ||
        FrontWindow() != win || !direct_stage_supported() || !mono || font_id != 4 ||
        font_size != 9 || cell_w != 6 || line_h != 11 || font_ascent != 9 || columns < 1 ||
        columns > 85)
        return 0;
    long first = direct_stage_live_first() - scrollback;
    if (first < oldest_line)
        first = oldest_line;
    int down = first == drawn_first + 1;
    if ((!down && first != drawn_first - 1) || first + visible >= current_line)
        return 0;
    Rect area;
    SetRect(&area, TEXT_LEFT, TEXT_TOP, TEXT_LEFT + columns * 6, TEXT_TOP + (visible + 1) * 11);
    if (!region_contains(win->visRgn, &area) || !region_contains(win->clipRgn, &area))
        return 0;
    /* Every new row is completed history, so input layout/overlay cannot affect
    it. Normalize one row at a time exactly as compose_input does, retaining
    the complete pixel/model comparison before accepting any screen move. */
    char model[COLS] __attribute__((aligned(2)));
    memset(model, 0, sizeof model);
    /* Move the full history viewport, including its bottom row. Only pixels
    whose corresponding model rows match, with no source caret, are reused. */
    /* Rows are even-aligned and fully composed, including padding/end markers.
    The existing fixed-row comparator avoids libc's byte comparison loop. */
    const char (*old_rows)[COLS] = last_screen + (down ? 1 : 0);
    for (int row = 0; row < visible; row++) {
        long line = first + row + (down ? 0 : 1);
        memcpy(model, text[line % ROWS], columns);
        model[COLS - 2] = !wrapped[line % ROWS];
        if (old_rows[row][COLS - 1] || asm_terminal_row_changed(model, old_rows[row])) {
            return 0;
        }
    }
    long incoming = first + (down ? visible : 0);
    memcpy(model, text[incoming % ROWS], columns);
    model[COLS - 2] = !wrapped[incoming % ROWS];
    char rendered[COLS];
    for (int x = 0; x < columns; x++) {
        unsigned char c = model[x];
        if (c && (c < 32 || c > 126))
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
    int native_up = !down && visible > 0 && columns * 6 >= 32;
    if (native_up) {
        /* Start near the vertical blank. Move the model here, before either
     pixel transfer, so the prepared row follows the history immediately. */
        long when;
        Delay(1, &when);
        BlockMove(last_screen, last_screen + 1, visible * COLS);
    }
    ForeColor(blackColor);
    BackColor(whiteColor);
    HideCursor();
    unsigned long moved;
    if (native_up) {
        int right = px + columns * 6 - 1;
        int interior_words = right / 16 - px / 16 - 1;
        unsigned long left_mask = 0xffffU >> phase;
        unsigned long right_mask = 0xffffU << (15 - (right & 15));
        unsigned char *top = (unsigned char *)win->portBits.baseAddr + py * 64 + (px / 16) * 2;
        unsigned char *bottom = top + (visible * 11 - 1) * 64;
        asm_scroll_scanlines(bottom, bottom + 11 * 64, interior_words, left_mask, right_mask,
                             visible * 11);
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
    if (down)
        BlockMove(last_screen + 1, last_screen, visible * COLS);
    else if (!native_up)
        BlockMove(last_screen, last_screen + 1, visible * COLS);
    memcpy(last_screen[down ? visible : 0], model, COLS);
    drawn_first = first;
    drawn_prompt = (int)(current_line - first);
    drawn_rows = visible + 1;
    dirty = force_draw = 0;
    last_paint = TickCount();
    prepared_scroll_frames++;
    return 1;
}
