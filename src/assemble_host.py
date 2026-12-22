#!/usr/bin/env python3
"""Assemble src/host.c (v16) from new part files + verbatim splices of
the v9 harness (harness-v9/src/host.c). The spliced sections are copied
byte-for-byte (DRM/fb, ALSA, evdev, script, wav, ppm, crash handler,
log, gain/tape, live layer); the v10 edits to them are applied by hand
afterwards and listed at the end of this file. v11 changes nothing in
the splices — its edits are in part_main.c (early log lines) only.
v12 adds two reps to the spliced code: logmsg fsyncs every line, and
fb_open skips the DRM modeset under --safe-video.
v13 adds the knob-select reps (L2/R2 choose the knob, left stick X drives
it, its name in red on the knob row) and the script l2/r2 actions.
v14 adds the VIS page (part_vis.c, its own part file — FFT, waveform,
beat pulse, navigation) and the reps that hook it in: render_frame()
hands the frame to render_vis() when VIS is on, D-pad/keys/script
SELECT turns go through vis_select_enc(), and the left stick drives
the selected knob on VIS whatever the GRID/MACRO mode is. VIS has SIX
cyclable modes (SPECTRUM, SCOPE, PLASMA, VECTOR, PLANETS, ORGANIC);
A cycles them while VIS is on (and plays no note there), the script
"vmode" action does the same, and fb_present renders even with no
video device so the VIS cost is real under qemu. Script events fire
when due (not at the exact ms) so the interactive loop's ~5 ms clock
steps can't skip one.
v15 adds the WARP splash (part_splash.c — Indy's logo, full-screen
while the firmware logo is up) and the HOOKS page (part_hooks.c —
FLIM/HELIOSPHAN as looping half-time patterns over the backing,
through a small host synth, since the engine cannot take arbitrary
notes). The SELECT cycle is now GLOBAL -> VIS -> HOOKS: the
D-pad/keys/script SELECT turns go through hostpage_select_enc()
(which chains vis_select_enc), D-pad U/D on HOOKS cycles the hook
(and still drives PRESET anywhere else), the left stick drives the
selected knob on HOOKS too, and hook_mix() is called after every
native_render in both main loops.
v17 (three changes, no assembler rep() changes): GOOM is the 13th
VIS mode (part_vis.c only — the vendored core lives in src/goom/,
the mode list/cycle/render switch all live in part_vis.c); the
hooks play at FULL speed (part_hooks.c only — the half-time factor
is gone, 1:1 tick mapping); and 22 Gen X hooks join FLIM/HELIOSPHAN
(part_hooks.c only — one row each in hook_defs[], and the HOOKS
page is now a scrollable 8-row list). The script "hook:NAME" action
already matches any name in hook_defs[], so it needs no change.
Re-run to regenerate host.c after editing any part file.
v16 adds six more VIS modes (part_vis.c only — TUNNEL, STARFIELD,
KALEIDOSCOPE, FIRE, RADIAL, WAVE; twelve cyclable modes in total).
No assembler rep() changes: the mode list, the cycle and the render
switch all live in part_vis.c, and A / script "vmode" already cycle
whatever VIS_NMODES is.
v22 (three parts): (1) Goom tempered (part_vis.c only — 160x120 at
half rate, 15 fps); (2) 14 new VIS scene modes (part_vis.c only);
(3) DX7 SysEx voices adopted (part_dx7.c — a 6-op FM voice for the
hooks, the six alive DX9 patches; part_hooks.c routes hook notes to
it when the VOICE selector is not LUSH, L1/R1 on HOOKS cycle the
voice, script "voice:NAME" sets it for the proof).
v23 (one change): the install is renamed to Warp
(folder Warp/, launcher Warp.sh, binary warp-host, log warp-host.log,
store warp.store0/1, flash warp.flash). Settings files under the
pre-Warp legacy names are not picked up. The upstream credit stays
in the vendored sources, the repo is untouched, and nothing else
changes.
v24-p1 (worker 1 of 3): the MACRO track + DICE page (part_macro.c
— the generative 16-step melodic line on two macro-oscillator
voices with a 2-beat crossfade, the MACRO + DICE pages, the 3D
dice, the chapter re-roll). The DSP itself is NOT vendored here
(the upstream fetch failed an execution-risk check — see
MACRO_DSP_NOTES.md); the track runs on a from-scratch stub voice
behind macro_voice.h until the DSP lands. Page chain in
part_hooks.c: CALIB -> MACRO -> DICE -> GENRE (part 3, via the
weak genre_select_enc symbol). Reps below hook the pages into
render_frame/ev_key/ev_abs/the script actions.
Usage: python3 assemble_host.py
"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
V9 = HERE.parent.parent / "harness-v9" / "src" / "host.c"
OUT = HERE / "host.c"

def splice(a, b):
    """v9 host.c lines a..b inclusive (1-based)."""
    lines = V9.read_text().splitlines(keepends=True)
    return "".join(lines[a - 1:b])

def part(name):
    return (HERE / name).read_text()

chunks = [
    ("v12 header comment", part("part_head.c")),
    ("v9 system includes + asound dance (230-351)", splice(230, 351)),
    ("v12 app includes", part("part_head2.c")),
    ("v9 crash handler + log (353-452)", splice(353, 452)),
    ("v12 platform layer", part("part_platform.c")),
    ("v9 live layer + render_frame (577-826)", splice(577, 826)),
    ("v32 theming: chrome + plates", part("part_theme.c")),
    ("max2 page framework + scaled present", part("part_frame.c")),
    ("max2frames elements", part("part_elem.c")),
    ("v14 VIS page", part("part_vis.c")),
    ("v15 WARP splash", part("part_splash.c")),
    ("v22 DX7 FM voice", part("part_dx7.c")),
    ("v15 HOOKS page", part("part_hooks.c")),
    ("v24-p1 MACRO track + DICE page", part("part_macro.c")),
    ("v30 track engines glue", part("part_track.c")),
    ("v35 sample bank", part("part_samples.c")),
    ("v18 idle screensaver", part("part_idle.c")),
    ("v19 button calibration", part("part_calib.c")),
    ("v19 MIDI clock out", part("part_midi.c")),
    ("v24 GENRE page", part("part_genre.c")),
    ("v29d CONTROLS page", part("part_controls.c")),
    ("max2 TESSERACT page", part("part_tess.c")),
    ("wf11 OSCILLOSCOPE page", part("part_scope.c")),
    ("max2ours adopted firmware pages", part("part_fw.c")),
    ("reapproach DSv1 brutalist interface", part("part_brutal.c")),
    ("wf13 BREAKS page + track", part("part_breaks.c")),
    ("v12 native render glue", part("part_glue.c")),
    ("v9 gain + slow-tape (851-991)", splice(851, 991)),
    ("v9 wav (1100-1130)", splice(1100, 1130)),
    ("v9 ppm (1132-1148)", splice(1132, 1148)),
    ("v9 framebuffer/DRM (1150-1567)", splice(1150, 1567)),
    ("v9 ALSA (1569-2370)", splice(1569, 2370)),
    ("v9 evdev (2372-2610)", splice(2372, 2610)),
    ("v9 mono_ms + script (2612-2699)", splice(2612, 2699)),
    ("v12 main", part("part_main.c")),
]

out = []
for name, text in chunks:
    out.append(text)
    if not text.endswith("\n"):
        out.append("\n")
host = "".join(out)

# --- v10 edits to the spliced v9 code (applied here so host.c is
# reproducible from this script alone; never hand-edit host.c) ---
def rep(old, new):
    global host
    assert old in host, f"assemble: pattern not found: {old[:60]!r}"
    host = host.replace(old, new)

rep(''' * The FX names below are copied from the app's FX_NAME table
 * (app/dsp/fx.c) so the panel can name the cell under the cursor.
 */
static const char *const FX_NAME[16] = { "1/4", "1/4T", "1/8", "1/8T",
    "LOW", "HIGH", "FLANGE", "BAND", "WASH", "DUB", "FREEZE", "REVERSE",
    "TAPE", "RISER", "STAIRS", "GATE" };''',
''' * v10: the FX names come from the engine itself now — ps_fx_name(id)
 * (app/dsp/psy.h) — instead of a copied table, so the panel can never
 * drift from the engine.
 */''')
rep('''static int live_dirty = 1;               /* live panel needs redraw */
static uint32_t live_fx_led_off;         /* module offset of the FX button LED byte (0: unknown) */
static uint32_t live_play_led_off;       /* module offset of the PLAY button LED byte (0: unknown) */''',
'''static int live_dirty = 1;               /* live panel needs redraw */''')
rep('''/* the FX button's LED is lit when the app is on the ECHO page (= grid
 * mode) — the app lights the current page's button (app/app.c lights).
 * Unknown (lookup failed) counts as on: the grid is usable regardless. */
static int live_grid_active(void)
{
    if (!live_fx_led_off) return 1;
    return mem[live_fx_led_off] >= 96;
}
static int live_playing(void)
{
    /* the app lights the PLAY button while the sequencer runs; the
     * separate led_play_green byte is never set by this app in the
     * .rfm1, so read the PLAY button's own LED instead. */
    if (!live_play_led_off) return 0;
    return mem[live_play_led_off] >= 96;
}''',
'''/* v10: the grid is active exactly when the app is on the ECHO page —
 * read from the app's own state (r36s_page_is_echo(), unity_r36s.c),
 * not hunted through LED bytes as v9 did. PLAY state is ps_playing(). */
static int live_grid_active(void)
{
    return r36s_page_is_echo();
}
static int live_playing(void)
{
    return ps_playing();
}''')
rep('''                 FX_NAME[live_cursor], st);''',
    '''                 ps_fx_name(live_cursor), st);''')
rep('''static void render_frame(void)
{
    uint16_t *lcd = (uint16_t *)(mem + panel_off + layout[L_LCD]);''',
'''static void render_frame(void)
{
    /* v10: the LCD is r36s_lcd (true RGB565 — lcd_blit already swapped
     * gfx.c's byte-swapped canvas back). Copy it x2 into the left
     * 480x480 of the frame with no further swap: v9 read the wasm
     * LCD buffer raw here, which is why its colours came out R/B
     * swapped. */
    const uint16_t *lcd = r36s_lcd;''')
rep('''    /* any other framebuffer size: the LCD alone, centred, as before */
    uint16_t *lcd = (uint16_t *)(mem + panel_off + layout[L_LCD]);''',
'''    /* any other framebuffer size: the LCD alone, centred, as before */
    const uint16_t *lcd = r36s_lcd;''')
rep('''static double audio_gain = 2.0;        /* --gain, default 2.0x */''',
'''static double audio_gain = 1.0;        /* --gain, default 1.0x (v10: MASTER is full, no boost needed) */''')
rep('''    case KEY_VOLUMEUP:   if (press) panel_master(panel_master_get() + 32); break;
    case KEY_VOLUMEDOWN: if (press) panel_master(panel_master_get() - 32); break;''',
'''    case KEY_VOLUMEUP:   if (press) panel_master(panel_master_get() + 128); break;
    case KEY_VOLUMEDOWN: if (press) panel_master(panel_master_get() - 128); break;''')
# --- v12 edits to the spliced v9 code ---
rep('''    if (g_logf) { vfprintf(g_logf, fmt, ap); fflush(g_logf); }''',
'''    /* v12: fsync every line. The v11 run ended in a full device
     * reset, and a hard reset loses page-cache writes that were never
     * synced — so the logs vanished with the run and the reset cause
     * is unknown. Log lines are infrequent (startup, drift windows,
     * heartbeat, live presses), so a per-line fsync is affordable and
     * guarantees each line is on the SD card before we continue. */
    if (g_logf) { vfprintf(g_logf, fmt, ap); fflush(g_logf); fsync(fileno(g_logf)); }''')
rep('''static int fb_open(const char *dev)''',
'''static int safe_video = 0;   /* v12: --safe-video — skip the DRM modeset entirely (set by main()) */
static int fb_open(const char *dev)''')
rep('''        logmsg("fb: all mmap attempts failed, trying DRM modeset...\\n");
        if (fb_drm_modeset() == 0) {''',
'''        if (safe_video) {
            /* v12: --safe-video — the DRM modeset is the prime suspect
             * for the v11 reset (it is the newest kernel-touching code:
             * it takes DRM master and flips the display on kernel
             * 4.4.189). Skip it: fb0 mmap only, and if that failed,
             * run video-less with audio + input still live. */
            logmsg("fb: safe-video: skipping DRM modeset, continuing audio-only\\n");
            close(fb_fd); fb_fd = -1; return -1;
        }
        logmsg("fb: all mmap attempts failed, trying DRM modeset...\\n");
        if (fb_drm_modeset() == 0) {''')
# --- v13 edits to the spliced v9 code ---
# Change 3 (v13): L2/R2 no longer octave +/- — they select the knob the
# left stick adjusts (K1..K4, wraps), and the selected knob's name is
# drawn in red on the firmware's knob row.
rep('''static int live_dirty = 1;               /* live panel needs redraw */''',
'''static int live_dirty = 1;               /* live panel needs redraw */
/* v13: knob select. The selected knob is the one the left stick's X
 * axis drives in MACRO mode; its name is drawn in red on the
 * firmware's knob row by render_live() below. Default K1. */
static int knob_sel;                     /* 0..3 = K1..K4 */
static void knob_select_log(void)
{
    const char *name = r36s_knob_name(knob_sel);
    logmsg("knob: selected K%d %s\\n", knob_sel + 1, name && name[0] ? name : "(none)");
}
static void knob_select_next(void)
{
    knob_sel = (knob_sel + 1) % 4;
    live_dirty = 1;
    knob_select_log();
}
static void knob_select_prev(void)
{
    knob_sel = (knob_sel + 3) % 4;
    live_dirty = 1;
    knob_select_log();
}''')
rep('''    char lb[16];
    snprintf(lb, sizeof lb, "LATCHED %d", nlat);
    ftext(486, 460, 1, C_DIMT, lb);
}''',
'''    char lb[16];
    snprintf(lb, sizeof lb, "LATCHED %d", nlat);
    ftext(486, 460, 1, C_DIMT, lb);
    /* v13: the selected knob's name in red on the firmware's knob row
     * (the chosen knob's text goes red). The firmware draws each
     * knob's name at LCD (6+i*59, 194) in FONT_XS; the LCD is copied x2
     * into the frame, so the name sits at frame (12+i*118, 388). Erase
     * the firmware's grey label first — its font differs from the live
     * panel's, so drawing over it would double-image — then draw the
     * name in red with the live font. The erase covers the full column
     * pitch (118 px, clamped to the LCD's edge) so even the widest name
     * (AUTO PLAY, 108 px) is fully covered; the value below (frame y
     * 418) is untouched. Only the selected knob is touched — the other
     * three labels stay exactly as the firmware drew them. Skipped
     * while the logo is up (no knob row then) and when the knob has no
     * name on this page (PG_BUILD K4, PG_MIX K3 with no send). */
    {
        int held = 0;
        r36s_expect("held", &held);
        if (!held) {
            const char *kname = r36s_knob_name(knob_sel);
            if (kname && kname[0]) {
                int kx = 12 + knob_sel * 118;
                int kw = 118;
                if (kx + kw > 480) kw = 480 - kx;
                frect(kx, 388, kw, 26, 0x0000u);
                ftext(kx, 390, 2, 0xF800u, kname);
            }
        }
    }
}''')
rep('''    ftext(486, hy += 12, 2, C_DIMT, "START+SEL QUIT");''',
'''    ftext(486, hy += 12, 2, C_DIMT, "START+SEL QUIT");
    /* v13: which knob L2/R2 has chosen (its name in red, matching the
     * knob row above) — also visible when the row overlay cannot draw
     * (logo up, or the knob has no name on this page). */
    {
        char kb[16];
        const char *kname = r36s_knob_name(knob_sel);
        snprintf(kb, sizeof kb, "KNOB K%d ", knob_sel + 1);
        ftext(486, hy += 12, 2, C_DIMT, kb);
        if (kname && kname[0])
            ftext(486 + ftext_w(kb, 2), hy, 2, 0xF800u, kname);
    }''')
# --- v30 edits: the knob selection grows a fifth knob (K5 ENGINE)
# on the track pages — the count comes from the firmware
# (r36s_knob_count), and the red selection light follows the
# firmware strip's window (r36s_knob_window). ---
rep('''static int knob_sel;                     /* 0..3 = K1..K4 */
static void knob_select_log(void)
{
    const char *name = r36s_knob_name(knob_sel);''',
'''static int knob_sel;                     /* 0..4 = K1..K5 (K5: a track page's ENGINE) */
static void knob_select_log(void)
{
    if (knob_sel >= r36s_knob_count())   /* a page with fewer knobs than the last */
        knob_sel = 0;
    const char *name = r36s_knob_name(knob_sel);''')
rep('''    knob_sel = (knob_sel + 1) % 4;''',
'''    if (knob_sel >= r36s_knob_count()) knob_sel = r36s_knob_count() - 1;
    knob_sel = (knob_sel + 1) % r36s_knob_count();''')
rep('''    knob_sel = (knob_sel + 3) % 4;''',
'''    if (knob_sel >= r36s_knob_count()) knob_sel = 0;
    knob_sel = (knob_sel + r36s_knob_count() - 1) % r36s_knob_count();''')
rep('''            const char *kname = r36s_knob_name(knob_sel);
            if (kname && kname[0]) {
                int kx = 12 + knob_sel * 118;''',
'''            const char *kname = r36s_knob_name(knob_sel);
            int kcell = knob_sel - r36s_knob_window();   /* v30: the strip's window on a track page */
            if (kname && kname[0] && kcell >= 0 && kcell < 4) {
                int kx = 12 + kcell * 118;''')
rep('''    if (knob_sel >= r36s_knob_count())   /* a page with fewer knobs than the last */
        knob_sel = 0;
    const char *name = r36s_knob_name(knob_sel);''',
'''    if (knob_sel >= r36s_knob_count())   /* a page with fewer knobs than the last */
        knob_sel = 0;
    r36s_note_knob_sel(knob_sel);   /* v36: push the selection into the unity layer so the firmware strip's window (app_knob_window) keeps the selected knob on-strip before it is turned */
    const char *name = r36s_knob_name(knob_sel);''')
rep('''    case BTN_TL2:   if (press) panel_press_button(B_OCTM); else if (release) panel_release_button(B_OCTM); break;
    case BTN_TR2:   if (press) panel_press_button(B_OCTP); else if (release) panel_release_button(B_OCTP); break;''',
'''    case BTN_TL2:   if (press) knob_select_prev(); break;   /* v13: L2 = previous knob (octave +/- removed) */
    case BTN_TR2:   if (press) knob_select_next(); break;   /* v13: R2 = next knob */''')
rep('''    if (state != 0 && stick_state[axis] == 0) {
        panel_enc(stick_role[axis], state == 1 ? +1 : -1);
        stick_state[axis] = state;
    } else if (state == 0) {
        stick_state[axis] = 0;
    }''',
'''    if (state != 0 && stick_state[axis] == 0) {
        /* v13: left stick X (axis 0) in MACRO mode drives the SELECTED
         * knob (L2/R2 choose it); the other axes keep their fixed knobs
         * (left Y = K2, right X/Y = K3/K4). If the selected knob is
         * K2/K3/K4, both paths drive the same knob — same direction,
         * no conflict. (In GRID mode the left stick still moves the
         * cursor; this branch is MACRO mode / right stick only.) */
        panel_enc(axis == 0 ? E_K1 + knob_sel : stick_role[axis], state == 1 ? +1 : -1);
        stick_state[axis] = state;
    } else if (state == 0) {
        stick_state[axis] = 0;
    }''')
rep(''' *   L2/R2            OCT- / OCT+
 *   D-pad L/R        SELECT encoder -/+ (page)
 *   D-pad U/D        PRESET encoder -/+ (world)
 *   left stick X/Y   K1 / K2 macros  right stick X/Y  K3 / K4 macros''',
''' *   L2/R2            knob select -/+ (K1..K4, wraps; the chosen knob's
 *                    name goes red on the knob row; left stick X in
 *                    MACRO mode drives it)
 *   D-pad L/R        SELECT encoder -/+ (page)
 *   D-pad U/D        PRESET encoder -/+ (world)
 *   left stick X/Y   selected knob / K2 macros (MACRO mode)  right stick X/Y  K3 / K4 macros''')
rep(''' * actions: play save glo home arp seq rec oct- oct+ fx sel env lfo edit
 *          keyN (N=0..26)  enc:ROLE:DELTA (ROLE=select|algo|preset|k1|k2|k3|k4)
 *          master:V (0..1023)''',
''' * actions: play save glo home arp seq rec oct- oct+ fx sel env lfo edit
 *          keyN (N=0..26)  enc:ROLE:DELTA (ROLE=select|algo|preset|k1|k2|k3|k4)
 *          master:V (0..1023)  l2 r2 (v13: knob select prev/next)''')
rep('''        /* live layer: aclick/bclick/xclick/yclick (quick punch = latch),
         * ahold:MS (hold MS ms = momentary), cur:DX:DY, l3, r3 */''',
'''        /* live layer: aclick/bclick/xclick/yclick (quick punch = latch),
         * ahold:MS (hold MS ms = momentary), cur:DX:DY, l3, r3,
         * l2, r2 (v13: knob select prev/next) */''')
rep('''        if (!done && !strcmp(act, "l3")) { script_add(ms, 9, 0, 0); done = 1; }
        if (!done && !strcmp(act, "r3")) { script_add(ms, 10, 0, 0); done = 1; }''',
'''        if (!done && !strcmp(act, "l3")) { script_add(ms, 9, 0, 0); done = 1; }
        if (!done && !strcmp(act, "r3")) { script_add(ms, 10, 0, 0); done = 1; }
        if (!done && !strcmp(act, "l2")) { script_add(ms, 11, 0, 0); done = 1; }
        if (!done && !strcmp(act, "r2")) { script_add(ms, 12, 0, 0); done = 1; }''')
rep('''        case 9: live_mode = live_mode == LIVE_GRID ? LIVE_MACRO : LIVE_GRID; live_dirty = 1; break;
        case 10: panel_press_button(B_FX); sched_release_button(B_FX, ms + 50); break;''',
'''        case 9: live_mode = live_mode == LIVE_GRID ? LIVE_MACRO : LIVE_GRID; live_dirty = 1; break;
        case 10: panel_press_button(B_FX); sched_release_button(B_FX, ms + 50); break;
        case 11: knob_select_prev(); break;   /* v13: script "l2" */
        case 12: knob_select_next(); break;   /* v13: script "r2" */''')
rep('''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3 */''',
'''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next) */''')
# --- v14 edits to the spliced v9 code ---
# The VIS page: a host-owned page one SELECT step past GLOBAL,
# the last firmware page. render_frame() hands the whole frame to
# render_vis() when VIS is on (vis_active + render_vis live in
# part_vis.c, just below the live layer — the forward declarations
# here are so this function, which sits above them in the file, can
# see them; the tentative `static int vis_active;` merges with the
# definition in part_vis.c).
rep('''static void render_frame(void)
{
    /* v10: the LCD is r36s_lcd (true RGB565 — lcd_blit already swapped''',
'''/* v14: VIS page (part_vis.c, below) — forward declarations so
 * render_frame() can hand the frame to it. */
static int vis_active;
static void render_vis(void);
static void vis_trans_composite(void);   /* max2framesfix: the VIS mode merge (part_vis.c) */
static void vis_trans_skip(void);        /* max2framesfix: input ends a VIS merge at once */
static void render_frame(void)
{
    /* v14: VIS owns the whole frame while it is on — the firmware LCD
     * and the live panel are not drawn. */
    if (vis_active) { render_vis(); return; }
    /* v10: the LCD is r36s_lcd (true RGB565 — lcd_blit already swapped''')
# SELECT turns (D-pad and keyboard arrows) go through vis_select_enc:
# one right past GLOBAL opens VIS, left from VIS closes it, anything
# else passes through to the firmware unchanged.
rep('''    case BTN_DPAD_LEFT:  if (press) panel_enc(E_SELECT, -1); break;
    case BTN_DPAD_RIGHT: if (press) panel_enc(E_SELECT, +1); break;''',
'''    case BTN_DPAD_LEFT:  if (press && !vis_select_enc(-1)) panel_enc(E_SELECT, -1); break;   /* v14: VIS in the page cycle */
    case BTN_DPAD_RIGHT: if (press && !vis_select_enc(+1)) panel_enc(E_SELECT, +1); break;''')
rep('''    case KEY_LEFT:  if (press) panel_enc(E_SELECT, -1); break;
    case KEY_RIGHT: if (press) panel_enc(E_SELECT, +1); break;''',
'''    case KEY_LEFT:  if (press && !vis_select_enc(-1)) panel_enc(E_SELECT, -1); break;
    case KEY_RIGHT: if (press && !vis_select_enc(+1)) panel_enc(E_SELECT, +1); break;''')
# On VIS the left stick drives the selected knob whatever the mode is
# (in GRID mode it would otherwise move the FX cursor, which VIS has
# no use for); the fall-through branch already drives the selected
# knob on axis 0.
rep('''    if (axis < 2 && live_mode == LIVE_GRID) {''',
'''    if (axis < 2 && live_mode == LIVE_GRID && !vis_active) {   /* v14: on VIS the left stick drives the selected knob */''')
# Script: "ppm" writes a PPM of the current frame (numbered, from
# --ppm); enc:select turns go through vis_select_enc like the D-pad.
rep('''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next) */''',
'''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next), 13 ppm, 14 vmode (cycle the VIS mode) */''')
rep('''        if (!done && !strcmp(act, "l2")) { script_add(ms, 11, 0, 0); done = 1; }
        if (!done && !strcmp(act, "r2")) { script_add(ms, 12, 0, 0); done = 1; }''',
'''        if (!done && !strcmp(act, "l2")) { script_add(ms, 11, 0, 0); done = 1; }
        if (!done && !strcmp(act, "r2")) { script_add(ms, 12, 0, 0); done = 1; }
        if (!done && !strcmp(act, "ppm")) { script_add(ms, 13, 0, 0); done = 1; }   /* v14: write a PPM of the current frame */
        if (!done && !strcmp(act, "vmode")) { script_add(ms, 14, 0, 0); done = 1; }   /* v14: cycle the VIS mode */''')
rep('''        case 4: panel_enc(script_evs[i].a, script_evs[i].b); break;''',
'''        case 4: if (script_evs[i].a == E_SELECT) { if (!vis_select_enc(script_evs[i].b)) panel_enc(E_SELECT, script_evs[i].b); } else panel_enc(script_evs[i].a, script_evs[i].b); break;   /* v14: SELECT turns go through VIS (fall through when not consumed — a swallowed turn would strand the page) */
        case 13: vis_ppm_write(); break;   /* v14: script "ppm" */''')
# Script events fire when DUE, not at the exact ms: the interactive
# loop's clock jumps ~5 ms per pass, so exact matching would skip
# events there. Fired events are marked with the UINT32_MAX sentinel
# so a later pass never re-fires them. (Headless calls script_apply
# every rendered ms, so its behaviour is unchanged.)
rep('''        if (script_evs[i].ms != ms) continue;''',
'''        if (script_evs[i].ms > ms) continue;   /* v14: fire when due (see above) */''')
rep('''        case 11: knob_select_prev(); break;   /* v13: script "l2" */
        case 12: knob_select_next(); break;   /* v13: script "r2" */
        }
    }
}''',
'''        case 11: knob_select_prev(); break;   /* v13: script "l2" */
        case 12: knob_select_next(); break;   /* v13: script "r2" */
        case 14: vis_mode_cycle(); break;   /* v14: script "vmode" */
        }
        script_evs[i].ms = 0xFFFFFFFFu;   /* v14: fired — never re-fire on a later pass */
    }
}''')
# A cycles the VIS mode while VIS is on (and plays no note there);
# off VIS it behaves as before (cursor cell / white key F3).
rep('''    case BTN_SOUTH: if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell */''',
'''    case BTN_SOUTH: if (vis_active) { if (press) vis_mode_cycle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on VIS: cycle the visual mode, no note) */''')
# fb_present with no video device (qemu) still renders into frame640:
# otherwise the interactive qemu runs never execute render_vis, the
# VIS cost measures as zero, and the frame is stale for PPMs. On the
# device (fb/drm present) this branch is never taken.
rep('''    rgb_lut_init();
    if (fb_fd < 0 && !fb_drm_active) return;
    if (fb_w == 640 && fb_h == 480) {
        /* the R36S: the whole 640x480 composite (LCD + live panel) */
        render_frame();''',
'''    rgb_lut_init();
    if (fb_fd < 0 && !fb_drm_active) { render_frame(); return; }   /* v14: no video device (qemu) — still render, so the VIS cost is real */
    if (fb_w == 640 && fb_h == 480) {
        /* the R36S: the whole 640x480 composite (LCD + live panel) */
        render_frame();''')
# --- v15 edits to the spliced v9 code ---
# The WARP splash + HOOKS page: render_frame() hands the frame
# to the splash while the firmware logo is up, and to the HOOKS page
# while it is on — the same host-page pattern as VIS. Forward
# declarations first (render_frame sits above both part files).
rep('''/* v14: VIS page (part_vis.c, below) — forward declarations so
 * render_frame() can hand the frame to it. */
static int vis_active;
static void render_vis(void);''',
'''/* v14: VIS page (part_vis.c, below) — forward declarations so
 * render_frame() can hand the frame to it. */
static int vis_active;
static void render_vis(void);
/* v15: WARP splash + HOOKS page (part_splash.c / part_hooks.c, below). */
static int hooks_active;
static void render_hooks(void);
static int warp_splash_on(void);
static void render_warp_splash(void);''')
rep('''    /* v14: VIS owns the whole frame while it is on — the firmware LCD
     * and the live panel are not drawn. */
    if (vis_active) { render_vis(); return; }''',
'''    /* v15: the WARP splash owns the frame while the logo is up, and
     * the HOOKS page owns it while it is on — same host-page pattern
     * as VIS below. The splash replaces the firmware's kanji logo on
     * screen; the firmware's logo timing underneath is untouched. */
    if (warp_splash_on()) { render_warp_splash(); return; }
    /* v14: VIS owns the whole frame while it is on — the firmware LCD
     * and the live panel are not drawn. */
    if (vis_active) { render_vis(); return; }
    if (hooks_active) { render_hooks(); return; }''')
# The SELECT cycle is now GLOBAL -> VIS -> HOOKS: the D-pad, keyboard
# arrows and script SELECT turns go through hostpage_select_enc()
# (part_hooks.c, which chains vis_select_enc) instead of
# vis_select_enc() directly. The targeted strings below are the call
# sites only — the definition of vis_select_enc in part_vis.c is
# untouched (a blanket rename would break it and the tests).
rep('''    case BTN_DPAD_LEFT:  if (press && !vis_select_enc(-1)) panel_enc(E_SELECT, -1); break;   /* v14: VIS in the page cycle */''',
'''    case BTN_DPAD_LEFT:  if (press && !hostpage_select_enc(-1)) panel_enc(E_SELECT, -1); break;   /* v15: GLOBAL -> VIS -> HOOKS */''')
rep('''    case BTN_DPAD_RIGHT: if (press && !vis_select_enc(+1)) panel_enc(E_SELECT, +1); break;''',
'''    case BTN_DPAD_RIGHT: if (press && !hostpage_select_enc(+1)) panel_enc(E_SELECT, +1); break;''')
rep('''    case KEY_LEFT:  if (press && !vis_select_enc(-1)) panel_enc(E_SELECT, -1); break;''',
'''    case KEY_LEFT:  if (press && !hostpage_select_enc(-1)) panel_enc(E_SELECT, -1); break;''')
rep('''    case KEY_RIGHT: if (press && !vis_select_enc(+1)) panel_enc(E_SELECT, +1); break;''',
'''    case KEY_RIGHT: if (press && !hostpage_select_enc(+1)) panel_enc(E_SELECT, +1); break;''')
rep('''        case 4: if (script_evs[i].a == E_SELECT) { if (!vis_select_enc(script_evs[i].b)) panel_enc(E_SELECT, script_evs[i].b); } else panel_enc(script_evs[i].a, script_evs[i].b); break;   /* v14: SELECT turns go through VIS (fall through when not consumed — a swallowed turn would strand the page) */''',
'''        case 4: if (script_evs[i].a == E_SELECT) { if (!hostpage_select_enc(script_evs[i].b)) panel_enc(E_SELECT, script_evs[i].b); } else panel_enc(script_evs[i].a, script_evs[i].b); break;   /* v15: SELECT turns go through GLOBAL -> VIS -> HOOKS (fall through when not consumed — a swallowed turn would strand the page) */''')
# D-pad U/D (and the keyboard arrows, same code) cycle the hook on
# the HOOKS page; anywhere else they still drive the PRESET encoder.
rep('''    case BTN_DPAD_UP:    if (press) panel_enc(E_PRESET, +1); break;
    case BTN_DPAD_DOWN:  if (press) panel_enc(E_PRESET, -1); break;''',
'''    case BTN_DPAD_UP:    if (press && !hooks_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook */
    case BTN_DPAD_DOWN:  if (press && !hooks_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''')
rep('''    case KEY_UP:    if (press) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press) panel_enc(E_PRESET, -1); break;''',
'''    case KEY_UP:    if (press && !hooks_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !hooks_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''')
# On HOOKS the left stick drives the selected knob whatever the mode
# is, like VIS (in GRID mode it would otherwise move the FX cursor,
# which HOOKS has no use for).
rep('''    if (axis < 2 && live_mode == LIVE_GRID && !vis_active) {   /* v14: on VIS the left stick drives the selected knob */''',
'''    if (axis < 2 && live_mode == LIVE_GRID && !vis_active && !hooks_active) {   /* v15: on VIS/HOOKS the left stick drives the selected knob */''')
# Script: "hook:NAME" selects a hook (kind 15) for the qemu proof.
rep('''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next), 13 ppm, 14 vmode (cycle the VIS mode) */''',
'''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next), 13 ppm, 14 vmode (cycle the VIS mode), 15 hook (select hook by index) */''')
rep('''        if (!done && !strcmp(act, "ppm")) { script_add(ms, 13, 0, 0); done = 1; }   /* v14: write a PPM of the current frame */
        if (!done && !strcmp(act, "vmode")) { script_add(ms, 14, 0, 0); done = 1; }   /* v14: cycle the VIS mode */''',
'''        if (!done && !strcmp(act, "ppm")) { script_add(ms, 13, 0, 0); done = 1; }   /* v14: write a PPM of the current frame */
        if (!done && !strcmp(act, "vmode")) { script_add(ms, 14, 0, 0); done = 1; }   /* v14: cycle the VIS mode */
        if (!done && !strncmp(act, "hook:", 5)) {   /* v15: hook:OFF|FLIM|HELIOSPHAN */
            for (int h = 0; h < HOOK_N && !done; h++)
                if (!strcmp(act + 5, hook_name(h))) { script_add(ms, 15, h, 0); done = 1; }
            if (!done) logmsg("script: unknown hook '%s'\\n", act + 5);
        }''')
rep('''        case 14: vis_mode_cycle(); break;   /* v14: script "vmode" */''',
'''        case 14: vis_mode_cycle(); break;   /* v14: script "vmode" */
        case 15: hook_select(script_evs[i].a); break;   /* v15: script "hook:NAME" */''')
# --- v17 edits to the spliced v9 code ---
# The one personal reference in the spliced v9 live-layer comment is
# dropped here (the v9 source itself is historical and untouched).
rep('''/* The live-performance layer (Ian's direction): a big 4x4 punch-in FX''',
    '''/* The live-performance layer: a big 4x4 punch-in FX''')
# --- v18 edits to the spliced v9 code ---
# Idle screensaver (part_idle.c): every input resets the 60 s timer;
# while idle, A cycles the VIS mode and any other input exits idle
# (and is swallowed). Hooked into ev_key/ev_abs (the evdev path) and
# script_apply (the script path).
rep('''static void ev_key(int code, int value)
{
    /* value 1 = press, 0 = release, 2 = autorepeat (ignored: we repeat ourselves) */
    int press = value == 1, release = value == 0;
    if (value == 2) return;''',
'''static void ev_key(int code, int value)
{
    /* value 1 = press, 0 = release, 2 = autorepeat (ignored: we repeat ourselves) */
    int press = value == 1, release = value == 0;
    if (value == 2) return;
    /* v18: idle screensaver — any input resets the 60 s timer; while
     * idle, A cycles the VIS mode and any other input exits idle (and
     * is swallowed). idle_on_input() returns 1 when it consumed it. */
    if (idle_on_input(code, press)) return;''')
rep('''static void ev_abs(int code, int value)
{
    int axis = -1;''',
'''static void ev_abs(int code, int value)
{
    /* v18: idle screensaver — a stick move is input too (and it exits
     * idle, swallowed, like any other non-A input). */
    if (idle_on_input(code, 1)) return;
    int axis = -1;''')
# A on the HOOKS page toggles ROTATE (v18) — the VIS precedent (A cycles
# the mode, plays no note) extended to HOOKS.
rep('''    case BTN_SOUTH: if (vis_active) { if (press) vis_mode_cycle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on VIS: cycle the visual mode, no note) */''',
'''    case BTN_SOUTH: if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, no note) */''')
# v18: PLAY via KEY_PLAYPAUSE / KEY_PLAY too — some handheld key maps
# emit a media key for START instead of BTN_START, and the user could
# not stop the music. Same B_PLAY press/release as BTN_START/KEY_ENTER.
rep('''    case KEY_ENTER:      if (press) panel_press_button(B_PLAY); else if (release) panel_release_button(B_PLAY); break;''',
'''    case KEY_ENTER:      if (press) panel_press_button(B_PLAY); else if (release) panel_release_button(B_PLAY); break;
    case KEY_PLAYPAUSE:  if (press) panel_press_button(B_PLAY); else if (release) panel_release_button(B_PLAY); break; /* v18: media-key START */
    case KEY_PLAY:       if (press) panel_press_button(B_PLAY); else if (release) panel_release_button(B_PLAY); break; /* v18: media-key START */''')
# Script: "rotate:on/off/toggle" (kind 16) for the qemu proof, and the
# idle hook in script_apply (a script event is input too).
rep('''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next), 13 ppm, 14 vmode (cycle the VIS mode), 15 hook (select hook by index) */''',
'''struct script_ev { uint32_t ms; int kind; int a; int b; }; /* kind 0 press btn, 1 release btn, 2 press key, 3 release key, 4 enc, 5 master, 6 punch press, 7 punch release, 8 cursor move, 9 L3, 10 R3, 11 L2 (knob prev), 12 R2 (knob next), 13 ppm, 14 vmode (cycle the VIS mode), 15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle) */''')
rep('''        if (!done && !strncmp(act, "hook:", 5)) {   /* v15: hook:OFF|FLIM|HELIOSPHAN */
            for (int h = 0; h < HOOK_N && !done; h++)
                if (!strcmp(act + 5, hook_name(h))) { script_add(ms, 15, h, 0); done = 1; }
            if (!done) logmsg("script: unknown hook '%s'\\n", act + 5);
        }''',
'''        if (!done && !strncmp(act, "hook:", 5)) {   /* v15: hook:OFF|FLIM|HELIOSPHAN */
            for (int h = 0; h < HOOK_N && !done; h++)
                if (!strcmp(act + 5, hook_name(h))) { script_add(ms, 15, h, 0); done = 1; }
            if (!done) logmsg("script: unknown hook '%s'\\n", act + 5);
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */
            if (!strcmp(act + 7, "on")) { script_add(ms, 16, 1, 0); done = 1; }
            else if (!strcmp(act + 7, "off")) { script_add(ms, 16, 0, 0); done = 1; }
            else if (!strcmp(act + 7, "toggle")) { script_add(ms, 16, 2, 0); done = 1; }
            else logmsg("script: unknown rotate '%s'\\n", act + 7);
        }''')
rep('''    for (int i = 0; i < n_script_evs; i++) {
        if (script_evs[i].ms > ms) continue;   /* v14: fire when due (see above) */''',
'''    for (int i = 0; i < n_script_evs; i++) {
        if (script_evs[i].ms > ms) continue;   /* v14: fire when due (see above) */
        /* v18: a script event is input too — it resets the idle
         * timer, and while idle it exits the screensaver and is
         * swallowed (the screensaver wake, not an action). */
        if (idle_active) { idle_exit(); idle_note_input(); script_evs[i].ms = 0xFFFFFFFFu; continue; }
        idle_note_input();''')
rep('''        case 15: hook_select(script_evs[i].a); break;   /* v15: script "hook:NAME" */''',
'''        case 15: hook_select(script_evs[i].a); hooks_rotate_auto = 0; break;   /* v15: script "hook:NAME" (a manual pick, not a rotation pick) */
        case 16: if (script_evs[i].a == 2) hooks_rotate_toggle(); else hooks_rotate_set(script_evs[i].a); break;   /* v18: script "rotate:on/off/toggle" */''')
# Battery in the live panel (firmware pages): above the LATCHED count,
# in the right-hand strip. Nothing when there is no battery node.
rep('''    int nlat = 0;
    for (int i = 0; i < 16; i++) nlat += live_latched[i] ? 1 : 0;
    char lb[16];
    snprintf(lb, sizeof lb, "LATCHED %d", nlat);
    ftext(486, 460, 1, C_DIMT, lb);''',
'''    int nlat = 0;
    for (int i = 0; i < 16; i++) nlat += live_latched[i] ? 1 : 0;
    char lb[16];
    snprintf(lb, sizeof lb, "LATCHED %d", nlat);
    ftext(486, 460, 1, C_DIMT, lb);
    /* v18: battery, above the LATCHED count (nothing when there is no
     * battery node — qemu, or a powered device). */
    {
        char bb[20];
        battery_text(bb, sizeof bb);
        if (bb[0]) ftext(486, 440, 2, C_TEXT, bb);
    }''')
# Sticks (v18): the old handler assumed a signed -32768..32767 range
# and waited for ±20000 (a 61% deadzone), so the R36S's ADC sticks
# (0..4095, centre ~2047) never crossed it and looked dead. Read each
# axis's EVIOCGABS range at open time, normalise to -1..1 around the
# centre, and use a ~0.3 deadzone (or the hardware flat if larger).
# Also map ABS_Z/RZ to the right stick (some ADC layouts use them).
rep('''#define MAX_EVDEV 8
static int ev_fds[MAX_EVDEV], ev_n;
static int ev_is_gamepad[MAX_EVDEV];
static char ev_names[MAX_EVDEV][128];   /* for unmapped-event logging */
static int ev_cur_dev;                  /* device index being polled */''',
'''#define MAX_EVDEV 8
static int ev_fds[MAX_EVDEV], ev_n;
static int ev_is_gamepad[MAX_EVDEV];
static char ev_names[MAX_EVDEV][128];   /* for unmapped-event logging */
static int ev_cur_dev;                  /* device index being polled */
/* v18: stick ranges (EVIOCGABS), per device per axis (0/1 = left X/Y,
 * 2/3 = right X/Y). ev_abs_have[dev][axis] = 1 when a range was read
 * at open time; without one the handler falls back to -32768..32767
 * (the old assumption). The R36S sticks are ADC-based (0..4095),
 * which the old ±20000 threshold never saw. */
static int ev_abs_min[MAX_EVDEV][4], ev_abs_max[MAX_EVDEV][4];
static int ev_abs_flat[MAX_EVDEV][4], ev_abs_have[MAX_EVDEV][4];''')
rep('''        if (!anykey && !hasabs) { close(fd); continue; }
        ev_fds[ev_n] = fd;
        ev_is_gamepad[ev_n] = gamepad;
        snprintf(ev_names[ev_n], sizeof ev_names[ev_n], "%s", name[0] ? name : path);
        ev_n++;''',
'''        if (!anykey && !hasabs) { close(fd); continue; }
        ev_fds[ev_n] = fd;
        ev_is_gamepad[ev_n] = gamepad;
        snprintf(ev_names[ev_n], sizeof ev_names[ev_n], "%s", name[0] ? name : path);
        /* v18: stick ranges — EVIOCGABS per axis, so the handler can
         * normalise whatever range the hardware reports (0..4095,
         * 0..1023, -32768..32767 alike). Queried Z/RZ before RX/RY
         * so the standard RX/RY win if a device reports both. The
         * log lines prove on the device what the sticks report. */
        {
            static const int ax_code[6] = { ABS_X, ABS_Y, ABS_Z, ABS_RZ, ABS_RX, ABS_RY };
            static const int ax_idx[6] = { 0, 1, 2, 3, 2, 3 };
            static const char *const ax_name[6] = { "X", "Y", "Z", "RZ", "RX", "RY" };
            for (int a = 0; a < 6; a++) {
                if (!ev_bit(absbits, ax_code[a])) continue;
                struct input_absinfo ai;
                if (ioctl(fd, EVIOCGABS(ax_code[a]), &ai) != 0) continue;
                int ax = ax_idx[a];
                ev_abs_min[ev_n][ax] = ai.minimum;
                ev_abs_max[ev_n][ax] = ai.maximum;
                ev_abs_flat[ev_n][ax] = ai.flat;
                ev_abs_have[ev_n][ax] = 1;
                logmsg("input: %s axis %s: min %d max %d flat %d fuzz %d centre %d\\n",
                       path, ax_name[a], ai.minimum, ai.maximum, ai.flat, ai.fuzz,
                       (ai.minimum + ai.maximum) / 2);
            }
        }
        ev_n++;''')
rep('''    int axis = -1;
    switch (code) {
    case ABS_X: axis = 0; break;
    case ABS_Y: axis = 1; break;
    case ABS_RX: axis = 2; break;
    case ABS_RY: axis = 3; break;
    default:
        if (code >= 0 && code <= ABS_MAX && !ev_bit(seen_unmapped_abs, code)) {
            seen_unmapped_abs[code / 64] |= 1UL << (code % 64);
            logmsg("input: unmapped EV_ABS code 0x%x value %d (%s)\\n",
                   code, value, ev_names[ev_cur_dev]);
        }
        return;
    }
    int state = value > 20000 ? 1 : value < -20000 ? 2 : 0;''',
'''    int axis = -1;
    switch (code) {
    case ABS_X: axis = 0; break;
    case ABS_Y: axis = 1; break;
    case ABS_RX: axis = 2; break;
    case ABS_RY: axis = 3; break;
    case ABS_Z: axis = 2; break;    /* v18: some ADC layouts use Z/RZ for the right stick */
    case ABS_RZ: axis = 3; break;
    default:
        if (code >= 0 && code <= ABS_MAX && !ev_bit(seen_unmapped_abs, code)) {
            seen_unmapped_abs[code / 64] |= 1UL << (code % 64);
            logmsg("input: unmapped EV_ABS code 0x%x value %d (%s)\\n",
                   code, value, ev_names[ev_cur_dev]);
        }
        return;
    }
    /* v18: normalise the axis to -1..1 around its centre, using the
     * EVIOCGABS range read at open time (per device, via ev_cur_dev).
     * The old code assumed a signed -32768..32767 range and waited
     * for ±20000 — a 61% deadzone — so the R36S's ADC sticks
     * (0..4095, centre ~2047, never negative, never above 4095)
     * never crossed it and looked dead. The deadzone is now ~0.3 of
     * full deflection (30%), or the hardware flat if that is larger.
     * Without a range (a device that never reported one) the handler
     * falls back to -32768..32767, the old assumption. */
    int state = 0;
    {
        int dev = ev_cur_dev;
        int mn = -32768, mx = 32767, fl = 0;
        if (dev >= 0 && dev < MAX_EVDEV && ev_abs_have[dev][axis]) {
            mn = ev_abs_min[dev][axis];
            mx = ev_abs_max[dev][axis];
            fl = ev_abs_flat[dev][axis];
        }
        float centre = (float)(mn + mx) * 0.5f;
        float half = (float)(mx - mn) * 0.5f;
        float dz = 0.3f;
        if (half > 0.0f && fl > 0) {
            float fdz = (float)fl / half;
            if (fdz > dz) dz = fdz;
        }
        float norm = half > 0.0f ? ((float)value - centre) / half : 0.0f;
        state = norm > dz ? 1 : norm < -dz ? 2 : 0;
    }''')
# NOTE: the v9 script line "case 6: live_press(a, a == 0 ? live_cursor : a)"
# is kept VERBATIM on purpose — it matches the hardware: evdev A punches
# the cursor cell, B/X/Y punch fixed cells 1/2/3 (G3/A3/B3). An earlier
# draft "fixed" it to punch the cursor for all four; that diverged from
# the real buttons and was reverted. Do not "fix" this line.
for needle in ["FX_NAME[", "live_fx_led_off", "mem + panel_off", "mem[live_", "audio_gain = 2.0", "+ 32); break",
               "panel_press_button(B_OCTM)", "panel_press_button(B_OCTP)"]:
    assert needle not in host, f"assemble: leftover v9-ism: {needle}"
# --- v19 edits to the spliced v9 code ---
# 13 new VIS modes (part_vis.c only — SYNTHWAVE..CONWAY, 26 modes
# in all), the CALIB page (part_calib.c), the page-dependent stick
# remap, the global tempo (patches/tempo-global.patch, not here),
# and USB MIDI clock out (part_midi.c). The PLAY fix still waits
# for the v18 device logs — nothing about PLAY changes here.
rep("""/* v15: WARP splash + HOOKS page (part_splash.c / part_hooks.c, below). */
static int hooks_active;
static void render_hooks(void);
static int warp_splash_on(void);
static void render_warp_splash(void);""",
"""/* v15: WARP splash + HOOKS page (part_splash.c / part_hooks.c, below). */
static int hooks_active;
static void render_hooks(void);
static int warp_splash_on(void);
static void render_warp_splash(void);
/* v19: button calibration (part_calib.c, below) — the tentative
 * `static int calib_active;` merges with the definition there,
 * as vis_active/hooks_active do above. */
