/* ================================================================
 * max2frames: THE ELEMENTS.
 *
 * A page is an arrangement of frames; an element is a piece of
 * drawing defined ONCE, by its behaviour — what it shows and
 * what the controls do to it — and reused wherever it appears,
 * inside whatever frame the page gives it. An element draws
 * only inside its frame: the frame stack (assemble_host.py's
 * fpx) applies the frame's origin and clips at its edges, so
 * an element cannot escape, and two elements on one page
 * cannot overlap — their frames do not. Draw order decides
 * nothing.
 *
 * THE PAGE LAYOUT (640x480, every paged page):
 *   the field column  x 0..472    (the page's own content)
 *   the panel column  x 472..640  (the preview + the live panel
 *                                  on firmware pages; the
 *                                  preview + page furniture on
 *                                  host pages)
 *   the preview frame (472, 0, 168, 132) — the mini-viz, drawn
 *                                  by the compositor (part_
 *                                  frame.c) into its frame at
 *                                  present time; no page
 *                                  content frame touches it.
 *   the strip frame   (0, 382, 640, 58) — the knob strip.
 *
 * The elements defined here:
 *   el_fw_field      the firmware pages' FIELD frame: the
 *                    adopted pages (part_fw.c), or the stock
 *                    LCD copy when adoption is off (the test
 *                    path — a compositor blit, not an element).
 *   el_fw_panel      the firmware pages' PANEL frame: its
 *                    background, the live panel (render_live)
 *                    in the LIVE sub-frame, and the status
 *                    cluster in the STATUS sub-frame.
 *   el_status_cluster the panel's status lines (page position,
 *                    hook, genre, MACRO engine label) — one
 *                    element, four readouts, fixed slots.
 *   el_knob_strip    the unified knob strip in its frame.
 *   el_beat_readout  the "BEAT n" readout, right-aligned to a
 *                    given edge — the header element GENRE /
 *                    MACRO / DICE / TESSERACT / CONTROLS share.
 *   el_col_*         a data column: a titled stack of text rows
 *                    inside a frame, drawn in local coords
 *                    (the TESSERACT's two columns are built
 *                    from it).
 *   frm_push_box     a frame with its chrome: the themed
 *                    border the frame system draws round the
 *                    rect (the themes dress the frames now —
 *                    the full-page plates are retired).
 * ================================================================ */

/* forwards: the renderers these elements frame (defined in
 * their own parts, after this one) */
static void render_fw_page(void);
static int fw_adopted(void);
static void render_live(void);

/* the layout, named once */
#define FRM_FIELD_X 0
#define FRM_FIELD_W 472
#define FRM_PANEL_X 472
#define FRM_PANEL_W 168
#define FRM_PREVIEW_H 132
#define FRM_STRIP_Y 382
#define FRM_STRIP_H 58

/* a frame with its chrome: the themed border, drawn in the
 * parent's coordinates before the push, then the push itself.
 * The border is the theme's ch_border — the same ink the knob
 * strip's treatments and the host pages' rules already wear. */
static void frm_push_box(int x, int y, int w, int h)
{
    fborder(x, y, w, h, 2, ch_border);
    frm_push(x, y, w, h);
}
/* the containment flavour of the same: the themed border, then
 * a clip frame — the element inside keeps the page's
 * coordinates and cannot draw outside the rect. */
static void frm_push_clip_box(int x, int y, int w, int h)
{
    fborder(x, y, w, h, 2, ch_border);
    frm_push_clip(x, y, w, h);
}

/* --- the knob strip: one element, every page ------------------ */
static void el_knob_strip(void)
{
    frm_push_clip(0, FRM_STRIP_Y, 640, FRM_STRIP_H);
    knob_strip_draw();
    frm_pop();
}

/* --- the BEAT readout (header element) ------------------------ */
static void el_beat_readout(int right_edge, int y)
{
    char beat[24];
    snprintf(beat, sizeof beat, "BEAT %u", (unsigned)(r36s_beat_tick() / 24u));
    ftext(right_edge - ftext_w(beat, 2), y, 2, C_DIMT, beat);
}

/* --- the status cluster (the panel's foot) -------------------- */
static void el_status_cluster(void)
{
    page_pos_draw(486, 378, 1);            /* the page position ("MAIN 0/24") */
    hook_status_draw(486, 386, 1, 154);    /* the hook, above the MACRO line */
    genre_status_draw(486, 408, 1);        /* the genre, above the play indicator */
    macro_engine_label_draw(486, 470, 1);  /* GLOBAL only: the flippers' engine label */
}

/* --- the FIELD frame (firmware pages) ------------------------- */
static void el_fw_field(void)
{
    if (fw_adopted()) {
        frm_push_clip(FRM_FIELD_X, 0, FRM_FIELD_W, 480);
        render_fw_page();
        frm_pop();
    } else {
        /* the un-adopted fallback (the test suite drives it):
         * the stock x2 LCD copy, a compositor blit bounded to
         * the field's 480 px as it has always been — the panel
         * element below paints its own column over the seam. */
        const uint16_t *lcd = r36s_lcd;
        for (int y = 0; y < 480; y++) {
            const uint16_t *src = lcd + (y / 2) * 240;
            uint16_t *row = frame640 + y * 640;
            for (int x = 0; x < 480; x++) row[x] = src[x / 2];
        }
    }
}

/* --- the PANEL frame (firmware pages) --------------------------
 * The panel column is a parent frame: the preview sub-frame at
 * its top (the compositor's — nothing is drawn into it here),
 * the LIVE sub-frame beneath it. The panel paints its own
 * background first: with the plates retired, nothing else does. */
static void el_fw_panel(void)
{
    frm_push_clip(FRM_PANEL_X, 0, FRM_PANEL_W, 480);
    frect(FRM_PANEL_X, 0, FRM_PANEL_W, 480, C_BG);   /* the panel's ground */
    frm_push_clip(FRM_PANEL_X, FRM_PREVIEW_H, FRM_PANEL_W, 480 - FRM_PREVIEW_H);
    render_live();
    el_status_cluster();
    frm_pop();
    frm_pop();
}

/* --- the data column ------------------------------------------
 * A titled stack of rows inside a frame, in local coordinates:
 * el_col_begin pushes the frame and draws the title; each
 * el_col_row prints one line and steps down; el_col_gap leaves
 * air; el_col_end pops. The column's rows are clipped by the
 * frame like everything else — a row that runs long is cut at
 * the frame's edge, never painted over a neighbour. */
static int el_col_y;
static void el_col_begin(int x, int y, int w, int h, const char *title)
{
    frm_push_box(x, y, w, h);
    el_col_y = 6;
    if (title) {
        ftext(6, el_col_y, 2, 0xFDE0u, title);   /* bigtext: sc2 — the Tesseract rails' titles */
        el_col_y += 22;
    }
}
static void el_col_row(uint16_t c, const char *s)
{
    ftext(6, el_col_y, 2, c, s);   /* bigtext: sc2 */
    el_col_y += 14;
}
static void el_col_gap(void) { el_col_y += 8; }   /* bigtext: air between the sc2 row groups */
static void el_col_end(void) { frm_pop(); }
