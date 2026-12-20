/* unity_r36s.c — the native app, compiled verbatim from the repo.
 *
 * Mirrors fm1-base's device/unity.c order, minus everything that is
 * the FM-1 hardware: no felucca-bsp headers, no libc.c (glibc), no
 * lcd.c (the LCD below), no storage.c / panel.c / plat_fm1.c / cpu2.c /
 * touch.c (the platform layer in host.c provides plat_* / touch_* and the
 * store), no main_fm1.c (host.c is the main loop). What is compiled:
 *
 *   gfx.c       the cv_* canvas renderer + palettes (needs lcd_* + the
 *               generated felucca_font.h on the include path)
 *   announce.c  the screen-reader protocol (ann_wire_send returns "not
 *               sent": no reader ever connects on the R36S, so ann_on()
 *               stays 0 and ann_say() is a no-op)
 *   app.c       the firmware app itself (unity build, as the repo builds it)
 *
 * The app is NOT compiled with PLAT_HOST: it takes its device code path
 * (render time from plat_ticks24, MIDI clock from plat_midi_in_t24,
 * speed-based knob steps). psy.c is a separate -O2 unit (fm1.toml o2).
 *
 * The LCD below is the app's 240x240 screen as TRUE RGB565. gfx.c's
 * canvas is byte-swapped (swap16), so lcd_blit swaps each pixel back.
 */
#include <stdint.h>
#include <string.h>
#include "plat.h"
#include "app.h"
#include "touch.h"
#include "r36s.h"

/* ------------------------------------------------------------ the LCD --- */
uint16_t r36s_lcd[240 * 240];
uint32_t r36s_lcd_writes;
static inline uint16_t r36s_swap16(uint32_t c)
{
    return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8));
}
void lcd_fill(int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 240) w = 240 - x;
    if (y + h > 240) h = 240 - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        uint16_t *row = r36s_lcd + (y + j) * 240 + x;
        for (int i = 0; i < w; i++) row[i] = c;
    }
    r36s_lcd_writes++;
}
/* v32 (theming v2): the live theme's backdrop plate for the LCD, a
 * 240x240 true-RGB565 image registered by the host (part_theme.c) —
 * NULL when the theme has no plate (or it failed to load), in which
 * case the LCD renders exactly as stock. lcd_blit substitutes the
 * plate pixel wherever the app's canvas pixel is the field colour
 * (0x0000): the firmware never draws true black as ink (its darkest
 * step is a neutral grey), so the plate shows through every unpainted
 * pixel while all ink stays opaque. This is the production form of
 * the themeplate prototype's keyed present — the keying happens
 * here, on the 240x240 blit the app already pays for, and the host's
 * present path stays the plain x2 copy it always was. */
const uint16_t *r36s_plate_lcd;
void lcd_blit(int x, int y, int w, int h, const uint16_t *px)
{
    /* px is gfx.c's canvas: byte-swapped RGB565. Swap back to true
     * RGB565 while copying, clipped to the 240x240 screen. */
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        if (sy < 0 || sy >= 240) continue;
        for (int i = 0; i < w; i++) {
            int sx = x + i;
            if (sx < 0 || sx >= 240) continue;
            uint16_t p = r36s_swap16(px[j * w + i]);
            if (!p && r36s_plate_lcd) p = r36s_plate_lcd[sy * 240 + sx];
            r36s_lcd[sy * 240 + sx] = p;
        }
    }
    r36s_lcd_writes++;
}
void lcd_sync(void) { }   /* no DMA: blits land at once */

/* ------------------------------------------------------- the platform --- */
#include "gfx.c"          /* cv_*, RGB, C_*, PALETTES (needs felucca_font.h) */
#include "fm1b_config.h" /* APP_GAIN etc., after gfx.c (RGB) */

/* announce.c: the includer supplies ann_wire_send (0 = sent). No
 * reader exists on the R36S, so this always reports "not sent" and
 * the announce layer stays silent. */
#define ANN_NAME "WARP"
static int ann_wire_send(const uint8_t *p, uint32_t n)
{
    (void)p; (void)n;
    return 1;
}
#include "announce.c"

#include "app.c"          /* the app, verbatim */

/* ------------------------------------------------- app-state accessors --- */
/* The live layer (host.c) needs two facts the app already knows. These
 * read the app's own statics — same translation unit, so no header
 * change and no app change. PG_ECHO is the app's page enum (app.c). */
int r36s_page_is_echo(void)
{
    return ui.page == PG_ECHO;
}
/* v19: the left stick on LINE_SEQ drives the line's STYLE (the
 * pattern slot — the ALGO encoder), and the MIDI clock needs the
 * transport state. Same pattern as r36s_page_is_echo. */
