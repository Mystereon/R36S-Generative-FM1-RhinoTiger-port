/* ------------------------------------------------ max2ours: the adopted
 * firmware pages.
 *
 * THE ADOPTION (designer's order, 2026-12-13): the original
 * firmware pages lagged on the Max2 while the host's own pages
 * did not, so the firmware pages are re-homed onto the host page
 * system — "adopt them into the functional system, make it truly
 * ours". This file is that re-homing: a line-by-line port of the
 * firmware's five draw units (app.c draw_header / draw_lanes /
 * draw_mix / draw_grid / draw_knobs incl. draw_rule) onto the
 * host's drawing primitives (fpx / frect / ftext into frame640),
 * at the same x2 geometry the LCD copy used (LCD px * 2, the left
 * 480x480 field), reading the app's state through the snapshot
 * (r36s_fw_snapshot, unity_r36s.c) and its colours through the
 * app's own part_col / part_txt / hsv / hsv_lift forwards — so
 * the colours, layouts, content, knob names/values and behaviour
 * are the firmware's; only the hand that draws them changed.
 *
 * With fw_adopt_enable() called (once, from main), app_frame()
 * skips draw() — every state update still runs — and
 * render_frame()'s firmware branch calls render_fw_page() instead
 * of copying r36s_lcd. The boot logo is not adopted: it still
 * draws into the LCD behind the host's WARP splash, as before.
 *
 * Known, deliberate differences from the firmware's rendering
 * (also in RELEASE-max2ours.md):
 *  - Text is the host's FONT35 block font (the same primitives
 *    every host page uses), sized per felucca role (T/XS->3,
 *    S/B->4) matched to the felucca fonts' average advances, so
 *    strings occupy the same widths the layout assumes. Glyph
 *    shapes differ (blocky, monospace); every anchor (left /
 *    right edge / centre) is computed the same way from the host
 *    font's own width, so text lands on the same edges, and the
 *    knob value picks the widest scale that fits its 52 px cell,
 *    mirroring the firmware's B->S/XS->T fallback.
 *  - Ink is opaque. The firmware anti-aliases text edges into
 *    the background; the host font has no AA to blend.
 *  - Where the firmware's canvas pixel is 0x0000 its blit once
 *    showed the theme plate; the plates are retired
 *    (max2frames), so the field fill below is the stock black,
 *    and fw_rect() still skips pure-black rects (e.g. a muted
 *    strip's dark meter segments, the AUTO PLAY bar's chapter
 *    marks) — over a black field they are the same pixels. */

/* HUE_MAGENTA / HUE_HOOK as app.c defines them (app.c:1332-1333);
 * the snapshot carries the hue tables, these two scalars are the
 * lanes' phrase-bar base and the MIX HOOK strip's hue. */
#define FW_HUE_MAGENTA 1365
#define FW_HUE_HOOK 1470

/* the firmware's page order (app.c's PG_* enum): the snapshot
 * carries ui.page in this numbering */
enum { PG_MAIN_F, PG_GROOVE_F, PG_BREAK_F, PG_BUILD_F, PG_AUTO_F, PG_KICK_F, PG_BASS_F, PG_PERC_F,
       PG_EVENTS_F, PG_ATMOS_F, PG_LINE_F, PG_LINE_SEQ_F, PG_LINE_B_F, PG_LINE_BS_F, PG_MIX_F,
       PG_ECHO_F, PG_GLOBAL_F, NPAGE_FW };

static int fw_adopt_flag;
static void fw_adopt_enable(void)
{
    fw_adopt_flag = 1;
    r36s_adopt_pages();
    logmsg("fw: pages adopted — the host renders the firmware's 17 pages (part_fw.c)\n");
}
static int fw_adopted(void) { return fw_adopt_flag; }
/* the present cadence's question: is a firmware page on screen
 * (so the screen is animating at the app's own ~33 ms redraw
 * cadence, as it was when lcd_writes drove the check)? */
static int fw_pages_active(void)
{
    return fw_adopt_flag && !warp_splash_on() && !vis_active && !hooks_active &&
           !calib_active && !controls_active && !genre_active && !macro_active &&
           !dice_active && !tess_active && !idle_active;
}

