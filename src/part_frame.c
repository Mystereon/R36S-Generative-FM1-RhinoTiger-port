/* ================================================================
 * max2: THE PRESENT-TIME COMPOSITE (was: THE PAGE FRAMEWORK).
 *
 * max2nf (2026-12-13): THE OUTER FRAME IS REMOVED. The designer
 * tested the framework build + present fix on his Max2 and it
 * stuttered and lagged awfully — his verdict: "lose the frames,
 * it's stuttering and obviously lagging awfully, layers are
 * killing it. keep the vis preview though". The new pages (the
 * TESSERACT) did not lag; the original pages under the frame
 * treatment did. So frame_compose() no longer rescales the page
 * into an inner window and no longer draws the brushed border
 * field, the title band, the accent rule or the corner screws:
 * the page presents FULL-BLEED, exactly as the pre-framework
 * builds presented it, and the only thing this part still draws
 * over it is the mini-viz. The frame code is kept in the tree
 * behind FRAME_OUTER (below) — set it to 1 and re-assemble to
 * bring the framework back (e.g. in a cheaper form); with it 0
 * the shipped binary neither draws the frame nor spends a cycle
 * on it beyond the #if.
 *
 * History (the max2 framework build): one identical outer frame
 * on every settings page — a brushed-aluminium border with
 * corner screws and the page's title at the top, drawn AROUND
 * the page's existing rendering at present time (fb_present /
 * the PPM writers — never inside render_frame, so the unit
 * tests keep seeing the raw page), the finished page scaled
 * undistorted into the frame's inner window, styling from the
 * v32 theme chrome (ch_*). The VIS page and the WARP splash
 * were NOT framed (VIS stays full-screen, unaltered; the idle
 * screensaver's pure picture stays frameless — the v27 rule),
 * and neither was the quit confirmation.
 *
 * THE MINI-VIZ (kept, as ordered): on every page except VIS
 * itself, the screensaver and (max2frames) the TESSERACT, the
 * live VIS engine's current picture rides in a small window at
 * the top right — the same render_vis() output, downscaled,
 * not a separate scene. Its size is one named constant,
 * FRAME_VIZ_DIV: the window is the page width / FRAME_VIZ_DIV
 * (640/4 = 160 by 120 — the proportion of the approved Max2
 * concepts, ~1/4 width). It refreshes every second compose
 * (about 15 Hz at the device's 33 ms present cadence, the Goom
 * rate) and holds its last picture between refreshes.
 * max2frames: the window is the PREVIEW FRAME (part_elem.c's
 * layout: 472,0,168,132) — the compositor draws it into its
 * frame at present time, and every page's own frames are laid
 * out around it, so nothing is ever underneath it.
 *
 * THE PRESENT SCALER: fb_present's stock paths show the 640x480
 * composite only on a 640x480 framebuffer; any other size used
 * to get the LCD alone, centred (the Max2's 1024x768 panel
 * showed the doubled, cut-up picture photographed on
 * 2026-12-12). frame_present_fb() below scales the composite
 * to any framebuffer size, aspect-fit and centred — on the
 * Max2's 4:3 1024x768 panel it fills exactly. The DRM modeset
 * now prefers the panel's native mode (assemble reps).
 * ================================================================ */

#define FRAME_VIZ_DIV 4        /* the mini-viz window: 640/DIV x 480/DIV */
#define FRAME_VIZ_W (640 / FRAME_VIZ_DIV)
#define FRAME_VIZ_H (480 / FRAME_VIZ_DIV)

/* max2nf: the outer frame's master switch. 0 = the shipped
 * no-frame build (frame_compose draws ONLY the mini-viz; the
 * frame's geometry, helpers and drawing code below are compiled
 * out entirely). 1 = the max2 framework build's frame. */
#define FRAME_OUTER 0

#define FRAME_T 10             /* the frame's outer edge inset */
#define FRAME_TITLE_H 30       /* the title bar's height */
#define FRAME_IN_X 14          /* the inner window's geometry */
#define FRAME_IN_Y (FRAME_T + FRAME_TITLE_H)
#define FRAME_IN_W (640 - 2 * FRAME_IN_X)
#define FRAME_IN_H (480 - FRAME_IN_Y - FRAME_T)