int r36s_page_is_line_seq(void)
{
    return ui.page == PG_LINE_SEQ;
}
int r36s_playing(void)
{
    return ps_playing();
}
/* v13: AUTO PLAY on by default + the knob-select red label. Same
 * pattern — the host drives these, the app itself is untouched.
 * au_start() is the firmware's own AUTO PLAY start (the K1-up turn on
 * the AUTO page does exactly this); knob_name() is the firmware's own
 * knob label for the current page; au.ch[] is the set's planned
 * chapters (au_plan), each with its BPM. */
/* v13: the host's own expect — the firmware's app_expect() lives
 * behind #ifdef PLAT_HOST, which the native build deliberately does
 * NOT define (it gates host_jitter/host_skew and other host-only code
 * we have not audited). Same TU as app.c, so it reads the statics
 * directly; only the keys the host needs. */
int r36s_expect(const char *what, int *got)
{
    int v = 0;
    if (!strcmp(what, "held")) v = boot_hold;
    else if (!strcmp(what, "autoplay")) v = au.on;
    else if (!strcmp(what, "chapter")) v = au.cur;
    else if (!strcmp(what, "auto_len")) v = set.auto_len;
    else if (!strcmp(what, "glitch_chop")) v = ps_glitch_count(0);   /* v25: GLITCH events fired, by type */
    else if (!strcmp(what, "glitch_rev")) v = ps_glitch_count(1);
    else if (!strcmp(what, "glitch_stut")) v = ps_glitch_count(2);
    else if (!strcmp(what, "warp_chop")) v = ps_warp_count(0);   /* v28: WARP-held glitch chops fired, by type */
    else if (!strcmp(what, "warp_rev")) v = ps_warp_count(1);
    else if (!strcmp(what, "warp_stut")) v = ps_warp_count(2);
    /* v33: the VIS cast's ears — the same line app_expect()
     * serves behind PLAT_HOST (app.c), which this build does
     * not define; without it every cast meter read returns 0
     * and the cast never hears its track. */
    else if (!strncmp(what, "meter", 5)) v = ps_ui.meter[atoi(what + 5) % NPART];
    /* v35: the MIX page with its HOOK strip selected — the strip
     * is not a firmware part, so its L1/R1 (ALGO) belong to the
     * host (mix_hook_voice_enc, part_hooks.c). */
    else if (!strcmp(what, "mix_hook")) v = (ui.page == PG_MIX && mix_track == HOOK_TRACK);
    if (got) *got = v;
    return 0;
}
void r36s_autoplay_start(void)
{
    if (!au.on)
        au_start();
}
int r36s_autoplay_on(void)
{
    return au.on;
}
/* v18: PLAY (START) stops the music and turns AUTO PLAY off, so it stays
 * stopped — au_stop(1) is the firmware's own K1-off-while-playing
 * (app.c): keep the knobs where the set left them. */
void r36s_autoplay_stop(void)
{
    if (au.on)
        au_stop(1);
}
const char *r36s_knob_name(int k)
{
    return knob_name(ui.page, k);
}
/* v30: the track pages carry a fifth knob (K5 ENGINE); the strip
 * windows over it (app_knob_window is the firmware's own calc).
 * v36: the count runs to PG_LINE_BS, not PG_LINE — page_part()
 * maps PG_LINE_SEQ / PG_LINE_B / PG_LINE_BS to PART_LINE too, and
 * v35 stopped the range at PG_LINE, so on those three pages the
 * host's knob selection wrapped over four knobs and the LINE
 * track's ENGINE could never be selected there at all (proven on
 * the shipped v35 binary through the evdev rig: R2 cycles
 * K1..K4 forever on LINE B). Every page page_part() maps to a
 * track now carries the fifth knob. */
int r36s_knob_count(void)
{
    return ui.page >= PG_KICK && ui.page <= PG_LINE_BS ? 5 : 4;
}
/* v36: the host's knob selection, pushed into this layer on every
 * change (knob_select_log in the host TU calls r36s_note_knob_sel)
 * because app.c takes its device code path here and cannot read
 * the host TU's knob_sel. app_knob_window() reads the shadow so
 * the strip window keeps the SELECTED knob — K5 ENGINE above
 * all — visible before it is turned; in v35 the window followed
 * only the last TURNED knob, so a selected-but-unturned K5 sat
 * off-strip (selection cell 4 on a 4-cell strip) and the 4th R2
 * press looked like it did nothing. -1 until the first push:
 * the turned-knob rule alone, exactly as v35. */
