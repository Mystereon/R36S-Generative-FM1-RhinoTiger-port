/* r36s.h — shared between host.c (the harness) and unity_r36s.c (the
 * app + gfx + announce, compiled verbatim from the repo).
 *
 * The LCD: a 240x240 buffer of TRUE RGB565 (not byte-swapped). gfx.c
 * stores its canvas pixels byte-swapped (the FM-1 panel takes RGB565
 * big-endian), so lcd_blit swaps each pixel back while copying; lcd_fill
 * stores the colour as given. The harness's render_frame() copies this
 * buffer with no further swap — v9's R/B-swapped colours are fixed by
 * construction. r36s_lcd_writes counts blits+fills (the present logic's
 * "is the screen changing" check).
 */
#pragma once
#include <stdint.h>

extern uint16_t r36s_lcd[240 * 240];
extern uint32_t r36s_lcd_writes;
void lcd_fill(int x, int y, int w, int h, uint16_t c);
void lcd_blit(int x, int y, int w, int h, const uint16_t *px);
void lcd_sync(void);

/* The live layer's view of the app's state (unity_r36s.c reads the
 * app's own statics — same translation unit, the app itself untouched):
 * is the app on the ECHO page, i.e. is the FX grid live? */
int r36s_page_is_echo(void);
/* v19: LINE_SEQ (the left stick drives the line's STYLE there) and
 * the transport state (the MIDI clock's start/stop). */
int r36s_page_is_line_seq(void);
int r36s_playing(void);
/* v13: AUTO PLAY on by default (r36s_autoplay_start is the firmware's
 * own au_start, the K1-up turn on the AUTO page) and the knob-select
 * red label (the firmware's own knob name for the current page, and
 * the set's planned chapter BPMs, for the startup log). r36s_expect
 * is the host's own app_expect (the firmware's is behind PLAT_HOST). */
void r36s_autoplay_start(void);
int r36s_autoplay_on(void);
/* v18: PLAY (START) stops the music and turns AUTO PLAY off, so it stays
 * stopped — the firmware's au_stop(1), the K1-off-while-playing. */
void r36s_autoplay_stop(void);
const char *r36s_knob_name(int k);
void r36s_knob_value(int k, char *buf, int n);   /* v29e: the knob's value text (the unified strip) */
int r36s_knob_count(void);   /* v30: 5 on the track pages (K5 is ENGINE), else 4; v36: the track pages run PG_KICK..PG_LINE_BS */
int r36s_knob_window(void);  /* v30: the firmware strip's window offset on this page */
void r36s_note_knob_sel(int sel);   /* v36: the host pushes its knob selection here on every change */
int r36s_knob_sel_shadow(void);     /* v36: the last pushed selection (-1: none yet) — app_knob_window keeps it on-strip */
int r36s_expect(const char *what, int *got);
/* v33: the MACRO bus meter — the VIS cast's eighth ear. The MACRO
 * track is a host performance layer, not a metered firmware part
 * (NPART is 6 and there is no PART_MACRO), so the meter lives
 * host-side in part_macro.c, fed per block by macro_mix() with the
 * bus's post-LEVEL peak — the exact pattern of the HOOK meter
 * (ps_hook_meter / ps_hook_meter_now in psy.c), chosen over a
 * vis_level() proxy so a MACRO-bound cast member dances to the
 * MACRO track itself, never to the whole mix. */
void ps_macro_meter(float peak);
float ps_macro_meter_now(void);
/* v35: the sample bank's sting request (part_samples.c, host side):
 * the app's GLOBAL WARP knob and the host's dice both raise it; a
 * SAMPLER voice on EVENTS consumes it. */
void samples_request_sting(void);
int r36s_au_nch(void);
int r36s_au_chapter_bpm(int i);
/* v14: VIS page — the host-owned visualisation. Same pattern as the
 * accessors above: the host reads the app's own statics, the app
 * itself is untouched. Page now/count/name locate VIS in the SELECT
 * cycle (it sits past GLOBAL, the last firmware page); the beat tick
 * is the engine's tick (24 per beat); the colours are the firmware's
 * own drifting part hues (part_col) and hue conversion (hsv). */
int r36s_page_now(void);
int r36s_page_count(void);
const char *r36s_page_name(void);
/* v32 (theming v2): the live theme for the host chrome/plates, and
 * the LCD backdrop plate the host registers (NULL = stock LCD). */