/* the page flags + friends, defined in their own parts below
 * (tentative declarations — the vis_active pattern). */
static int hooks_active, calib_active, macro_active, dice_active;
static int genre_active, controls_active, tess_active, scope_active, idle_active, breaks_active;
static void render_vis(void);
static int page_cycle_index(void);
static const char *page_pos_text(void);
static int warp_splash_on(void);
static void brutal_compose(void);   /* DSv1: the brutalist skeleton + templates (part_brutal.c) */
/* the framebuffer globals (the v9 fb splice, below) */
static uint8_t *fb_mem;
static int fb_w, fb_h, fb_bpp, fb_line;

static uint16_t frame_scratch[640 * 480];
static uint16_t frame_viz[FRAME_VIZ_W * FRAME_VIZ_H];
static int frame_viz_have, frame_viz_tick;

/* --- small RGB565 helpers ------------------------------------- */
static uint16_t frm_mix(uint16_t a, uint16_t b, int t)   /* t: 0..256 */
{
    int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
    int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
    int r = ar + (br - ar) * t / 256;
    int g = ag + (bg - ag) * t / 256;
    int bl = ab + (bb - ab) * t / 256;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}
static uint16_t frm_grey(int v)   /* v: 0..255 */
{
    return (uint16_t)(((v >> 3) << 11) | ((v >> 2) << 5) | (v >> 3));
}
/* the theme's tint on a neutral metal grey: 3/4 grey, 1/4 ink */
static uint16_t frm_metal(int v)
{
    return frm_mix(frm_grey(v), ch_border, 64);
}
#if FRAME_OUTER
static void frm_disc(int cx, int cy, int r, uint16_t c)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r) fpx(cx + x, cy + y, c);
}
/* one corner screw: a bright head, a shadow crescent, a slot */
static void frm_screw(int cx, int cy)
{
    frm_disc(cx, cy, 6, frm_metal(96));
    frm_disc(cx - 1, cy - 1, 5, frm_metal(178));
    for (int x = -4; x <= 4; x++) fpx(cx + x, cy, frm_metal(70));
    for (int y = -4; y <= 4; y++) fpx(cx, cy + y, frm_metal(70));
}

/* the frame's page name: the host pages by flag, the firmware
 * pages by the app's own name */
static const char *frame_page_name(void)
{
    if (tess_active) return "TESSERACT";
    if (scope_active) return "OSCILLOSCOPE";
    if (controls_active) return "CONTROLS";
    if (genre_active) return "GENRE";
    if (dice_active) return "DICE";
    if (macro_active) return "MACRO";
    if (calib_active) return "CALIB";
    return r36s_page_name();
}
#endif /* FRAME_OUTER */

/* refresh the mini-viz picture: render the VIS engine over a
 * saved copy of the page, downscale its frame into the cache,
 * restore the page. Called at most every second compose. */
static void frame_viz_refresh(void)
{
    memcpy(frame_scratch, frame640, sizeof frame640);
    render_vis();
    for (int y = 0; y < FRAME_VIZ_H; y++)
        for (int x = 0; x < FRAME_VIZ_W; x++) {
            /* a 4x4 box average of the full VIS frame */
            int r = 0, g = 0, b = 0;
            for (int dy = 0; dy < FRAME_VIZ_DIV; dy++)
                for (int dx = 0; dx < FRAME_VIZ_DIV; dx++) {
                    uint16_t p = frame640[(y * FRAME_VIZ_DIV + dy) * 640
                                          + x * FRAME_VIZ_DIV + dx];
                    r += (p >> 11) & 31; g += (p >> 5) & 63; b += p & 31;
                }
            int n = FRAME_VIZ_DIV * FRAME_VIZ_DIV;
            frame_viz[y * FRAME_VIZ_W + x] =
                (uint16_t)(((r / n) << 11) | ((g / n) << 5) | (b / n));
        }
    memcpy(frame640, frame_scratch, sizeof frame640);
    frame_viz_have = 1;
}

/* compose over the page currently in frame640: with
 * FRAME_OUTER 0 (the shipped max2nf build) ONLY the mini-viz —
 * the page itself is left pixel-for-pixel as its renderer drew
 * it. With FRAME_OUTER 1, the max2 framework: the page scaled
 * into the frame's inner window, the frame drawn around it,
 * the mini-viz inside the frame's field. */
