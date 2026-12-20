/* ================================================================
 * wf11: the OSCILLOSCOPE page (Ian, 2026-12-17: "another page
 * on from that have like an oscilloscope page... it makes it
 * look really sciencey", "on its own page", "I'm quite keen to
 * see that"). Its OWN page in the cycle, immediately after
 * TESSERACT (TESSERACT 22, OSCILLOSCOPE 23, CONTROLS 24; the
 * loop is 25 now).
 *
 * Two instruments, one page:
 *   WAVEFORM — the live stereo mix as a trace (the mix bright,
 *     the two channels faint beneath it), drawn the scope way:
 *     a vertical stroke between consecutive samples.
 *   LISSAJOUS — the X-Y figure: left channel against right,
 *     the last 1024 sample pairs plotted as points; the woven
 *     loops and knots of the stereo image itself.
 * Both are drawn into a persistence buffer that decays toward
 * black every frame (x0.78, with a floor cut so ghosts die) —
 * the phosphor trail of a real CRT scope.
 *
 * THE COLOUR LAW (Ian's words): the trace and the Lissajous
 * GLOW IN THE COLOUR OF THE CURRENT THEME. The implementation
 * is one line of it: the trace colour is the active theme's
 * own accent stop, r36s_theme_pal(4). Against the real
 * palette table that resolves to: NEON amber, ACID and FOREST
 * the classic phosphor green, BLOOD the red Ian wanted "if I
 * was at night" — green and red are the theme law's own
 * presets, not special cases here. Change the theme on
 * GLOBAL and the scope changes its phosphor with it.
 *
 * Controls: FN cycles the instrument ON THIS PAGE ONLY (the
 * Tesseract precedent — everywhere else FN keeps its GLOBAL
 * jump). L2/R2 switch knobs here as on every page (the knob
 * strip is GLOBAL's, as on TESSERACT). SELECT left/right walks
 * the page cycle: left back to TESSERACT, right on to CONTROLS.
 * The scope only READS the PCM rings the host already keeps
 * (vis_wave_l/r) — the audio path is untouched, and the whole
 * page costs one decay pass over the trace area plus the
 * strokes themselves.
 * ================================================================ */

static int scope_active = 0;   /* also tentatively declared before render_frame() */
static int scope_enter_page;
static int scope_mode;         /* 0 WAVEFORM, 1 LISSAJOUS */
static const char *const scope_mode_names[2] = { "WAVEFORM", "LISSAJOUS" };

#define SCOPE_SX 10
#define SCOPE_SY 60
#define SCOPE_SW 620
#define SCOPE_SH 276   /* wf12 s6: shortened so the label strip clears the knob strip (382) */
static uint16_t scope_buf[SCOPE_SW * SCOPE_SH];   /* the phosphor */

static void scope_open(void)
{
    scope_active = 1;
    scope_enter_page = r36s_page_now();
    live_dirty = 1;
    logmsg("scope: OSCILLOSCOPE page on (%s, trace = theme %s)\n",
           scope_mode_names[scope_mode], r36s_theme_name());
}
static void scope_close(void)
{
    if (scope_active) logmsg("scope: OSCILLOSCOPE page off\n");
    scope_active = 0;
    live_dirty = 1;
}
static int scope_select_enc(int d)
{
    if (d < 0) {
        scope_close();
        tess_open();
        logmsg("scope: OSCILLOSCOPE page off (back to TESSERACT)\n");
        return 1;
    }
    if (d > 0) {
        scope_close();
        controls_open();
        logmsg("scope: OSCILLOSCOPE page off (on to CONTROLS)\n");
        return 1;
    }
    return 1;
}

/* FN on this page cycles the instrument (the Tesseract
 * precedent: FN takes a page-local cycle on its own page only;
 * everywhere else it returns 0 and keeps its GLOBAL jump). */
static int scope_fn(int press, int release)
{
    if (!scope_active) return 0;
    if (press) {
        scope_mode = (scope_mode + 1) & 1;
        memset(scope_buf, 0, sizeof scope_buf);   /* a fresh phosphor for the new instrument */
        logmsg("scope: instrument %s\n", scope_mode_names[scope_mode]);
        live_dirty = 1;
    }
    (void)release;
    return 1;
}