static fw_state_t fw;                  /* this frame's snapshot */
static uint16_t FW_LINE, FW_DIM, FW_GRAY, FW_AMB, FW_HI;
#define FW_BLACK 0x0000u
#define FW_WHITE 0xFFFFu

static int fw_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* text roles -> host font scales, matched to the felucca fonts'
 * WIDTHS (their advance tables in generated/felucca_font.h: the
 * NEON set averages T 5.1, XS 6.1, S 7.5, B 7.9 LCD px per char
 * over A-Z/0-9 — 10.2/12.2/15/15.8 frame px; FONT35 advances
 * 4*sc). Width is what the firmware's layout maths assumes (a
 * lane name must end before the steps begin, a knob name inside
 * its cell), so width wins; the heights land a little under the
 * felucca cells' (FONT35 ink is 5*sc: 15/15/20/20 frame px). */
enum { FW_T, FW_XS, FW_S, FW_B };
static const int FW_SC[4] = { 3, 3, 4, 4 };
/* a text's width in LCD px, in the host font (the firmware's
 * anchor formulas, fed the host font's measure) */
static int fw_w(int role, const char *s) { return ftext_w(s, FW_SC[role]) / 2; }
/* a character CELL's advance in LCD px: ftext steps 4*sc frame
 * px per glyph, whatever the glyph's ink width (3*sc). A chain
 * that places one character at a time (the header's rainbow)
 * must step by THIS, never by fw_w — fw_w is an ink width, one
 * column narrower per character, so stepping by it parks every
 * glyph on the previous glyph's last column and the name
 * overprints itself into a smeared double image
 * (max2framesfix: the MAIN/ECHO header title, pixel-matched
 * against the proof frames before the fix). */
static int fw_adv(int role) { return 2 * FW_SC[role]; }
static int32_t fw_text(int32_t x, int32_t y, int role, const char *s, uint16_t c)
{
    ftext(x * 2, y * 2, FW_SC[role], c, s);
    return x + fw_w(role, s);
}
static void fw_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (c == 0 || w <= 0 || h <= 0) return;   /* 0x0000: the field's black shows (see header) */
    frect(x * 2, y * 2, w * 2, h * 2, c);
}

/* the field: black, the stock look. (Pre-max2frames the field
 * was the theme plate x2 wherever the firmware's canvas was
 * black; the plates are retired — a plate under the page is a
 * layer — so the field paints its own ground, exactly the
 * stock fallback the plate system always kept.) */
static void fw_field(void)
{
    frect(0, 0, 480, 480, 0x0000);
}

/* draw_header (app.c), band y 0..31 */
static void fw_header(void)
{
    uint32_t now = fw.now;
    if (fw.msg_on) {                   /* a message over the header */
        int big = 18 + fw_w(FW_B, fw.msg0) + fw_w(FW_B, fw.msg1) <= 230;
        int role = big ? FW_B : FW_XS;
        int32_t y = big ? 6 : 9;
        int32_t x = fw_text(10, y, role, fw.msg0, FW_WHITE);
        if (fw.msg_kit) {              /* a kit's: each word in its part's hue */
            char wd[32];
            const char *c = fw.msg1;
            uint32_t p = 0;
            x += 8;
            while (*c) {
                uint32_t k;
                for (k = 0; c[k] && c[k] != ' ' && k + 1 < sizeof wd; k++)
                    wd[k] = c[k];
                wd[k] = 0;
                while (p <= PS_KIT_GROOVE && !(fw.msg_kit >> p & 1u))
                    p++;
                x = fw_text(x, y, role, wd, r36s_fw_txt(fw.part_hue[p < NPART ? p : PART_BASS], 255)) + fw_w(role, " ");
                p++;
                c += k;
                while (*c == ' ')
                    c++;
            }
        } else {
            fw_text(x + 8, y, role, fw.msg1, FW_HI);
        }
    } else {
        uint32_t tick = fw.tick, beat = tick / PS_TPB % 4u;
        if (fw.world_on)               /* just turned to */
            fw_text(10, 6, FW_B, ps_world_name(ps_world_now()), FW_WHITE);
        else if (ps_playing()) {       /* the rainbow, flowing with the beat */
            const char *nm = ps_world_name(ps_world_now());
            int32_t x = 10;
            for (int i = 0; nm[i]; i++) {
                char c2[2] = { nm[i], 0 };
                fw_text(x, 6, FW_B, c2, r36s_fw_lift(fw.rainbow_base - i * 70, 150, 255, 255 * 110 / 255));
                x += fw_adv(FW_B);   /* max2framesfix: the cell advance, not fw_text's ink-width return — see fw_adv */
            }
        } else
            fw_text(10, 6, FW_B, ps_world_name(ps_world_now()), FW_GRAY);
        {
            char t[12];
            snprintf(t, sizeof t, "%d", ps_bpm());
            fw_text(230 - fw_w(FW_B, t) - 14, 6, FW_B, t, FW_WHITE);
        }
        if (ps_playing())              /* the beat lamp */
            fw_rect(222, 12, 8, 8, tick % PS_TPB < 6u ? (beat == 0u ? FW_WHITE : r36s_fw_col(fw.lane_hue[beat + 1u], 255))
                                                      : r36s_fw_col(fw.lane_hue[beat + 1u], 60));
    }
}