static void frame_compose(void)
{
    /* max2frames: the TESSERACT page gets no preview either —
     * the page is a visualisation in its own right (the
     * designer's word, 2026-12-14), so the preview frame stays
     * empty there and the shape frame has the whole field. */
    if (vis_active || idle_active || warp_splash_on()) return;   /* DSv1: TESSERACT no longer returns here — it gets the skeleton bands (no viz) from brutal_compose */
    /* --- the mini-viz picture, refreshed at half rate --- */
    if (tess_active) { brutal_compose(); return; }   /* DSv1: TESSERACT — skeleton only, NO preview (its own viz) */
    if (scope_active) { brutal_compose(); return; }   /* wf11: OSCILLOSCOPE — the same treatment (its own viz) */
    if (breaks_active) { brutal_compose(); return; }   /* wf13: BREAKS — the same treatment (its own page) */
    if (++frame_viz_tick >= 2) {
        frame_viz_tick = 0;
        frame_viz_refresh();
    }
#if FRAME_OUTER
    /* --- scale the page into the inner window (uniform fit) --- */
    memcpy(frame_scratch, frame640, sizeof frame640);
    {
        float s = (float)FRAME_IN_W / 640.0f;
        float sh = (float)FRAME_IN_H / 480.0f;
        if (sh < s) s = sh;
        int cw = (int)(640.0f * s), chh = (int)(480.0f * s);
        int cx0 = FRAME_IN_X + (FRAME_IN_W - cw) / 2;
        int cy0 = FRAME_IN_Y + (FRAME_IN_H - chh) / 2;
        /* the surround: the frame's inner shadow tone everywhere,
         * then the scaled page inside the window */
        frect(0, 0, 640, 480, frm_metal(52));
        for (int y = 0; y < chh; y++) {
            int sy = (int)((float)y / s);
            const uint16_t *src = frame_scratch + sy * 640;
            uint16_t *dst = frame640 + (cy0 + y) * 640 + cx0;
            for (int x = 0; x < cw; x++)
                dst[x] = src[(int)((float)x / s)];
        }
    }
    /* --- the outer frame: brushed aluminium --- */
    {
        uint16_t hi = frm_metal(196), mid = frm_metal(150),
                 lo = frm_metal(104), sh = frm_metal(64);
        /* the border field, with a brushed grain (a per-row
         * brightness step, deterministic in y) */
        for (int y = 0; y < 480; y++) {
            int grain = ((y * 2654435761u) >> 28) & 3;   /* 0..3 */
            uint16_t c = frm_metal(140 + grain * 7);
            if (y < FRAME_T || y >= 480 - FRAME_T) {
                uint16_t *row = frame640 + y * 640;
                for (int x = 0; x < 640; x++) row[x] = c;
            } else {
                uint16_t *row = frame640 + y * 640;
                for (int x = 0; x < FRAME_T; x++) row[x] = c;
                for (int x = 640 - FRAME_T; x < 640; x++) row[x] = c;
            }
        }
        /* machined edges: highlight inside-top/left, shadow
         * inside-bottom/right, a dark outer rule */
        fborder(0, 0, 640, 480, 2, frm_metal(40));
        fborder(2, 2, 636, 476, 1, hi);
        fborder(FRAME_T - 2, FRAME_T - 2, 640 - 2 * (FRAME_T - 2),
                480 - 2 * (FRAME_T - 2), 2, lo);
        fborder(FRAME_IN_X - 3, FRAME_IN_Y - 3, FRAME_IN_W + 6,
                FRAME_IN_H + 6, 2, sh);
        fborder(FRAME_IN_X - 1, FRAME_IN_Y - 1, FRAME_IN_W + 2,
                FRAME_IN_H + 2, 1, hi);
        (void)mid;
        /* the title bar: a darker machined band, the page's name
         * at the left, its cycle position at the right */
        frect(FRAME_T, FRAME_T, 640 - 2 * FRAME_T, FRAME_TITLE_H - 4,
              frm_metal(116));
        frect(FRAME_T, FRAME_T + FRAME_TITLE_H - 4, 640 - 2 * FRAME_T, 2,
              ch_sel);   /* the theme's accent rule under the title */
        ftext(FRAME_T + 26, FRAME_T + 7, 2, ch_text, frame_page_name());
        {
            const char *pos = page_pos_text();
            ftext(640 - FRAME_T - 26 - ftext_w(pos, 2),
                  FRAME_T + 7, 2, ch_dim, pos);
        }
        /* corner screws */
        frm_screw(16, 16);
        frm_screw(640 - 17, 16);
        frm_screw(16, 480 - 17);
        frm_screw(640 - 17, 480 - 17);
    }
#endif /* FRAME_OUTER */
    /* --- the mini-viz window, top right (of the frame's inner
     * field when framed; of the page itself when not) --- */
    if (frame_viz_have) {
#if FRAME_OUTER
        int vx = FRAME_IN_X + FRAME_IN_W - FRAME_VIZ_W - 2;
        int vy = FRAME_IN_Y + 2;
#else
        int vx = 640 - FRAME_VIZ_W - 4;
        int vy = 24;   /* DSv1: the viz strip sits under the HEADER frame, in the panel column */
#endif
        fborder(vx - 3, vy - 3, FRAME_VIZ_W + 6, FRAME_VIZ_H + 6, 2,
                frm_metal(64));
        fborder(vx - 1, vy - 1, FRAME_VIZ_W + 2, FRAME_VIZ_H + 2, 1,
                frm_metal(196));
        for (int y = 0; y < FRAME_VIZ_H; y++)
            memcpy(frame640 + (vy + y) * 640 + vx,
                   frame_viz + y * FRAME_VIZ_W, FRAME_VIZ_W * 2);
        ftext(vx + 4, vy + 4, 2, ch_text, "VIS");   /* bigtext: sc2 */
    }
    brutal_compose();   /* DSv1: header/field/focus/footer over the composed page */
}