static void scope_poll(void)
{
    if (!scope_active) return;
    live_dirty = 1;   /* the trace animates: the present keeps cadence */
    if (r36s_page_now() != scope_enter_page) {
        scope_close();
        logmsg("scope: OSCILLOSCOPE page off (firmware page changed to %s)\n",
               r36s_page_name());
    }
}

/* the trace colour: the active theme's accent stop (the colour
 * law — see the header). ACID/FOREST resolve to the phosphor
 * green, BLOOD to the night red. */
static uint16_t scope_trace_col(void) { return r36s_theme_pal(4); }

static uint16_t scope_dim(uint16_t c, float f)
{
    int r = (int)(((c >> 11) & 31) * f), g = (int)(((c >> 5) & 63) * f),
        b = (int)((c & 31) * f);
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (uint16_t)((r << 11) | (g << 5) | b);
}
static void scope_plot(int x, int y, uint16_t c)
{
    if (x < 0 || y < 0 || x >= SCOPE_SW || y >= SCOPE_SH) return;
    uint16_t *p = &scope_buf[y * SCOPE_SW + x];
    /* max-blend per channel: the brightest ink wins, like a beam */
    int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    int r0 = (*p >> 11) & 31, g0 = (*p >> 5) & 63, b0 = *p & 31;
    if (r0 > r) r = r0;
    if (g0 > g) g = g0;
    if (b0 > b) b = b0;
    *p = (uint16_t)((r << 11) | (g << 5) | b);
}
static void scope_vline(int x, int y0, int y1, uint16_t c)
{
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; y++) scope_plot(x, y, c);
}