/* draw_grid (app.c), band y 32..179: the performance's sixteen,
 * the parts row, the black keys' state line */
static void fw_grid(void)
{
    static const char *const FX_ROW[4] = { "REPEAT", "FILTER", "SPACE", "MOTION" };
    static const char *const PART_NAME_F[NPART] = { "KICK", "BASS", "PERC", "LINE", "EVENTS", "ATMOS" };
    int32_t r, c, i;
    for (r = 0; r < 4; r++) {
        int32_t y = 32 + 6 + r * 24;
        fw_text(8, y + 4, FW_XS, FX_ROW[r], r36s_fw_txt(fw.lane_hue[r], 220));
        for (c = 0; c < 4; c++) {
            int id = (int)(r * 4 + c), on = fw.fx_held >> id & 1u;
            int32_t x = 56 + c * 46, tw = fw_w(FW_XS, ps_fx_name(id));
            fw_rect(x, y, 44, 18, r36s_fw_col(fw.lane_hue[r] + c * 40, on ? 255 : c == 0 ? 105 : 60));
            fw_text(x + (44 - tw) / 2, y + 4, FW_XS, ps_fx_name(id), on ? FW_BLACK : FW_WHITE);
        }
    }
    for (i = 0, c = 8; i < 6; i++) {   /* the parts, in the black keys' order */
        int pt = fw.bk_part[i], mu = fw.muted >> pt & 1u;
        int32_t tw = fw_w(FW_XS, PART_NAME_F[pt]);
        fw_text(c, 32 + 106, FW_XS, PART_NAME_F[pt], mu || (ps_stat(10) >> pt & 1) ? FW_LINE : r36s_fw_txt(fw.part_hue[pt], 240));
        if (mu)
            fw_rect(c, 32 + 110, tw, 1, FW_GRAY);
        c += tw + 10;
    }
    {   /* the other black keys, lit while they work */
        static const char *const T[9] = { "BLACK: MUTE  ", "FILL", " ", "HALF", " ", "GAP", "  ", "OUT", "  ALL" };
        int st = ps_stat(8), doing = ps_stat(11), low = 1 << PART_KICK | 1 << PART_BASS,
            on[9] = { 0, doing & 2, 0, (st & 4) | (doing & 1), 0, st & 3, 0, ps_stat(7) || (ps_stat(10) & low) == low, 0 };
        for (i = 0, c = 8; i < 9; i++) {
            fw_text(c, 32 + 126, FW_XS, T[i], on[i] ? FW_WHITE : FW_DIM);
            c += fw_w(FW_XS, T[i]);
        }
    }
}

/* draw_mix (app.c), band y 32..179: seven strips, the six parts +
 * HOOK. (The meter smoothing draw_mix ran is done in the snapshot
 * gather — see r36s_fw_snapshot — so meter_s here is its output.) */