/* --- the present scaler: the composite onto any
 * framebuffer, aspect-fit and centred (16 and 32 bpp). Used by
 * fb_present for every size that is not 640x480, and by the
 * headless --fbppm proof path in part_main.c. --- */
/* max2fix: the scaler's cost cut. The v1 scaler divided by the
 * scale factor PER PIXEL (786k float divisions at 1024x768),
 * converted RGB565 with shifts per pixel, and memset the WHOLE
 * surface black before overwriting nearly all of it with the
 * image — two full passes over 3 MB, into the VISIBLE buffer,
 * unsynced: the tear the designer filmed on the Max2. Now the
 * source index maps are computed once per size and cached, the
 * 32 bpp conversion goes through the fb section's rgb565_lut,
 * and only the letterbox bars are cleared (when the aspect
 * matches — 640x480 into 1024x768, both 4:3 — there are no
 * bars at all). The mapping arithmetic is unchanged, so the
 * picture is pixel-identical; only its cost is not. */
static int ps_key_w, ps_key_h, ps_cw, ps_chh, ps_ox, ps_oy;
static int *ps_xmap, *ps_ymap;
/* wf12 s5: the 640x480 Max 2 render mode — a GLOBAL/SYS setting,
 * SESSION-ONLY, booting to native (the PERFORMANCE knob's
 * discipline: a session choice, never saved). ON: the whole app
 * already renders into the 640x480 composite; the present then
 * (a) on the DRM route, asks for a 640x480 panel mode (the mode
 * pick in the platform layer consults warp_render640_now()), so
 * the panel itself runs 640x480 and the present is 1:1 — no
 * 786k-pixel scale pass on the 1024x768 panel; (b) on the fbdev
 * route, which cannot modeset, presents the composite 1:1,
 * centred, instead of scaling it. Geometrically clean on the
 * 4:3 Max 2 panel either way. WF11's own 640x480 internal
 * render is a separate thing and is untouched. */
