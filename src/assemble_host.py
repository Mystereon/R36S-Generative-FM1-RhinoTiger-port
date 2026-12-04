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
v23 (one change): the install is renamed from RhinoTiger to Warp
(folder Warp/, launcher Warp.sh, binary warp-host, log warp-host.log,
store warp.store0/1, flash warp.flash), with migration from the
legacy rhinotiger.* names (part_platform.c + part_main.c only — the
legacy store0/1 are copied over, and a legacy .flash is read and
then copied to warp.flash). The RhinoTiger credit stays everywhere
it belongs, the repo is untouched, and nothing else changes.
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
    ("v14 VIS page", part("part_vis.c")),
    ("v15 WARP splash", part("part_splash.c")),
    ("v22 DX7 FM voice", part("part_dx7.c")),
    ("v15 HOOKS page", part("part_hooks.c")),
    ("v18 idle screensaver", part("part_idle.c")),
    ("v19 button calibration", part("part_calib.c")),
    ("v19 MIDI clock out", part("part_midi.c")),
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
/* v20: play/pause indicator shapes + the two-step quit. The shapes
 * are shared by the live panel (render_live, below) and the VIS /
 * HOOKS / CALIB info blocks (part_vis.c / part_hooks.c /
 * part_calib.c, later in this file), so they live here, next to
 * frect/fborder/ftext. */
static void ftri(int x, int y, int w, int h, uint16_t c)
{
    /* filled right-pointing triangle: vertical left edge, apex at
     * mid-height on the right (the "play" glyph). */
    for (int i = 0; i < h; i++) {
        int d = 2 * i - (h - 1);
        if (d < 0) d = -d;
        int ww = 1 + ((w - 1) * ((h - 1) - d)) / (h - 1);
        frect(x, y + i, ww, 1, c);
    }
}
static void fdisc(int x, int y, int r, uint16_t c)
{
    /* filled disc of radius r centred on (x, y) (the "stop" glyph). */
    for (int dy = -r; dy <= r; dy++) {
        int hw = (int)sqrtf((float)(r * r - dy * dy));
        frect(x - hw, y + dy, 2 * hw + 1, 1, c);
    }
}
/* v20: the play/pause state indicator — a green triangle + PLAYING
 * while the engine plays, a red circle + STOPPED while it rests.
 * Drawn in the shared info block on every page (live panel, VIS,
 * HOOKS, CALIB). The state is the engine's own ps_playing(). */
static void play_ind_draw(int x, int y, int sc)
{
    if (ps_playing()) {
        ftri(x, y + 1, 5 * sc, 6 * sc, C_LATCH);
        ftext(x + 8 * sc, y, sc, C_LATCH, "PLAYING");
    } else {
        fdisc(x + 3 * sc, y + 3 * sc + 1, 3 * sc, 0xF800u);
        ftext(x + 8 * sc, y, sc, 0xF800u, "STOPPED");
    }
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

OUT.write_text(host)
print(f"wrote {OUT} ({OUT.stat().st_size} bytes)")
for name, text in chunks:
    print(f"  {name}: {len(text.splitlines())} lines")
print()
print("host.c is reproducible: hand edits live in assemble_host.py,")
print("never edit host.c directly — edit a part file and re-run this.")