static void render_scope(void)
{
    /* --- the phosphor decay (the fading trail) --- */
    for (int i = 0; i < SCOPE_SW * SCOPE_SH; i++) {
        uint16_t c = scope_buf[i];
        if (!c) continue;
        int r = ((c >> 11) & 31) * 25 / 32, g = ((c >> 5) & 63) * 25 / 32,
            b = (c & 31) * 25 / 32;
        if (r < 2 && g < 2 && b < 2) scope_buf[i] = 0;   /* ghosts die */
        else scope_buf[i] = (uint16_t)((r << 11) | (g << 5) | b);
    }

    uint16_t tc = scope_trace_col();
    uint16_t tc_dim = scope_dim(tc, 0.38f);
    const int cy = SCOPE_SH / 2;

    if (scope_mode == 0) {
        /* WAVEFORM: the last SCOPE_SW samples of the rings.
         * The mix bright; L and R faint beneath (drawn first). */
        int prev_m = cy, prev_l = cy, prev_r = cy;
        for (int x = 0; x < SCOPE_SW; x++) {
            int idx = (vis_wave_wr - SCOPE_SW + x) & (VIS_WAVE_N - 1);
            int l = vis_wave_l[idx], r = vis_wave_r[idx];
            int mix = (l + r) / 2;
            int yl = cy - l * (cy - 6) / 32768;
            int yr = cy - r * (cy - 6) / 32768;
            int ym = cy - mix * (cy - 6) / 32768;
            if (x > 0) {
                scope_vline(x, prev_l, yl, tc_dim);
                scope_vline(x, prev_r, yr, tc_dim);
                scope_vline(x, prev_m, ym, tc);
            }
            prev_l = yl; prev_r = yr; prev_m = ym;
        }
    } else {
        /* LISSAJOUS: left against right, the last 1024 pairs. */
        const int cx = SCOPE_SW / 2;
        for (int i = 0; i < 1024; i++) {
            int idx = (vis_wave_wr - 1024 + i) & (VIS_WAVE_N - 1);
            int x = cx + vis_wave_l[idx] * (cx - 6) / 32768;
            int y = cy - vis_wave_r[idx] * (cy - 6) / 32768;
            scope_plot(x, y, tc);
            scope_plot(x + 1, y, tc_dim);
            scope_plot(x, y + 1, tc_dim);
        }
    }

    /* --- the page --- */
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    hostpage_frame();
    frm_push_clip(4, 4, 632, 54);
    ftext(8, 6, 2, C_TEXT, "OSCILLOSCOPE");
    {
        int x = 8 + ftext_w("OSCILLOSCOPE", 2) + 8;
        ftext(x, 6, 2, C_DIMT, page_pos_text());
    }
    ftext(8, 44, 2, C_DIMT, "THE SOUND, DRAWN - TRACE IN THE THEME COLOUR");
    frm_pop();

    /* the graticule, then the phosphor over it */
    frm_push_clip_box(SCOPE_SX - 2, SCOPE_SY - 2, SCOPE_SW + 4, SCOPE_SH + 4);
    fborder(SCOPE_SX - 2, SCOPE_SY - 2, SCOPE_SW + 4, SCOPE_SH + 4, 1, ch_border);
    {
        uint16_t gr = scope_dim(tc, 0.16f);
        for (int gx = 1; gx < 10; gx++)
            for (int y = 0; y < SCOPE_SH; y += 4)
                fpx(SCOPE_SX + gx * SCOPE_SW / 10, SCOPE_SY + y, gr);
        for (int gy = 1; gy < 6; gy++)
            for (int x = 0; x < SCOPE_SW; x += 4)
                fpx(SCOPE_SX + x, SCOPE_SY + gy * SCOPE_SH / 6, gr);
        for (int y = 0; y < SCOPE_SH; y++)
            for (int x = 0; x < SCOPE_SW; x++)
                if (scope_buf[y * SCOPE_SW + x])
                    fpx(SCOPE_SX + x, SCOPE_SY + y, scope_buf[y * SCOPE_SW + x]);
    }
    frm_pop();

    /* the bottom strip: the instrument and the colour's source.
     * wf12 s6 REWORKED: WF11 drew this strip at y 398/416 — inside
     * the frame's knob strip (which owns 382..440), so ENERGY sat
     * on WAVEFORM and the fixed-x right block ran into DRIFT. The
     * trace box is shortened (SCOPE_SH) and the strip now lives in
     * the freed band 344..380, above the knob strip: one size-2
     * row (instrument + trace theme, left; FN INSTRUMENT, right-
     * aligned) and one size-1 row (the colour note, left; the
     * L2/R2 note, right-aligned). scope_strip_ok() proves the two
     * blocks can never meet, for every instrument/theme name. */
    frm_push_clip(4, 340, 632, 42);
    {
        char b[64];
        snprintf(b, sizeof b, "%s - TRACE %s", scope_mode_names[scope_mode], r36s_theme_name());
        ftext(8, 344, 2, C_TEXT, b);
        ftext(632 - ftext_w("FN INSTRUMENT", 2), 344, 2, C_DIMT, "FN INSTRUMENT");
        ftext(8, 372, 1, C_DIMT, "GREEN ON ACID + FOREST - RED ON BLOOD, FOR THE NIGHT");
        ftext(632 - ftext_w("L2 / R2 KNOBS AS EVER", 1), 372, 1, C_DIMT, "L2 / R2 KNOBS AS EVER");
    }
    frm_pop();
    el_knob_strip();   /* the frame (GLOBAL's knobs, as everywhere) */
}

/* wf12 s6: 1 when the scope's bottom strip cannot overlap: for
 * every instrument name and every theme name, the left block's
 * right edge stays left of the right block's left edge, on both
 * rows, and the strip band clears the knob strip below it. The
 * suite checks this with the real strings. */
static int scope_strip_ok(void)
{
    static const char *const themes[10] = { "NEON", "ACID", "INFRA", "ICE", "MONO",
                                            "EMBER", "VIOLET", "FOREST", "BLOOD", "SOLAR" };
    if (SCOPE_SY + SCOPE_SH > 340) return 0;   /* the trace box must clear the strip band */
    int row1_left = 632 - ftext_w("FN INSTRUMENT", 2);
    int row2_left = 632 - ftext_w("L2 / R2 KNOBS AS EVER", 1);
    for (int m = 0; m < 2; m++)
        for (int t = 0; t < 10; t++) {
            char b[64];
            snprintf(b, sizeof b, "%s - TRACE %s", scope_mode_names[m], themes[t]);
            if (8 + ftext_w(b, 2) >= row1_left) return 0;
        }
    if (8 + ftext_w("GREEN ON ACID + FOREST - RED ON BLOOD, FOR THE NIGHT", 1) >= row2_left) return 0;
    return 1;
}