static int frame_render640;
int warp_render640_now(void) { return frame_render640; }
void warp_render640_set(int on)
{
    on = on ? 1 : 0;
    if (on == frame_render640) return;
    frame_render640 = on;
    ps_key_w = ps_key_h = -1;   /* the present maps rebuild */
    logmsg("frame: render mode %s (session-only)\n", on ? "640X480" : "NATIVE");
}
static int ps_key_r640;
static void frame_scale_maps(int dw, int dh)
{
    if (ps_xmap && dw == ps_key_w && dh == ps_key_h && frame_render640 == ps_key_r640) return;
    ps_key_r640 = frame_render640;
    if (frame_render640 && dw >= 640 && dh >= 480) {
        /* 1:1, centred: the identity map over a 640x480 window */
        ps_cw = 640; ps_chh = 480;
        ps_ox = (dw - 640) / 2; ps_oy = (dh - 480) / 2;
        free(ps_xmap); free(ps_ymap);
        ps_xmap = malloc((size_t)ps_cw * sizeof *ps_xmap);
        ps_ymap = malloc((size_t)ps_chh * sizeof *ps_ymap);
        if (!ps_xmap || !ps_ymap) { free(ps_xmap); free(ps_ymap); ps_xmap = ps_ymap = NULL; return; }
        for (int x = 0; x < ps_cw; x++) ps_xmap[x] = x;
        for (int y = 0; y < ps_chh; y++) ps_ymap[y] = y;
        ps_key_w = dw; ps_key_h = dh;
        return;
    }
    float s = (float)dw / 640.0f;
    float sh = (float)dh / 480.0f;
    if (sh < s) s = sh;
    ps_cw = (int)(640.0f * s); ps_chh = (int)(480.0f * s);
    ps_ox = (dw - ps_cw) / 2; ps_oy = (dh - ps_chh) / 2;
    free(ps_xmap); free(ps_ymap);
    ps_xmap = malloc((size_t)ps_cw * sizeof *ps_xmap);
    ps_ymap = malloc((size_t)ps_chh * sizeof *ps_ymap);
    if (!ps_xmap || !ps_ymap) { free(ps_xmap); free(ps_ymap); ps_xmap = ps_ymap = NULL; return; }
    for (int x = 0; x < ps_cw; x++) ps_xmap[x] = (int)((float)x / s);
    for (int y = 0; y < ps_chh; y++) ps_ymap[y] = (int)((float)y / s);
    ps_key_w = dw; ps_key_h = dh;
}
static void frame_present_scale(uint8_t *dst, int dw, int dh,
                                int dbpp, int dline)
{
    frame_scale_maps(dw, dh);
    if (!ps_xmap) {   /* allocation failed: the v1 arithmetic, inline */
        float s = (float)dw / 640.0f;
        float sh = (float)dh / 480.0f;
        if (sh < s) s = sh;
        int cw = (int)(640.0f * s), chh = (int)(480.0f * s);
        int ox = (dw - cw) / 2, oy = (dh - chh) / 2;
        for (int y = 0; y < dh; y++)
            memset(dst + (size_t)y * dline, 0, (size_t)dline);
        for (int y = 0; y < chh; y++) {
            const uint16_t *src = frame640 + (int)((float)y / s) * 640;
            uint8_t *drow = dst + (size_t)(oy + y) * dline;
            if (dbpp == 32) {
                uint32_t *d32 = (uint32_t *)drow;
                for (int x = 0; x < cw; x++) {
                    uint16_t p = src[(int)((float)x / s)];
                    uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
                    d32[ox + x] = (r << 19) | (g << 10) | (b << 3);
                }
            } else {
                uint16_t *d16 = (uint16_t *)drow;
                for (int x = 0; x < cw; x++)
                    d16[ox + x] = src[(int)((float)x / s)];
            }
        }
        return;
    }
    rgb_lut_init();
    int cw = ps_cw, chh = ps_chh, ox = ps_ox, oy = ps_oy;
    /* the letterbox bars only (see the note above) */
    for (int y = 0; y < oy; y++)
        memset(dst + (size_t)y * dline, 0, (size_t)dline);
    for (int y = oy + chh; y < dh; y++)
        memset(dst + (size_t)y * dline, 0, (size_t)dline);
    int lb = ox * (dbpp / 8), rb = (dw - ox - cw) * (dbpp / 8);
    for (int y = 0; y < chh; y++) {
        const uint16_t *src = frame640 + ps_ymap[y] * 640;
        uint8_t *drow = dst + (size_t)(oy + y) * dline;
        if (lb) memset(drow, 0, (size_t)lb);
        if (rb) memset(drow + (size_t)(ox + cw) * (dbpp / 8), 0, (size_t)rb);
        if (dbpp == 32) {
            uint32_t *d32 = (uint32_t *)drow + ox;
            for (int x = 0; x < cw; x++)
                d32[x] = rgb565_lut[src[ps_xmap[x]]];
        } else {
            uint16_t *d16 = (uint16_t *)drow + ox;
            for (int x = 0; x < cw; x++)
                d16[x] = src[ps_xmap[x]];
        }
    }
}
/* max2fix: present bench. WARP_PRESENT_BENCH=1 in the
 * environment makes frame_present_fb time 60 scale passes over
 * the current frame (into the same surface the real present
 * uses) and log the average / worst in ms, once. Off by
 * default: not one timing call is made when the variable is
 * unset, so the shipped present is unchanged by its presence.
 * max2nf: the bench also times 60 frame_compose passes first —
 * the compose is the layer the frame's removal cuts, and the
 * scale alone cannot show it. Same gating, same zero cost when
 * the variable is unset. */