static void fw_mix(void)
{
    static const char *const SHORT[7] = { "KICK", "BASS", "PERC", "EVT", "ATM", "LINE", "HOOK" };
    uint32_t now = fw.now;
    int sel = fw.mix_track % 7,
        lit = (fw.turned_at[1] && now - fw.turned_at[1] < 600u) ||
              (fw.turned_at[2] && now - fw.turned_at[2] < 600u);
    int32_t i, j;
    for (i = 0; i < 7; i++) {
        int is_hook = (i == 6);
        int pt = is_hook ? -1 : fw.track_part[i];
        int32_t x = 11 + i * 33, y0 = 32 + 8, h = 96, cap, lit_n;
        int32_t hue = is_hook ? FW_HUE_HOOK : fw.part_hue[pt];
        int mu = is_hook ? ps_hook_mute_now() : fw.muted >> pt & 1u, f = i == sel,
            sp = is_hook ? -1 : fw.track_send[i];
        int32_t v = f ? 255 : 150;     /* the chosen brighter */
        float db = fw.meter_s[i] > 0.0001f ? 6.0206f * log2f(fw.meter_s[i]) : -99.0f;
        lit_n = mu ? 0 : fw_clamp((int32_t)((db + 36.0f) / 36.0f * 23.0f + 0.5f), 0, 23);
        if (f) {                       /* the chosen: framed */
            fw_rect(x - 3, y0 - 4, 31, 1, FW_HI);
            fw_rect(x - 3, 32 + 134, 31, 1, FW_HI);
            fw_rect(x - 3, y0 - 4, 1, 131, FW_HI);
            fw_rect(x + 27, y0 - 4, 1, 131, FW_HI);
        }
        for (j = 0; j < 23; j++)       /* the meter: 23 segments up the hue */
            fw_rect(x, y0 + h - 4 - j * 4, 12, 3,
                    j < lit_n ? r36s_fw_col(hue + j * 10, j >= 21 ? 255 : v * 9 / 10)
                              : mu ? FW_BLACK : r36s_fw_col(hue + j * 10, f ? 40 : 26));
        fw_rect(x + 18, y0, 2, h, mu ? FW_LINE : r36s_fw_col(hue, f ? 90 : 55));   /* the level's slot */
        cap = is_hook ? ps_hook_level_now() : fw_clamp(fw.par_level[i], 0, 100);
        if (!is_hook && pt == PART_ATMOS)
            cap = cap * ps_stat(14) / 100;   /* (as AUTO PLAY rides it) */
        cap = y0 + h - 2 - cap * (h - 4) / 100;
        fw_rect(x + 14, cap, 10, 3, f && lit ? FW_WHITE : mu ? FW_GRAY : r36s_fw_txt(hue, v));
        {
            const char *nm = SHORT[i];
            int32_t tw = fw_w(FW_XS, nm);
            fw_text(x + 12 - tw / 2, 32 + 110, FW_XS, nm, mu ? FW_LINE : f ? FW_WHITE : r36s_fw_txt(hue, 190));
            if (mu)
                fw_rect(x + 12 - tw / 2, 32 + 114, tw, 1, FW_GRAY);
        }
        if (sp >= 0) {                 /* the send: a short bar under the name */
            int32_t len = fw.par_send[i] * 24 / 100;
            fw_rect(x, 32 + 126, 24, 2, FW_LINE);
            if (len > 0)
                fw_rect(x, 32 + 126, len, 2, mu ? FW_GRAY : r36s_fw_col(hue + 60, f ? 255 : 170));
        }
    }
}

/* draw_lanes (app.c), band y 32..179: the five lanes, the phrase
 * bars, the cue / LIGHTER line, the event + rhythm boxes */