static int knob_sel_shadow = -1;
void r36s_note_knob_sel(int sel) { knob_sel_shadow = sel; }
int r36s_knob_sel_shadow(void) { return knob_sel_shadow; }
int r36s_knob_window(void)
{
    return app_knob_window(ui.page);
}
/* v29e: the current page's knob value text (the firmware's own
 * knob_value) — the host's unified lower strip shows name + value
 * on the host pages, as the firmware frame does on its own. */
void r36s_knob_value(int k, char *buf, int n)
{
    int32_t pos = 0, span = 0;
    if (n > 0) buf[0] = 0;
    if (n < 16) return;   /* knob_value writes up to 12 chars + sign */
    knob_value(ui.page, k, buf, &pos, &span);
    buf[n - 1] = 0;
}
int r36s_au_nch(void)
{
    return au.nch;
}
int r36s_au_chapter_bpm(int i)
{
    return (i >= 0 && (unsigned)i < au.nch) ? (int)(au.ch[i].bpm + 0.5f) : -1;
}
/* v14: VIS page (host-owned visualisation). Same pattern — the host
 * reads the app's own statics, the app itself is untouched.
 * r36s_page_now/count: the SELECT cycle's end (GLOBAL, the last page)
 * is where VIS sits — one more SELECT right past it opens VIS.
 * r36s_beat_tick: the engine's tick (24 per beat, ps_ui.tick) — the
 * beat pulse fires exactly when tick/24 changes, no audio analysis.
 * r36s_vis_part_col / r36s_vis_hue: the firmware's own colours —
 * part_col() is the part's hue (PART_HUE) drifted by hue.shift, the
 * same sway/jolt/drop movement the firmware screen shows; hsv() is
 * the raw hue -> RGB565 conversion. The VIS reuses them; it invents
 * no palette of its own. */
int r36s_page_now(void)
{
    return ui.page;
}
int r36s_page_count(void)
{
    return NPAGE;
}
const char *r36s_page_name(void)
{
    return PAGE_NAME[clamp(ui.page, 0, NPAGE - 1)];
}
uint32_t r36s_beat_tick(void)
{
    return ps_ui.tick;
}
uint16_t r36s_vis_part_col(int part, int v)
{
    if (part < 0 || part >= NPART) part = 0;
    return part_col(PART_HUE[part], v);
}
uint16_t r36s_vis_hue(int32_t h, int32_t sat, int32_t v)
{
    return hsv(h, sat, v);
}
/* the world name's rainbow, exactly as the firmware draws it
 * (app.c text_rainbow at the top of the screen: HUE_MAGENTA + the
 * hue drift, -70 per character, lifted so it reads on black). */
uint16_t r36s_vis_world_col(int i)
{
    return hsv_lift(HUE_MAGENTA + hue.shift - i * 70, 150, 255, 255 * 110 / 255);
}
/* max2ours (the adoption build): the host renders the firmware's
 * pages (part_fw.c). r36s_adopt_pages() flips app.c's gate so
 * app_frame() runs every state update but skips draw(); the host
 * then draws the same pages from r36s_fw_snapshot() — a straight
 * copy of the values draw() itself reads, gathered here because
 * this TU is the only place the app's statics are visible. The
 * colour forwards are draw()'s own functions, so the adopted
 * pages' colours are the firmware's by construction. */