static int frame_bench_on(void)
{
    static int v = -1;
    if (v < 0) v = getenv("WARP_PRESENT_BENCH") ? 1 : 0;
    return v;
}
static void frame_present_bench(uint8_t *surf)
{
    enum { N = 60 };
    {   /* max2ours: the bench also times 60 render_frame() passes
         * over the current page — the render half of the frame
         * cost, which is what the adoption changes (the firmware
         * pages used to arrive via the app's canvas + blit + the
         * x2 LCD copy; they now draw straight into the frame).
         * The page on screen when the bench fires is the one the
         * run's script left current; the log names the family. */
        uint64_t rbest = UINT64_MAX, rworst = 0, rtotal = 0;
        for (int i = 0; i < N; i++) {
            uint64_t t0 = mono_ns();
            render_frame();
            uint64_t dt = mono_ns() - t0;
            rtotal += dt;
            if (dt < rbest) rbest = dt;
            if (dt > rworst) rworst = dt;
        }
        logmsg("present bench: render (%s): avg %.2f ms, best %.2f ms, worst %.2f ms (%d passes)\n",
               fw_adopted() ? "adopted page" : "lcd-copy page",
               (double)rtotal / N / 1e6, (double)rbest / 1e6,
               (double)rworst / 1e6, N);
    }
    {
        uint64_t cbest = UINT64_MAX, cworst = 0, ctotal = 0;
        for (int i = 0; i < N; i++) {
            uint64_t t0 = mono_ns();
            frame_compose();
            uint64_t dt = mono_ns() - t0;
            ctotal += dt;
            if (dt < cbest) cbest = dt;
            if (dt > cworst) cworst = dt;
        }
        logmsg("present bench: compose: avg %.2f ms, best %.2f ms, worst %.2f ms (%d passes)\n",
               (double)ctotal / N / 1e6, (double)cbest / 1e6,
               (double)cworst / 1e6, N);
    }
    uint64_t best = UINT64_MAX, worst = 0, total = 0;
    for (int i = 0; i < N; i++) {
        uint64_t t0 = mono_ns();
        frame_present_scale(surf, fb_w, fb_h, fb_bpp, fb_line);
        uint64_t dt = mono_ns() - t0;
        total += dt;
        if (dt < best) best = dt;
        if (dt > worst) worst = dt;
    }
    logmsg("present bench: scale %dx%d %dbpp: avg %.2f ms, best %.2f ms, worst %.2f ms (%d passes)\n",
           fb_w, fb_h, fb_bpp, (double)total / N / 1e6,
           (double)best / 1e6, (double)worst / 1e6, N);
}

static int frame_present_fb(void)
{
    if (!fb_mem || fb_w <= 0 || fb_h <= 0) return 0;
    /* max2fix: scale into the BACK surface (the hidden half of a
     * double buffer, a second DRM dumb buffer, or a persistent
     * software buffer — fb_back_surface in the fb section picks)
     * and flip it in synced to the refresh. The v1 code scaled
     * straight into the visible framebuffer, unsynced. On the
     * headless fake-framebuffer route the surface IS fb_mem and
     * the flip is a no-op, so the proof path is unchanged. */
    uint8_t *surf = fb_back_surface();
    if (frame_bench_on()) frame_present_bench(surf);
    frame_present_scale(surf, fb_w, fb_h, fb_bpp, fb_line);
    fb_flip();
    return 1;
}