int r36s_theme(void);
void r36s_theme_set(int t);
const char *r36s_theme_name(void);
uint16_t r36s_theme_pal(int i);
extern const uint16_t *r36s_plate_lcd;
uint32_t r36s_beat_tick(void);
uint16_t r36s_vis_part_col(int part, int v);
uint16_t r36s_vis_hue(int32_t h, int32_t sat, int32_t v);
uint16_t r36s_vis_world_col(int i);
/* max2ours (the adoption build): the host renders the firmware's 17
 * pages itself (part_fw.c), from this snapshot of the app's draw
 * state, gathered once per frame by unity_r36s.c (the app's own TU —
 * the only place the app's statics are visible). r36s_adopt_pages()
 * tells app_frame() to skip draw() (state updates keep running);
 * the colour forwards are the app's own part_col / part_txt / hsv /
 * hsv_lift, so an adopted page's colours are the firmware's colours
 * by construction, theme folds and all. */
typedef struct {
    uint32_t now;              /* plat_ms() at gather time */
    uint32_t tick;             /* ps_ui.tick */
    int page;                  /* ui.page: 0 MAIN .. 16 GLOBAL (PG_*) */
    int msg_on;                /* now < ui.msg_until */
    char msg0[32], msg1[32];   /* ui.msg (valid when msg_on) */
    int msg_kit;               /* ui.msg_kit bitmask */
    int world_on;              /* now < ui.world_until */
    int focus_lane;            /* page_lane(ui.page), -1 = none */
    int algo_part;             /* algo_part(), -1 = none */
    int echo_page;             /* grid_mode(): page == PG_ECHO */
    int au_show;               /* ui.au_show: the grid overlays any page */
    uint32_t turned_at[5];     /* ui.turned_at */
    uint32_t struck_at[5];     /* ui.struck_at[NLANE] */
    uint32_t thrown_at;        /* ui.thrown_at (0 = none) */
    int thrown_type;           /* ui.thrown_type */
    int muted;                 /* ps_ui.muted bitmask (by part) */
    int section, sec_bar, sec_len, cued;   /* ps_ui.section / sec_bar / sec_len / cued */
    int build_kind, build_end;             /* ps_ui.build_kind / build_end */
    int meter_raw[6];          /* ps_ui.meter[part] 0..255 (MIX's m before smoothing) */
    int mix_track;             /* mix_track, 0..6 (6 = HOOK) */
    float meter_s[7];          /* ui.meter_s AFTER draw_mix's smoothing step (run in
                                * the gather, on the MIX page only — exactly where
                                * draw_mix ran it) */
    int fx_held;               /* pf.fx_held | ps_stat(9): the grid's lit cells */
    int set_dirty;             /* set_dirty (GLOBAL's SAVE hint) */
    int32_t hue_shift, hue_sat;            /* hue.shift / hue.sat now */
    int hue_full;              /* HUE_FULL (1536) */
    int rainbow_base;          /* the playing header's rainbow start hue:
                                * HUE_MAGENTA + hue.shift - flow(tick) */
    int16_t lane_hue[5], part_hue[6];      /* LANE_HUE / PART_HUE */
    const char *page_name;     /* PAGE_NAME[page] */
    uint8_t page_btn[17];      /* PAGE_BTN[0..16] */
    int bk_part[6];            /* BK_PART[0..5] (the grid's part row order) */
    int track_part[6], track_send[6];      /* TRACK_PART / TRACK_SEND */
    int par_level[6];          /* set.par[TRACK_LEVEL[i]] */
    int par_send[6];           /* set.par[TRACK_SEND[i]] (send >= 0 only) */
    int au_on, au_closing, au_endless;     /* au.on / au.closing / au.len == ENDLESS */
    char au_text[64];          /* au_text() (valid when au_on) */
    float au_ends[20];         /* au_progress(): chapter end fractions */
    int au_nends;
    float au_prog;             /* au_progress(): the set's progress 0..1 */
    int shed_b_gone;           /* ps_shedding() && !plat_cpu2_on() (lanes' B line) */
} fw_state_t;
void r36s_fw_snapshot(fw_state_t *s);
uint16_t r36s_fw_col(int32_t base, int32_t v);
uint16_t r36s_fw_txt(int32_t base, int32_t v);
uint16_t r36s_fw_hsv(int32_t h, int32_t sat, int32_t v);
uint16_t r36s_fw_lift(int32_t h, int32_t sat, int32_t v, int32_t lo);
void r36s_adopt_pages(void);
void r36s_knob_bar(int k, int *pos, int *span);