static void fw_lanes(void)
{
    static const int8_t ROW_LANE[NLANE] = { LANE_KICK, LANE_BASS, LANE_PERC, LANE_EVENTS, LANE_LINE };
    static const char *const LANE_NAME_F[NLANE] = { "KICK", "BASS", "PERC", "LINE", "EVENTS" };
    uint32_t now = fw.now;
    uint32_t tick = fw.tick ? fw.tick - 1u : 0u;
    int32_t range = ps_line_range();
    int focus = fw.focus_lane, shed_now = ps_shedding(), b_gone = fw.shed_b_gone;
    uint8_t st[24];
    int32_t row, i;
    for (row = 0; row < NLANE; row++) {
        int32_t lane = ROW_LANE[row], y = 32 + 4 + row * 21, base = y + 15;
        int n = ps_lane((int)lane, st), per = n / 4;
        int f = lane == focus, muted = fw.muted >> lane & 1u;
        int32_t cur = ps_playing() ? (int32_t)(n == 24 ? tick / 4u % 24u : tick / 6u % 16u) : -1;
        int flare = now - fw.struck_at[lane] < 90u;
        int32_t v = f ? 255 : 210;     /* the page's lane brightest */
        fw_text(8, y + 3, FW_XS, LANE_NAME_F[lane], muted ? FW_LINE : r36s_fw_txt(fw.lane_hue[lane], f ? 255 : 210));
        if (per <= 0) continue;        /* ps_lane returns 16/24; the guard is ours alone */
        for (i = 0; i < n; i++) {
            int32_t x = 62 + i * (n == 24 ? 20 : 30) / 3 + i / per * 2, w = n == 24 ? 5 : 8;
            int here = i == cur;
            uint16_t c = here ? (muted ? FW_GRAY : FW_WHITE) : muted ? FW_LINE : r36s_fw_col(fw.lane_hue[lane] + i * 96 / per, v);
            if (!st[i]) {
                fw_rect(x, base - 1, w, 1, here ? FW_GRAY : muted ? FW_LINE : r36s_fw_col(fw.lane_hue[lane] + i * 96 / per, 55));
            } else if (lane == LANE_LINE) {
                int b = st[i] >> 7, h = ((st[i] & 0x7F) - 1) * 11 / (range > 0 ? range : 1);
                fw_rect(x, base - 3 - (h > 11 ? 11 : h), w, b ? 2 : 3,
                        b && (!here || b_gone) ? (muted || b_gone ? FW_LINE : r36s_fw_col(fw.lane_hue[lane] + i * 96 / per, f ? 150 : 110)) : c);
            } else {
                int32_t h = st[i] == 1 ? 5 : st[i] == 2 ? 9 : 13;
                if (here && flare && !muted)
                    h += 2;
                fw_rect(x, base - h, w, h, c);
            }
        }
    }
    {   /* the phrase's eight bars; in a break / build, its bars */
        static const char *const SEC_NAME[3] = { "PHRASE", "BREAK", "BUILD" };
        int sec = fw.section, sb = fw.sec_bar, nb = sec == SEC_BUILD && fw.sec_len ? fw.sec_len : 8,
            inph = sec == SEC_BREAK ? sb % 8 : sb;
        fw_text(8, 32 + 112, FW_XS, SEC_NAME[fw_clamp(sec, 0, 2)], sec == SEC_MAIN ? FW_GRAY : FW_WHITE);
        for (i = 0; i < nb; i++) {     /* a bar a hue round the circle */
            int now_bar = i == inph && ps_playing();
            fw_rect(62 + i * (168 / nb), 32 + (now_bar ? 114 : 116), 168 / nb - 4, now_bar ? 6 : 3,
                    r36s_fw_hsv(FW_HUE_MAGENTA + fw.hue_shift - i * fw.hue_full / nb, fw.hue_sat, now_bar ? 255 : 70));
        }
        if (fw.cued)                   /* a cue waiting for the next bar */
            fw_text(8, 32 + 126, FW_XS, fw.cued == PS_CUE_DROP ? "DROP >" : fw.cued == PS_CUE_BUILD ? "BUILD >" : "BREAK >", FW_WHITE);
        if (shed_now)                  /* lighter: some of the rest not heard */
            fw_text(fw.cued ? 62 : 8, 32 + 126, FW_XS, "LIGHTER", FW_HI);
    }
    {   /* a key's event, named at the right; the rhythm a black key holds, left of it */
        int32_t xr = 236;
        if (fw.thrown_at && now - fw.thrown_at < 900u && fw.thrown_type >= 0) {
            const char *n = ps_event_name(fw.thrown_type);
            int32_t w = fw_w(FW_B, n);
            fw_rect(xr - w - 12, 32 + 126, w + 8, 20, FW_LINE);
            fw_text(xr - w - 8, 32 + 128, FW_B, n, FW_WHITE);
            xr -= w + 16;
        }
        if (ps_rhythm() >= 0 && !fw.echo_page) {
            const char *n = ps_rhythm_name(ps_rhythm());
            int32_t w = fw_w(FW_B, n);
            fw_rect(xr - w - 12, 32 + 126, w + 8, 20, FW_LINE);
            fw_text(xr - w - 8, 32 + 128, FW_B, n, r36s_fw_txt(fw.lane_hue[LANE_EVENTS], 255));
        }
    }
}