void r36s_adopt_pages(void)
{
    app_host_pages = 1;
}
uint16_t r36s_fw_col(int32_t base, int32_t v) { return part_col(base, v); }
uint16_t r36s_fw_txt(int32_t base, int32_t v) { return part_txt(base, v); }
uint16_t r36s_fw_hsv(int32_t h, int32_t sat, int32_t v) { return hsv(h, sat, v); }
uint16_t r36s_fw_lift(int32_t h, int32_t sat, int32_t v, int32_t lo) { return hsv_lift(h, sat, v, lo); }
void r36s_knob_bar(int k, int *pos, int *span)
{
    char buf[16];
    int32_t p = 0, s = 0;
    knob_value(ui.page, k, buf, &p, &s);
    if (pos) *pos = (int)p;
    if (span) *span = (int)s;
}
void r36s_fw_snapshot(fw_state_t *s)
{
    int i;
    memset(s, 0, sizeof *s);
    s->now = plat_ms();
    s->tick = ps_ui.tick;
    s->page = ui.page;
    s->msg_on = (int32_t)(s->now - ui.msg_until) < 0;
    if (s->msg_on) {
        memcpy(s->msg0, ui.msg[0], sizeof s->msg0);
        memcpy(s->msg1, ui.msg[1], sizeof s->msg1);
        s->msg0[sizeof s->msg0 - 1] = 0;
        s->msg1[sizeof s->msg1 - 1] = 0;
    }
    s->msg_kit = ui.msg_kit;
    s->world_on = (int32_t)(s->now - ui.world_until) < 0;
    s->focus_lane = page_lane(ui.page);
    s->algo_part = algo_part();
    s->echo_page = grid_mode();
    s->au_show = ui.au_show;
    for (i = 0; i < 5; i++) {
        s->turned_at[i] = ui.turned_at[i];
        s->struck_at[i] = ui.struck_at[i];
    }
    s->thrown_at = ui.thrown_at;
    s->thrown_type = ui.thrown_type;
    s->muted = ps_ui.muted;
    s->section = ps_ui.section;
    s->sec_bar = ps_ui.sec_bar;
    s->sec_len = ps_ui.sec_len;
    s->cued = ps_ui.cued;
    s->build_kind = ps_ui.build_kind;
    s->build_end = ps_ui.build_end;
    for (i = 0; i < NPART; i++)
        s->meter_raw[i] = ps_ui.meter[i];
    s->mix_track = mix_track;
    if (ui.page == PG_MIX) {
        /* draw_mix's own smoothing step, run here (and only here,
         * on the MIX page — exactly where draw_mix ran it) so the
         * host renderer reads the same meter_s draw_mix would. */
        for (i = 0; i < MIX_NTRACK; i++) {
            float m = i == HOOK_TRACK ? ps_hook_meter_now()
                                      : (float)ps_ui.meter[TRACK_PART[i]] / 255.0f;
            ui.meter_s[i] = fm_maxf(m, ui.meter_s[i] * 0.9f);
        }
    }
    for (i = 0; i < MIX_NTRACK; i++)
        s->meter_s[i] = ui.meter_s[i];
    s->fx_held = pf.fx_held | (unsigned)ps_stat(9);
    s->set_dirty = set_dirty;
    s->hue_shift = hue.shift;
    s->hue_sat = hue.sat;
    s->hue_full = HUE_FULL;
    {   /* the header rainbow's flow, as draw_header computes it */
        uint32_t tick = ps_ui.tick;
        float f = (float)(tick % PS_TPB) / (float)PS_TPB, e = 1.0f - (1.0f - f) * (1.0f - f) * (1.0f - f);
        int32_t flow = (int32_t)(((float)(tick / PS_TPB % 6u) + e) * (float)(HUE_FULL / 6));
        s->rainbow_base = HUE_MAGENTA + hue.shift - flow;
    }
    for (i = 0; i < NLANE; i++) s->lane_hue[i] = LANE_HUE[i];
    for (i = 0; i < NPART; i++) s->part_hue[i] = PART_HUE[i];
    s->page_name = PAGE_NAME[clamp(ui.page, 0, NPAGE - 1)];
    for (i = 0; i < NPAGE; i++) s->page_btn[i] = PAGE_BTN[i];
    for (i = 0; i < BK_FILL; i++) s->bk_part[i] = BK_PART[i];
    for (i = 0; i < NTRACK; i++) {
        s->track_part[i] = TRACK_PART[i];
        s->track_send[i] = TRACK_SEND[i];
        s->par_level[i] = set.par[TRACK_LEVEL[i]];
        s->par_send[i] = TRACK_SEND[i] >= 0 ? set.par[TRACK_SEND[i]] : 0;
    }
    s->au_on = au.on;
    s->au_closing = au.closing;
    s->au_endless = au.len == AU_LEN_ENDLESS;
    if (au.on) {
        float ends[AU_NCH];
        int ne = 0, n;
        const char *t = au_text();
        s->au_prog = au_progress(ends, &ne);
        s->au_nends = ne < 20 ? ne : 20;
        for (n = 0; n < s->au_nends; n++) s->au_ends[n] = ends[n];
        if (t) {
            strncpy(s->au_text, t, sizeof s->au_text - 1);
            s->au_text[sizeof s->au_text - 1] = 0;
        }
    }
    s->shed_b_gone = ps_shedding() && !plat_cpu2_on();
}
/* v32 (theming v2): the host's view of the live theme — its index
 * (app.c's THEME order), its name, and the live palette steps (gfx.c's
 * pal[], already theme-applied) for the splash duotone LUT. */
int r36s_theme(void)
{
    return set.theme;
}
/* v32: set the theme as GLOBAL's K2 knob does (clamp + theme_apply) —
 * the script "theme:N" verb drives it for the proof. */
void r36s_theme_set(int t)
{
    set.theme = (uint8_t)clamp(t, 0, NTHEME - 1);
    theme_apply();
}
const char *r36s_theme_name(void)
{
    return theme_name(set.theme);
}
uint16_t r36s_theme_pal(int i)
{
    return (i >= 0 && i < 5) ? pal[i] : (uint16_t)0xFFFFu;
}