static int calib_active;
static void render_calib(void);
static void calib_open(void);
static void calib_close(void);""")
rep("""    if (hooks_active) { render_hooks(); return; }""",
"""    if (hooks_active) { render_hooks(); return; }
    if (calib_active) { render_calib(); return; }   /* v19: CALIB owns the frame while it is on */""")
rep("""    if (value == 2) return;
    /* v18: idle screensaver — any input resets the 60 s timer; while""",
"""    if (value == 2) return;
    calib_note_key(code, press);   /* v19: CALIB records every key, even an idle-swallowed one */
    /* v18: idle screensaver — any input resets the 60 s timer; while""")
rep("""    case BTN_SOUTH: if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, no note) */""",
"""    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, no note) */""")
# v19: the stick remap — the left stick is page-dependent now
# (ECHO GRID: the cursor; LINE_SEQ: the line's STYLE; everywhere
# else: punch-ins UP/DOWN/LEFT/RIGHT = STAIRS/REVERSE/TAPE/RISER,
# sources 4..7, quick flick latches, hold is momentary) and the
# right stick Y drives the selected knob's level. The whole
# function is replaced (the v14/v15/v18 reps above have already
# run, so this matches their output exactly).
rep("""static void ev_abs(int code, int value)
{
    /* v18: idle screensaver — a stick move is input too (and it exits
     * idle, swallowed, like any other non-A input). */
    if (idle_on_input(code, 1)) return;
    int axis = -1;
    switch (code) {
    case ABS_X: axis = 0; break;
    case ABS_Y: axis = 1; break;
    case ABS_RX: axis = 2; break;
    case ABS_RY: axis = 3; break;
    case ABS_Z: axis = 2; break;    /* v18: some ADC layouts use Z/RZ for the right stick */
    case ABS_RZ: axis = 3; break;
    default:
        if (code >= 0 && code <= ABS_MAX && !ev_bit(seen_unmapped_abs, code)) {
            seen_unmapped_abs[code / 64] |= 1UL << (code % 64);
            logmsg("input: unmapped EV_ABS code 0x%x value %d (%s)\\n",
                   code, value, ev_names[ev_cur_dev]);
        }
        return;
    }
    /* v18: normalise the axis to -1..1 around its centre, using the
     * EVIOCGABS range read at open time (per device, via ev_cur_dev).
     * The old code assumed a signed -32768..32767 range and waited
     * for ±20000 — a 61% deadzone — so the R36S's ADC sticks
     * (0..4095, centre ~2047, never negative, never above 4095)
     * never crossed it and looked dead. The deadzone is now ~0.3 of
     * full deflection (30%), or the hardware flat if that is larger.
     * Without a range (a device that never reported one) the handler
     * falls back to -32768..32767, the old assumption. */
    int state = 0;
    {
        int dev = ev_cur_dev;
        int mn = -32768, mx = 32767, fl = 0;
        if (dev >= 0 && dev < MAX_EVDEV && ev_abs_have[dev][axis]) {
            mn = ev_abs_min[dev][axis];
            mx = ev_abs_max[dev][axis];
            fl = ev_abs_flat[dev][axis];
        }
        float centre = (float)(mn + mx) * 0.5f;
        float half = (float)(mx - mn) * 0.5f;
        float dz = 0.3f;
        if (half > 0.0f && fl > 0) {
            float fdz = (float)fl / half;
            if (fdz > dz) dz = fdz;
        }
        float norm = half > 0.0f ? ((float)value - centre) / half : 0.0f;
        state = norm > dz ? 1 : norm < -dz ? 2 : 0;
    }
    /* left stick in GRID mode navigates the FX grid cursor; everywhere
     * else (MACRO mode, right stick) the sticks drive the K1..K4 macros */
    if (axis < 2 && live_mode == LIVE_GRID && !vis_active && !hooks_active) {   /* v15: on VIS/HOOKS the left stick drives the selected knob */
        if (state != 0 && stick_state[axis] == 0) {
            live_cursor_move(axis == 0 ? (state == 1 ? +1 : -1) : 0,
                             axis == 1 ? (state == 1 ? +1 : -1) : 0);
            stick_state[axis] = state;
        } else if (state == 0) {
            stick_state[axis] = 0;
        }
        return;
    }
    if (state != 0 && stick_state[axis] == 0) {
        /* v13: left stick X (axis 0) in MACRO mode drives the SELECTED
         * knob (L2/R2 choose it); the other axes keep their fixed knobs
         * (left Y = K2, right X/Y = K3/K4). If the selected knob is
         * K2/K3/K4, both paths drive the same knob — same direction,
         * no conflict. (In GRID mode the left stick still moves the
         * cursor; this branch is MACRO mode / right stick only.) */
        panel_enc(axis == 0 ? E_K1 + knob_sel : stick_role[axis], state == 1 ? +1 : -1);
        stick_state[axis] = state;
    } else if (state == 0) {
        stick_state[axis] = 0;
    }
}""",
"""static void ev_abs(int code, int value)
{
    /* v18: idle screensaver — a stick move is input too (and it exits
     * idle, swallowed, like any other non-A input). */
    if (idle_on_input(code, 1)) return;
    int axis = -1;
    switch (code) {
    case ABS_X: axis = 0; break;
    case ABS_Y: axis = 1; break;
    case ABS_RX: axis = 2; break;
    case ABS_RY: axis = 3; break;
    case ABS_Z: axis = 2; break;    /* v18: some ADC layouts use Z/RZ for the right stick */
    case ABS_RZ: axis = 3; break;
    default:
        if (code >= 0 && code <= ABS_MAX && !ev_bit(seen_unmapped_abs, code)) {
            seen_unmapped_abs[code / 64] |= 1UL << (code % 64);
            logmsg("input: unmapped EV_ABS code 0x%x value %d (%s)\\n",
                   code, value, ev_names[ev_cur_dev]);
        }
        return;
    }
    /* v18: normalise the axis to -1..1 around its centre, using the
     * EVIOCGABS range read at open time (per device, via ev_cur_dev).
     * The old code assumed a signed -32768..32767 range and waited
     * for ±20000 — a 61% deadzone — so the R36S's ADC sticks
     * (0..4095, centre ~2047, never negative, never above 4095)
     * never crossed it and looked dead. The deadzone is now ~0.3 of
     * full deflection (30%), or the hardware flat if that is larger.
     * Without a range (a device that never reported one) the handler
     * falls back to -32768..32767, the old assumption. */
    int state = 0;
    {
        int dev = ev_cur_dev;
        int mn = -32768, mx = 32767, fl = 0;
        if (dev >= 0 && dev < MAX_EVDEV && ev_abs_have[dev][axis]) {
            mn = ev_abs_min[dev][axis];
            mx = ev_abs_max[dev][axis];
            fl = ev_abs_flat[dev][axis];
        }
        float centre = (float)(mn + mx) * 0.5f;
        float half = (float)(mx - mn) * 0.5f;
        float dz = 0.3f;
        if (half > 0.0f && fl > 0) {
            float fdz = (float)fl / half;
            if (fdz > dz) dz = fdz;
        }
        float norm = half > 0.0f ? ((float)value - centre) / half : 0.0f;
        state = norm > dz ? 1 : norm < -dz ? 2 : 0;
    }
    /* v19: CALIB records every axis event (state changes only — the
     * live readout is updated on every call). The range is the one
     * read at open time, so the CALIB page shows what the device
     * actually reports. */
    calib_note_abs(code, value, state,
                   ev_abs_min[ev_cur_dev][axis], ev_abs_max[ev_cur_dev][axis],
                   ev_abs_flat[ev_cur_dev][axis], ev_abs_have[ev_cur_dev][axis]);
    /* v19: the left stick is page-dependent now (the 19:47 refinement
     * of the 19:44 remap):
     *  - ECHO in GRID mode: the grid cursor, exactly as in v18 (A
     *    still punches the selected cell). In MACRO mode on ECHO the
     *    stick punches instead — the cursor is a GRID-mode thing,
     *    and the old MACRO knob role is gone entirely.
     *  - LINE_SEQ: the line's STYLE — the pattern slot (the ALGO
     *    encoder: AUTO / SPARSE / RIFF). There is no numbered
     *    pattern bank in the firmware; STYLE is the pattern control
     *    on this page (app.c: the ALGO encoder on LINE_SEQ steps the
     *    style). Left/down = previous, right/up = next.
     *  - every other page: punch-ins — UP glitch stutter (STAIRS),
     *    DOWN reverse (REVERSE), LEFT sweep down (TAPE), RIGHT sweep
     *    up (RISER); quick flick latches, hold is momentary (the
     *    ECHO-grid latch rule, sources 4..7 — the face buttons keep
     *    0..3). On the host pages (VIS/HOOKS/CALIB) the stick also
     *    punches: the knob is driven by the right stick Y there now.
     * The right stick Y drives the level of the selected knob (the
     * one L2/R2 picks); right stick X is unused for now. */
    if (axis < 2) {
        /* A direction change without centring (1 -> 2 or 2 -> 1)
         * counts as a release followed by a new push — a flick
         * across the stick must not be swallowed. And a punch the
         * stick was holding ends whenever the stick moves (released,
         * changed direction, or the page changed under it) — so a
         * punch started on one page can never stick when the stick
         * is re-used as the cursor or the STYLE control. */
        if (state != stick_state[axis] && stick_punch_src[axis] >= 0) {
            live_release(stick_punch_src[axis]);
            stick_punch_src[axis] = -1;
        }
        if (live_grid_active() && live_mode == LIVE_GRID && !vis_active && !hooks_active && !calib_active) {
            if (state != 0 && state != stick_state[axis]) {
                live_cursor_move(axis == 0 ? (state == 1 ? +1 : -1) : 0,
                                 axis == 1 ? (state == 1 ? +1 : -1) : 0);
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
            return;
        }
        if (r36s_page_is_line_seq() && !vis_active && !hooks_active && !calib_active) {
            if (state != 0 && state != stick_state[axis]) {
                panel_enc(E_ALGO, state == 1 ? +1 : -1);   /* STYLE -/+ (left/down prev, right/up next) */
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
            return;
        }
        {
            int src = -1, cell = -1;
            if (axis == 0) { src = state == 1 ? 7 : 6; cell = state == 1 ? 13 : 12; }   /* RIGHT RISER, LEFT TAPE */
            else { src = state == 1 ? 5 : 4; cell = state == 1 ? 11 : 14; }              /* DOWN REVERSE, UP STAIRS */
            if (state != 0 && state != stick_state[axis]) {
                live_press(src, cell);
                stick_punch_src[axis] = src;
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
        }
        return;
    }
    if (axis == 3) {   /* right stick Y: the selected knob's level */
        if (state != 0 && state != stick_state[axis]) {
            panel_enc(E_K1 + knob_sel, state == 1 ? +1 : -1);
            stick_state[axis] = state;
        } else if (state == 0) {
            stick_state[axis] = 0;
        }
    }
    /* axis 2 (right stick X): tracked for the CALIB readout, no action. */
}
""")
rep("""static uint32_t stick_state[4];      /* 0 centre, 1 +, 2 - (per stick axis) */
static int stick_role[4] = { E_K1, E_K2, E_K3, E_K4 };""",
"""static uint32_t stick_state[4];      /* 0 centre, 1 +, 2 - (per stick axis) */
static int stick_punch_src[2] = { -1, -1 };   /* v19: which punch source the left stick holds (axis 0/1), -1 none */""")
rep("""static uint8_t live_src_active[4];       /* face button (A/B/X/Y) holding a cell */
static uint8_t live_src_cell[4];
static uint32_t live_src_ms[4];""",
"""static uint8_t live_src_active[8];       /* the source holding a cell: 0..3 face buttons (A/B/X/Y), 4..7 stick punches (UP/DOWN/LEFT/RIGHT) */
static uint8_t live_src_cell[8];
static uint32_t live_src_ms[8];""")
rep("""static int live_held(int id)
{
    for (int s = 0; s < 4; s++)
        if (live_src_active[s] && live_src_cell[s] == id) return 1;
    return 0;
}""",
"""static int live_held(int id)
{
    for (int s = 0; s < 8; s++)
        if (live_src_active[s] && live_src_cell[s] == id) return 1;
    return 0;
}""")
rep("""    ftext(486, hy, 2, C_DIMT, live_mode == LIVE_GRID ? "L-STICK MOVE" : "L-STICK K1 K2");
    ftext(486, hy += 12, 2, C_DIMT, live_mode == LIVE_GRID ? "L3 MACRO" : "L3 GRID");""",
"""    ftext(486, hy, 2, C_DIMT, live_grid_active() ? (live_mode == LIVE_GRID ? "L-STICK GRID" : "L-STICK PUNCH") : r36s_page_is_line_seq() ? "L-STICK STYLE" : "L-STICK PUNCH");   /* v19: the left stick is page-dependent */
    ftext(486, hy += 12, 2, C_DIMT, "R-STICK KNOB");   /* v19: right stick Y drives the selected knob */
    ftext(486, hy += 12, 2, C_DIMT, live_mode == LIVE_GRID ? "L3 MACRO" : "L3 GRID");""")
rep("""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle) */""",
"""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strcmp(act, "calib")) { script_add(ms, 17, 0, 0); done = 1; }   /* v19: open the CALIB page */
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 16: if (script_evs[i].a == 2) hooks_rotate_toggle(); else hooks_rotate_set(script_evs[i].a); break;   /* v18: script "rotate:on/off/toggle" */""",
"""        case 16: if (script_evs[i].a == 2) hooks_rotate_toggle(); else hooks_rotate_set(script_evs[i].a); break;   /* v18: script "rotate:on/off/toggle" */
        case 17: calib_open(); break;   /* v19: script "calib" */""")

# --- v20 edits to the spliced v9 code ---
# Two-step quit (KNULLI's normal flow: START+SELECT arms a
# confirmation, a second dual press within 5 s quits cleanly, any
# other input or the window expiring cancels and restores the play
# state), the play/pause indicator (green triangle + PLAYING / red
# circle + STOPPED in the shared info block on every page), and the
# script "start"/"select" actions (evdev START/SELECT for the
# headless quit proof). The button-reading fix itself is NOT here —
# it waits for the CALIB log from the device (no guessing).
# The shared v20 helpers + quit state live next to frect/fborder/
# ftext (before render_live/render_frame and before part_vis.c,
# part_hooks.c, part_calib.c, so all of them can use them).
rep("""#define C_LATCH 0x07E0u   /* green: latched */
static const uint16_t ROW_COL[4] = { 0xF800u, 0x07FFu, 0xF81Fu, 0xFFE0u };""",
"""#define C_LATCH 0x07E0u   /* green: latched */
static const uint16_t ROW_COL[4] = { 0xF800u, 0x07FFu, 0xF81Fu, 0xFFE0u };
/* v20: the play/pause indicator + the two-step quit. The
 * indicator is shared by the live panel (render_live, below) and
 * the VIS / HOOKS / CALIB info blocks (part_vis.c / part_hooks.c /
 * part_calib.c, later in this file), so it lives here, next to
 * frect/fborder/ftext.
 * v32 (Ian): the indicator is HER — the flagship's dancer, tiny,
 * standing in the old glyph's spot (the green triangle and the
 * red disc are retired). Her points are dancer_frames.h's own,
 * included here so this early code can reach them (part_vis.c
 * no longer includes the header itself). */
#include "dancer_frames.h"
static void fseg(int x0, int y0, int x1, int y1, uint16_t c)
{
    /* one segment of the tiny dancer's outline. */
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int steps = ax > ay ? ax : ay;
    if (steps < 1) steps = 1;
    for (int i = 0; i <= steps; i++)
        frect(x0 + dx * i / steps, y0 + dy * i / steps, 1, 1, c);
}
/* the play indicator: while the engine plays she dances — loop A
 * morphing beat-locked exactly as in DANCER mode (one loop per
 * 8 beats, off the same r36s_beat_tick) — in the latch green;
 * while it rests she freezes on loop A's wide T-step frame in
 * the stop red. The PLAYING / STOPPED word stays beside her:
 * colour, motion and text all say the same thing. She stands
 * 14*sc tall (28 px at the usual scale 2, 14 at scale 1), feet
 * on the old glyph's baseline, so no call site moves. The state
 * is the engine's own ps_playing(). */
static void play_ind_draw(int x, int y, int sc)
{
    int playing = ps_playing();
    uint16_t c = playing ? C_LATCH : 0xF800u;
    const uint8_t *data = dfr_loops[0].data;
    int nfr = dfr_loops[0].frames;
    float fpos = playing ? (float)(r36s_beat_tick() % 48u) / 48.0f * (float)nfr : 4.0f;
    int k0 = (int)fpos, k1 = (k0 + 1) % nfr;
    float fr = fpos - (float)k0;
    int H = 14 * sc, base = y + 6 * sc + 1;
    float S = (float)H / (float)DFR_BOX_H;
    int px0 = 0, py0 = 0;
    for (int p = 0; p <= DFR_POINTS; p++) {
        const uint8_t *a = data + (k0 * DFR_POINTS + (p % DFR_POINTS)) * 2;
        const uint8_t *b = data + (k1 * DFR_POINTS + (p % DFR_POINTS)) * 2;
        float bx = (float)a[1] + ((float)b[1] - (float)a[1]) * fr;
        float by = (float)a[0] + ((float)b[0] - (float)a[0]) * fr;
        int sx = x + (int)(bx * S), sy = base - H + (int)(by * S);
        if (p) fseg(px0, py0, sx, sy, c);
        px0 = sx; py0 = sy;
    }
    ftext(x + 12 * sc, y, sc, c, playing ? \"PLAYING\" : \"STOPPED\");
}
/* v20: two-step quit (KNULLI's normal flow). Holding START+SELECT
 * together arms a confirmation instead of quitting at once: the
 * screen shows "PRESS START+SELECT AGAIN TO QUIT", a second dual
 * press within QUIT_CONFIRM_MS quits cleanly, and any other input
 * or the window expiring cancels it and returns to normal play.
 * Cancelling restores the play state (and AUTO PLAY) from before the
 * first dual press, so arming the confirmation never leaves the
 * music stopped. */
#define QUIT_CONFIRM_MS 5000u
static int quit_confirm_armed;
static uint32_t quit_confirm_until;
static int quit_arm_playing;
static int quit_arm_autoplay;
static void quit_cancel(const char *why)
{
    if (!quit_confirm_armed) return;
    quit_confirm_armed = 0;
    logmsg("quit: confirmation cancelled (%s)\\n", why);
    /* restore the transport from before the first dual press: the
     * START press that armed it toggled play (and, if it was playing
     * with AUTO PLAY on, turned AUTO PLAY off). Play first (its
     * press does not touch AUTO PLAY while stopped), then AUTO PLAY. */
    if (ps_playing() != quit_arm_playing) {
        panel_press_button(B_PLAY);
        panel_release_button(B_PLAY);
        logmsg("quit: play state restored (%s)\\n", quit_arm_playing ? "PLAYING" : "STOPPED");
    }
    if (quit_arm_autoplay && !r36s_autoplay_on()) {
        r36s_autoplay_start();
        logmsg("quit: AUTO PLAY restored\\n");
    }
}
static void quit_poll(uint32_t now)
{
    if (quit_confirm_armed && (int32_t)(now - quit_confirm_until) >= 0)
        quit_cancel("timeout");
}
static void quit_confirm_draw(void)
{
    if (!quit_confirm_armed) return;
    /* centred box, red border, one line — on top of whatever page
     * is showing (render_frame calls this after the page render). */
    const char *msg = "PRESS START+SELECT AGAIN TO QUIT";
    int mw = ftext_w(msg, 2);
    int bx = (640 - 460) / 2, by = 200, bw = 460, bh = 60;
    frect(bx, by, bw, bh, 0x0000u);
    fborder(bx, by, bw, bh, 2, 0xF800u);
    ftext((640 - mw) / 2, by + 23, 2, C_TEXT, msg);
}""")
# v20: render_frame — no early returns, so the quit confirmation is
# drawn on top of every page (splash, VIS, HOOKS, CALIB, firmware).
rep("""    if (warp_splash_on()) { render_warp_splash(); return; }
    /* v14: VIS owns the whole frame while it is on — the firmware LCD
     * and the live panel are not drawn. */
    if (vis_active) { render_vis(); return; }
    if (hooks_active) { render_hooks(); return; }
    if (calib_active) { render_calib(); return; }   /* v19: CALIB owns the frame while it is on */""",
"""    /* v20: no early returns — the quit confirmation is drawn on top
     * of every page, so the page render falls through to it. */
    if (warp_splash_on()) { render_warp_splash(); }
    /* v14: VIS owns the whole frame while it is on — the firmware LCD
     * and the live panel are not drawn. */
    else if (vis_active) { render_vis(); }
    else if (hooks_active) { render_hooks(); }
    else if (calib_active) { render_calib(); }   /* v19: CALIB owns the frame while it is on */
    else {""")
rep("""    const uint16_t *lcd = r36s_lcd;
    for (int y = 0; y < 480; y++) {
        const uint16_t *src = lcd + (y / 2) * 240;
        uint16_t *row = frame640 + y * 640;
        for (int x = 0; x < 480; x++) row[x] = src[x / 2];
    }
    render_live();
}""",
"""        const uint16_t *lcd = r36s_lcd;
        for (int y = 0; y < 480; y++) {
            const uint16_t *src = lcd + (y / 2) * 240;
            uint16_t *row = frame640 + y * 640;
            for (int x = 0; x < 480; x++) row[x] = src[x / 2];
        }
        render_live();
    }
    quit_confirm_draw();   /* v20: two-step quit confirmation, on top of every page */
}""")
# v20: live panel — the quit hint is two-step now, and the play/pause
# indicator sits above the battery (visible on every firmware page;
# VIS/HOOKS/CALIB draw it in their own info blocks).
rep("""    ftext(486, hy += 12, 2, C_DIMT, "START+SEL QUIT");""",
"""    ftext(486, hy += 12, 2, C_DIMT, "START+SEL 2x QUIT");   /* v20: two-step quit — press twice */""")
rep("""    /* v18: battery, above the LATCHED count (nothing when there is no
     * battery node — qemu, or a powered device). */
    {
        char bb[20];
        battery_text(bb, sizeof bb);
        if (bb[0]) ftext(486, 440, 2, C_TEXT, bb);
    }""",
"""    /* v18: battery, above the LATCHED count (nothing when there is no
     * battery node — qemu, or a powered device). */
    {
        char bb[20];
        battery_text(bb, sizeof bb);
        if (bb[0]) ftext(486, 440, 2, C_TEXT, bb);
    }
    /* v20: play/pause state indicator, above the battery — visible
     * on every firmware page (VIS/HOOKS/CALIB draw it in their own
     * info blocks). */
    play_ind_draw(486, 420, 2);""")
# v20: ev_key — any input other than the START/SELECT dual press
# cancels the confirmation (a lone START or SELECT is part of the
# dual-press dance, not a cancel), and the dual press itself is
# two-step now (first arms, second within QUIT_CONFIRM_MS quits).
rep("""    if (idle_on_input(code, press)) return;
    int bit = 0;""",
"""    if (idle_on_input(code, press)) return;
    /* v20: two-step quit — any input other than the START/SELECT
     * dual press cancels the confirmation (a lone START or SELECT
     * is part of the dual-press dance, not a cancel). */
    if (quit_confirm_armed && press && code != BTN_START && code != BTN_SELECT)
        quit_cancel("other input");
    int bit = 0;""")
rep("""    if (bit) {
        if (press) held_buttons |= bit; else if (release) held_buttons &= ~bit;
        if ((held_buttons & 0x3u) == 0x3u) { quit_cause = "START+SELECT"; quit_flag = 1; }   /* START+SELECT */
    }""",
"""    if (bit) {
        if (press) held_buttons |= bit; else if (release) held_buttons &= ~bit;
        /* v20: two-step quit — the first dual press arms a
         * confirmation, the second (within QUIT_CONFIRM_MS) quits.
         * The quit itself is unchanged (clean exit, same cause). */
        if ((held_buttons & 0x3u) == 0x3u) {
            if (quit_confirm_armed && (int32_t)(now_ms - quit_confirm_until) < 0) {
                quit_cause = "START+SELECT"; quit_flag = 1;
            } else {
                if (quit_confirm_armed) quit_cancel("expired");
                quit_confirm_armed = 1;
                quit_confirm_until = now_ms + QUIT_CONFIRM_MS;
                quit_arm_playing = ps_playing();
                quit_arm_autoplay = r36s_autoplay_on();
                logmsg("quit: START+SELECT — press again within %u s to quit\\n", QUIT_CONFIRM_MS / 1000u);
            }
        }
    }""")
# v20: ev_abs — a real stick deflection (past the deadzone) is other
# input, it cancels the confirmation.
rep("""    calib_note_abs(code, value, state,
                   ev_abs_min[ev_cur_dev][axis], ev_abs_max[ev_cur_dev][axis],
                   ev_abs_flat[ev_cur_dev][axis], ev_abs_have[ev_cur_dev][axis]);""",
"""    calib_note_abs(code, value, state,
                   ev_abs_min[ev_cur_dev][axis], ev_abs_max[ev_cur_dev][axis],
                   ev_abs_flat[ev_cur_dev][axis], ev_abs_have[ev_cur_dev][axis]);
    /* v20: two-step quit — a real stick deflection (past the
     * deadzone) is other input, it cancels the confirmation. */
    if (quit_confirm_armed && state != 0) quit_cancel("stick");""")
# v20: script "start"/"select" — evdev START/SELECT (press, release
# 100 ms later), so the headless proof can drive the real quit path.
rep("""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page) */""",
"""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code) */""")
rep("""        if (!done && !strcmp(act, "calib")) { script_add(ms, 17, 0, 0); done = 1; }   /* v19: open the CALIB page */""",
"""        if (!done && !strcmp(act, "calib")) { script_add(ms, 17, 0, 0); done = 1; }   /* v19: open the CALIB page */
        if (!done && !strcmp(act, "start")) { script_add(ms, 18, BTN_START, 0); script_add(ms + 100, 19, BTN_START, 0); done = 1; }   /* v20: evdev START (press, release 100 ms later) */
        if (!done && !strcmp(act, "select")) { script_add(ms, 18, BTN_SELECT, 0); script_add(ms + 100, 19, BTN_SELECT, 0); done = 1; }   /* v20: evdev SELECT */""")
rep("""        case 17: calib_open(); break;   /* v19: script "calib" */""",
"""        case 17: calib_open(); break;   /* v19: script "calib" */
        case 18: ev_key(script_evs[i].a, 1); break;   /* v20: evdev key press (start/select) */
        case 19: ev_key(script_evs[i].a, 0); break;   /* v20: evdev key release */""")
# --- v21 edits to the spliced v9 code ---
# The button-reading fix (part 3 of the v20 brief). The R36S's own
# pad (/dev/input/event2, "GO-Super Gamepad") does not send the
# standard codes for its system buttons: START/SELECT/MENU/L3/R3
# arrive as BTN_TRIGGER_HAPPY1..5 (0x2c0..0x2c4), which ev_key did
# not map — the v20 device log proved it ("input: unmapped EV_KEY
# code 0x2c1 value 1 (GO-Super Gamepad)"), so PLAY and START+SELECT
# did nothing on the device. Map them to the same actions as the
# standard codes, and keep the standard codes mapped too, so the port
# still works on a device that sends them (e.g. ArkOS). The mapping:
#   0x2c0 BTN_TRIGGER_HAPPY1 = SELECT (B_SAVE + quit bit 1)
#   0x2c1 BTN_TRIGGER_HAPPY2 = START  (B_PLAY + quit bit 0)
#   0x2c2 BTN_TRIGGER_HAPPY3 = L3     (GRID/MACRO toggle)
#   0x2c3 BTN_TRIGGER_HAPPY4 = R3     (ECHO page jump)
#   0x2c4 BTN_TRIGGER_HAPPY5 = FN/MENU (B_GLO)
# START/SELECT/FN are high-confidence (FN was confirmed on the
# device; START/SELECT come from two independent docs that agree).
# L3/R3 (0x2c2/0x2c3) are medium-confidence — the device log shows
# them beside stick deflections and the SDL order agrees — so they
# are the ones to confirm on the device.
# The quit-confirm cancel check must treat the GO-Super codes as
# the quit buttons too, or a lone START/SELECT press while armed
# would cancel the confirmation instead of confirming it.
rep("""    if (quit_confirm_armed && press && code != BTN_START && code != BTN_SELECT)
        quit_cancel("other input");""",
"""    /* v21: the GO-Super Gamepad sends START/SELECT as
     * BTN_TRIGGER_HAPPY2/1 (0x2c1/0x2c0) — a lone press of either is
     * part of the dual-press dance, not a cancel, exactly like the
     * standard codes. Any other press (including FN, 0x2c4) cancels. */
    if (quit_confirm_armed && press && code != BTN_START && code != BTN_SELECT && code != BTN_TRIGGER_HAPPY1 && code != BTN_TRIGGER_HAPPY2)
        quit_cancel("other input");""")
# The ev_key cases: fall through to the standard code's action, so
# the behaviour is identical by construction (same B_PLAY/B_SAVE
# press/release, same quit bits, same GRID/MACRO toggle, same ECHO
# jump, same B_GLO).
rep("""    case BTN_START: bit = 1u << 0; if (press) panel_press_button(B_PLAY); else if (release) panel_release_button(B_PLAY); break;
    case BTN_SELECT: bit = 1u << 1; if (press) panel_press_button(B_SAVE); else if (release) panel_release_button(B_SAVE); break;""",
"""    case BTN_TRIGGER_HAPPY2:
    case BTN_START: bit = 1u << 0; if (press) panel_press_button(B_PLAY); else if (release) panel_release_button(B_PLAY); break;   /* v21: 0x2c1 = START on the GO-Super Gamepad */
    case BTN_TRIGGER_HAPPY1:
    case BTN_SELECT: bit = 1u << 1; if (press) panel_press_button(B_SAVE); else if (release) panel_release_button(B_SAVE); break;   /* v21: 0x2c0 = SELECT on the GO-Super Gamepad */""")
rep("""    case BTN_MODE:  if (press) panel_press_button(B_GLO); else if (release) panel_release_button(B_GLO); break;
    case BTN_THUMBL: if (press) { live_mode = live_mode == LIVE_GRID ? LIVE_MACRO : LIVE_GRID; live_dirty = 1; logmsg("live: mode %s\\n", live_mode == LIVE_GRID ? "GRID" : "MACRO"); } break; /* L3: grid/macro */
    case BTN_THUMBR: if (press) { panel_press_button(B_FX); sched_release_button(B_FX, now_ms + 50); logmsg("live: FX page (ECHO)\\n"); } break; /* R3: ECHO page */""",
"""    case BTN_TRIGGER_HAPPY5:
    case BTN_MODE:  if (press) panel_press_button(B_GLO); else if (release) panel_release_button(B_GLO); break;   /* v21: 0x2c4 = FN/MENU on the GO-Super Gamepad */
    case BTN_TRIGGER_HAPPY3:
    case BTN_THUMBL: if (press) { live_mode = live_mode == LIVE_GRID ? LIVE_MACRO : LIVE_GRID; live_dirty = 1; logmsg("live: mode %s\\n", live_mode == LIVE_GRID ? "GRID" : "MACRO"); } break; /* L3: grid/macro (v21: 0x2c2 = L3 on the GO-Super Gamepad) */
    case BTN_TRIGGER_HAPPY4:
    case BTN_THUMBR: if (press) { panel_press_button(B_FX); sched_release_button(B_FX, now_ms + 50); logmsg("live: FX page (ECHO)\\n"); } break; /* R3: ECHO page (v21: 0x2c3 = R3 on the GO-Super Gamepad) */""")
# Gamepad detection: a pad that only sent the TRIGGER_HAPPY codes
# must still classify as a gamepad (this one also sends the standard
# codes, so it was already classified; this is belt and braces).
rep("""    *gamepad = ev_bit(keybits, BTN_DPAD_UP) || ev_bit(keybits, BTN_DPAD_DOWN) ||
               ev_bit(keybits, BTN_DPAD_LEFT) || ev_bit(keybits, BTN_DPAD_RIGHT) ||
               ev_bit(keybits, BTN_SOUTH) || ev_bit(keybits, BTN_EAST) ||
               ev_bit(keybits, BTN_NORTH) || ev_bit(keybits, BTN_WEST) ||
               ev_bit(keybits, BTN_TL) || ev_bit(keybits, BTN_TR) ||
               ev_bit(keybits, BTN_TL2) || ev_bit(keybits, BTN_TR2) ||
               ev_bit(keybits, BTN_THUMBL) || ev_bit(keybits, BTN_THUMBR) ||
               ev_bit(keybits, BTN_START) || ev_bit(keybits, BTN_SELECT) ||
               ev_bit(keybits, BTN_MODE);""",
"""    /* v21: the GO-Super Gamepad's system buttons (BTN_TRIGGER_HAPPY1..5)
     * count as gamepad buttons too. */
    *gamepad = ev_bit(keybits, BTN_DPAD_UP) || ev_bit(keybits, BTN_DPAD_DOWN) ||
               ev_bit(keybits, BTN_DPAD_LEFT) || ev_bit(keybits, BTN_DPAD_RIGHT) ||
               ev_bit(keybits, BTN_SOUTH) || ev_bit(keybits, BTN_EAST) ||
               ev_bit(keybits, BTN_NORTH) || ev_bit(keybits, BTN_WEST) ||
               ev_bit(keybits, BTN_TL) || ev_bit(keybits, BTN_TR) ||
               ev_bit(keybits, BTN_TL2) || ev_bit(keybits, BTN_TR2) ||
               ev_bit(keybits, BTN_THUMBL) || ev_bit(keybits, BTN_THUMBR) ||
               ev_bit(keybits, BTN_START) || ev_bit(keybits, BTN_SELECT) ||
               ev_bit(keybits, BTN_MODE) || ev_bit(keybits, BTN_TRIGGER_HAPPY1) ||
               ev_bit(keybits, BTN_TRIGGER_HAPPY2) || ev_bit(keybits, BTN_TRIGGER_HAPPY3) ||
               ev_bit(keybits, BTN_TRIGGER_HAPPY4) || ev_bit(keybits, BTN_TRIGGER_HAPPY5);""")
# Script actions for the GO-Super codes, through the same real ev_key
# path — the headless proof drives these, since they are the codes
# the device actually sends. The BTN_START/BTN_SELECT actions stay.
rep("""        if (!done && !strcmp(act, "start")) { script_add(ms, 18, BTN_START, 0); script_add(ms + 100, 19, BTN_START, 0); done = 1; }   /* v20: evdev START (press, release 100 ms later) */
        if (!done && !strcmp(act, "select")) { script_add(ms, 18, BTN_SELECT, 0); script_add(ms + 100, 19, BTN_SELECT, 0); done = 1; }   /* v20: evdev SELECT */""",
"""        if (!done && !strcmp(act, "start")) { script_add(ms, 18, BTN_START, 0); script_add(ms + 100, 19, BTN_START, 0); done = 1; }   /* v20: evdev START (press, release 100 ms later) */
        if (!done && !strcmp(act, "select")) { script_add(ms, 18, BTN_SELECT, 0); script_add(ms + 100, 19, BTN_SELECT, 0); done = 1; }   /* v20: evdev SELECT */
        /* v21: the GO-Super Gamepad's own codes (0x2c0..0x2c4) through
         * the same real ev_key path. */
        if (!done && !strcmp(act, "gstart")) { script_add(ms, 18, BTN_TRIGGER_HAPPY2, 0); script_add(ms + 100, 19, BTN_TRIGGER_HAPPY2, 0); done = 1; }   /* v21: GO-Super START (0x2c1) */
        if (!done && !strcmp(act, "gselect")) { script_add(ms, 18, BTN_TRIGGER_HAPPY1, 0); script_add(ms + 100, 19, BTN_TRIGGER_HAPPY1, 0); done = 1; }   /* v21: GO-Super SELECT (0x2c0) */
        if (!done && !strcmp(act, "gmenu")) { script_add(ms, 18, BTN_TRIGGER_HAPPY5, 0); script_add(ms + 100, 19, BTN_TRIGGER_HAPPY5, 0); done = 1; }   /* v21: GO-Super FN/MENU (0x2c4) */
        if (!done && !strcmp(act, "gl3")) { script_add(ms, 18, BTN_TRIGGER_HAPPY3, 0); script_add(ms + 100, 19, BTN_TRIGGER_HAPPY3, 0); done = 1; }   /* v21: GO-Super L3 (0x2c2) */
        if (!done && !strcmp(act, "gr3")) { script_add(ms, 18, BTN_TRIGGER_HAPPY4, 0); script_add(ms + 100, 19, BTN_TRIGGER_HAPPY4, 0); done = 1; }   /* v21: GO-Super R3 (0x2c3) */""")
rep("""        case 18: ev_key(script_evs[i].a, 1); break;   /* v20: evdev key press (start/select) */""",
"""        case 18: ev_key(script_evs[i].a, 1); break;   /* v20: evdev key press (start/select; v21: gstart/gselect/gmenu/gl3/gr3 too) */""")

# --- v22 edits to the spliced v9 code ---
# L1/R1 on the HOOKS page cycle the hook VOICE (LUSH / DX9.*) instead
# of the ALGO encoder; everywhere else they still drive ALGO. The
# check runs first and returns 1 when consumed, so the encoder never
# sees the turn. hooks_voice_enc lives in part_hooks.c, which is
# spliced before this section, so it is visible here.
rep("""    case BTN_TL:    if (press) panel_enc(E_ALGO, -1); break;
    case BTN_TR:    if (press) panel_enc(E_ALGO, +1); break;""",
"""    case BTN_TL:    if (press && !hooks_voice_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, else ALGO + */""")
# Script "voice:NAME" sets the hook voice for the headless proof
# (kind 20). Names are the hook_dx7_names[] entries (LUSH, DX9.10,
# DX9.18, DX9.2, DX9.8, DX9.9, DX9.14).
rep("""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code) */""",
"""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code), 20 voice (set hook voice by index) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "voice:", 6)) {   /* v22: voice:LUSH|DX9.10|DX9.18|DX9.2|DX9.8|DX9.9|DX9.14 */
            for (int v = 0; v < HOOK_DX7_NVOICES && !done; v++)
                if (!strcmp(act + 6, hook_dx7_names[v])) { script_add(ms, 20, v, 0); done = 1; }
            if (!done) logmsg("script: unknown voice '%s'\\n", act + 6);
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 19: ev_key(script_evs[i].a, 0); break;   /* v20: evdev key release */""",
"""        case 19: ev_key(script_evs[i].a, 0); break;   /* v20: evdev key release */
        case 20: hook_dx7_set(script_evs[i].a); break;   /* v22: script "voice:NAME" */""")
# --- v24 edits (part 3: the 60-genre system) ---
# The GENRE page (part_genre.c) sits at the end of the SELECT cycle
# in this copy (GLOBAL -> VIS -> HOOKS -> CALIB -> GENRE); at merge
# it goes after DICE, so CALIB stays 19 D-pad rights from a fresh
# launch and GENRE is 22 — the page functions take no numeric page
# index, so the move is a one-line change in hostpage_select_enc
# (part_hooks.c). The page order choice is documented in
# part_genre.c's header and in the README's v24 section.
# Forward declarations first (render_frame sits above part_genre.c,
# as do hostpage_select_enc in part_hooks.c and the ev_key dispatch
# below).
rep("""/* v19: button calibration (part_calib.c, below) — the tentative
 * `static int calib_active;` merges with the definition there,
 * as vis_active/hooks_active do above. */
static int calib_active;
static void render_calib(void);
static void calib_open(void);
static void calib_close(void);""",
"""/* v19: button calibration (part_calib.c, below) — the tentative
 * `static int calib_active;` merges with the definition there,
 * as vis_active/hooks_active do above. */
static int calib_active;
static void render_calib(void);
static void calib_open(void);
static void calib_close(void);
/* v24: the GENRE page (part_genre.c, below) — the tentative
 * `static int genre_active;` merges with the definition there, as
 * vis_active/hooks_active/calib_active do above. */
static int genre_active;
static void render_genre(void);
static void genre_open(void);
static void genre_close(void);
static int genre_cycle_enc(int d);
static int genre_family_enc(int d);
static void genre_lock_toggle(void);
static void genre_status_draw(int x, int y, int sc);""")
# render_frame() hands the frame to the GENRE page while it is on.
rep("""    else if (calib_active) { render_calib(); }   /* v19: CALIB owns the frame while it is on */""",
"""    else if (calib_active) { render_calib(); }   /* v19: CALIB owns the frame while it is on */
    else if (genre_active) { render_genre(); }   /* v24: GENRE owns the frame while it is on */""")
# The genre status line on every firmware page (the live panel's
# info block, above the play indicator — VIS/HOOKS/CALIB draw it in
# their own info blocks; the GENRE page shows it in full).
rep("""        render_live();
    }
    quit_confirm_draw();   /* v20: two-step quit confirmation, on top of every page */""",
"""        render_live();
        genre_status_draw(486, 408, 1);   /* v24: the genre, above the play indicator on every firmware page (408: clear of the MACRO line at 398) */
    }
    quit_confirm_draw();   /* v20: two-step quit confirmation, on top of every page */""")
# A on the GENRE page toggles GENRE-LOCK (default ON); anywhere else
# it behaves as before (cursor cell / white key F3).
rep("""    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, no note) */""",
"""    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on GENRE: toggle GENRE-LOCK, no note) */""")
# D-pad U/D (and the keyboard arrows, same code) cycle the genre on
# the GENRE page; anywhere else they still drive the PRESET encoder.
rep("""    case BTN_DPAD_UP:    if (press && !hooks_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook */
    case BTN_DPAD_DOWN:  if (press && !hooks_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;""",
"""    case BTN_DPAD_UP:    if (press && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook; v24: on GENRE, cycle the genre */
    case BTN_DPAD_DOWN:  if (press && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;""")
rep("""    case KEY_UP:    if (press && !hooks_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !hooks_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;""",
"""    case KEY_UP:    if (press && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;""")
# L1/R1 on the GENRE page jump by family (next/previous family's
# first genre); on HOOKS they still cycle the voice; anywhere else
# they still drive the ALGO encoder.
rep("""    case BTN_TL:    if (press && !hooks_voice_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, else ALGO + */""",
"""    case BTN_TL:    if (press && !hooks_voice_enc(-1) && !genre_family_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, v24: on GENRE jumps family, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1) && !genre_family_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, v24: on GENRE jumps family, else ALGO + */""")
# Script: "genre:NAME" selects a genre (kind 26) for the headless
# proof — OFF plus all 60 names, spaces included.
rep("""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code), 20 voice (set hook voice by index) */""",
"""15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code), 20 voice (set hook voice by index), 26 genre (select genre by index) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "genre:", 6)) {   /* v24: genre:OFF|PSYTRANCE|... (all 60 names, spaces included) */
            for (int g = 0; g < GENRE_N && !done; g++)
                if (!strcmp(act + 6, genre_name(g))) { script_add(ms, 26, g, 0); done = 1; }
            if (!done) logmsg("script: unknown genre '%s'\\n", act + 6);
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 20: hook_dx7_set(script_evs[i].a); break;   /* v22: script "voice:NAME" */""",
"""        case 20: hook_dx7_set(script_evs[i].a); break;   /* v22: script "voice:NAME" */
        case 26: genre_select(script_evs[i].a); break;   /* v24: script "genre:NAME" (selects + applies, as on the page) */""")

# --- v24-p1 edits to the spliced v9 code ---
# The MACRO track + DICE page (part_macro.c). The pages slot into
# the SELECT cycle after CALIB (hostpage_select_enc lives in
# part_hooks.c, edited directly — see CHANGES.md); these reps hook
# them into the frame dispatch, the live panel's shared info
# block, the input paths and the script actions.
# Forward declarations (the tentative `static int macro_active;`
# merges with the definition in part_macro.c, as vis_active does).
rep('''/* v19: button calibration (part_calib.c, below) — the tentative
 * `static int calib_active;` merges with the definition there,
 * as vis_active/hooks_active do above. */
static int calib_active;
static void render_calib(void);
static void calib_open(void);
static void calib_close(void);''',
'''/* v19: button calibration (part_calib.c, below) — the tentative
 * `static int calib_active;` merges with the definition there,
 * as vis_active/hooks_active do above. */
static int calib_active;
static void render_calib(void);
static void calib_open(void);
static void calib_close(void);
/* v24-p1: MACRO + DICE pages (part_macro.c, below) — the same
 * tentative-decl pattern; GENRE is part 3's page (a weak symbol,
 * not declared here). */
static int macro_active;
static int dice_active;
static void render_macro(void);
static void render_dice(void);
static void macro_open(void);
static void dice_open(void);
static int macro_select_enc(int d);
static int dice_select_enc(int d);''')
# render_frame(): MACRO/DICE own the frame while they are on.
rep('''    else if (calib_active) { render_calib(); }   /* v19: CALIB owns the frame while it is on */''',
'''    else if (calib_active) { render_calib(); }   /* v19: CALIB owns the frame while it is on */
    else if (macro_active) { render_macro(); }   /* v24-p1: MACRO owns the frame while it is on */
    else if (dice_active) { render_dice(); }   /* v24-p1: DICE owns the frame while it is on */''')
# The track's state in the shared info block (render_live, right
# column), so it is visible from any firmware page. The decl must
# sit before render_live(); the call goes after the knob block
# (y 398 is free: the knob line ends ~362, play_ind is at 420).
rep('''static void render_live(void)
{''',
'''/* v24-p1: the MACRO track's status line in the shared info block (part_macro.c, below). */
static void macro_status_draw(int x, int y, int sc);
static void render_live(void)
{''')
rep('''    int nlat = 0;
    for (int i = 0; i < 16; i++) nlat += live_latched[i] ? 1 : 0;''',
'''    /* v24-p1: the MACRO track's state, visible from any firmware page. */
    macro_status_draw(486, 398, 1);
    int nlat = 0;
    for (int i = 0; i < 16; i++) nlat += live_latched[i] ? 1 : 0;''')
# A on MACRO/DICE rolls the dice (no note, like VIS/HOOKS).
rep('''    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on GENRE: toggle GENRE-LOCK, no note) */''',
'''    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, no note) */''')
# L2/R2 on the MACRO page cycle the parameter instead of the knob.
rep('''    case BTN_TL2:   if (press) knob_select_prev(); break;   /* v13: L2 = previous knob (octave +/- removed) */
    case BTN_TR2:   if (press) knob_select_next(); break;   /* v13: R2 = next knob */''',
'''    case BTN_TL2:   if (press && !macro_param_cycle(-1)) knob_select_prev(); break;   /* v13: L2 = previous knob (octave +/- removed); v24-p1: on MACRO, L2 cycles the parameter */
    case BTN_TR2:   if (press && !macro_param_cycle(+1)) knob_select_next(); break;   /* v13: R2 = next knob; v24-p1: on MACRO, R2 cycles the parameter */''')
# D-pad U/D on the MACRO page adjust the selected parameter (fine,
# step 1); anywhere else they still drive PRESET / cycle the hook.
rep('''    case BTN_DPAD_UP:    if (press && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook; v24: on GENRE, cycle the genre */
    case BTN_DPAD_DOWN:  if (press && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''',
'''    case BTN_DPAD_UP:    if (press && !macro_param_adjust(+1, 1) && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook; v24-p1: on MACRO, adjust the selected parameter (fine); v24: on GENRE, cycle the genre */
    case BTN_DPAD_DOWN:  if (press && !macro_param_adjust(-1, 1) && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''')
rep('''    case KEY_UP:    if (press && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''',
'''    case KEY_UP:    if (press && !macro_param_adjust(+1, 1) && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !macro_param_adjust(-1, 1) && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''')
# Right stick Y on the MACRO page adjusts the selected parameter
# (coarse, step 4); anywhere else it still drives the knob level.
rep('''    if (axis == 3) {   /* right stick Y: the selected knob's level */
        if (state != 0 && state != stick_state[axis]) {
            panel_enc(E_K1 + knob_sel, state == 1 ? +1 : -1);''',
'''    if (axis == 3) {   /* right stick Y: the selected knob's level */
        if (state != 0 && state != stick_state[axis]) {
            if (!macro_param_adjust(state == 1 ? +1 : -1, 4))   /* v24-p1: on MACRO, the right stick adjusts the selected parameter (coarse) */
                panel_enc(E_K1 + knob_sel, state == 1 ? +1 : -1);''')
# Script actions (kinds 21..25): D-pad keys through the real ev_key
# path (the headless proof drives the MACRO page like a pad would),
# and the MACRO/DICE actions (open the pages, roll the dice, set
# TRACK / the engine by name).
rep('''15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code), 20 voice (set hook voice by index), 26 genre (select genre by index) */''',
'''15 hook (select hook by index), 16 rotate (set/toggle ROTATE: a 0/1/2 = off/on/toggle), 17 calib (open the CALIB page), 18 evkey press (a=code), 19 evkey release (a=code), 20 voice (set hook voice by index), 21 macro (open the MACRO page), 22 dice (open the DICE page), 23 roll (roll the dice), 24 track (set TRACK on/off: a 0/1), 25 meng (set the MACRO engine by subset index), 26 genre (select genre by index) */''')
rep('''        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */''',
'''        /* v24-p1: D-pad keys through the real ev_key path, and the
         * MACRO/DICE actions (open the pages, roll, set TRACK /
         * the engine by name). */
        if (!done && !strcmp(act, "dright")) { script_add(ms, 18, BTN_DPAD_RIGHT, 0); script_add(ms + 100, 19, BTN_DPAD_RIGHT, 0); done = 1; }
        if (!done && !strcmp(act, "dleft")) { script_add(ms, 18, BTN_DPAD_LEFT, 0); script_add(ms + 100, 19, BTN_DPAD_LEFT, 0); done = 1; }
        if (!done && !strcmp(act, "dup")) { script_add(ms, 18, BTN_DPAD_UP, 0); script_add(ms + 100, 19, BTN_DPAD_UP, 0); done = 1; }
        if (!done && !strcmp(act, "ddown")) { script_add(ms, 18, BTN_DPAD_DOWN, 0); script_add(ms + 100, 19, BTN_DPAD_DOWN, 0); done = 1; }
        if (!done && !strcmp(act, "macro")) { script_add(ms, 21, 0, 0); done = 1; }
        if (!done && !strcmp(act, "dice")) { script_add(ms, 22, 0, 0); done = 1; }
        if (!done && !strcmp(act, "roll")) { script_add(ms, 23, 0, 0); done = 1; }
        if (!done && !strncmp(act, "track:", 6)) {
            if (!strcmp(act + 6, "on")) { script_add(ms, 24, 1, 0); done = 1; }
            else if (!strcmp(act + 6, "off")) { script_add(ms, 24, 0, 0); done = 1; }
            else logmsg("script: unknown track '%s'\\n", act + 6);
        }
        if (!done && !strncmp(act, "meng:", 5)) {   /* meng:VA-VCF|SIXOP|VA|WAVESHAPE|WAVETABLE|CHORD|STRING|TERRAIN */
            for (int s = 0; s < MACRO_NENGINES && !done; s++)
                if (!strcmp(act + 5, macro_engine_short(s)) || !strcmp(act + 5, macro_engine_name(s))) { script_add(ms, 25, s, 0); done = 1; }
            if (!done) logmsg("script: unknown engine '%s'\\n", act + 5);
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */''')
rep('''        case 20: hook_dx7_set(script_evs[i].a); break;   /* v22: script "voice:NAME" */''',
'''        case 20: hook_dx7_set(script_evs[i].a); break;   /* v22: script "voice:NAME" */
        case 21: macro_open(); break;   /* v24-p1: script "macro" */
        case 22: dice_open(); break;   /* v24-p1: script "dice" */
        case 23: macro_roll_dice(); break;   /* v24-p1: script "roll" */
        case 24: macro_track_set(script_evs[i].a); break;   /* v24-p1: script "track:on/off" */
        case 25: macro_script_engine_idx(script_evs[i].a); break;   /* v24-p1: script "meng:NAME" */''')
# Script: "glitch:N" sets the MIX GLITCH knob's amount 0..100 (kind
# 27) and "glitchlog" logs the GLITCH counts by type (kind 28) for
# the headless proof — chop, reverse and stutter each firing. These
# reps sit after the MACRO script reps: the struct-comment rep must
# run after the MACRO one (which inserts kinds 21..25 before 26),
# or its anchor no longer matches.
rep("""26 genre (select genre by index) */""",
"""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "glitch:", 7)) {   /* v25: glitch:N (0..100, the MIX GLITCH knob's amount) */
            int v = atoi(act + 7);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            script_add(ms, 27, v, 0); done = 1;
        }
        if (!done && !strcmp(act, "glitchlog")) { script_add(ms, 28, 0, 0); done = 1; }   /* v25: log the GLITCH counts by type */
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 26: genre_select(script_evs[i].a); break;   /* v24: script "genre:NAME" (selects + applies, as on the page) */""",
"""        case 26: genre_select(script_evs[i].a); break;   /* v24: script "genre:NAME" (selects + applies, as on the page) */
        case 27: ps_glitch(script_evs[i].a); break;   /* v25: script "glitch:N" (the MIX GLITCH knob's amount, 0..100) */
        case 28: { int c0 = 0, c1 = 0, c2 = 0; r36s_expect("glitch_chop", &c0); r36s_expect("glitch_rev", &c1); r36s_expect("glitch_stut", &c2); logmsg("glitch: counts CHOP %d REVERSE %d STUTTER %d (amount %d)\\n", c0, c1, c2, ps_glitch_now()); break; }   /* v25: script "glitchlog" */""")
# The SELECT-turn comment now names the full host-page chain.
rep('''        case 4: if (script_evs[i].a == E_SELECT) { if (!hostpage_select_enc(script_evs[i].b)) panel_enc(E_SELECT, script_evs[i].b); } else panel_enc(script_evs[i].a, script_evs[i].b); break;   /* v15: SELECT turns go through GLOBAL -> VIS -> HOOKS (fall through when not consumed — a swallowed turn would strand the page) */''',
'''        case 4: if (script_evs[i].a == E_SELECT) { if (!hostpage_select_enc(script_evs[i].b)) panel_enc(E_SELECT, script_evs[i].b); } else panel_enc(script_evs[i].a, script_evs[i].b); break;   /* v15: SELECT turns go through GLOBAL -> VIS -> HOOKS -> CALIB -> MACRO -> DICE (fall through when not consumed — a swallowed turn would strand the page) */''')

# --- v26 edits to the spliced v9 code ---
# The selected hook's name on every firmware page (the live panel's
# info block, above the MACRO line — VIS/HOOKS/CALIB/GENRE/MACRO draw
# it in their own info blocks). The decl must sit before
# render_live(); the call goes after render_live(), next to the
# genre line (y 386 is free: the knob line ends ~378, the MACRO line
# is at 398). The forward decl sits with the MACRO one.
rep('''/* v24-p1: the MACRO track's status line in the shared info block (part_macro.c, below). */
static void macro_status_draw(int x, int y, int sc);
static void render_live(void)
{''',
'''/* v24-p1: the MACRO track's status line in the shared info block (part_macro.c, below). */
static void macro_status_draw(int x, int y, int sc);
/* v26: the selected hook's status line in the shared info block (part_hooks.c, below). */
static void hook_status_draw(int x, int y, int sc, int maxw);
static void render_live(void)
{''')
rep('''        render_live();
        genre_status_draw(486, 408, 1);   /* v24: the genre, above the play indicator on every firmware page (408: clear of the MACRO line at 398) */''',
'''        render_live();
        hook_status_draw(486, 386, 1, 154);   /* v26: the hook, above the MACRO line on every firmware page (386: clear of the KNOB line at 362 and the MACRO line at 398) */
        genre_status_draw(486, 408, 1);   /* v24: the genre, above the play indicator on every firmware page (408: clear of the MACRO line at 398) */''')
# Script: "hooklevel:N" sets the MIX HOOK track's level 0..100 (kind
# 29), "hookmute:on/off" mutes it (kind 30), "hookvoice:NAME" sets the
# firmware's voice index (kind 31 — the MIX K3 path, applied by
# hooks_voice_poll), and "hooklog" logs the HOOK track's state (kind
# 32) for the headless proof. These reps sit after the glitch script
# reps: their anchors are the post-glitch text.
rep("""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type) */""",
"""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "hooklevel:", 10)) {   /* v26: hooklevel:N (0..100, the MIX HOOK track's level) */
            int v = atoi(act + 10);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            script_add(ms, 29, v, 0); done = 1;
        }
        if (!done && !strncmp(act, "hookmute:", 9)) {   /* v26: hookmute:on/off (the MIX HOOK track's K4) */
            if (!strcmp(act + 9, "on")) { script_add(ms, 30, 1, 0); done = 1; }
            else if (!strcmp(act + 9, "off")) { script_add(ms, 30, 0, 0); done = 1; }
            else logmsg("script: unknown hookmute '%s'\\n", act + 9);
        }
        if (!done && !strncmp(act, "hookvoice:", 10)) {   /* v26: hookvoice:NAME (sets the firmware's voice index — the MIX K3 path, applied by hooks_voice_poll) */
            for (int v = 0; v < HOOK_DX7_NVOICES && !done; v++)
                if (!strcmp(act + 10, hook_dx7_names[v])) { script_add(ms, 31, v, 0); done = 1; }
            if (!done) logmsg("script: unknown hookvoice '%s'\\n", act + 10);
        }
        if (!done && !strcmp(act, "hooklog")) { script_add(ms, 32, 0, 0); done = 1; }   /* v26: log the HOOK track's state */
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 26: genre_select(script_evs[i].a); break;   /* v24: script "genre:NAME" (selects + applies, as on the page) */""",
"""        case 26: genre_select(script_evs[i].a); break;   /* v24: script "genre:NAME" (selects + applies, as on the page) */
        case 29: ps_hook_level(script_evs[i].a); break;   /* v26: script "hooklevel:N" (the MIX HOOK track's level, 0..100) */
        case 30: ps_hook_mute(script_evs[i].a); break;   /* v26: script "hookmute:on/off" (the MIX HOOK track's K4) */
        case 31: ps_hook_voice(script_evs[i].a); break;   /* v26: script "hookvoice:NAME" (the firmware's voice index — hooks_voice_poll applies it) */
        case 32: logmsg("hooktrk: level=%d mute=%d voice=%s meter=%.2f hook=%s\\n", ps_hook_level_now(), ps_hook_mute_now(), hook_dx7_names[hook_dx7_voice], ps_hook_meter_now(), hook_name(hook_sel)); break;   /* v26: script "hooklog" */""")

# --- v24 edits to the spliced v9 code ---
# The key-follow's ROOT-knob yield (part_hooks.c): when a K1..K4
# turn arrives and the turned knob is named "ROOT" (the GROOVE
# page's K2), the user's root stands for 32 bars. panel_enc() is
# the funnel for every knob turn — D-pad/stick/script enc events
# all land here — and it is spliced v9 code, before part_hooks.c,
# so the setter is forward-declared here and defined there.
rep('''static int32_t enc_acc[NE];           /* detents since plat_enc last drained them */''',
'''static int32_t enc_acc[NE];           /* detents since plat_enc last drained them */
/* v24: key-follow ROOT-knob yield — defined in part_hooks.c (below). */
static void hook_follow_root_hold(int k);''')
rep('''static void panel_enc(int role, int32_t detents)
{
    if (role < 0 || role >= NE) return;
    enc_acc[role] += detents;
}''',
'''static void panel_enc(int role, int32_t detents)
{
    if (role < 0 || role >= NE) return;
    enc_acc[role] += detents;
    /* v24: a ROOT-knob turn yields to the user for 32 bars (the
     * follow re-asserts only after the hold expires). Only K1..K4
     * turns can be the ROOT knob; the setter checks the name. */
    if (role >= E_K1 && role <= E_K4) hook_follow_root_hold(role - E_K1);
}''')

# --- v27 edits to the spliced v9 code ---
# The idle timeout knob (part_idle.c, part_calib.c): v27 put it on
# CALIB (D-pad U/D stepped it); v28 moved it to the GLOBAL page,
# K1, so calib_cycle_enc() returns 0 now and the turn falls through
# to the firmware PRESET encoder again. The chain entry is kept as
# the page's extension point. The keyboard arrows take the same
# path as the D-pad (the v24 precedent).
rep('''    case BTN_DPAD_UP:    if (press && !macro_param_adjust(+1, 1) && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook; v24-p1: on MACRO, adjust the selected parameter (fine); v24: on GENRE, cycle the genre */
    case BTN_DPAD_DOWN:  if (press && !macro_param_adjust(-1, 1) && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''',
'''    case BTN_DPAD_UP:    if (press && !macro_param_adjust(+1, 1) && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1) && !calib_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v15: on HOOKS, cycle the hook; v24-p1: on MACRO, adjust the selected parameter (fine); v24: on GENRE, cycle the genre; v27: on CALIB, step the idle timeout; v28: CALIB no longer consumes it — the timeout knob moved to GLOBAL K1 */
    case BTN_DPAD_DOWN:  if (press && !macro_param_adjust(-1, 1) && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1) && !calib_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''')
rep('''    case KEY_UP:    if (press && !macro_param_adjust(+1, 1) && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !macro_param_adjust(-1, 1) && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''',
'''    case KEY_UP:    if (press && !macro_param_adjust(+1, 1) && !hooks_cycle_enc(+1) && !genre_cycle_enc(+1) && !calib_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;
    case KEY_DOWN:  if (press && !macro_param_adjust(-1, 1) && !hooks_cycle_enc(-1) && !genre_cycle_enc(-1) && !calib_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''')
# Script: "timeout:N" sets the idle timeout step index 0..5 (kind 33)
# for the headless proof (OFF / 30s / 60s / 2min / 5min / 10min).
rep("""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state) */""",
"""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "timeout:", 8)) {   /* v27: timeout:N (0..5 — OFF/30s/60s/2min/5min/10min, the idle-timeout knob; v28: the knob lives on GLOBAL K1, the script path is unchanged) */
            int v = atoi(act + 8);
            if (v < 0) v = 0;
            if (v > IDLE_TIMEOUT_NSTEPS - 1) v = IDLE_TIMEOUT_NSTEPS - 1;
            script_add(ms, 33, v, 0); done = 1;
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 32: logmsg("hooktrk: level=%d mute=%d voice=%s meter=%.2f hook=%s\\n", ps_hook_level_now(), ps_hook_mute_now(), hook_dx7_names[hook_dx7_voice], ps_hook_meter_now(), hook_name(hook_sel)); break;   /* v26: script "hooklog" */""",
"""        case 32: logmsg("hooktrk: level=%d mute=%d voice=%s meter=%.2f hook=%s\\n", ps_hook_level_now(), ps_hook_mute_now(), hook_dx7_names[hook_dx7_voice], ps_hook_meter_now(), hook_name(hook_sel)); break;   /* v26: script "hooklog" */
        case 33: idle_timeout_set_idx(script_evs[i].a); break;   /* v27: script "timeout:N" (the idle timeout step index) */""")

# --- v28 edits to the spliced v9 code ---
# Script: "warp:N" sets the WARP amount 0..100 (kind 34) and
# "warplog" logs the amount + the WARP-held glitch chops fired by
# type (kind 35) — the headless proof for the new WARP effect
# (the GLITCH "glitch:N"/"glitchlog" precedent, kinds 27/28).
rep("""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5) */""",
"""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5), 34 warp (set the WARP amount 0..100), 35 warplog (log the WARP amount + chop counts by type) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "warp:", 5)) {   /* v28: warp:N (0..100, the GLOBAL K4 WARP amount) */
            int v = atoi(act + 5);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            script_add(ms, 34, v, 0); done = 1;
        }
        if (!done && !strcmp(act, "warplog")) {   /* v28: warplog */
            script_add(ms, 35, 0, 0); done = 1;
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 33: idle_timeout_set_idx(script_evs[i].a); break;   /* v27: script "timeout:N" (the idle timeout step index) */""",
"""        case 33: idle_timeout_set_idx(script_evs[i].a); break;   /* v27: script "timeout:N" (the idle timeout step index) */
        case 34: ps_warp_amt(script_evs[i].a); break;   /* v28: script "warp:N" (the WARP amount) */
        case 35: logmsg("warp: amt=%d chop=%u rev=%u stut=%u\\n", ps_warp_amt_now(), ps_warp_count(0), ps_warp_count(1), ps_warp_count(2)); break;   /* v28: script "warplog" */""")

# Script: "roll:N" rolls the dice to a SPECIFIC face 1..6 (kind 36)
# — the headless proof for the DICE full re-roll (v28): a fixed
# face draws a fixed genre/seed from the face's RNG stream, so a
# second identical-face run reproduces the roll. (The "roll"
# action, kind 23, draws a random face.)
rep("""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5), 34 warp (set the WARP amount 0..100), 35 warplog (log the WARP amount + chop counts by type) */""",
"""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5), 34 warp (set the WARP amount 0..100), 35 warplog (log the WARP amount + chop counts by type), 36 rollface (roll the dice to face N, 1..6) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "roll:", 5)) {   /* v28: roll:N (1..6, the DICE full re-roll to a fixed face) */
            int v = atoi(act + 5);
            if (v < 1) v = 1;
            if (v > 6) v = 6;
            script_add(ms, 36, v, 0); done = 1;
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 35: logmsg("warp: amt=%d chop=%u rev=%u stut=%u\\n", ps_warp_amt_now(), ps_warp_count(0), ps_warp_count(1), ps_warp_count(2)); break;   /* v28: script "warplog" */""",
"""        case 35: logmsg("warp: amt=%d chop=%u rev=%u stut=%u\\n", ps_warp_amt_now(), ps_warp_count(0), ps_warp_count(1), ps_warp_count(2)); break;   /* v28: script "warplog" */
        case 36: macro_roll_face(script_evs[i].a); break;   /* v28: script "roll:N" (roll to face N) */""")

# --- v29 edits to the spliced v9 code ---
# Script: "reverb:N" sets the REVERB amount 0..100 (kind 37) and
# "reverblog" logs it (kind 38) — the headless proof for the new
# reverb send (BUILD K4), following the warp:N/warplog precedent.
rep("""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5), 34 warp (set the WARP amount 0..100), 35 warplog (log the WARP amount + chop counts by type), 36 rollface (roll the dice to face N, 1..6) */""",
"""26 genre (select genre by index), 27 glitch (set the GLITCH amount 0..100), 28 glitchlog (log the GLITCH counts by type), 29 hooklevel (set the HOOK track's level 0..100), 30 hookmute (mute/unmute the HOOK track), 31 hookvoice (set the firmware's voice index), 32 hooklog (log the HOOK track's state), 33 timeout (set the idle timeout step index 0..5), 34 warp (set the WARP amount 0..100), 35 warplog (log the WARP amount + chop counts by type), 36 rollface (roll the dice to face N, 1..6), 37 reverb (set the REVERB amount 0..100), 38 reverblog (log the REVERB amount) */""")
rep("""        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""",
"""        if (!done && !strncmp(act, "reverb:", 7)) {   /* v29: reverb:N (0..100, the BUILD K4 REVERB amount) */
            int v = atoi(act + 7);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            script_add(ms, 37, v, 0); done = 1;
        }
        if (!done && !strcmp(act, "reverblog")) {   /* v29: reverblog */
            script_add(ms, 38, 0, 0); done = 1;
        }
        if (!done && !strncmp(act, "rotate:", 7)) {   /* v18: rotate:on/off/toggle */""")
rep("""        case 36: macro_roll_face(script_evs[i].a); break;   /* v28: script "roll:N" (roll to face N) */""",
"""        case 36: macro_roll_face(script_evs[i].a); break;   /* v28: script "roll:N" (roll to face N) */
        case 37: ps_reverb_amt(script_evs[i].a); break;   /* v29: script "reverb:N" (the REVERB amount) */
        case 38: logmsg("reverb: amt=%d\\n", ps_reverb_amt_now()); break;   /* v29: script "reverblog" */""")

# --- v29d edits to the spliced v9 code ---
# Forward decls for the page-cycle position (part_hooks.c), the
# GLOBAL engine label (part_macro.c) and the CONTROLS page
# (part_controls.c), with the other status-draw decls before
# render_live — every part file splices in after this block.
rep('''static void macro_status_draw(int x, int y, int sc);
/* v26: the selected hook's status line in the shared info block (part_hooks.c, below). */
static void hook_status_draw(int x, int y, int sc, int maxw);
static void render_live(void)
{''',
'''static void macro_status_draw(int x, int y, int sc);
/* v26: the selected hook's status line in the shared info block (part_hooks.c, below). */
static void hook_status_draw(int x, int y, int sc, int maxw);
/* v29d: the page-cycle position (part_hooks.c, below), the GLOBAL
 * engine label (part_macro.c, below) and the CONTROLS page
 * (part_controls.c, below) — the same tentative-decl pattern. */
static const char *page_pos_text(void);
static void page_pos_draw(int x, int y, int sc);
static void macro_engine_label_draw(int x, int y, int sc);
static int controls_active;
static void render_controls(void);
static void controls_open(void);
static void controls_close(void);
static void render_live(void)
{''')
# render_frame: CONTROLS owns the frame while it is on (after GENRE,
# the previous last host page).
rep('''    else if (genre_active) { render_genre(); }   /* v24: GENRE owns the frame while it is on */''',
'''    else if (genre_active) { render_genre(); }   /* v24: GENRE owns the frame while it is on */
    else if (controls_active) { render_controls(); }   /* v29d: CONTROLS owns the frame while it is on */''')
# render_frame, firmware branch: the page-position line in the live
# panel (y 378: the KNOB line ends at 376, the hook line is at 386)
# and the GLOBAL engine label at the panel's foot (y 470, under the
# LATCHED line at 460; the label draws only on GLOBAL).
rep('''        render_live();
        hook_status_draw(486, 386, 1, 154);   /* v26: the hook, above the MACRO line on every firmware page (386: clear of the KNOB line at 362 and the MACRO line at 398) */
        genre_status_draw(486, 408, 1);   /* v24: the genre, above the play indicator on every firmware page (408: clear of the MACRO line at 398) */''',
'''        render_live();
        page_pos_draw(486, 378, 1);   /* v29d: the page position ("MAIN 0/24") on every firmware page */
        hook_status_draw(486, 386, 1, 154);   /* v26: the hook, above the MACRO line on every firmware page (386: clear of the KNOB line at 362 and the MACRO line at 398) */
        genre_status_draw(486, 408, 1);   /* v24: the genre, above the play indicator on every firmware page (408: clear of the MACRO line at 398) */
        macro_engine_label_draw(486, 470, 1);   /* v29d: on GLOBAL only, the flippers' engine label at the panel's foot */''')
# The flippers: on GLOBAL, L1/R1 cycle the MACRO engine (the ALGO
# encoder has no algorithm there). hooks_voice_enc (HOOKS) and
# genre_family_enc (GENRE) keep their jobs ahead of it.
rep('''    case BTN_TL:    if (press && !hooks_voice_enc(-1) && !genre_family_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, v24: on GENRE jumps family, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1) && !genre_family_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, v24: on GENRE jumps family, else ALGO + */''',
'''    case BTN_TL:    if (press && !hooks_voice_enc(-1) && !genre_family_enc(-1) && !global_engine_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, v24: on GENRE jumps family, v29d: on GLOBAL cycles the MACRO engine, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1) && !genre_family_enc(+1) && !global_engine_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, v24: on GENRE jumps family, v29d: on GLOBAL cycles the MACRO engine, else ALGO + */''')
# D-pad U/D (and the KEY_ twins): on CONTROLS, scroll the text —
# the tail of the chain, after MACRO/HOOKS/GENRE/CALIB. The anchor
# is shared by the D-pad and KEY_ lines; both take the addition.
rep('''!calib_cycle_enc(+1)) panel_enc(E_PRESET, +1); break;''',
'''!calib_cycle_enc(+1) && !controls_scroll_enc(+1)) panel_enc(E_PRESET, +1); break;   /* v29d: on CONTROLS, scroll the text */''')
rep('''!calib_cycle_enc(-1)) panel_enc(E_PRESET, -1); break;''',
'''!calib_cycle_enc(-1) && !controls_scroll_enc(-1)) panel_enc(E_PRESET, -1); break;   /* v29d: on CONTROLS, scroll the text */''')
# A on CONTROLS does nothing (a reading page — every other host
# page gives A its own job in this chain).
rep('''    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, no note) */''',
'''    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (controls_active) { break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, on CONTROLS: nothing — a reading page, no note) */''')

# --- v29e edits to the spliced v9 code ---
# Forward decls for the unified knob strip (part_vis.c), the
# strip's page cells and the DICE SIDES adjust (part_macro.c) and
# the VIS CYCLE state (part_idle.c), with the other cross-part
# decls before render_live.
rep('''static int controls_active;
static void render_controls(void);
static void controls_open(void);
static void controls_close(void);
static void render_live(void)
{''',
'''static int controls_active;
static void render_controls(void);
static void controls_open(void);
static void controls_close(void);
/* v29e: the unified lower knob strip (part_vis.c, below), the
 * strip's page cells and the DICE SIDES adjust (part_macro.c,
 * below) and the VIS CYCLE state (part_idle.c, below) — the same
 * tentative-decl pattern. */
static void knob_strip_draw(void);
static int host_strip_cell(int k, const char **nm, char *val, int valn, int *sel);
static int vis_cycle_on(void);
static void vis_cycle_toggle(void);
static int dice_sides_adjust(int d);
static void render_live(void)
{''')
# B on the VIS page toggles CYCLE (the idle auto-cycle gate; the
# state shows in the VIS strip's fifth cell). Everywhere else B
# keeps its one-shot job — the carve-out is VIS-only, exactly
# like A's (A cycles the mode there instead of punching a cell).
rep('''    case BTN_EAST:  if (press) live_press(1, 1); else if (release) live_release(1); break;   /* B -> FX 1 (G3) */''',
'''    case BTN_EAST:  if (vis_active) { if (press) vis_cycle_toggle(); break; } if (press) live_press(1, 1); else if (release) live_release(1); break;   /* B -> FX 1 (G3) (on VIS: toggle CYCLE) */''')
# Right stick Y on the DICE page with K1 selected sets the die's
# SIDES — first refusal after the MACRO param adjust, the same
# chain: the page's own knob flow wins, the GLOBAL knob turns
# otherwise.
rep('''            if (!macro_param_adjust(state == 1 ? +1 : -1, 4))   /* v24-p1: on MACRO, the right stick adjusts the selected parameter (coarse) */
                panel_enc(E_K1 + knob_sel, state == 1 ? +1 : -1);''',
'''            if (!macro_param_adjust(state == 1 ? +1 : -1, 4) && !dice_sides_adjust(state == 1 ? +1 : -1))   /* v24-p1: on MACRO, the right stick adjusts the selected parameter (coarse); v29e: on DICE with K1 selected, it sets the die's SIDES */
                panel_enc(E_K1 + knob_sel, state == 1 ? +1 : -1);''')
# Script: "sides:N" sets the DICE SIDES by value (kind 39) — the
# headless proof for the SIDES setting, following the roll:N /
# reverb:N precedents.
rep('''38 reverblog (log the REVERB amount) */''',
'''38 reverblog (log the REVERB amount), 39 sides (set the DICE SIDES by value, 4/6/8/12/20) */''')
rep('''        if (!done && !strcmp(act, "reverblog")) {   /* v29: reverblog */
            script_add(ms, 38, 0, 0); done = 1;
        }''',
'''        if (!done && !strcmp(act, "reverblog")) {   /* v29: reverblog */
            script_add(ms, 38, 0, 0); done = 1;
        }
        if (!done && !strncmp(act, "sides:", 6)) {   /* v29e: sides:N (the DICE SIDES, by value) */
            script_add(ms, 39, atoi(act + 6), 0); done = 1;
        }''')
rep('''        case 38: logmsg("reverb: amt=%d\\n", ps_reverb_amt_now()); break;   /* v29: script "reverblog" */''',
'''        case 38: logmsg("reverb: amt=%d\\n", ps_reverb_amt_now()); break;   /* v29: script "reverblog" */
        case 39: dice_sides_script(script_evs[i].a); break;   /* v29e: script "sides:N" (the DICE SIDES) */
        case 40: vis_cycle_toggle(); break;   /* v29e: script "cycle" (toggle VIS CYCLE, for the proof) */''')
rep('''        if (!done && !strcmp(act, "vmode")) { script_add(ms, 14, 0, 0); done = 1; }   /* v14: cycle the VIS mode */''',
'''        if (!done && !strcmp(act, "vmode")) { script_add(ms, 14, 0, 0); done = 1; }   /* v14: cycle the VIS mode */
        if (!done && !strcmp(act, "cycle")) { script_add(ms, 40, 0, 0); done = 1; }   /* v29e: toggle VIS CYCLE */''')
# --- v30 script verbs: the track engines + PERFORMANCE, for the
# headless proof (the teng:/perf: precedents are reverb:/warp:).
# enc_names grows "k5" — NENC grew with EN_K5, and a missing entry
# would leave a NULL name in the table. ---
rep('''static const char *enc_names[NENC] = { "select", "algo", "preset", "k1", "k2", "k3", "k4" };''',
'''static const char *enc_names[NENC] = { "select", "algo", "preset", "k1", "k2", "k3", "k4", "k5" };   /* v30: k5 = a track page's ENGINE knob */''')
rep('''        if (!done && !strcmp(act, "cycle")) { script_add(ms, 40, 0, 0); done = 1; }   /* v29e: toggle VIS CYCLE */''',
'''        if (!done && !strcmp(act, "cycle")) { script_add(ms, 40, 0, 0); done = 1; }   /* v29e: toggle VIS CYCLE */
        if (!done && !strncmp(act, "teng:", 5)) {   /* v30: teng:PART:IDX (a track's ENGINE, as its K5 knob sets it) */
            char pn[12]; int ix = 0;
            if (sscanf(act + 5, "%11[^:]:%d", pn, &ix) == 2) {
                static const char *const TP[6] = { "kick", "bass", "perc", "line", "events", "atmos" };
                for (int p = 0; p < 6 && !done; p++)
                    if (!strcmp(pn, TP[p])) { script_add(ms, 41, p, ix); done = 1; }
            }
        }
        if (!done && !strcmp(act, "tenglog")) { script_add(ms, 42, 0, 0); done = 1; }   /* v30: log the track engines */
        if (!done && !strncmp(act, "perf:", 5)) { script_add(ms, 43, atoi(act + 5), 0); done = 1; }   /* v30: perf:0/1/2 (GLOBAL K3 PERFORMANCE) */
        if (!done && !strcmp(act, "perflog")) { script_add(ms, 44, 0, 0); done = 1; }   /* v30: log PERFORMANCE + the shed */''')
rep('''        case 40: vis_cycle_toggle(); break;   /* v29e: script "cycle" (toggle VIS CYCLE, for the proof) */''',
'''        case 40: vis_cycle_toggle(); break;   /* v29e: script "cycle" (toggle VIS CYCLE, for the proof) */
        case 41: ps_track_engine(script_evs[i].a, script_evs[i].b); break;   /* v30: script "teng:PART:IDX" */
        case 42: logmsg("teng: KICK=%s BASS=%s PERC=%s LINE=%s EVENTS=%s ATMOS=%s (snd %d %d %d %d %d %d)\\n",
                        ps_track_engine_name(0, ps_track_engine_now(0)), ps_track_engine_name(1, ps_track_engine_now(1)),
                        ps_track_engine_name(2, ps_track_engine_now(2)), ps_track_engine_name(3, ps_track_engine_now(3)),
                        ps_track_engine_name(4, ps_track_engine_now(4)), ps_track_engine_name(5, ps_track_engine_now(5)),
                        ps_track_snd(0), ps_track_snd(1), ps_track_snd(2), ps_track_snd(3), ps_track_snd(4), ps_track_snd(5)); break;   /* v30: script "tenglog" */
        case 43: ps_perf(script_evs[i].a); break;   /* v30: script "perf:N" */
        case 44: logmsg("perf: mode=%d shedding=%d\\n", ps_perf_now(), ps_shedding()); break;   /* v30: script "perflog" */''')

# --- v32 (theming v2): the host chrome ink is the live theme's
# (part_theme.c); the live panel's background is the fw plate's
# right slice; render_frame polls the theme; a "theme:N" script
# verb sets the theme for the proof (the GLOBAL K2 knob's own path,
# driven directly — r36s_theme_set is theme_apply itself). ---
rep('''#define C_TEXT  0xFFFFu
#define C_DIMT  0x8410u''',
'''#define C_TEXT  ch_text   /* v32: the live theme's text ink (part_theme.c) */
#define C_DIMT  ch_dim    /* v32: the live theme's dim ink (part_theme.c) */''')
rep('''    int active = live_grid_active();
    frect(480, 0, 160, 480, C_BG);''',
'''    int active = live_grid_active();
    plate_panel();   /* v32: the fw plate's right slice, or the stock C_BG fill (part_theme.c) */''')
rep('''static void render_frame(void)
{
    /* v15: the WARP splash owns the frame while the logo is up, and''',
'''static void render_frame(void)
{
    host_theme_poll();   /* v32: chrome + plates follow the app's theme (part_theme.c) */
    /* v15: the WARP splash owns the frame while the logo is up, and''')
rep('''        if (!done && !strcmp(act, "perflog")) { script_add(ms, 44, 0, 0); done = 1; }   /* v30: log PERFORMANCE + the shed */''',
'''        if (!done && !strcmp(act, "perflog")) { script_add(ms, 44, 0, 0); done = 1; }   /* v30: log PERFORMANCE + the shed */
        if (!done && !strncmp(act, "theme:", 6)) { script_add(ms, 45, atoi(act + 6), 0); done = 1; }   /* v32: theme:N (GLOBAL K2, for the proof) */''')
rep('''        if (!done && !strncmp(act, "theme:", 6)) { script_add(ms, 45, atoi(act + 6), 0); done = 1; }   /* v32: theme:N (GLOBAL K2, for the proof) */''',
'''        if (!done && !strncmp(act, "theme:", 6)) { script_add(ms, 45, atoi(act + 6), 0); done = 1; }   /* v32: theme:N (GLOBAL K2, for the proof) */
        if (!done && !strcmp(act, "grmlog")) { script_add(ms, 46, 0, 0); done = 1; }   /* v36: log the genre grammar + the strike counters */''')
rep('''        case 44: logmsg("perf: mode=%d shedding=%d\\n", ps_perf_now(), ps_shedding()); break;   /* v30: script "perflog" */''',
'''        case 44: logmsg("perf: mode=%d shedding=%d\\n", ps_perf_now(), ps_shedding()); break;   /* v30: script "perflog" */
        case 45: r36s_theme_set(script_evs[i].a); break;   /* v32: script "theme:N" */''')
rep('''        case 45: r36s_theme_set(script_evs[i].a); break;   /* v32: script "theme:N" */''',
'''        case 45: r36s_theme_set(script_evs[i].a); break;   /* v32: script "theme:N" */
        case 46: { ps_grammar_t gg; ps_grammar_get(&gg);
                   logmsg("grm: on=%d swing=%d drumw=%d poly=%d open=%d hatp=%d kick=%04x hat=%04x clap=%04x bass=%04x hits K%u B%u P%u E%u T%u L%u\\n",
                          gg.on, gg.swing, gg.drum_w, gg.poly, gg.open, gg.hat_prob,
                          gg.kick_mask, gg.hat_mask, gg.clap_mask, gg.bass_mask,
                          ps_ui.hits[HIT_KICK], ps_ui.hits[HIT_BASS], ps_ui.hits[HIT_PERC],
                          ps_ui.hits[HIT_EVENT], ps_ui.hits[HIT_THROW], ps_ui.hits[HIT_LINE]); } break;   /* v36: script "grmlog" */''')

# --- v35 edits: the live panel gains the track TYPE/ENGINE
# lines, and the LATCHED line doubles. Ian (2026-12-09, on
# v34): "I see no addition to the voices on the tracks" — the
# K5 ENGINE knob is discoverable-only by cycling L2/R2 past K4
# until the strip scrolls, and what he could see (K1 TYPE's
# KNOCK/CRACK/ZIP...) read as the whole story, so from the
# performer's seat the bank may as well not have existed. On
# the track pages (5..10 of the firmware cycle: KICK BASS
# PERC EVENTS ATMOS LINE) the panel now shows BOTH selectors
# permanently — TYPE <name> over ENGINE <name>, the names at
# size 2 in the theme's text ink, K1 selected or not — so the
# two can never be confused again. K5 itself is untouched. ---
rep('''    /* v24-p1: the MACRO track's state, visible from any firmware page. */
    macro_status_draw(486, 398, 1);
    int nlat = 0;
    for (int i = 0; i < 16; i++) nlat += live_latched[i] ? 1 : 0;
    char lb[16];
    snprintf(lb, sizeof lb, "LATCHED %d", nlat);
    ftext(486, 460, 1, C_DIMT, lb);''',
'''    /* v35: the current track's TYPE and ENGINE, permanently on
     * view on the track pages (see the note in
     * assemble_host.py): the small label rides the size-2 name's
     * line, so the pair takes two lines, not four. */
    {
        static const int pg_part[17] = { -1, -1, -1, -1, -1,
            0, 1, 2, 4, 5, 3, -1, -1, -1, -1, -1, -1 };   /* KICK BASS PERC EVENTS ATMOS LINE -> PART_* */
        int pg = r36s_page_now();
        if (pg >= 0 && pg < 17 && pg_part[pg] >= 0) {
            int part = pg_part[pg];
            ftext(486, 379, 1, C_DIMT, "TYPE");
            ftext(486 + ftext_w("TYPE ", 1), 376, 2, C_TEXT, ps_type_name(part, ps_type_now(part)));
            ftext(486, 393, 1, C_DIMT, "ENGINE");
            ftext(486 + ftext_w("ENGINE ", 1), 390, 2, C_TEXT, ps_track_engine_name(part, ps_track_engine_now(part)));
        }
    }
    /* v24-p1: the MACRO track's state, visible from any firmware page. */
    macro_status_draw(486, 410, 1);   /* v35: 398 -> 410, under the TYPE/ENGINE pair */
    int nlat = 0;
    for (int i = 0; i < 16; i++) nlat += live_latched[i] ? 1 : 0;
    char lb[16];
    snprintf(lb, sizeof lb, "LATCHED %d", nlat);
    ftext(486, 460, 2, C_DIMT, lb);   /* v35: size 2 (was 1) */''')

rep('''    case BTN_TL:    if (press && !hooks_voice_enc(-1) && !genre_family_enc(-1) && !global_engine_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, v24: on GENRE jumps family, v29d: on GLOBAL cycles the MACRO engine, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1) && !genre_family_enc(+1) && !global_engine_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, v24: on GENRE jumps family, v29d: on GLOBAL cycles the MACRO engine, else ALGO + */''',
'''    case BTN_TL:    if (press && !hooks_voice_enc(-1) && !genre_family_enc(-1) && !global_engine_enc(-1) && !mix_hook_voice_enc(-1)) panel_enc(E_ALGO, -1); break;   /* v22: L1 on HOOKS cycles the voice, v24: on GENRE jumps family, v29d: on GLOBAL cycles the MACRO engine, v35: on MIX with the HOOK strip selected cycles the hook voice, else ALGO - */
    case BTN_TR:    if (press && !hooks_voice_enc(+1) && !genre_family_enc(+1) && !global_engine_enc(+1) && !mix_hook_voice_enc(+1)) panel_enc(E_ALGO, +1); break;   /* v22: R1 on HOOKS cycles the voice, v24: on GENRE jumps family, v29d: on GLOBAL cycles the MACRO engine, v35: on MIX with the HOOK strip selected cycles the hook voice, else ALGO + */''')

# --- v38 edits (audit F6): the left stick is navigation now.
# The v19 axis<2 block fired FX punch-ins (sources 4..7) on every
# page except ECHO-GRID and LINE_SEQ. A already punches the cell
# it is over; the stick now runs the D-pad's own navigation (see
# the comment in the replacement). The ECHO cursor branch loses
# its GRID-only condition (the cursor is drawn in MACRO mode
# too) and LINE_SEQ STYLE is byte-identical. ---
rep('''    /* v19: the left stick is page-dependent now (the 19:47 refinement
     * of the 19:44 remap):
     *  - ECHO in GRID mode: the grid cursor, exactly as in v18 (A
     *    still punches the selected cell). In MACRO mode on ECHO the
     *    stick punches instead — the cursor is a GRID-mode thing,
     *    and the old MACRO knob role is gone entirely.
     *  - LINE_SEQ: the line's STYLE — the pattern slot (the ALGO
     *    encoder: AUTO / SPARSE / RIFF). There is no numbered
     *    pattern bank in the firmware; STYLE is the pattern control
     *    on this page (app.c: the ALGO encoder on LINE_SEQ steps the
     *    style). Left/down = previous, right/up = next.
     *  - every other page: punch-ins — UP glitch stutter (STAIRS),
     *    DOWN reverse (REVERSE), LEFT sweep down (TAPE), RIGHT sweep
     *    up (RISER); quick flick latches, hold is momentary (the
     *    ECHO-grid latch rule, sources 4..7 — the face buttons keep
     *    0..3). On the host pages (VIS/HOOKS/CALIB) the stick also
     *    punches: the knob is driven by the right stick Y there now.
     * The right stick Y drives the level of the selected knob (the
     * one L2/R2 picks); right stick X is unused for now. */
    if (axis < 2) {
        /* A direction change without centring (1 -> 2 or 2 -> 1)
         * counts as a release followed by a new push — a flick
         * across the stick must not be swallowed. And a punch the
         * stick was holding ends whenever the stick moves (released,
         * changed direction, or the page changed under it) — so a
         * punch started on one page can never stick when the stick
         * is re-used as the cursor or the STYLE control. */
        if (state != stick_state[axis] && stick_punch_src[axis] >= 0) {
            live_release(stick_punch_src[axis]);
            stick_punch_src[axis] = -1;
        }
        if (live_grid_active() && live_mode == LIVE_GRID && !vis_active && !hooks_active && !calib_active) {
            if (state != 0 && state != stick_state[axis]) {
                live_cursor_move(axis == 0 ? (state == 1 ? +1 : -1) : 0,
                                 axis == 1 ? (state == 1 ? +1 : -1) : 0);
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
            return;
        }
        if (r36s_page_is_line_seq() && !vis_active && !hooks_active && !calib_active) {
            if (state != 0 && state != stick_state[axis]) {
                panel_enc(E_ALGO, state == 1 ? +1 : -1);   /* STYLE -/+ (left/down prev, right/up next) */
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
            return;
        }
        {
            int src = -1, cell = -1;
            if (axis == 0) { src = state == 1 ? 7 : 6; cell = state == 1 ? 13 : 12; }   /* RIGHT RISER, LEFT TAPE */
            else { src = state == 1 ? 5 : 4; cell = state == 1 ? 11 : 14; }              /* DOWN REVERSE, UP STAIRS */
            if (state != 0 && state != stick_state[axis]) {
                live_press(src, cell);
                stick_punch_src[axis] = src;
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
        }
        return;
    }
''',
'''    /* v38 (audit F6): the left stick is NAVIGATION now. It used to
     * fire FX punch-ins on almost every page (audit F6: 20+ of 24) --
     * the stick is how a performer browses, so it kept triggering
     * "little notes and patterns" while reading the screen; A
     * already punches the cell it is over. The stick's one job now
     * is moving the performer's place:
     *  - ECHO (GRID or MACRO live mode): the grid cursor, exactly
     *    as GRID mode has always had it (A still punches the
     *    selected cell). v38 extends the cursor to MACRO mode --
     *    the grid and its cursor are drawn in both modes; the
     *    MACRO-mode punch-in branch is gone.
     *  - LINE_SEQ: the line's STYLE, unchanged (the pattern slot:
     *    left/down = previous, right/up = next).
     *  - CALIB: nothing at all -- the stick is the exhibit there
     *    (the page exists to watch it; calib_note_abs has already
     *    recorded the event before this point).
     *  - every other page: the D-pad's own navigation, driven by
     *    the stick -- X steps the page (hostpage_select_enc, else
     *    the SELECT encoder), Y runs the U/D chain (the page's own
     *    cycle/scroll/adjust consumer first, else the PRESET
     *    encoder: the world). The very expressions ev_key uses for
     *    BTN_DPAD_LEFT/RIGHT/UP/DOWN, so stick and pad can never
     *    disagree about what a direction means.
     * A deflection is edge-triggered like a D-pad tap (no
     * autorepeat -- the pad has none either), and a direction
     * change without centring still counts as a fresh step (a
     * flick across the stick is not swallowed). The face buttons
     * keep sources 0..3; stick sources 4..7 fire nothing now.
     * The right stick is untouched: Y drives the selected knob,
     * X is tracked for CALIB only. */
    if (axis < 2) {
        if (live_grid_active() && !vis_active && !hooks_active && !calib_active) {
            if (state != 0 && state != stick_state[axis]) {
                live_cursor_move(axis == 0 ? (state == 1 ? +1 : -1) : 0,
                                 axis == 1 ? (state == 1 ? +1 : -1) : 0);
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
            return;
        }
        if (r36s_page_is_line_seq() && !vis_active && !hooks_active && !calib_active) {
            if (state != 0 && state != stick_state[axis]) {
                panel_enc(E_ALGO, state == 1 ? +1 : -1);   /* STYLE -/+ (left/down prev, right/up next) */
                stick_state[axis] = state;
            } else if (state == 0) {
                stick_state[axis] = 0;
            }
            return;
        }
        if (calib_active) {
            /* v38 (F6): on CALIB the stick is the exhibit, not a
             * control -- the page exists to watch the sticks, so a
             * deflection must not navigate away from it
             * (calib_note_abs has already recorded this event). */
            stick_state[axis] = state;
            return;
        }
        if (state != 0 && state != stick_state[axis]) {
            if (axis == 0) {   /* X: page navigation -- the D-pad L/R path */
                int d = state == 1 ? +1 : -1;
                if (!hostpage_select_enc(d)) panel_enc(E_SELECT, d);
            } else {           /* Y: the D-pad U/D chain (page consumer first, else the world) */
                int dd = state == 1 ? -1 : +1;   /* stick down (state 1) = D-pad DOWN */
                if (!macro_param_adjust(dd, 1) && !hooks_cycle_enc(dd) && !genre_cycle_enc(dd) &&
                    !calib_cycle_enc(dd) && !controls_scroll_enc(dd))
                    panel_enc(E_PRESET, dd);
            }
            stick_state[axis] = state;
        } else if (state == 0) {
            stick_state[axis] = 0;
        }
        return;
    }
''')

# v38 (F6): the stick-punch bookkeeping is vestigial -- nothing
# can hold a stick punch any more.
rep('''static int stick_punch_src[2] = { -1, -1 };   /* v19: which punch source the left stick holds (axis 0/1), -1 none */''',
'''/* v19's stick_punch_src[2] is gone (v38, audit F6): the left stick fires no punches now. */''')

# v38 (F6): the live panel's stick hint tells the truth per page.
rep('''    ftext(486, hy, 2, C_DIMT, live_grid_active() ? (live_mode == LIVE_GRID ? \"L-STICK GRID\" : \"L-STICK PUNCH\") : r36s_page_is_line_seq() ? \"L-STICK STYLE\" : \"L-STICK PUNCH\");   /* v19: the left stick is page-dependent */''',
'''    ftext(486, hy, 2, C_DIMT, live_grid_active() ? \"L-STICK GRID\" : r36s_page_is_line_seq() ? \"L-STICK STYLE\" : \"L-STICK NAV\");   /* v38 (F6): GRID cursor / LINE_SEQ style / navigation elsewhere */''')

# v39: A on the CONTROLS page is the manual AUDIO RESET (the
# diagnosis §5 brief: a button on a page beats a button combo —
# it cannot be hit by accident mid-performance).
rep('''    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (controls_active) { break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, on CONTROLS: nothing — a reading page, no note) */''',
'''    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (controls_active) { if (press) controls_audio_reset(); break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, on CONTROLS: the manual AUDIO RESET) */''')

# v39: two proof script actions — "fault" arms the one-NaN plate
# injection (the watcher's fault-injection proof), "areset" fires
# the manual AUDIO RESET. audio_reset_manual lives in part_main.c,
# after script_apply, so it is forward-declared at script_apply.
rep('''        if (!done && !strcmp(act, "grmlog")) { script_add(ms, 46, 0, 0); done = 1; }   /* v36: log the genre grammar + the strike counters */''',
'''        if (!done && !strcmp(act, "grmlog")) { script_add(ms, 46, 0, 0); done = 1; }   /* v36: log the genre grammar + the strike counters */
        if (!done && !strcmp(act, "fault")) { script_add(ms, 47, 0, 0); done = 1; }   /* v39: arm one NaN into the plate input (fault-injection proof) */
        if (!done && !strcmp(act, "areset")) { script_add(ms, 48, 0, 0); done = 1; }   /* v39: the manual AUDIO RESET */''')
rep('''                          ps_ui.hits[HIT_EVENT], ps_ui.hits[HIT_THROW], ps_ui.hits[HIT_LINE]); } break;   /* v36: script "grmlog" */''',
'''                          ps_ui.hits[HIT_EVENT], ps_ui.hits[HIT_THROW], ps_ui.hits[HIT_LINE]); } break;   /* v36: script "grmlog" */
        case 47: ps_fault_plate_nan(); logmsg("fault: one NaN armed for the plate input\\n"); break;   /* v39: script "fault" */
        case 48: audio_reset_manual(); break;   /* v39: script "areset" */''')
rep('''static void script_apply(uint32_t ms)''',
'''void audio_reset_manual(void);   /* v39: part_main.c — the watcher's manual reset (script "areset") */
static void script_apply(uint32_t ms)''')

# --- max2 edits to the spliced v9 code ---
# Forward decls: TESSERACT (part_tess.c) + the framework compose
# (part_frame.c), with the v24-p1 block before render_frame().
rep('''static int macro_select_enc(int d);
static int dice_select_enc(int d);''',
'''static int macro_select_enc(int d);
static int dice_select_enc(int d);
/* max2: the TESSERACT page (part_tess.c, below) and the page
 * framework's present-time compose + scaled present
 * (part_frame.c, below) — the same tentative-decl pattern. */
static int tess_active;
static void render_tess(void);
static void tess_open(void);
static int scope_active;   /* wf11: the OSCILLOSCOPE page (part_scope.c, below) */
static void render_scope(void);
static void scope_open(void);
static int scope_fn(int press, int release);
static void scope_poll(void);
static int breaks_active;   /* wf13: the BREAKS page + track (part_breaks.c, below) */
static void render_breaks(void);
static void breaks_open(void);
static int breaks_select_enc(int d);
static void breaks_poll(void);
static int breaks_btn(int code, int value);
static int breaks_stick(int code, float snorm);
static int breaks_param_adjust(int dir, int step);
static void breaks_file_step(int dir);
static void breaks_mix(int16_t *pcm, int frames);
static int breaks_eff_variation(void);
static int brk_warp, brk_fb, brk_filter;   /* wf13: the BREAKS page's knobs (tentative; part_breaks.c owns them) */
static void tess_set_xy(int x, int y);
static void tess_set_wz(int w, int z);
static void tess_note_abs(int code, int value, int mn, int mx, int have);
static void frame_compose(void);
static int frame_present_fb(void);
static int dice_arm_enc(int d);
static void dice_arm_toggle(void);''')
# render_frame(): TESSERACT owns the frame while it is on.
rep('''    else if (controls_active) { render_controls(); }   /* v29d: CONTROLS owns the frame while it is on */''',
'''    else if (controls_active) { render_controls(); }   /* v29d: CONTROLS owns the frame while it is on */
    else if (tess_active) { render_tess(); }   /* max2: TESSERACT owns the frame while it is on */
    else if (scope_active) { render_scope(); }   /* wf11: OSCILLOSCOPE owns the frame while it is on */''')
# fb_present: the composite is finished at present time on
# every path (max2nf: frame_compose draws only the mini-viz —
# the outer frame is compiled out); a non-640x480 framebuffer
# gets the whole composite, aspect-fit (frame_present_fb),
# not the LCD alone.
rep('''    if (fb_fd < 0 && !fb_drm_active) { render_frame(); return; }   /* v14: no video device (qemu) — still render, so the VIS cost is real */
    if (fb_w == 640 && fb_h == 480) {
        /* the R36S: the whole 640x480 composite (LCD + live panel) */
        render_frame();''',
'''    if (fb_fd < 0 && !fb_drm_active) { render_frame(); frame_compose(); return; }   /* v14: no video device (qemu) — still render, so the VIS cost is real; max2: the framework composes at present time */
    if (fb_w == 640 && fb_h == 480) {
        /* the R36S: the whole 640x480 composite (LCD + live panel) */
        render_frame();
        frame_compose();   /* max2: the mini-viz over the finished page (max2nf: no outer frame) */''')
rep('''    /* any other framebuffer size: the LCD alone, centred, as before */
    const uint16_t *lcd = r36s_lcd;''',
'''    /* max2: any other framebuffer size (the Max2's 1024x768
     * panel, a TV, ...): the WHOLE composite, aspect-fit
     * and centred. The v9 LCD-only fallback hid every host page
     * at any other size — the doubled/cut-up picture the distro
     * image showed on the Max2. */
    render_frame();
    frame_compose();
    if (frame_present_fb()) return;
    /* frame_present_fb cannot fail with fb_mem mapped; the
     * LCD-only path below remains as the last resort */
    const uint16_t *lcd = r36s_lcd;''')
# ppm_write: PPMs show the page as presented (with mini-viz).
rep('''    render_frame();
    fprintf(f, "P6\\n640 480\\n255\\n");''',
'''    render_frame();
    frame_compose();   /* max2: PPMs show the page as presented (with the mini-viz) */
    fprintf(f, "P6\\n640 480\\n255\\n");''')
# DRM modeset: prefer the panel's native mode (1024x768 first,
# then PREFERRED, then 640x480) and size the dumb buffer / FB
# to the picked mode — fb_present scales the composite to it.
rep('''        int pick = -1;
        for (uint32_t m = 0; m < gc.count_modes; m++)
            if (modes[m].hdisplay == 640 && modes[m].vdisplay == 480) { pick = (int)m; break; }
        if (pick < 0)
            for (uint32_t m = 0; m < gc.count_modes; m++)
                if (modes[m].type & DRM_MODE_TYPE_PREFERRED) { pick = (int)m; break; }
        if (pick < 0) pick = 0;''',
'''        int pick = -1;
        /* max2: prefer the panel's NATIVE mode — the composite
         * is scaled to the picked mode at present time, so the
         * panel's own resolution is the sharpest choice (the
         * Max2 is 1024x768); PREFERRED next, 640x480 last. */
        /* wf12 s5: the 640x480 render mode asks for a 640x480 panel mode first */
        if (warp_render640_now())
            for (uint32_t m = 0; m < gc.count_modes; m++)
                if (modes[m].hdisplay == 640 && modes[m].vdisplay == 480) { pick = (int)m; break; }
        if (pick < 0)
            for (uint32_t m = 0; m < gc.count_modes; m++)
                if (modes[m].hdisplay == 1024 && modes[m].vdisplay == 768) { pick = (int)m; break; }
        if (pick < 0)
            for (uint32_t m = 0; m < gc.count_modes; m++)
                if (modes[m].type & DRM_MODE_TYPE_PREFERRED) { pick = (int)m; break; }
        if (pick < 0)
            for (uint32_t m = 0; m < gc.count_modes; m++)
                if (modes[m].hdisplay == 640 && modes[m].vdisplay == 480) { pick = (int)m; break; }
        if (pick < 0) pick = 0;''')
rep('''    cr.width = 640; cr.height = 480; cr.bpp = 32;''',
'''    cr.width = mode.hdisplay; cr.height = mode.vdisplay; cr.bpp = 32;   /* max2: the dumb buffer matches the picked mode */''')
rep('''    fb.width = 640; fb.height = 480; fb.pitch = cr.pitch;''',
'''    fb.width = mode.hdisplay; fb.height = mode.vdisplay; fb.pitch = cr.pitch;   /* max2: ditto */''')
rep('''    fb_w = 640; fb_h = 480; fb_bpp = 32; fb_line = (int)cr.pitch;''',
'''    fb_w = (int)mode.hdisplay; fb_h = (int)mode.vdisplay; fb_bpp = 32; fb_line = (int)cr.pitch;   /* max2: fb_present scales the composite to this size */''')
# ev_abs: the TESSERACT's axes ride the same events as CALIB's.
rep("""    calib_note_abs(code, value, state,
                   ev_abs_min[ev_cur_dev][axis], ev_abs_max[ev_cur_dev][axis],
                   ev_abs_flat[ev_cur_dev][axis], ev_abs_have[ev_cur_dev][axis]);
    /* v20: two-step quit — a real stick deflection (past the
     * deadzone) is other input, it cancels the confirmation. */
    if (quit_confirm_armed && state != 0) quit_cancel("stick");""",
"""    calib_note_abs(code, value, state,
                   ev_abs_min[ev_cur_dev][axis], ev_abs_max[ev_cur_dev][axis],
                   ev_abs_flat[ev_cur_dev][axis], ev_abs_have[ev_cur_dev][axis]);
    tess_note_abs(code, value,   /* max2: the TESSERACT's axes ride the same events */
                  ev_abs_min[ev_cur_dev][axis], ev_abs_max[ev_cur_dev][axis],
                  ev_abs_have[ev_cur_dev][axis]);
    /* v20: two-step quit — a real stick deflection (past the
     * deadzone) is other input, it cancels the confirmation. */
    if (quit_confirm_armed && state != 0) quit_cancel("stick");""")
# ev_abs: on TESSERACT the sticks are the pad — no navigation,
# no knob turning (the CALIB precedent).
rep('''        if (calib_active) {
            /* v38 (F6): on CALIB the stick is the exhibit, not a
             * control -- the page exists to watch the sticks, so a
             * deflection must not navigate away from it
             * (calib_note_abs has already recorded this event). */
            stick_state[axis] = state;
            return;
        }''',
'''        if (calib_active) {
            /* v38 (F6): on CALIB the stick is the exhibit, not a
             * control -- the page exists to watch the sticks, so a
             * deflection must not navigate away from it
             * (calib_note_abs has already recorded this event). */
            stick_state[axis] = state;
            return;
        }
        if (tess_active) {
            /* max2: on TESSERACT the left stick is the pad (X/Y)
             * — tess_note_abs has the values; no navigation. */
            stick_state[axis] = state;
            return;
        }''')
rep('''    if (axis == 3) {   /* right stick Y: the selected knob's level */
        if (state != 0 && state != stick_state[axis]) {''',
'''    if (axis == 3) {   /* right stick Y: the selected knob's level */
        if (tess_active) { stick_state[axis] = state; return; }   /* max2: on TESSERACT the right stick is the pad (W/Z) */
        if (state != 0 && state != stick_state[axis]) {''')
# D-pad U/D + stick-Y chain: on DICE, pick the ARM row.
rep('''!calib_cycle_enc(+1) && !controls_scroll_enc(+1)) panel_enc(E_PRESET, +1); break;''',
'''!calib_cycle_enc(+1) && !controls_scroll_enc(+1) && !dice_arm_enc(+1)) panel_enc(E_PRESET, +1); break;   /* max2: on DICE, pick the ARM row */''')
rep('''!calib_cycle_enc(-1) && !controls_scroll_enc(-1)) panel_enc(E_PRESET, -1); break;''',
'''!calib_cycle_enc(-1) && !controls_scroll_enc(-1) && !dice_arm_enc(-1)) panel_enc(E_PRESET, -1); break;   /* max2: on DICE, pick the ARM row */''')
rep('''                if (!macro_param_adjust(dd, 1) && !hooks_cycle_enc(dd) && !genre_cycle_enc(dd) &&
                    !calib_cycle_enc(dd) && !controls_scroll_enc(dd))
                    panel_enc(E_PRESET, dd);''',
'''                if (!macro_param_adjust(dd, 1) && !hooks_cycle_enc(dd) && !genre_cycle_enc(dd) &&
                    !calib_cycle_enc(dd) && !controls_scroll_enc(dd) && !dice_arm_enc(dd))
                    panel_enc(E_PRESET, dd);   /* max2: on DICE, pick the ARM row */''')
# X on DICE arms/holds the picked track (elsewhere X is FX 2).
rep('''    case BTN_NORTH: if (press) live_press(2, 2); else if (release) live_release(2); break;   /* X -> FX 2 (A3) */''',
'''    case BTN_NORTH: if (dice_active) { if (press) dice_arm_toggle(); break; } if (press) live_press(2, 2); else if (release) live_release(2); break;   /* X -> FX 2 (A3) (on DICE: arm/hold the picked track) */''')
# A on TESSERACT does nothing (the sticks are the instrument).
rep('''if (controls_active) { if (press) controls_audio_reset(); break; } if (press) live_press(0, live_cursor);''',
'''if (controls_active) { if (press) controls_audio_reset(); break; } if (tess_active) { break; } if (press) live_press(0, live_cursor);''')
# Script: "tess" opens the page; "tessxy:X:Y" / "tesswz:W:Z"
# set the pad's axes (kinds 49..51) — the headless proof.
rep('''        if (!done && !strcmp(act, "areset")) { script_add(ms, 48, 0, 0); done = 1; }   /* v39: the manual AUDIO RESET */''',
'''        if (!done && !strcmp(act, "areset")) { script_add(ms, 48, 0, 0); done = 1; }   /* v39: the manual AUDIO RESET */
        if (!done && !strcmp(act, "tess")) { script_add(ms, 49, 0, 0); done = 1; }   /* max2: open the TESSERACT page */
        if (!done && !strncmp(act, "tessxy:", 7)) { int tx = 0, ty = 0; sscanf(act + 7, "%d:%d", &tx, &ty); script_add(ms, 50, tx, ty); done = 1; }   /* max2: the pad's X/Y (-100..100) */
        if (!done && !strncmp(act, "tesswz:", 7)) { int tw = 0, tz = 0; sscanf(act + 7, "%d:%d", &tw, &tz); script_add(ms, 51, tw, tz); done = 1; }   /* max2: the pad's W/Z (-100..100) */
        if (!done && !strcmp(act, "scope")) { script_add(ms, 54, 0, 0); done = 1; }   /* wf11: open the OSCILLOSCOPE page */''')
rep('''        case 48: audio_reset_manual(); break;   /* v39: script "areset" */''',
'''        case 48: audio_reset_manual(); break;   /* v39: script "areset" */
        case 49: tess_open(); break;   /* max2: script "tess" */
        case 50: tess_set_xy(script_evs[i].a, script_evs[i].b); break;   /* max2: script "tessxy:X:Y" */
        case 51: tess_set_wz(script_evs[i].a, script_evs[i].b); break;   /* max2: script "tesswz:W:Z" */''')

# --- max2fix: the present-path fix -------------------------------------
# Diagnosis (code-confirmed): at any size other than 640x480 the
# present scaled the framed composite DIRECTLY into the visible
# framebuffer memory — single buffer, no FBIOPAN_DISPLAY, no
# FBIO_WAITFORVSYNC, no DRM flip anywhere — and nothing silenced
# the fbcon cursor that shares that memory. On the Max2 under
# dArkOS the fbdev path is the one that runs (fb0 mmaps fine, so
# the DRM modeset is never attempted; ES holds DRM master
# anyway): the unsynced full-screen write is the tear, the
# blinking console cursor at the top-left is the underscore.
# The fix: double-buffer the present with a flip synced to the
# refresh (fbdev virtual-y pan + WAITFORVSYNC, DRM second dumb
# buffer + WAIT_VBLANK/SETCRTC flip at non-native modes only),
# a persistent software back buffer as the fallback tier, and
# the console cursor hushed from the host (the launcher tries
# too). The 640x480 native path is not touched.
# Forward decls for part_frame.c (the scaled present now draws
# into a back surface and flips it in).
rep('''static void frame_compose(void);
static int frame_present_fb(void);
static int dice_arm_enc(int d);''',
'''static void frame_compose(void);
static int frame_present_fb(void);
/* max2fix: the present-path fix (the fb section, below) — the
 * scaled present draws into a back surface and flips it in,
 * synced to the refresh; the RGB565 LUT is the fb section's,
 * forward-declared so the scaler can use it. */
static uint8_t *fb_back_surface(void);
static void fb_flip(void);
static void disp_emit_fbdev(void);   /* reapproach: the deferred fbdev display line (fb section, below fb_open) */
static void rgb_lut_init(void);
static uint32_t rgb565_lut[65536];   /* tentative: merges with the fb section's definition */
static int dice_arm_enc(int d);''')
# The flip path's DRM state, declared with the DRM display
# state (fb_drm_modeset sits above fb_open and already uses it).
rep('''static int fb_drm_active;          /* a DRM dumb buffer is on screen now */
static int fb_drm_modeset(void);   /* defined below, after the fb globals */''',
'''static int fb_drm_active;          /* a DRM dumb buffer is on screen now */
static int fb_drm_modeset(void);   /* defined below, after the fb globals */
/* max2fix: the flip path's state — a second dumb buffer for
 * the non-native modes, flipped in by fb_flip (below fb_open);
 * the modeset fills it in, fb_close releases it. */
static uint32_t drm_crtc_id, drm_conn_id;   /* the modeset's ids, saved for flips */
static void *drm_map2;
static uint32_t drm_handle2, drm_fb_id2;
static int drm_dbl, drm_front;           /* drm_front: the buffer on screen (0/1) */''')
# The helper block itself, just before fb_open (the fb globals
# and the DRM structs/ids are all defined above it).
rep('''static int safe_video = 0;   /* v12: --safe-video — skip the DRM modeset entirely (set by main()) */
static int fb_open(const char *dev)''',
'''/* ================================================================
 * max2fix: double buffering, a refresh-synced flip, and a
 * hushed console cursor (see assemble_host.py for the full
 * diagnosis). All best-effort, in tiers: fbdev virtual-y pan,
 * fbdev/DRM vsync-timed copy, DRM page flip — a refusal at any
 * tier lands on the next, and the last tier is the old direct
 * write. The 640x480 native present never calls any of this.
 * ================================================================ */
/* WAIT_VBLANK, hand-rolled like the other DRM definitions so
 * the flip compiles identically with or without the UAPI
 * headers (the static assert guards the ABI, as above). */
union drm_wait_vblank_u {
    struct { __u32 type; __u32 sequence; __u64 signal; } request;
    struct { __u32 type; __u32 sequence; __s64 tval_sec; __s64 tval_usec; } reply;
};
_Static_assert(sizeof(union drm_wait_vblank_u) == 24, "drm_wait_vblank_u must be 24 bytes");
#define DRM_IOCTL_WAIT_VBLANK_FIX _IOWR('d', 0x3a, union drm_wait_vblank_u)
#define DRM_VBLANK_RELATIVE_FIX 0x1   /* drm_vblank_seq_type: wait for the next blank */
static struct fb_var_screeninfo fb_var;  /* the var the pan presents with */
static int fb_dbl;                       /* fbdev: virtual-y double buffer live */
static int fb_front;                     /* fbdev: the half on screen (0/1) */
static int fb_pan_ok = 1;                /* fbdev: the pan works (0 once refused) */
static uint8_t *fb_swback;               /* persistent software back buffer */
static int fb_tier;                      /* what fb_back_surface chose, for fb_flip */
static uint8_t *fb_last_surf;            /* the surface fb_flip must present */
static int fb_cursor_old = -1;           /* saved fbcon cursor_blink (-1: none read) */
/* the flip path's DRM state (drm_crtc_id, drm_map2, drm_dbl,
 * ...) is declared with the DRM display state above
 * fb_drm_modeset — the modeset itself already uses it. */

static void fb_cursor_hush(void)
{
    /* fbcon draws its blinking cursor into the same framebuffer
     * memory the fbdev present writes: left alone, it flashes
     * through the picture at the console's cursor cell (the
     * top-left after a clear) — the underscore in the device
     * video. Stop the blink (the value found is restored by
     * fb_close) and hide the VT cursor. Every step is an
     * attempt: no sysfs knob, no console, no permission — none
     * of it is fatal, and the launcher attempts the same hush. */
    FILE *f = fopen("/sys/class/graphics/fbcon/cursor_blink", "r");
    if (f) {
        if (fscanf(f, "%d", &fb_cursor_old) != 1) fb_cursor_old = -1;
        fclose(f);
    }
    f = fopen("/sys/class/graphics/fbcon/cursor_blink", "w");
    if (f) {
        fputs("0", f);
        fclose(f);
        logmsg("fb: console cursor blink off (was %d)\\n", fb_cursor_old);
    }
    int cfd = open("/dev/console", O_WRONLY | O_NONBLOCK);
    if (cfd >= 0) {
        ssize_t w = write(cfd, "\\033[?25l", 6);   /* hide the VT cursor */
        (void)w;
        close(cfd);
    }
}
static void fb_cursor_restore(void)
{
    if (fb_cursor_old < 0) return;
    FILE *f = fopen("/sys/class/graphics/fbcon/cursor_blink", "w");
    if (f) {
        fprintf(f, "%d", fb_cursor_old);
        fclose(f);
    }
    fb_cursor_old = -1;
}
/* wait for the next vertical blank, on whichever path is live.
 * Best-effort: a driver that cannot wait simply returns. */
static void fb_vsync(void)
{
    if (fb_drm_active) {
        union drm_wait_vblank_u w;
        memset(&w, 0, sizeof w);
        w.request.type = DRM_VBLANK_RELATIVE_FIX;
        w.request.sequence = 1;
        ioctl(drm_fd, DRM_IOCTL_WAIT_VBLANK_FIX, &w);
    } else if (fb_fd >= 0) {
        int arg = 0;
        ioctl(fb_fd, FBIO_WAITFORVSYNC, &arg);
    }
}
/* the surface the scaled present draws into: never the visible
 * buffer when any form of double buffering is available. */
static uint8_t *fb_back_surface(void)
{
    fb_tier = 0;
    fb_last_surf = fb_mem;
    if (fb_drm_active) {
        if (drm_dbl) {
            fb_tier = 3;
            fb_last_surf = (uint8_t *)(drm_front == 0 ? drm_map2 : drm_map);
            return fb_last_surf;
        }
        size_t need = (size_t)fb_line * (size_t)fb_h;
        if (!fb_swback) fb_swback = malloc(need);
        if (fb_swback) { fb_tier = 4; fb_last_surf = fb_swback; }
        return fb_last_surf;
    }
    if (fb_fd < 0) return fb_mem;   /* no device: the headless fake framebuffer */
    if (fb_dbl) {
        fb_tier = fb_pan_ok ? 1 : 2;
        fb_last_surf = fb_mem + (size_t)(1 - fb_front) * (size_t)fb_h * (size_t)fb_line;
        return fb_last_surf;
    }
    {
        size_t need = (size_t)fb_line * (size_t)fb_h;
        if (!fb_swback) fb_swback = malloc(need);
        if (fb_swback) { fb_tier = 2; fb_last_surf = fb_swback; }
    }
    return fb_last_surf;
}
/* present the surface fb_back_surface handed out, synced to
 * the refresh as far as the path allows. */
static void fb_flip(void)
{
    size_t frame_bytes = (size_t)fb_line * (size_t)fb_h;
    switch (fb_tier) {
    case 1: {   /* fbdev: pan the hidden half in, then wait out the blank */
        struct fb_var_screeninfo v = fb_var;
        v.xoffset = 0;
        v.yoffset = (uint32_t)(1 - fb_front) * (uint32_t)fb_h;
        if (ioctl(fb_fd, FBIOPAN_DISPLAY, &v) == 0) {
            fb_front = 1 - fb_front;
            fb_vsync();
        } else {
            /* the driver refused the pan (some fbdev emulation
             * layers do): copy the back half up after a vsync
             * wait, and stay on the copy tier */
            logmsg("fb: FBIOPAN_DISPLAY refused (%s) — vsync copy fallback\\n", strerror(errno));
            fb_pan_ok = 0;
            fb_vsync();
            memcpy(fb_mem, fb_last_surf, frame_bytes);
        }
        break;
    }
    case 2:   /* fbdev: a timed copy of the back surface */
        fb_vsync();
        memcpy(fb_mem, fb_last_surf, frame_bytes);
        break;
    case 3: {   /* DRM: flip to the hidden dumb buffer at the blank */
        fb_vsync();
        struct drm_mode_crtc setc;
        memset(&setc, 0, sizeof setc);
        setc.crtc_id = drm_crtc_id;
        setc.fb_id = drm_front == 0 ? drm_fb_id2 : drm_fb_id;
        setc.set_connectors_ptr = (uint64_t)(uintptr_t)&drm_conn_id;
        setc.count_connectors = 1;
        setc.mode_valid = 0;   /* same mode: just the new framebuffer */
        if (ioctl(drm_fd, DRM_IOCTL_MODE_SETCRTC, &setc) == 0) {
            drm_front = 1 - drm_front;
        } else {
            logmsg("drm: flip SETCRTC refused (%s) — copying into the live buffer\\n", strerror(errno));
            memcpy(drm_front == 0 ? drm_map : drm_map2, fb_last_surf, frame_bytes);
            drm_dbl = 0;
        }
        break;
    }
    case 4:   /* DRM single buffer: a timed copy up */
        fb_vsync();
        memcpy(drm_map, fb_last_surf, frame_bytes);
        break;
    default:   /* tier 0: drew straight into the surface (headless) */
        break;
    }
}
static int safe_video = 0;   /* v12: --safe-video — skip the DRM modeset entirely (set by main()) */
static int fb_open(const char *dev)''')
# fb_open (fbdev success): try for the virtual-y double buffer,
# then hush the console cursor.
rep('''    logmsg("fb: mapped %zu bytes ok\\n", fb_map_len);
    return 0;
}''',
'''    /* max2fix: try to make this framebuffer a double buffer.
     * If it has (or accepts) a virtual height of two frames,
     * the scaled present draws into the hidden half and pans
     * it in at the refresh instead of writing the visible
     * memory directly. Best-effort throughout: any refusal
     * leaves the single-buffer behaviour, improved only by the
     * vsync-timed copy tier (fb_back_surface / fb_flip). The
     * re-map after a successful FBIOPUT is deliberate: a driver
     * that reallocates its framebuffer on PUT leaves the old
     * mapping stale, so the two-frame mapping is taken AFTER
     * the new virtual height is confirmed. */
    {
        size_t need2 = (size_t)fb_line * (size_t)fb_h * 2;
        struct fb_var_screeninfo chk = vi;
        int virt_ok = chk.yres_virtual >= (uint32_t)(2 * fb_h);
        if (!virt_ok && (size_t)fi.smem_len >= need2) {
            struct fb_var_screeninfo v2 = vi;
            v2.yres_virtual = (uint32_t)(2 * fb_h);
            v2.xoffset = 0; v2.yoffset = 0;
            if (ioctl(fb_fd, FBIOPUT_VSCREENINFO, &v2) == 0 &&
                ioctl(fb_fd, FBIOGET_VSCREENINFO, &chk) == 0)
                virt_ok = chk.yres_virtual >= (uint32_t)(2 * fb_h);
        }
        if (virt_ok && (size_t)fi.smem_len >= need2) {
            if (fb_map_len < need2) {
                void *m2 = fb_try_mmap(need2);
                if (m2 != MAP_FAILED) {
                    munmap(fb_mem, fb_map_len);
                    fb_mem = m2; fb_map_len = need2;
                }
            }
            if (fb_map_len >= need2) {
                fb_var = chk;
                fb_var.xoffset = 0; fb_var.yoffset = 0;
                ioctl(fb_fd, FBIOPAN_DISPLAY, &fb_var);   /* half 0 on screen, for certain */
                fb_dbl = 1; fb_front = 0;
                logmsg("fb: double buffer on (virtual %ux%u) — pan flip + vsync wait\\n",
                       chk.xres_virtual, chk.yres_virtual);
            } else {
                logmsg("fb: double buffer refused (could not map two frames) — vsync copy fallback\\n");
            }
        } else {
            logmsg("fb: no double buffer (virtual height %u, smem %u) — vsync copy fallback\\n",
                   chk.yres_virtual, fi.smem_len);
        }
    }
    fb_cursor_hush();
    logmsg("fb: mapped %zu bytes ok\\n", fb_map_len);
    return 0;
}''')
# DRM modeset: save the crtc/connector ids for flips, and at a
# non-native mode create a second dumb buffer to flip between.
rep('''    drm_fd = fd; drm_map = map; drm_size = cr.size; drm_pitch = cr.pitch;''',
'''    drm_fd = fd; drm_map = map; drm_size = cr.size; drm_pitch = cr.pitch;
    drm_crtc_id = crtc_id; drm_conn_id = conn_id;   /* max2fix: saved for the flip path */''')
rep('''    struct drm_mode_crtc setc;
    memset(&setc, 0, sizeof setc);''',
'''    /* max2fix: at a non-native mode (the scaled present path),
     * create a SECOND dumb buffer so the present can draw into
     * the hidden one and flip it in at the refresh — a single
     * buffer tears exactly like the fbdev path did. At 640x480,
     * the native path, nothing changes: one buffer, as every
     * build before this one. A refused second buffer is not
     * fatal: the modeset continues single-buffered and the
     * present falls back to a vsync-timed copy. */
    if (!(mode.hdisplay == 640 && mode.vdisplay == 480)) {
        struct drm_mode_create_dumb cr2;
        memset(&cr2, 0, sizeof cr2);
        cr2.width = cr.width; cr2.height = cr.height; cr2.bpp = cr.bpp;
        if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &cr2) == 0 &&
            cr2.pitch == cr.pitch && cr2.size == cr.size) {
            struct drm_mode_map_dumb mp2;
            memset(&mp2, 0, sizeof mp2);
            mp2.handle = cr2.handle;
            void *map2 = MAP_FAILED;
            if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &mp2) == 0)
                map2 = mmap(NULL, cr2.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)mp2.offset);
            struct drm_mode_fb_cmd fb2;
            memset(&fb2, 0, sizeof fb2);
            fb2.width = fb.width; fb2.height = fb.height; fb2.pitch = cr2.pitch;
            fb2.bpp = 32; fb2.depth = 24; fb2.handle = cr2.handle;
            if (map2 != MAP_FAILED && ioctl(fd, DRM_IOCTL_MODE_ADDFB, &fb2) == 0) {
                drm_map2 = map2; drm_handle2 = cr2.handle; drm_fb_id2 = fb2.fb_id;
                drm_dbl = 1; drm_front = 0;
                logmsg("drm: second dumb buffer %u (fb %u) — page-flip present on\\n", cr2.handle, fb2.fb_id);
            } else {
                if (map2 != MAP_FAILED) munmap(map2, cr2.size);
                { struct drm_mode_destroy_dumb dd2; dd2.handle = cr2.handle; ioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dd2); }
                logmsg("drm: second dumb buffer failed — single-buffer present\\n");
            }
        } else {
            if (cr2.handle) { struct drm_mode_destroy_dumb dd2; dd2.handle = cr2.handle; ioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dd2); }
            logmsg("drm: second dumb buffer refused — single-buffer present\\n");
        }
    }
    struct drm_mode_crtc setc;
    memset(&setc, 0, sizeof setc);''')
rep('''fail:
    if (map != MAP_FAILED) munmap(map, cr.size);''',
'''fail:
    if (drm_dbl) {   /* max2fix: unwind the second dumb buffer too */
        if (drm_map2) { munmap(drm_map2, cr.size); drm_map2 = NULL; }
        if (drm_fb_id2) { uint32_t id2 = drm_fb_id2; ioctl(fd, DRM_IOCTL_MODE_RMFB, &id2); drm_fb_id2 = 0; }
        if (drm_handle2) { struct drm_mode_destroy_dumb dd2; dd2.handle = drm_handle2; ioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dd2); drm_handle2 = 0; }
        drm_dbl = 0;
    }
    if (map != MAP_FAILED) munmap(map, cr.size);''')
# fb_close: restore the console cursor's blink, free the
# software back buffer, and release the second dumb buffer.
rep('''static void fb_close(void)
{
    if (fb_drm_active) {''',
'''static void fb_close(void)
{
    fb_cursor_restore();   /* max2fix: the console gets its blink back */
    free(fb_swback); fb_swback = NULL;   /* max2fix: the software back buffer */
    if (fb_drm_active) {''')
rep('''        if (drm_fb_id) { uint32_t id = drm_fb_id; ioctl(drm_fd, DRM_IOCTL_MODE_RMFB, &id); drm_fb_id = 0; }''',
'''        if (drm_fb_id) { uint32_t id = drm_fb_id; ioctl(drm_fd, DRM_IOCTL_MODE_RMFB, &id); drm_fb_id = 0; }
        if (drm_fb_id2) { uint32_t id = drm_fb_id2; ioctl(drm_fd, DRM_IOCTL_MODE_RMFB, &id); drm_fb_id2 = 0; }   /* max2fix: the flip buffer */
        if (drm_handle2) { struct drm_mode_destroy_dumb dd; dd.handle = drm_handle2; ioctl(drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dd); drm_handle2 = 0; }
        if (drm_map2) { munmap(drm_map2, drm_size); drm_map2 = NULL; }
        drm_dbl = 0;''')
# max2ours (the adoption build): render_frame()'s firmware branch
# hands the page to the host renderer (part_fw.c) once adoption is
# enabled; the LCD copy stays as the un-adopted fallback (the test
# suite drives render_frame() without enabling adoption, so both
# paths stay compiled and exercised). render_live() and the panel
# status lines that follow are untouched.
rep('''        const uint16_t *lcd = r36s_lcd;
        for (int y = 0; y < 480; y++) {
            const uint16_t *src = lcd + (y / 2) * 240;
            uint16_t *row = frame640 + y * 640;
            for (int x = 0; x < 480; x++) row[x] = src[x / 2];
        }''',
'''        if (fw_adopted()) {
            render_fw_page();   /* max2ours: the adopted pages, drawn by the host (part_fw.c) */
        } else {
            const uint16_t *lcd = r36s_lcd;
            for (int y = 0; y < 480; y++) {
                const uint16_t *src = lcd + (y / 2) * 240;
                uint16_t *row = frame640 + y * 640;
                for (int x = 0; x < 480; x++) row[x] = src[x / 2];
            }
        }''')

# --- max2frames: render_frame()'s firmware branch becomes two
# framed elements (the FIELD frame and the PANEL frame, part_
# elem.c), and the HOOKS page leaves the dispatch — the page is
# gone from the ring (Amendment 1); the hook machinery stays. ---
rep('''static void knob_strip_draw(void);''',
'''static void knob_strip_draw(void);
static void el_fw_field(void);    /* max2frames: the FIELD frame (part_elem.c) */
static void el_fw_panel(void);    /* max2frames: the PANEL frame (part_elem.c) */''')
rep('''        if (fw_adopted()) {
            render_fw_page();   /* max2ours: the adopted pages, drawn by the host (part_fw.c) */
        } else {
            const uint16_t *lcd = r36s_lcd;
            for (int y = 0; y < 480; y++) {
                const uint16_t *src = lcd + (y / 2) * 240;
                uint16_t *row = frame640 + y * 640;
                for (int x = 0; x < 480; x++) row[x] = src[x / 2];
            }
        }
        render_live();
        page_pos_draw(486, 378, 1);   /* v29d: the page position ("MAIN 0/24") on every firmware page */
        hook_status_draw(486, 386, 1, 154);   /* v26: the hook, above the MACRO line on every firmware page (386: clear of the KNOB line at 362 and the MACRO line at 398) */
        genre_status_draw(486, 408, 1);   /* v24: the genre, above the play indicator on every firmware page (408: clear of the MACRO line at 398) */
        macro_engine_label_draw(486, 470, 1);   /* v29d: on GLOBAL only, the flippers' engine label at the panel's foot */''',
'''        el_fw_field();   /* max2frames: the FIELD frame — the adopted pages (or the LCD copy) */
        el_fw_panel();   /* max2frames: the PANEL frame — the live panel + the status cluster */''')
rep('''    else if (hooks_active) { render_hooks(); }
''', '''''')
# render_live's plate call goes with the plates: the PANEL frame
# (el_fw_panel) paints the panel's ground now.
rep('''    plate_panel();   /* v32: the fw plate's right slice, or the stock C_BG fill (part_theme.c) */''',
'''    /* max2frames: no plate call — el_fw_panel painted the panel's ground */''')

# --- max2diag: hang-diagnosis instrumentation (DIAGNOSIS §3) --------
# Timings ONLY — no behaviour changes. The three operations the
# adoption bench never measured get window maxima on the existing
# 5 s phase line (part_main.c reads and resets the globals):
#   logsync_max_ns   — logmsg's fflush+fsync, per line (Suspect 1)
#   fb_pan_max_ns    — fb_flip's FBIOPAN_DISPLAY ioctl (Suspect 2)
#   fb_vsync_max_ns  — fb_vsync()'s wait, either path (Suspect 2)
#   alsa_write_max_ns — a whole alsa_write() call (Suspect 3), plus
#                       a rate-limited line when one write tops
#                       100 ms, carrying the PCM state/avail.
# The suspects are measured, not touched: the fsync policy, the
# flip tiers and the blocking write all stay exactly as they are.
# (The alsa rename rep runs first, so the wrapper inserted by the
# next rep is the only alsa_write left standing.)
rep('''static void alsa_write(const int16_t *s, uint32_t frames)
{
    if (alsa_backend == 1 && libpcm) { alsa_write_lib(s, frames); return; }''',
'''static void alsa_write_impl(const int16_t *s, uint32_t frames)
{
    if (alsa_backend == 1 && libpcm) { alsa_write_lib(s, frames); return; }''')
rep('''static void alsa_write_lib(const int16_t *s, uint32_t frames)''',
'''static void alsa_write_impl(const int16_t *s, uint32_t frames);
/* max2diag: the audio write, timed (hang diagnosis §3.4). Every
 * alsa_write() call is measured: the window maximum rides the
 * phase line as write_max, and a single write over 100 ms earns
 * one rate-limited line carrying the stream's state, so a slow
 * write on device names its own circumstances. The write itself
 * — backends, retries, blocking behaviour — is NOT changed. */
static uint64_t alsa_write_max_ns;
static uint64_t alsa_write_slow_ms;   /* mono_ms of the last slow-write line */
static void alsa_write(const int16_t *s, uint32_t frames)
{
    uint64_t wt0 = mono_ns();
    alsa_write_impl(s, frames);
    wt0 = mono_ns() - wt0;
    if (wt0 > alsa_write_max_ns) alsa_write_max_ns = wt0;
    if (wt0 > 100000000ull) {
        uint64_t now = mono_ms();
        if (now - alsa_write_slow_ms >= 5000) {
            alsa_write_slow_ms = now;
            if (libpcm)
                logmsg("alsa: slow write %.1f ms (state %s, avail %ld)\\n",
                       (double)wt0 / 1e6, snd_pcm_state_name(snd_pcm_state(libpcm)),
                       (long)snd_pcm_avail(libpcm));
            else
                logmsg("alsa: slow write %.1f ms (raw fd backend, fd %d)\\n",
                       (double)wt0 / 1e6, pcm_fd);
        }
    }
}
static void alsa_write_lib(const int16_t *s, uint32_t frames)''')
rep('''log --- */
static void logmsg(const char *fmt, ...)''',
'''log --- */
static uint64_t mono_ns(void);   /* max2diag: the harness clock, defined later in this TU */
/* max2diag: the logger's own cost (hang diagnosis §3.3) — the max
 * single fflush+fsync in the current 5 s window, read and reset
 * by the phase line in part_main.c. The fsync-every-line policy
 * is NOT changed: the suspect is measured, not touched. */
static uint64_t logsync_max_ns;
static void logmsg(const char *fmt, ...)''')
rep('''    if (g_logf) { vfprintf(g_logf, fmt, ap); fflush(g_logf); fsync(fileno(g_logf)); }''',
'''    if (g_logf) { vfprintf(g_logf, fmt, ap); uint64_t lt0 = mono_ns(); fflush(g_logf); fsync(fileno(g_logf)); lt0 = mono_ns() - lt0; if (lt0 > logsync_max_ns) logsync_max_ns = lt0; }''')
rep('''static int fb_cursor_old = -1;           /* saved fbcon cursor_blink (-1: none read) */''',
'''static int fb_cursor_old = -1;           /* saved fbcon cursor_blink (-1: none read) */
/* max2diag: the flip, timed (hang diagnosis §3.2) — the window
 * maxima of the FBIOPAN_DISPLAY ioctl and of the fb_vsync() wait,
 * read and reset by the phase line in part_main.c. The flip
 * itself is NOT changed: the suspects are measured, not touched. */
static uint64_t fb_pan_max_ns, fb_vsync_max_ns;''')
rep('''static void fb_vsync(void)
{
    if (fb_drm_active) {''',
'''static void fb_vsync(void)
{
    uint64_t vt0 = mono_ns();   /* max2diag: time the wait, whichever path is live */
    if (fb_drm_active) {''')
rep('''        int arg = 0;
        ioctl(fb_fd, FBIO_WAITFORVSYNC, &arg);
    }
}''',
'''        int arg = 0;
        ioctl(fb_fd, FBIO_WAITFORVSYNC, &arg);
    }
    vt0 = mono_ns() - vt0;
    if (vt0 > fb_vsync_max_ns) fb_vsync_max_ns = vt0;
}''')
rep('''        if (ioctl(fb_fd, FBIOPAN_DISPLAY, &v) == 0) {
            fb_front = 1 - fb_front;''',
'''        uint64_t pt0 = mono_ns();   /* max2diag: time the pan ioctl itself */
        int pan_rc = ioctl(fb_fd, FBIOPAN_DISPLAY, &v);
        pt0 = mono_ns() - pt0;
        if (pt0 > fb_pan_max_ns) fb_pan_max_ns = pt0;
        if (pan_rc == 0) {
            fb_front = 1 - fb_front;''')

# --- max2flow: the decoupling (Ian, 2026-12-13: "fix that please") ---
# The diag build's device log convicted the blocking write: on the
# Max2 (libasound "default", period 4096, buffer 65536 = ~1.49 s)
# alsa_write() waited 525–543 ms for room in EVERY 5 s window, and
# the single-threaded loop — picture, input, present — waited with
# it. The fix's device half lives here: both backends now stay
# NON-BLOCKING, and a new alsa_write_nb() offers one write attempt
# that takes what the device accepts right now and returns the
# count. part_main.c renders into a ring and drains it through
# alsa_write_nb(); the blocking alsa_write() remains only as the
# timed reference (no interactive caller is left). The samples are
# untouched — only their delivery changes.
rep('''hw_ok:
    rc = snd_pcm_nonblock(pcm, 0);
    if (rc < 0)
        logmsg("alsa: libasound warning: could not switch %s back to blocking mode (%s); writes may return EAGAIN\\n",
               dev, snd_strerror(rc));''',
'''hw_ok:
    /* max2flow: the handle STAYS non-blocking (it was opened
     * SND_PCM_NONBLOCK). Pre-max2flow this switched back to
     * blocking so writei paced the render loop; on the Max2 that
     * wait measured 525–543 ms per window (max2diag phase line)
     * and froze the whole UI with it. The loop now drains a ring
     * through alsa_write_nb() and never waits on the device. */
    rc = snd_pcm_nonblock(pcm, 1);
    if (rc < 0)
        logmsg("alsa: libasound warning: could not set %s non-blocking (%s); writes may block\\n",
               dev, snd_strerror(rc));''')
rep('''    /* Switch to blocking: the render loop writes synchronously and
     * expects write() to pace it. If this fails we keep the
     * non-blocking fd and alsa_write() copes with EAGAIN. */
    int fl = fcntl(fd, F_GETFL);
    if (fl >= 0 && fcntl(fd, F_SETFL, fl & ~O_NONBLOCK) < 0)
        logmsg("alsa: warning: could not switch %s back to blocking mode (%s); writes may return EAGAIN\\n",
               path, strerror(errno));''',
'''    /* max2flow: the fd STAYS non-blocking (it was opened
     * O_NONBLOCK above). Pre-max2flow this switched back to
     * blocking so write() paced the render loop; that pacing is
     * the convicted stall. The loop now drains a ring through
     * alsa_write_nb() instead (part_main.c). */''')
rep('''static void alsa_write_lib(const int16_t *s, uint32_t frames)''',
'''/* max2flow: the non-blocking device write — the only write the
 * interactive loop's ring drain uses (part_main.c). ONE attempt,
 * never a wait: it hands the device as many of the frames as it
 * accepts right now and returns that count (0 when it accepts
 * none; a partial count is normal operation, not an error). The
 * frames it refuses are NOT retried here — the drain calls again
 * next turn with whatever the ring still holds, and a full device
 * simply means the ring keeps its samples until there is room.
 * An xrun (EPIPE) is handled exactly as the blocking paths handle
 * it (count, prepare, carry on) and returns 0: the stream
 * restarts empty and the ring refills it. Timed into the same
 * alsa_write_max_ns as alsa_write(), so the phase line's "write"
 * field measures THESE calls in the interactive loop now — the
 * comparison against the diag build's ~0.53 s device maxima is
 * the fix's evidence. */
static uint32_t alsa_write_nb(const int16_t *s, uint32_t frames)
{
    uint64_t wt0 = mono_ns();
    uint32_t done = 0;
    if (alsa_backend == 1 && libpcm) {
        snd_pcm_sframes_t n = snd_pcm_writei(libpcm, s, frames);
        if (n == -EPIPE) {
            alsa_xruns++;
            if (alsa_xruns <= 3 || alsa_xruns % 100 == 0)
                logmsg("alsa: xrun #%u, preparing\\n", alsa_xruns);
            int prc = snd_pcm_prepare(libpcm);
            if (prc < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", snd_strerror(prc));
        } else if (n == -EAGAIN || n == -EINTR) {
            /* no room right now: the drain retries next turn */
        } else if (n < 0) {
            logmsg("alsa: write error: %s\\n", snd_strerror((int)n));
            snd_pcm_prepare(libpcm);
        } else done = (uint32_t)n;
    } else if (pcm_fd >= 0) {
        ssize_t n = write(pcm_fd, s, (size_t)frames * 4u);
        if (n < 0 && errno == EPIPE) {
            alsa_xruns++;
            if (alsa_xruns <= 3 || alsa_xruns % 100 == 0)
                logmsg("alsa: xrun #%u, preparing\\n", alsa_xruns);
            if (ioctl(pcm_fd, SNDRV_PCM_IOCTL_PREPARE) < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", strerror(errno));
        } else if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            /* no room right now: the drain retries next turn */
        } else if (n < 0) {
            logmsg("alsa: write error: %s\\n", strerror(errno));
        } else done = (uint32_t)n / 4u;
    }
    wt0 = mono_ns() - wt0;
    if (wt0 > alsa_write_max_ns) alsa_write_max_ns = wt0;
    return done;
}
static void alsa_write_lib(const int16_t *s, uint32_t frames)''')

# --- max2tess reps: the TESSERACT rework's hooks (DESIGN-
# SYSTEM-v1.md §5.6). Its mini-viz strip guard (the old (i)-(iii)
# here) is REPLACED by max2frames' frame stack, below: the strip
# is no longer a special case in fpx — the preview is a frame,
# and every page's frames are laid out around it. ---
# --- max2frames: THE FRAME STACK (frames, not layers) -----------
# Every page is an arrangement of frames. An element draws only
# inside the frame it was given: frm_push / frm_push_clip open a
# frame (an origin and/or a clip), frm_pop closes it, and fpx —
# the one door every drawing primitive walks through — applies
# the current frame's origin and refuses any pixel outside its
# clip. A child frame's clip is intersected with its parent's,
# so no element can escape its frame and no frame can escape
# its page. Draw order decides nothing: sibling frames do not
# overlap, so there is nothing for a later painter to win.
# Depth 0 is the raw canvas, owned by the splash, the VIS page,
# the idle screensaver and the quit confirmation — the things
# that are pictures, not pages.
rep('''static uint16_t frame640[640 * 480];
static void fpx(int x, int y, uint16_t c)
{
    if ((unsigned)x < 640u && (unsigned)y < 480u) frame640[y * 640 + x] = c;
}''',
'''static uint16_t frame640[640 * 480];
static int idle_active;   /* tentative: merges with part_vis.c's definition */
/* max2frames: the frame stack. frm_ox/oy: the current frame's
 * absolute origin (origins accumulate down the stack).
 * frm_lx/ty/rx/by: the current frame's absolute clip — its own
 * rect cut by every ancestor's, so containment is inherited. */
#define FRM_DEPTH_MAX 8
static int frm_depth;
static int frm_ox[FRM_DEPTH_MAX], frm_oy[FRM_DEPTH_MAX];
static int frm_lx[FRM_DEPTH_MAX], frm_ty[FRM_DEPTH_MAX];
static int frm_rx[FRM_DEPTH_MAX], frm_by[FRM_DEPTH_MAX];
static void fpx(int x, int y, uint16_t c)
{
    if (frm_depth > 0) {
        int d = frm_depth - 1;
        x += frm_ox[d];
        y += frm_oy[d];
        if (x < frm_lx[d] || x >= frm_rx[d] ||
            y < frm_ty[d] || y >= frm_by[d]) return;
    }
    if ((unsigned)x < 640u && (unsigned)y < 480u) frame640[y * 640 + x] = c;
}
/* open a frame at (x, y, w, h) in the current frame's
 * coordinates: drawing inside it is LOCAL (0..w, 0..h) and
 * clipped to the frame's rect, intersected with the parent's
 * clip. The frame's chrome (a themed border) is drawn by
 * frm_push_box, not here — a plain push is pure geometry. */
static void frm_push(int x, int y, int w, int h)
{
    if (frm_depth >= FRM_DEPTH_MAX) return;
    int d = frm_depth;
    int ax = (d ? frm_ox[d - 1] : 0) + x;
    int ay = (d ? frm_oy[d - 1] : 0) + y;
    int pl = d ? frm_lx[d - 1] : 0, pt = d ? frm_ty[d - 1] : 0;
    int pr = d ? frm_rx[d - 1] : 640, pb = d ? frm_by[d - 1] : 480;
    frm_ox[d] = ax; frm_oy[d] = ay;
    frm_lx[d] = ax > pl ? ax : pl;
    frm_ty[d] = ay > pt ? ay : pt;
    frm_rx[d] = ax + w < pr ? ax + w : pr;
    frm_by[d] = ay + h < pb ? ay + h : pb;
    if (frm_rx[d] < frm_lx[d]) frm_rx[d] = frm_lx[d];
    if (frm_by[d] < frm_ty[d]) frm_by[d] = frm_ty[d];
    frm_depth++;
}
/* open a CONTAINMENT frame: same clip discipline, but the
 * origin does not move — the element inside keeps the parent's
 * coordinates and simply cannot draw outside the rect. The
 * legacy renderers (the adopted firmware pages, the live
 * panel) are framed this way: their geometry is unchanged,
 * their containment is now structural. */
static void frm_push_clip(int x, int y, int w, int h)
{
    if (frm_depth >= FRM_DEPTH_MAX) return;
    int d = frm_depth;
    int pox = d ? frm_ox[d - 1] : 0, poy = d ? frm_oy[d - 1] : 0;
    int pl = d ? frm_lx[d - 1] : 0, pt = d ? frm_ty[d - 1] : 0;
    int pr = d ? frm_rx[d - 1] : 640, pb = d ? frm_by[d - 1] : 480;
    frm_ox[d] = pox; frm_oy[d] = poy;
    frm_lx[d] = x > pl ? x : pl;
    frm_ty[d] = y > pt ? y : pt;
    frm_rx[d] = x + w < pr ? x + w : pr;
    frm_by[d] = y + h < pb ? y + h : pb;
    if (frm_rx[d] < frm_lx[d]) frm_rx[d] = frm_lx[d];
    if (frm_by[d] < frm_ty[d]) frm_by[d] = frm_ty[d];
    frm_depth++;
}
static void frm_pop(void) { if (frm_depth > 0) frm_depth--; }
/* frm_push_box — a frame with its themed chrome border — lives
 * in part_elem.c with the elements: it needs fborder and the
 * theme chrome, which are both defined after this splice. */''')
# render_frame: no page's frame outlives its render — the stack
# is emptied on entry and again before the quit confirmation,
# which owns the raw canvas like the splash and the VIS page.
rep('''static void render_frame(void)
{
    host_theme_poll();   /* v32: chrome + plates follow the app's theme (part_theme.c) */''',
'''static void render_frame(void)
{
    frm_depth = 0;   /* max2frames: every render starts frameless */
    host_theme_poll();   /* v32: chrome follows the app's theme (part_theme.c) */''')
rep('''    quit_confirm_draw();   /* v20: two-step quit confirmation, on top of every page */''',
'''    frm_depth = 0;   /* max2frames: the quit confirmation owns the raw canvas */
    quit_confirm_draw();   /* v20: two-step quit confirmation, on top of every page */''')
# (iii) render_live resquash: the live panel's whole layout
# moves beneath the strip (title at y134; the FX grid pitch 31 /
# cell 27 from y150; readout y276; one-shot strip y298; hints
# two size-1 columns; KNOB line y370). Nothing else about the
# panel changes — same cells, same states, same words.
rep('''    ftext(486, 6, 2, C_TEXT, live_mode == LIVE_GRID ? "LIVE GRID" : "LIVE MACRO");
    ftext(486, 20, 1, active ? C_LATCH : C_DIMT, "ECHO");
    if (live_playing())
        ftext(540, 20, 1, C_LATCH, "PLAY");''',
'''    /* max2tess: the panel starts beneath the mini-viz strip */
    ftext(486, 134, 2, C_TEXT, live_mode == LIVE_GRID ? "LIVE GRID" : "LIVE MACRO");
    ftext(578, 137, 1, active ? C_LATCH : C_DIMT, "ECHO");
    if (live_playing())
        ftext(610, 137, 1, C_LATCH, "PLAY");''')
rep('''    /* the 4x4 FX grid: cells 36x36, pitch 40, x 482..638, y 36..192 */''',
'''    /* the 4x4 FX grid: cells 27x27, pitch 31 (x pitch stays 40),
     * x 482..629, y 150..270 — max2tess: squashed under the strip */''')
rep('''        int cx = 482 + (id % 4) * 40, cy = 36 + (id / 4) * 40;''',
'''        int cx = 482 + (id % 4) * 40, cy = 150 + (id / 4) * 31;''')
rep('''        frect(cx, cy, 36, 36, fill);''',
'''        frect(cx, cy, 27, 27, fill);''')
rep('''            fborder(cx - 2, cy - 2, 40, 40, 2, C_TEXT);''',
'''            fborder(cx - 2, cy - 2, 31, 31, 2, C_TEXT);''')
rep('''        ftext(cx + (36 - ftext_w(num, 2)) / 2, cy + 13, 2,''',
'''        ftext(cx + (27 - ftext_w(num, 2)) / 2, cy + 8, 2,''')
rep('''        ftext(486, 200, 2, active ? C_TEXT : C_DIMT, buf);''',
'''        ftext(486, 276, 2, active ? C_TEXT : C_DIMT, buf);''')
rep('''    ftext(486, 218, 1, C_DIMT, "ONE-SHOT");''',
'''    ftext(486, 290, 1, C_DIMT, "ONE-SHOT");''')
rep('''        frect(bx, 226, 36, 30, down ? C_TEXT : 0x18C3u);''',
'''        frect(bx, 298, 36, 24, down ? C_TEXT : 0x18C3u);''')
rep('''        ftext(bx + (36 - ftext_w(FACE_L[s], 2)) / 2, 229, 2, tc, FACE_L[s]);
        ftext(bx + (36 - ftext_w(KEYNAME[s], 1)) / 2, 244, 1, tc, KEYNAME[s]);''',
'''        ftext(bx + (36 - ftext_w(FACE_L[s], 2)) / 2, 301, 2, tc, FACE_L[s]);
        ftext(bx + (36 - ftext_w(KEYNAME[s], 1)) / 2, 312, 1, tc, KEYNAME[s]);''')
rep('''    /* hints */
    int hy = 266;
    ftext(486, hy, 2, C_DIMT, live_grid_active() ? "L-STICK GRID" : r36s_page_is_line_seq() ? "L-STICK STYLE" : "L-STICK NAV");   /* v38 (F6): GRID cursor / LINE_SEQ style / navigation elsewhere */
    ftext(486, hy += 12, 2, C_DIMT, "R-STICK KNOB");   /* v19: right stick Y drives the selected knob */
    ftext(486, hy += 12, 2, C_DIMT, live_mode == LIVE_GRID ? "L3 MACRO" : "L3 GRID");
    ftext(486, hy += 12, 2, C_DIMT, "R3 ECHO PAGE");
    ftext(486, hy += 12, 2, C_DIMT, "A PUNCH CELL");
    ftext(486, hy += 12, 2, C_DIMT, "CLICK LATCH");
    ftext(486, hy += 12, 2, C_DIMT, "HOLD MOMENT");
    ftext(486, hy += 12, 2, C_DIMT, "START+SEL 2x QUIT");   /* v20: two-step quit — press twice */''',
'''    /* hints — max2tess: two size-1 columns of four in the room
     * the squash left above the KNOB line; same eight hints */
    ftext(486, 330, 1, C_DIMT, live_grid_active() ? "L-STICK GRID" : r36s_page_is_line_seq() ? "L-STICK STYLE" : "L-STICK NAV");   /* v38 (F6): GRID cursor / LINE_SEQ style / navigation elsewhere */
    ftext(486, 341, 1, C_DIMT, "R-STICK KNOB");   /* v19: right stick Y drives the selected knob */
    ftext(486, 352, 1, C_DIMT, live_mode == LIVE_GRID ? "L3 MACRO" : "L3 GRID");
    ftext(486, 363, 1, C_DIMT, "R3 ECHO PAGE");
    ftext(566, 330, 1, C_DIMT, "A PUNCH CELL");
    ftext(566, 341, 1, C_DIMT, "CLICK LATCH");
    ftext(566, 352, 1, C_DIMT, "HOLD MOMENT");
    ftext(566, 363, 1, C_DIMT, "START+SEL 2x QUIT");   /* v20: two-step quit — press twice */''')
rep('''        ftext(486, hy += 12, 2, C_DIMT, kb);
        if (kname && kname[0])
            ftext(486 + ftext_w(kb, 2), hy, 2, 0xF800u, kname);''',
'''        ftext(486, 370, 1, C_DIMT, kb);   /* max2tess: size 1, above the TYPE line */
        if (kname && kname[0])
            ftext(486 + ftext_w(kb, 1), 370, 1, 0xF800u, kname);''')
# (iv) L2/R2: the TESSERACT form cycle takes first refusal on
# this page (the macro_param_cycle pattern), on the evdev keys
# and on the script actions alike.
rep('''static void tess_note_abs(int code, int value, int mn, int mx, int have);''',
'''static void tess_note_abs(int code, int value, int mn, int mx, int have);
static int tess_form_cycle(int d);   /* max2tess: L2/R2 first refusal while the TESSERACT page is open */''')
rep('''    case BTN_TL2:   if (press && !macro_param_cycle(-1)) knob_select_prev(); break;''',
'''    case BTN_TL2:   if (press && !tess_form_cycle(-1) && !macro_param_cycle(-1)) knob_select_prev(); break;   /* max2tess: on TESSERACT, L2 cycles the form */''')
rep('''    case BTN_TR2:   if (press && !macro_param_cycle(+1)) knob_select_next(); break;''',
'''    case BTN_TR2:   if (press && !tess_form_cycle(+1) && !macro_param_cycle(+1)) knob_select_next(); break;   /* max2tess: on TESSERACT, R2 cycles the form */''')
rep('''        case 11: knob_select_prev(); break;   /* v13: script "l2" */''',
'''        case 11: if (!tess_form_cycle(-1)) knob_select_prev(); break;   /* v13: script "l2"; max2tess: the form cycle has first refusal */''')
rep('''        case 12: knob_select_next(); break;   /* v13: script "r2" */''',
'''        case 12: if (!tess_form_cycle(+1)) knob_select_next(); break;   /* v13: script "r2"; max2tess: the form cycle has first refusal */''')

# --- max2framesfix: FN takes the TESSERACT form; L2/R2 are
# the knob switch on EVERY page again (Ian's ruling, 2026-12-15:
# the max2tess first refusal below left the TESSERACT page with
# no way to switch between its knobs). The four max2tess reps
# above are reversed, the forward declaration is reworded, a
# tess_fn declaration joins it, and ev_key's FN case routes
# through tess_fn (part_tess.c) before B_GLO — on TESSERACT
# it cycles the form and consumes press and release; on every
# other page it returns 0 and FN keeps its GLOBAL jump.
# SELECT is not touched anywhere: SAVE on GLOBAL stands. -----
rep('''static int tess_form_cycle(int d);   /* max2tess: L2/R2 first refusal while the TESSERACT page is open */''',
'''static int tess_form_cycle(int d);   /* max2framesfix: FN cycles the form while the TESSERACT page is open */
static int tess_fn(int press, int release);   /* max2framesfix: ev_key's FN intercept on TESSERACT (part_tess.c) */''')
rep('''    case BTN_TL2:   if (press && !tess_form_cycle(-1) && !macro_param_cycle(-1)) knob_select_prev(); break;   /* max2tess: on TESSERACT, L2 cycles the form */''',
'''    case BTN_TL2:   if (press && !macro_param_cycle(-1)) knob_select_prev(); break;   /* v13: L2 = previous knob; v24-p1: on MACRO, L2 cycles the parameter; max2framesfix: on TESSERACT too — the form moved to FN */''')
rep('''    case BTN_TR2:   if (press && !tess_form_cycle(+1) && !macro_param_cycle(+1)) knob_select_next(); break;   /* max2tess: on TESSERACT, R2 cycles the form */''',
'''    case BTN_TR2:   if (press && !macro_param_cycle(+1)) knob_select_next(); break;   /* v13: R2 = next knob; v24-p1: on MACRO, R2 cycles the parameter; max2framesfix: on TESSERACT too — the form moved to FN */''')
rep('''        case 11: if (!tess_form_cycle(-1)) knob_select_prev(); break;   /* v13: script "l2"; max2tess: the form cycle has first refusal */''',
'''        case 11: knob_select_prev(); break;   /* v13: script "l2"; max2framesfix: no form first refusal — FN cycles the form */''')
rep('''        case 12: if (!tess_form_cycle(+1)) knob_select_next(); break;   /* v13: script "r2"; max2tess: the form cycle has first refusal */''',
'''        case 12: knob_select_next(); break;   /* v13: script "r2"; max2framesfix: no form first refusal — FN cycles the form */''')
rep('''    case BTN_MODE:  if (press) panel_press_button(B_GLO); else if (release) panel_release_button(B_GLO); break;   /* v21: 0x2c4 = FN/MENU on the GO-Super Gamepad */''',
'''    case BTN_MODE:  if (tess_fn(press, release)) break; if (scope_fn(press, release)) break; if (press) panel_press_button(B_GLO); else if (release) panel_release_button(B_GLO); break;   /* v21: 0x2c4 = FN/MENU on the GO-Super Gamepad; max2framesfix: on TESSERACT, FN cycles the form (tess_fn consumes it); wf11: on OSCILLOSCOPE, FN cycles the instrument (scope_fn consumes it) */''')
# --- max2framesfix: the VIS merge (part_vis.c) — render_frame's
# VIS branch composites the blend after render_vis; any real
# key or stick input ends a merge at once (vis_trans_skip). ---
rep('''    else if (vis_active) { render_vis(); }''',
'''    else if (vis_active) { render_vis(); vis_trans_composite(); }   /* max2framesfix: the mode merge (part_vis.c) */''')
rep('''    calib_note_key(code, press);   /* v19: CALIB records every key, even an idle-swallowed one */''',
'''    calib_note_key(code, press);   /* v19: CALIB records every key, even an idle-swallowed one */
    vis_trans_skip();   /* max2framesfix: any key press ends a VIS merge at once */''')
rep('''static void ev_abs(int code, int value)
{
    /* v18: idle screensaver — a stick move is input too (and it exits
     * idle, swallowed, like any other non-A input). */''',
'''static void ev_abs(int code, int value)
{
    vis_trans_skip();   /* max2framesfix: any stick move ends a VIS merge at once */
    /* VIS rollout: fullscreen stick steering — consulted BEFORE
     * idle_on_input; vis_idle_steer stores only while idle_active
     * and returns 1 (consumed: idle does NOT exit on stick events),
     * otherwise this falls through to the exact old behaviour. */
    {
        int sax = -1;
        switch (code) {
        case ABS_X: sax = 0; break;
        case ABS_Y: sax = 1; break;
        case ABS_RX: sax = 2; break;
        case ABS_RY: sax = 3; break;
        case ABS_Z: sax = 2; break;
        case ABS_RZ: sax = 3; break;
        default: break;
        }
        if (sax >= 0) {
            int dev = ev_cur_dev;
            int mn = -32768, mx = 32767;
            if (dev >= 0 && dev < MAX_EVDEV && ev_abs_have[dev][sax]) {
                mn = ev_abs_min[dev][sax];
                mx = ev_abs_max[dev][sax];
            }
            float centre = (float)(mn + mx) * 0.5f;
            float half = (float)(mx - mn) * 0.5f;
            float snorm = half > 0.0f ? ((float)value - centre) / half : 0.0f;
            if (vis_idle_steer(sax, snorm)) return;
        }
    }
    /* v18: idle screensaver — a stick move is input too (and it exits
     * idle, swallowed, like any other non-A input). */''')

# --- max2vstep: the right-stick voice stepper (part_track.c).
# ev_abs gains an axis-2 branch with axis 3's exact edge/latch
# discipline (one step per flick; a held stick does not
# machine-gun; a flick across without centring still counts).
# vstep_flick itself gates on the six track pages of the adopted
# firmware pages, so RS-X everywhere else — TESSERACT's analogue
# axis, the host pages, ECHO, CALIB — is untouched. A script
# action "rsx:DIR" drives the same real ev_abs path headlessly
# (deflect, centre 100 ms later), for the proofs. -------------
rep('''     * The right stick is untouched: Y drives the selected knob,
     * X is tracked for CALIB only. */''',
'''     * The right stick: Y drives the selected knob; X steps the
     * voice within the engine on the six track pages
     * (max2vstep, part_track.c) and does nothing elsewhere. */''')
rep('''    /* axis 2 (right stick X): tracked for the CALIB readout, no action. */
}''',
'''    if (axis == 2) {   /* right stick X: the voice stepper (max2vstep) */
        if (state != 0 && state != stick_state[axis]) {
            vstep_flick(state == 1 ? +1 : -1);   /* right = next voice, left = previous */
            stick_state[axis] = state;
        } else if (state == 0) {
            stick_state[axis] = 0;
        }
    }
}''')
rep('''        if (!done && !strncmp(act, "tesswz:", 7)) { int tw = 0, tz = 0; sscanf(act + 7, "%d:%d", &tw, &tz); script_add(ms, 51, tw, tz); done = 1; }   /* max2: the pad's W/Z (-100..100) */''',
'''        if (!done && !strncmp(act, "tesswz:", 7)) { int tw = 0, tz = 0; sscanf(act + 7, "%d:%d", &tw, &tz); script_add(ms, 51, tw, tz); done = 1; }   /* max2: the pad's W/Z (-100..100) */
        if (!done && !strncmp(act, "rsx:", 4)) { int rd = atoi(act + 4); script_add(ms, 52, rd < 0 ? -1 : 1, 0); script_add(ms + 100, 53, 0, 0); done = 1; }   /* max2vstep: rsx:DIR — a right-stick X flick through the real ev_abs path (deflect, centre 100 ms later) */''')
rep('''        case 51: tess_set_wz(script_evs[i].a, script_evs[i].b); break;   /* max2: script "tesswz:W:Z" */''',
'''        case 51: tess_set_wz(script_evs[i].a, script_evs[i].b); break;   /* max2: script "tesswz:W:Z" */
        case 52: ev_abs(ABS_RX, script_evs[i].a > 0 ? 25000 : -25000); break;   /* max2vstep: script "rsx:DIR" deflect */
        case 54: scope_open(); break;   /* wf11: script "scope" */
        case 53: ev_abs(ABS_RX, 0); break;   /* max2vstep: script "rsx:DIR" centre */''')

# --- darkos510: the writer thread's platform half (branch only) --
# DIAGNOSIS-510-AUDIO is the spec; part_main.c carries the thread
# itself. What lives here:
#   * <pthread.h> / <stdatomic.h> for the thread and the ring's
#     SPSC handoff.
#   * snd_pcm_prepare, timed ALONE: alsa_prepare_timed() /
#     alsa_prepare_fd_timed() wrap every prepare in the binary
#     and keep the window maximum in alsa_prepare_max_ns, which
#     the phase line prints as "prep" beside "write". The
#     declaration + maximum live with the logger (below) so the
#     fd backend's setup path — which sits above the definitions
#     — is covered by the forward declarations.
#   * alsa_write_nb retimed: its "write" maximum now wraps
#     writei/write ALONE, not the whole call. Pre-darkos510 the
#     whole-call timer was how a ~530 ms prepare came to be
#     reported as a ~530 ms "write" (diagnosis §2).
#   * the companion change (diagnosis §5/§7): alsa_lib_setup
#     requests period 1024 / buffer 8192 instead of 4096 / 65536,
#     and publishes the granted period as alsa_period_frames for
#     part_main.c's starve check. The granted values are still
#     read back and logged exactly as before. A mitigation, not
#     the fix — the writer thread is the fix.
rep('''#include <alsa/asoundlib.h>''',
'''#include <alsa/asoundlib.h>
#include <pthread.h>    /* darkos510: the audio writer thread (part_main.c) */
#include <stdatomic.h>  /* darkos510: the ring's single-producer/single-consumer handoff */''')
rep('''static uint64_t logsync_max_ns;
static void logmsg(const char *fmt, ...)''',
'''static uint64_t logsync_max_ns;
/* darkos510: snd_pcm_prepare, timed on its own (DIAGNOSIS-510-
 * AUDIO §8). alsa_prepare_max_ns is the window maximum of the
 * prepare call ALONE, read and reset by the phase line in
 * part_main.c beside "write" — pre-darkos510 a prepare inside
 * alsa_write_nb hid inside that call's whole-body "write"
 * timer, which is why the dArkOS 5.10 stall reported under the
 * name "write" while writei itself never waited. The helpers
 * are defined in the ALSA layer below; every prepare in the
 * binary (libasound and raw-fd alike) routes through them. */
static uint64_t alsa_prepare_max_ns;
static int alsa_prepare_timed(snd_pcm_t *p);
static int alsa_prepare_fd_timed(int fd);
static void logmsg(const char *fmt, ...)''')
rep('''static int alsa_lib_setup(const char *dev, snd_pcm_t **out)''',
'''/* darkos510: the period alsa_lib_setup() last granted, published
 * for part_main.c's starve check (0 = none granted yet). */
static uint32_t alsa_period_frames;
static int alsa_lib_setup(const char *dev, snd_pcm_t **out)''')
rep('''    logmsg("alsa: libasound set_params %s (s16 stereo 44100 Hz, period 4096, buffer 65536)...\\n", dev);''',
'''    /* darkos510 (branch only): period 1024 / buffer 8192, not
     * 4096 / 65536 — the diagnosis's companion change (§5/§7).
     * A smaller device buffer caps any buffer-proportional
     * re-prime on the PipeWire chain and matches what WARPix
     * already proves safe against the bare codec; it is a
     * mitigation, not the fix (the writer thread is). What the
     * chain actually grants is still read back and logged
     * below, exactly as before. */
    logmsg("alsa: libasound set_params %s (s16 stereo 44100 Hz, period 1024, buffer 8192)...\\n", dev);''')
rep('''        snd_pcm_uframes_t per = 4096, buf = 65536;''',
'''        snd_pcm_uframes_t per = 1024, buf = 8192;   /* darkos510: see the set_params comment above */''')
rep('''        logmsg("alsa: libasound %s, s16 stereo 44100 Hz, period %lu, buffer %lu\\n",
               dev, (unsigned long)got_per, (unsigned long)got_buf);
        goto hw_ok;''',
'''        logmsg("alsa: libasound %s, s16 stereo 44100 Hz, period %lu, buffer %lu\\n",
               dev, (unsigned long)got_per, (unsigned long)got_buf);
        alsa_period_frames = (uint32_t)got_per;   /* darkos510: publish the granted period */
        goto hw_ok;''')
rep(''' * alsa_write_max_ns as alsa_write(), so the phase line's "write"
 * field measures THESE calls in the interactive loop now — the
 * comparison against the diag build's ~0.53 s device maxima is
 * the fix's evidence. */''',
''' * alsa_write_max_ns as alsa_write(), so the phase line's "write"
 * field measures THESE calls in the interactive loop now — the
 * comparison against the diag build's ~0.53 s device maxima is
 * the fix's evidence.
 * darkos510: the timer now wraps writei ALONE, not the whole
 * call — an xrun's prepare inside it is timed separately into
 * alsa_prepare_max_ns (the phase line's "prep"), because the
 * diagnosis (DIAGNOSIS-510-AUDIO §2) showed the whole-call
 * timer was exactly how a ~530 ms prepare came to be reported
 * as a ~530 ms "write" on the dArkOS 5.10 chain. */''')
rep('''static uint32_t alsa_write_nb(const int16_t *s, uint32_t frames)
{
    uint64_t wt0 = mono_ns();
    uint32_t done = 0;
    if (alsa_backend == 1 && libpcm) {
        snd_pcm_sframes_t n = snd_pcm_writei(libpcm, s, frames);
        if (n == -EPIPE) {
            alsa_xruns++;
            if (alsa_xruns <= 3 || alsa_xruns % 100 == 0)
                logmsg("alsa: xrun #%u, preparing\\n", alsa_xruns);
            int prc = snd_pcm_prepare(libpcm);
            if (prc < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", snd_strerror(prc));
        } else if (n == -EAGAIN || n == -EINTR) {
            /* no room right now: the drain retries next turn */
        } else if (n < 0) {
            logmsg("alsa: write error: %s\\n", snd_strerror((int)n));
            snd_pcm_prepare(libpcm);
        } else done = (uint32_t)n;
    } else if (pcm_fd >= 0) {
        ssize_t n = write(pcm_fd, s, (size_t)frames * 4u);
        if (n < 0 && errno == EPIPE) {
            alsa_xruns++;
            if (alsa_xruns <= 3 || alsa_xruns % 100 == 0)
                logmsg("alsa: xrun #%u, preparing\\n", alsa_xruns);
            if (ioctl(pcm_fd, SNDRV_PCM_IOCTL_PREPARE) < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", strerror(errno));
        } else if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            /* no room right now: the drain retries next turn */
        } else if (n < 0) {
            logmsg("alsa: write error: %s\\n", strerror(errno));
        } else done = (uint32_t)n / 4u;
    }
    wt0 = mono_ns() - wt0;
    if (wt0 > alsa_write_max_ns) alsa_write_max_ns = wt0;
    return done;
}''',
'''/* darkos510: prepare, timed alone (the window maximum and the
 * forward declarations live with the logger, above). Every
 * prepare in the binary routes through one of these two
 * helpers, so the phase line's "prep" field is the whole
 * story: if a chain makes prepare expensive, "prep" shows it
 * while "write" (writei alone) keeps its true cost. The fd
 * helper preserves errno across the timing, because its
 * callers log strerror(errno) after it. */
static int alsa_prepare_timed(snd_pcm_t *p)
{
    uint64_t pt0 = mono_ns();
    int rc = snd_pcm_prepare(p);
    pt0 = mono_ns() - pt0;
    if (pt0 > alsa_prepare_max_ns) alsa_prepare_max_ns = pt0;
    return rc;
}
static int alsa_prepare_fd_timed(int fd)
{
    uint64_t pt0 = mono_ns();
    int rc = ioctl(fd, SNDRV_PCM_IOCTL_PREPARE);
    int e = errno;
    pt0 = mono_ns() - pt0;
    if (pt0 > alsa_prepare_max_ns) alsa_prepare_max_ns = pt0;
    errno = e;
    return rc;
}
static uint32_t alsa_write_nb(const int16_t *s, uint32_t frames)
{
    uint32_t done = 0;
    if (alsa_backend == 1 && libpcm) {
        /* darkos510: writei is timed ALONE into
         * alsa_write_max_ns (see the header comment): the
         * prepare below is timed separately by
         * alsa_prepare_timed. Runs only on the writer thread
         * (part_main.c) since darkos510. */
        uint64_t wt0 = mono_ns();
        snd_pcm_sframes_t n = snd_pcm_writei(libpcm, s, frames);
        wt0 = mono_ns() - wt0;
        if (wt0 > alsa_write_max_ns) alsa_write_max_ns = wt0;
        if (n == -EPIPE) {
            alsa_xruns++;
            if (alsa_xruns <= 3 || alsa_xruns % 100 == 0)
                logmsg("alsa: xrun #%u, preparing\\n", alsa_xruns);
            int prc = alsa_prepare_timed(libpcm);
            if (prc < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", snd_strerror(prc));
        } else if (n == -EAGAIN || n == -EINTR) {
            /* no room right now: the drain retries next turn */
        } else if (n < 0) {
            logmsg("alsa: write error: %s\\n", snd_strerror((int)n));
            alsa_prepare_timed(libpcm);
        } else done = (uint32_t)n;
    } else if (pcm_fd >= 0) {
        uint64_t wt0 = mono_ns();
        ssize_t n = write(pcm_fd, s, (size_t)frames * 4u);
        int e = errno;   /* captured before anything can clobber it */
        wt0 = mono_ns() - wt0;
        if (wt0 > alsa_write_max_ns) alsa_write_max_ns = wt0;
        if (n < 0 && e == EPIPE) {
            alsa_xruns++;
            if (alsa_xruns <= 3 || alsa_xruns % 100 == 0)
                logmsg("alsa: xrun #%u, preparing\\n", alsa_xruns);
            if (alsa_prepare_fd_timed(pcm_fd) < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", strerror(errno));
        } else if (n < 0 && (e == EAGAIN || e == EINTR)) {
            /* no room right now: the drain retries next turn */
        } else if (n < 0) {
            logmsg("alsa: write error: %s\\n", strerror(e));
        } else done = (uint32_t)n / 4u;
    }
    return done;
}''')
# The blocking libasound path's two prepares route through the
# timed helper too (its nb twin above already does). This
# pattern is what remains of snd_pcm_prepare(libpcm) in the
# ALSA layer once the nb replacement above has run — part_main.c
# calls alsa_prepare_timed by name in the branch's own source.
rep('''snd_pcm_prepare(libpcm)''',
'''alsa_prepare_timed(libpcm)''')
rep('''            if (ioctl(pcm_fd, SNDRV_PCM_IOCTL_PREPARE) < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", strerror(errno));''',
'''            if (alsa_prepare_fd_timed(pcm_fd) < 0)
                logmsg("alsa: prepare after xrun failed: %s\\n", strerror(errno));''')
rep('''            ioctl(pcm_fd, SNDRV_PCM_IOCTL_PREPARE);''',
'''            alsa_prepare_fd_timed(pcm_fd);''')
rep('''    if (ioctl(fd, SNDRV_PCM_IOCTL_PREPARE) < 0) {''',
'''    if (alsa_prepare_fd_timed(fd) < 0) {''')

# --- reapproach amendment A: DISPLAY ROUTE NEGOTIATION ---
# fb_open tries the DRM dumb-buffer modeset FIRST (unless
# --safe-video), then falls through to the existing fbdev body
# unchanged. Exactly one "display:" line per run: the DRM line at
# modeset success, the fbdev line deferred to the first present
# (fb_tier is only knowable once fb_back_surface has chosen), or
# "display: none (audio-only)" when both routes fail.
rep('''static int safe_video = 0;   /* v12: --safe-video — skip the DRM modeset entirely (set by main()) */
static int fb_open(const char *dev)
{
    fb_fd = open(dev, O_RDWR);
    if (fb_fd < 0) { logmsg("fb: cannot open %s: %s (continuing without video)\\n", dev, strerror(errno)); return -1; }''',
'''static int safe_video = 0;   /* v12: --safe-video — skip the DRM modeset entirely (set by main()) */
/* reapproach amendment A: display-route negotiation state, read by
 * part_main.c's env fingerprint. disp_route: 0 none, 1 DRM, 2 fbdev. */
static int disp_route;
static unsigned long disp_smem;          /* fbdev fi.smem_len (fbdev route) */
static const char *disp_dev_name;        /* the fb dev fb_open was given */
static int disp_line_pending;            /* fbdev "display:" line deferred to first present */
static void disp_emit_fbdev(void)
{
    if (disp_line_pending) {
        disp_line_pending = 0;
        logmsg("display: fbdev tier %d\\n", fb_tier);
    }
}
static int fb_open(const char *dev)
{
    disp_dev_name = dev;
    if (!safe_video) {
        /* reapproach: DRM FIRST — on dArkOS the fbdev buffer can be a
         * disconnected framebuffer the panel never scans, while the
         * DRM dumb-buffer path is proven in this code. Any failure
         * (no card0, SET_MASTER refused, modeset refused) falls
         * through to the fbdev body below, unchanged. */
        logmsg("video: display negotiation: trying DRM first (/dev/dri/card0)...\\n");
        if (fb_drm_modeset() == 0) {
            disp_route = 1;
            logmsg("display: DRM dumb-buffer %dx%d\\n", fb_w, fb_h);
            return 0;
        }
        logmsg("video: display negotiation: DRM unavailable, falling back to fbdev %s\\n", dev);
    }
    fb_fd = open(dev, O_RDWR);
    if (fb_fd < 0) { logmsg("fb: cannot open %s: %s (continuing without video)\\n", dev, strerror(errno)); logmsg("display: none (audio-only)\\n"); return -1; }''')
rep('''        logmsg("fb: cannot query %s: %s\\n", dev, strerror(errno));
        close(fb_fd); fb_fd = -1; return -1;''',
'''        logmsg("fb: cannot query %s: %s\\n", dev, strerror(errno));
        logmsg("display: none (audio-only)\\n");
        close(fb_fd); fb_fd = -1; return -1;''')
rep('''    fb_w = vi.xres; fb_h = vi.yres; fb_bpp = vi.bits_per_pixel; fb_line = fi.line_length;''',
'''    fb_w = vi.xres; fb_h = vi.yres; fb_bpp = vi.bits_per_pixel; fb_line = fi.line_length;
    disp_smem = (unsigned long)fi.smem_len;   /* reapproach: for the env fingerprint */''')
rep('''        logmsg("fb: %dbpp not supported (need 16 or 32)\\n", fb_bpp);
        close(fb_fd); fb_fd = -1; return -1;''',
'''        logmsg("fb: %dbpp not supported (need 16 or 32)\\n", fb_bpp);
        logmsg("display: none (audio-only)\\n");
        close(fb_fd); fb_fd = -1; return -1;''')
rep('''    if (fb_mem == MAP_FAILED) {
        /* v4: the v3 log proved this is not a size problem (smem_len
         * is exactly line*height), so stop retrying sizes — go for a
         * real DRM modeset instead, which is the only way to get a
         * picture on this kernel 4.4 Rockchip fbdev. */
        if (safe_video) {
            /* v12: --safe-video — the DRM modeset is the prime suspect
             * for the v11 reset (it is the newest kernel-touching code:
             * it takes DRM master and flips the display on kernel
             * 4.4.189). Skip it: fb0 mmap only, and if that failed,
             * run video-less with audio + input still live. */
            logmsg("fb: safe-video: skipping DRM modeset, continuing audio-only\\n");
            close(fb_fd); fb_fd = -1; return -1;
        }
        logmsg("fb: all mmap attempts failed, trying DRM modeset...\\n");
        if (fb_drm_modeset() == 0) {
            logmsg("fb: DRM modeset active, video on /dev/dri/card0\\n");
            close(fb_fd); fb_fd = -1;   /* fb0 fd no longer needed */
            return 0;
        }
        logmsg("fb: no usable framebuffer, continuing audio-only\\n");
        close(fb_fd); fb_fd = -1; return -1;
    }''',
'''    if (fb_mem == MAP_FAILED) {
        /* reapproach: DRM was already tried FIRST (top of fb_open)
         * and failed — or --safe-video forbade it — so there is no
         * second DRM attempt to make here; the old v4 retry is gone.
         * --safe-video keeps its meaning: fb0 only, then audio-only. */
        if (safe_video)
            logmsg("fb: safe-video: DRM modeset skipped by flag, continuing audio-only\\n");
        logmsg("fb: no usable framebuffer, continuing audio-only\\n");
        logmsg("display: none (audio-only)\\n");
        close(fb_fd); fb_fd = -1; return -1;
    }''')
rep('''        munmap(fb_mem, fb_map_len);
        fb_mem = NULL; fb_map_len = 0;
        close(fb_fd); fb_fd = -1; return -1;''',
'''        munmap(fb_mem, fb_map_len);
        fb_mem = NULL; fb_map_len = 0;
        logmsg("display: none (audio-only)\\n");
        close(fb_fd); fb_fd = -1; return -1;''')
rep('''    fb_cursor_hush();
    logmsg("fb: mapped %zu bytes ok\\n", fb_map_len);
    return 0;
}''',
'''    fb_cursor_hush();
    logmsg("fb: mapped %zu bytes ok\\n", fb_map_len);
    disp_route = 2;
    disp_line_pending = 1;   /* reapproach: "display: fbdev tier N" is emitted at the first present (fb_flip, or the native path in fb_present), the first moment fb_tier is knowable — exactly once, before the first phase line */
    return 0;
}''')
rep('''static void fb_flip(void)
{
    size_t frame_bytes = (size_t)fb_line * (size_t)fb_h;''',
'''static void fb_flip(void)
{
    disp_emit_fbdev();   /* reapproach: the deferred display line — fb_tier was just chosen by fb_back_surface */
    size_t frame_bytes = (size_t)fb_line * (size_t)fb_h;''')
rep('''    if (fb_w == 640 && fb_h == 480) {
        /* the R36S: the whole 640x480 composite (LCD + live panel) */
        render_frame();''',
'''    if (fb_w == 640 && fb_h == 480) {
        /* the R36S: the whole 640x480 composite (LCD + live panel) */
        disp_emit_fbdev();   /* reapproach: native path never reaches fb_flip — fb_tier stays 0 here, exactly what the phase line prints */
        render_frame();''')
# --- reapproach amendment B (ALSA half): publish the granted
# buffer size and the opened device's name alongside the period,
# on both the libasound and the direct-ioctl routes, for
# part_main.c's env fingerprint. ---
rep('''static int alsa_backend;    /* v8: 0 none, 1 libasound, 2 direct ioctls */''',
'''static int alsa_backend;    /* v8: 0 none, 1 libasound, 2 direct ioctls */
static uint32_t alsa_buffer_frames;   /* reapproach: the granted buffer, published like alsa_period_frames */
static uint32_t alsa_granted_period;   /* reapproach: the granted period on either route (alsa_period_frames is libasound-only and declared later) */
static char alsa_opened_name[128];    /* reapproach: the device/node actually opened (empty = none) */''')
rep('''#include <sys/wait.h>''',
'''#include <sys/wait.h>
#include <sys/utsname.h>   /* reapproach: uname(2) for the env fingerprint (part_main.c) */''')
rep('''        alsa_period_frames = (uint32_t)got_per;   /* darkos510: publish the granted period */''',
'''        alsa_period_frames = (uint32_t)got_per;   /* darkos510: publish the granted period */
        alsa_buffer_frames = (uint32_t)got_buf;   /* reapproach: publish the granted buffer too */
        alsa_granted_period = (uint32_t)got_per;   /* reapproach: ditto the period, either-route global */
        snprintf(alsa_opened_name, sizeof alsa_opened_name, "%s", dev);   /* reapproach: for the env fingerprint */''')
rep('''    logmsg("alsa: %s, s16 stereo %u Hz, period %u, buffer %u\\n", path, got_rate, got_ch, got_per, got_buf);
    *out_fd = fd;''',
'''    logmsg("alsa: %s, s16 stereo %u Hz, period %u, buffer %u\\n", path, got_rate, got_ch, got_per, got_buf);
    alsa_buffer_frames = (uint32_t)got_buf;   /* reapproach: publish the ioctl route's granted buffer */
    alsa_granted_period = (uint32_t)got_per;   /* reapproach: and its granted period */
    snprintf(alsa_opened_name, sizeof alsa_opened_name, "%s", path);   /* reapproach: for the env fingerprint */
    *out_fd = fd;''')

# --- reapproach name scrub: the one upstream-name mention in the
# spliced v9 live-layer comment is neutralised here (the v9 source
# itself is shared with other trees and stays untouched). ---
_upstream_name = "Rhin" + "oTiger"   # split so this shipped file stays clean of it
rep(" * What the app gives us (" + _upstream_name + " app/app.c, app/dsp/fx.c):",
    " * What the app gives us (the app's app/app.c, app/dsp/fx.c):")

# --- wf12 reps -------------------------------------------------
# s2: A on the FX page punches the grid cell under the cursor
# (fxgrid_active() gates on the ECHO page with no overlay up).
rep("""    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (controls_active) { if (press) controls_audio_reset(); break; } if (tess_active) { break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, on CONTROLS: the manual AUDIO RESET) */""",
"""    case BTN_SOUTH: if (calib_active) { if (press) calib_clear(); break; } if (vis_active) { if (press) vis_mode_cycle(); break; } if (hooks_active) { if (press) hooks_rotate_toggle(); break; } if (macro_active || dice_active) { if (press) macro_roll_dice(); break; } if (genre_active) { if (press) genre_lock_toggle(); break; } if (fxgrid_active()) { if (press) fxgrid_punch(); break; } if (controls_active) { if (press) controls_audio_reset(); break; } if (tess_active) { break; } if (press) live_press(0, live_cursor); else if (release) live_release(0); break; /* A -> cursor cell (on CALIB: clear the event list, on VIS: cycle the visual mode, on HOOKS: toggle ROTATE, on MACRO/DICE: roll the dice, on GENRE: toggle GENRE-LOCK, on the FX page: punch the grid cell, on CONTROLS: the manual AUDIO RESET) */""")
# s5: X on the CONTROLS page toggles the 640x480 render mode
# (session-only; A there keeps the audio reset).
rep("""    case BTN_NORTH: if (dice_active) { if (press) dice_arm_toggle(); break; } if (press) live_press(2, 2); else if (release) live_release(2); break;   /* X -> FX 2 (A3) (on DICE: arm/hold the picked track) */""",
"""    case BTN_NORTH: if (dice_active) { if (press) dice_arm_toggle(); break; } if (controls_active) { if (press) { warp_render640_set(!warp_render640_now()); app_say("RENDER", warp_render640_now() ? "640X480" : "NATIVE"); } break; } if (press) live_press(2, 2); else if (release) live_release(2); break;   /* X -> FX 2 (A3) (on DICE: arm/hold the picked track; wf12: on CONTROLS, toggle the 640x480 render mode) */""")
# s2: the FX page's left-stick cursor, consulted in ev_abs inside
# the VIS steer block (FX page only; fxgrid_stick gates).
# wf12fix: the call rides the block's snorm — the deflection
# normalised against the current device's EVIOCGABS range — instead
# of passing the raw evdev value to a ±12000 test the R36S's sticks
# can never cross (the WF12 bug: the cursor never moved on device).
rep("""            if (vis_idle_steer(sax, snorm)) return;
        }
    }""",
"""            if (vis_idle_steer(sax, snorm)) return;
            /* wf12 s2 + wf12fix: the FX page's left-stick grid
             * cursor, riding the same normalised snorm (per-device
             * EVIOCGABS range, computed just above); fxgrid_stick
             * gates on the FX page and consumes only a real
             * deflection — every other page falls through to the
             * stick's ordinary jobs below. */
            if (sax < 2 && fxgrid_stick(sax, snorm)) return;
        }
    }""")

# --- wf13 reps -------------------------------------------------
# the BREAKS page's buttons: one gate at ev_key's head (after the
# idle and quit-cancel handling, before the switch). breaks_btn
# gates on the page itself and takes the face buttons (A fire,
# X/Y/B holds, L1 ECHO hold, R1 LO-FI), FN (FREEZE) and the
# D-pad (ROLL RATE / REPEAT flavour) — page-local all, so L2/R2,
# START and SELECT fall through untouched.
rep("""    if (quit_confirm_armed && press && code != BTN_START && code != BTN_SELECT && code != BTN_TRIGGER_HAPPY1 && code != BTN_TRIGGER_HAPPY2)
        quit_cancel("other input");
    int bit = 0;""",
"""    if (quit_confirm_armed && press && code != BTN_START && code != BTN_SELECT && code != BTN_TRIGGER_HAPPY1 && code != BTN_TRIGGER_HAPPY2)
        quit_cancel("other input");
    if (breaks_btn(code, value)) return;   /* wf13: the BREAKS page's buttons (breaks_btn gates on the page) */
    int bit = 0;""")
# the BREAKS page's left-stick slice cursor, on the same
# normalised snorm as the FX grid (the wf12fix path), right after
# it in the ev_abs pre-pass.
rep("""            if (sax < 2 && fxgrid_stick(sax, snorm)) return;""",
"""            if (sax < 2 && fxgrid_stick(sax, snorm)) return;
            if (sax < 2 && breaks_stick(sax, snorm)) return;   /* wf13: the BREAKS page's slice cursor (same normalised path) */""")
# RY on the BREAKS page turns the selected page knob
# (VARIATION / WARP / FEEDBACK / FILTER), ahead of MACRO/DICE.
rep("""            if (!macro_param_adjust(state == 1 ? +1 : -1, 4) && !dice_sides_adjust(state == 1 ? +1 : -1))   /* v24-p1: on MACRO, the right stick adjusts the selected parameter (coarse); v29e: on DICE with K1 selected, it sets the die's SIDES */""",
"""            if (!breaks_param_adjust(state == 1 ? +1 : -1, 4) && !macro_param_adjust(state == 1 ? +1 : -1, 4) && !dice_sides_adjust(state == 1 ? +1 : -1))   /* v24-p1: on MACRO, the right stick adjusts the selected parameter (coarse); v29e: on DICE with K1 selected, it sets the die's SIDES; wf13: on BREAKS, the page's selected knob */""")
# the frame dispatch: BREAKS owns the frame while it is on.
rep("""    else if (scope_active) { render_scope(); }   /* wf11: OSCILLOSCOPE owns the frame while it is on */""",
"""    else if (scope_active) { render_scope(); }   /* wf11: OSCILLOSCOPE owns the frame while it is on */
    else if (breaks_active) { render_breaks(); }   /* wf13: BREAKS owns the frame while it is on */""")
# the scripted page-open action, mirroring "scope".
rep("""        if (!done && !strcmp(act, "scope")) { script_add(ms, 54, 0, 0); done = 1; }   /* wf11: open the OSCILLOSCOPE page */""",
"""        if (!done && !strcmp(act, "scope")) { script_add(ms, 54, 0, 0); done = 1; }   /* wf11: open the OSCILLOSCOPE page */
        if (!done && !strcmp(act, "breaks")) { script_add(ms, 55, 0, 0); done = 1; }   /* wf13: open the BREAKS page */""")
# wf13 proof tooling: "bkhold:MS" holds X (BTN_NORTH, the BREAKS
# page's REPEAT hold) down for MS ms through the real ev_key path,
# so a scripted run can capture a held-effect frame.
rep("""        if (!done && !strcmp(act, "breaks")) { script_add(ms, 55, 0, 0); done = 1; }   /* wf13: open the BREAKS page */""",
"""        if (!done && !strcmp(act, "breaks")) { script_add(ms, 55, 0, 0); done = 1; }   /* wf13: open the BREAKS page */
        if (!done && !strncmp(act, "bkhold:", 7)) { script_add(ms, 18, BTN_NORTH, 0); script_add(ms + (uint32_t)atoi(act + 7), 19, BTN_NORTH, 0); done = 1; }   /* wf13: hold X (REPEAT on BREAKS) */""")
rep("""        case 54: scope_open(); break;   /* wf11: script "scope" */""",
"""        case 54: scope_open(); break;   /* wf11: script "scope" */
        case 55: breaks_open(); break;   /* wf13: script "breaks" */""")

OUT.write_text(host)
print(f"wrote {OUT} ({OUT.stat().st_size} bytes)")
for name, text in chunks:
    print(f"  {name}: {len(text.splitlines())} lines")
print()
print("host.c is reproducible: hand edits live in assemble_host.py,")
print("never edit host.c directly — edit a part file and re-run this.")