/* draw_rule (app.c): the line over the knobs — context at its
 * left, the page's name and the page dots at its right */
static void fw_rule(void)
{
    const char *ctx = 0, *name = fw.page_name;
    static char rec_t[16];
    int32_t xd = 231 - NPAGE_FW * 5, xt = xd - 6 - fw_w(FW_XS, name), xs = 0, i;
    int au_rule = 0;
    if (ps_rec_state() == 1)
        ctx = "REC: NEXT BAR";
    else if (ps_rec_state() == 2) {    /* taking: its bar, of its bars */
        int of, b = ps_rec_bar(&of);
        memcpy(rec_t, "REC: BAR 1/4", 13);
        rec_t[9] = (char)('0' + (b > 9 ? 9 : b));
        rec_t[11] = (char)('0' + of);
        ctx = rec_t;
    }
    else if (fw.page == PG_GLOBAL_F && fw.set_dirty)
        ctx = "SAVE: KEEP IT";
    else if (fw.au_on && (fw.page == PG_MAIN_F || fw.page == PG_BREAK_F || fw.page == PG_AUTO_F))
        ctx = fw.au_text, au_rule = 1;
    if (ctx)
        xs = fw_text(6, 180, FW_XS, ctx, FW_AMB) + 6;
    if (au_rule && ps_playing() && !fw.au_closing)   /* (the time's room as wide as it grows) */
        xs = 6 + fw_w(FW_XS, fw.au_endless ? "0:00:00" : "00:00") + 6;
    else if (fw.page == PG_BUILD_F && fw.section == SEC_BUILD && fw.build_kind > 0) {
        xs = fw_text(6, 180, FW_XS, "NOW", FW_GRAY) + 6;
        xs = fw_text(xs, 180, FW_XS, ps_build_name(fw.build_kind), FW_HI) + 6;
        xs = fw_text(xs, 180, FW_XS, ps_end_name(fw.build_end), FW_HI) + 6;
    } else if (fw.page == PG_GROOVE_F || fw.page == PG_ECHO_F) {   /* the bass's shape; the echo's kind */
        xs = 6;
        xs = fw_text(xs, 180, FW_XS, fw.page == PG_GROOVE_F ? ps_bass_shape_name(ps_bass_shape_now())
                                                            : ps_echo_kind_name(ps_echo_kind_now()), FW_HI) + 6;
    } else if (((fw.page >= PG_KICK_F && fw.page <= PG_LINE_BS_F) || fw.page == PG_MIX_F) && ps_ntypes(fw.algo_part) > 1) {
        /* a part's page, or MIX's track: its type (ps_ntypes(-1) is 1:
         * the HOOK track takes the plain rule, as in the firmware) */
        int part = fw.algo_part;
        xs = 6;
        xs = fw_text(xs, 180, FW_XS, fw.page == PG_LINE_B_F ? ps_line_b_type_name(ps_line_b_type_now())
                                      : fw.page == PG_LINE_SEQ_F ? ps_line_style_name(ps_line_style_now())
                                                                 : ps_type_name(part, ps_type_now(part)),
                     r36s_fw_txt(fw.part_hue[part], 255)) + 6;
    }
    if (au_rule && xt - 6 > xs) {      /* AUTO PLAY's: the line a bar, lit as far as the set has come */
        int w = xt - 6 - xs, lit = (int)(fw.au_prog * (float)w + 0.5f);
        fw_rect(xs, 180 + 5, w, 1, FW_LINE);
        if (lit > 0)
            fw_rect(xs, 180 + 4, lit, 3, FW_AMB);
        for (i = 0; i < fw.au_nends; i++) {
            int x = xs + (int)(fw.au_ends[i] * (float)w + 0.5f);
            if (x > xs && x < xs + w - 1)
                fw_rect(x, 180 + 3, 1, 5, x < xs + lit ? FW_BLACK : FW_GRAY);
        }
    } else if (xt - 6 > xs)
        fw_rect(xs, 180 + 5, xt - 6 - xs, 1, FW_LINE);
    fw_text(xt, 180, FW_XS, name, FW_HI);
    for (i = 0; i < NPAGE_FW; i++) {
        int cur = i == fw.page, group = fw.page_btn[i] == fw.page_btn[fw.page];
        fw_rect(xd + i * 5, 180 + (cur ? 2 : 3), 3, cur ? 7 : 5, cur ? FW_HI : group ? FW_GRAY : FW_LINE);
    }
}

/* draw_knobs (app.c), band y 180..239: the rule, then four knob
 * cells windowed over the page's knobs (r36s_knob_window — the
 * app's own app_knob_window). The selected knob's name is redrawn
 * in red over cell by render_live(), exactly as it was over the
 * LCD copy: the name sits at the same frame position. */
static void fw_knobs(void)
{
    uint32_t now = fw.now;
    int koff = r36s_knob_window();
    int32_t i;
    fw_rule();
    for (i = 0; i < 4; i++) {
        int32_t x = 6 + i * 59, w = 52, pos, span;
        int ki = (int)i + koff;
        int lit = fw.turned_at[ki] && now - fw.turned_at[ki] < 600u;
        const char *name = r36s_knob_name(ki);
        char t[32];
        if (!name || !name[0])
            continue;
        r36s_knob_value(ki, t, sizeof t);
        r36s_knob_bar(ki, &pos, &span);
        if (fw.page == PG_GLOBAL_F && ki == 1) {
            /* DSv1: the retired THEME knob's cell reads as the
             * one look (see part_theme.c / part_macro.c) */
            name = "LOOK";
            snprintf(t, sizeof t, "ONE");
            span = 0;
        }
        fw_text(x, 180 + 14, FW_XS, name, lit ? FW_WHITE : FW_GRAY);
        {   /* the value: the widest host scale that fits the cell —
             * the firmware's B -> S/XS -> T fallback, by the same
             * 52 px rule; the smallest scale sits 3 px lower, as
             * FONT_T did */
            int sc = 4;
            while (sc > 2 && ftext_w(t, sc) > w * 2) sc--;
            ftext(x * 2, (180 + (sc <= 2 ? 32 : 29)) * 2, sc, lit ? FW_WHITE : FW_HI, t);
        }
        fw_rect(x, 180 + 51, w, 2, FW_LINE);
        if (span > 0) {                /* the value: a run of hues, from the knob's own */
            int32_t len = w * pos / span, j;
            for (j = 0; j < len; j += 4)
                fw_rect(x + j, 180 + 51, len - j < 4 ? len - j : 4, 2,
                        lit ? FW_WHITE : r36s_fw_hsv(fw.lane_hue[i] + fw.hue_shift + j * 12, fw.hue_sat, 255));
        }
    }
}

/* render_frame()'s firmware branch, adopted: the whole 240x240
 * page at x2 in the frame's left field, band by band, in draw()'s
 * own order. render_live() and the panel status lines run after
 * this, untouched. */
static void render_fw_page(void)
{
    r36s_fw_snapshot(&fw);
    FW_LINE = r36s_theme_pal(0);
    FW_DIM = r36s_theme_pal(1);
    FW_GRAY = r36s_theme_pal(2);
    FW_AMB = r36s_theme_pal(3);
    FW_HI = r36s_theme_pal(4);
    fw_field();
    fw_header();
    if (fw.au_show)
        fw_grid();
    else if (fw.page == PG_MIX_F)
        fw_mix();
    else if (fw.echo_page)
        fw_grid();
    else
        fw_lanes();
    fw_knobs();
}
