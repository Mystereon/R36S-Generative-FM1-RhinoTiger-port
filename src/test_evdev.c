/* test_evdev.c — v10 regression tests. Compiles host.c into the test
 * (host main renamed away) so the tests exercise the real
 * ev_classify(), ev_bit(), alsa_build_hw_params(),
 * alsa_is_playback_node(), alsa_scan_nodes_dir(), alsa_retry_busy(),
 * gain_apply(), tape_feed() and tempo_update() — plus the v10-only
 * pieces: the virtual headless clock, the live-layer latch/momentary
 * logic and the script quirk fix, the FMB1 migration, and the v10
 * defaults (gain 1.0, master 0..4096). Native build only; no hardware
 * needed. The app itself is NOT linked — the app functions host.c
 * calls are stubbed below (the real app is proven by the headless
 * runs instead):
 *   ./build.sh test
 */
#define main host_main_unused
#include "host.c"
#undef main

#include <stdio.h>
#include "part_samples.h"   /* v35: the sample-bank test drives the real API */

/* --- v10 stubs for the app (unity_r36s.c in the real build) --- */
uint16_t r36s_lcd[240 * 240];
uint32_t r36s_lcd_writes;
static int stub_echo = 0;
int r36s_page_is_echo(void) { return stub_echo; }
static int stub_line_seq = 0;   /* v19: the stick remap reads the LINE_SEQ page */
int r36s_page_is_line_seq(void) { return stub_line_seq; }
void lcd_fill(int x, int y, int w, int h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void lcd_blit(int x, int y, int w, int h, const uint16_t *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
void lcd_sync(void) {}
void app_init(void) {}
void app_splash(void) {}
void app_ui_init(void) {}
void app_frame(void) {}
void app_input_only(void) {}
void app_panic(void) {}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    (void)master_q12;
    for (uint32_t i = 0; i < n * 2; i++) lr[i] = 0;
}
/* max2vstep: the say line, captured — the voice stepper announces
 * every step through app_say, and the tests read the announcement
 * back exactly as the page would show it. */
static char stub_say0[64], stub_say1[64];
static int stub_say_n;
void app_say(const char *a, const char *b)
{
    snprintf(stub_say0, sizeof stub_say0, "%s", a ? a : "");
    snprintf(stub_say1, sizeof stub_say1, "%s", b ? b : "");
    stub_say_n++;
}
/* bigtext-save: the settings mirrors, stubbed and recorded — the
 * record itself lives in app.c (not in this binary; its versions are
 * proven on the real binary), but the stepper's half of the bargain
 * (report every hand step) is proven here. */
static int stub_voice_changed_n, stub_voice_changed_part, stub_voice_changed_voice;
static int stub_engine_changed_n, stub_engine_changed_part;
void app_voice_changed(int part, int voice)
{
    stub_voice_changed_n++;
    stub_voice_changed_part = part;
    stub_voice_changed_voice = voice;
}
void app_engine_changed(int part)
{
    stub_engine_changed_n++;
    stub_engine_changed_part = part;
}
static int stub_playing = 1;   /* v18: the PLAY test sets the transport state */
int ps_playing(void) { return stub_playing; }
int r36s_playing(void) { return stub_playing; }   /* v19: the MIDI clock reads the transport through this */
static int stub_world = 2;   /* v24: the genre tests move the world */
int ps_world_now(void) { return stub_world; }
const char *ps_world_name(int w) { (void)w; return "FROSTWIRE"; }
static int stub_ps_fx_id = -1, stub_ps_fx_on, stub_ps_fx_n;
void ps_fx(int id, int on) { stub_ps_fx_id = id; stub_ps_fx_on = on; stub_ps_fx_n++; }   /* wf12: the FX grid's held punches land here */
const char *ps_fx_name(int id)
{
    static const char *const names[16] = { "1/4", "1/4T", "1/8", "1/8T",
        "LOW", "HIGH", "FLANGE", "BAND", "WASH", "DUB", "WARP", "REVERSE",
        "TAPE", "RISER", "STAIRS", "GATE" };
    return names[id & 15];
}
/* v28: the THEME names, copied from rt/app/app.c's THEME table (the
 * GLOBAL K2 knob's values, in table order). The test TU stubs the
 * firmware, so it cannot reach the real table — the same pattern as
 * stub_PAR and the FX names above. The real table is guarded at
 * build time (build.sh fails if NTHEME or the table's order drifts
 * from this list) and proven by the headless GLOBAL PPMs and the
 * v27-store migration run; this copy lets the suite lock the count
 * and the v27 index order. v32: SOLAR appended at 9, same rule. */
static const char *const stub_theme_names[10] = { "NEON", "ACID", "INFRA", "ICE", "MONO",
    "EMBER", "VIOLET", "FOREST", "BLOOD", "SOLAR" };
static const int stub_ntheme = 10;
/* v32 stubs: the live theme (the real accessors read app.c's set;
 * the setter clamps exactly as r36s_theme_set does) and the LCD
 * plate pointer (the real lcd_blit lives in unity_r36s.c; the stub
 * TU only needs the variable part_theme.c registers into). */
static int stub_theme = 0;
int r36s_theme(void) { return stub_theme; }
void r36s_theme_set(int t) { stub_theme = t < 0 ? 0 : t > 9 ? 9 : t; }
const char *r36s_theme_name(void) { return stub_theme_names[stub_theme]; }
/* wf11: the stub palette now mirrors gfx.c's real PALETTES table
 * (the accent stops at least must be true — the scope's colour
 * law is tested against them). RGB triples, same order. */
static const uint8_t stub_pal_rgb[10][5][3] = {
    { {34,34,40},{74,74,82},{150,150,158},{232,136,30},{255,184,70} },     /* NEON */
    { {34,34,40},{74,74,82},{150,150,158},{140,230,60},{200,255,110} },    /* ACID */
    { {40,32,32},{82,66,62},{158,140,132},{232,76,60},{255,132,112} },     /* INFRA */
    { {30,36,44},{66,78,92},{140,158,175},{60,180,235},{150,225,255} },    /* ICE */
    { {34,34,34},{74,74,74},{150,150,150},{196,196,202},{236,236,240} },   /* MONO */
    { {42,34,28},{84,68,56},{160,140,120},{238,92,26},{255,150,60} },      /* EMBER */
    { {36,32,48},{76,68,100},{152,142,180},{150,90,255},{200,160,255} },   /* VIOLET */
    { {28,38,30},{60,80,64},{128,152,130},{46,160,90},{120,235,160} },     /* FOREST */
    { {36,26,26},{72,52,50},{140,118,112},{200,30,26},{255,80,64} },       /* BLOOD */
    { {40,36,26},{82,74,54},{158,148,118},{240,180,40},{255,220,120} },    /* SOLAR */
};
uint16_t r36s_theme_pal(int i)
{
    if (i < 0 || i > 4) return 0xFFFFu;
    const uint8_t *c = stub_pal_rgb[stub_theme][i];
    return (uint16_t)(((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3));
}
const uint16_t *r36s_plate_lcd;
/* v13 stubs for the host's new unity accessors + the r36s_expect/ps_bpm
 * calls part_main.c makes (the real app is proven by the headless runs
 * instead). r36s_expect's stub always says 0 (logo still up) — the
 * tests never need the real boot_hold/autoplay state. The knob names are the MAIN page's macros, as the firmware
 * would return for them. */
/* v24 stubs for the key-follow: the engine root the host can read and
 * move, and the bar counter. stub_root starts at the FROSTWIRE
 * world root (30); the follow tests drive stub_bar. */
static int stub_root = 30;
static int stub_bar;
static int stub_auto_root = -1;   /* v24: the last ps_auto_root() value (-1: never called) */
static int stub_energy = 50, stub_detail = 50;   /* v24-p1: the MACRO density tests move these directly */
int ps_root(void) { return stub_root; }
void ps_auto_root(int r) { stub_root = r; stub_auto_root = r; }   /* v24: moves the root (key-follow) and records it (genre) */
/* ps_roll_oct/ps_roll_oct_now/ps_root_gen: the dice roll's
 * register offset (rt/app/dsp/psy.c), stubbed here — the test
 * links host.c only. The stub mirrors the real semantics:
 * clamped -24..0, and the generated root is the stub root plus
 * the offset. */
static int stub_roll_oct;
void ps_roll_oct(int semis) { stub_roll_oct = semis < -24 ? -24 : semis > 0 ? 0 : semis; }
int ps_roll_oct_now(void) { return stub_roll_oct; }
int ps_root_gen(void) { return stub_root + stub_roll_oct; }
int ps_bar(void) { return stub_bar; }
/* v24 stubs for the genre system (part_genre.c): the engine's
 * parameter table (copied from rt/app/dsp/psy.c, so the stub clamps
 * exactly as the real ps_set does) plus the world/type/shape/style
 * accessors the genre preset writes. The real engine is proven by
 * the headless runs instead; these stubs exist so the genre tests
 * can see what a preset applied. stub_par_reset() restores the
 * PAR defaults — the genre tests call it before each apply, the
 * same state a fresh boot would have. */
static const ps_param_t stub_PAR[P_NPARAMS] = {
    {"ENERGY", 0, 100, 50}, {"DETAIL", 0, 100, 50}, {"DARK", 0, 100, 50}, {"DRIFT", 0, 100, 50},
    {"TEMPO", -86, 114, 0}, {"ROOT", -5, 6, 0}, {"FILLS", 0, 4, 3}, {"SIT OUT", 0, 100, 25},
    {"LEVEL", 0, 100, 80}, {"TUNE", -6, 6, 0}, {"DRIVE", 0, 100, 50}, {"PUNCH", 0, 100, 50},
    {"LEVEL", 0, 100, 80}, {"BITE", 0, 100, 50}, {"LENGTH", 0, 100, 50}, {"DRIVE", 0, 100, 50},
    {"LEVEL", 0, 100, 80}, {"HATS", 0, 100, 50}, {"TONE", 0, 100, 50}, {"CLAP", 0, 100, 50},
    {"LEVEL", 0, 100, 80}, {"DENSITY", 0, 100, 50}, {"RUNS", 0, 100, 50}, {"ECHO", 0, 100, 50},
    {"LEVEL", 0, 100, 50}, {"FEEDBACK", 0, 90, 42}, {"TONE", 0, 100, 50}, {"TIME", 0, 3, 0},
    {"LEVEL", 0, 100, 70}, {"COLOUR", 0, 100, 50}, {"AIR", 0, 100, 50}, {"WASH", 0, 100, 50},
    {"LEVEL", 0, 100, 70}, {"DENSITY", 0, 100, 50}, {"LENGTH", 0, 100, 50}, {"MUTATE", 0, 100, 50},
    {"BREAKS", 0, 100, 50}, {"LENGTH", 0, 4, 0}, {"LENGTH", 0, 2, 1}, {"GAP", 0, 3, 1},
    {"RANGE", 0, 100, 50}, {"SLIDE", 0, 100, 50}, {"BITE", 0, 100, 50}, {"DECAY", 0, 100, 50},
    {"SEND", 0, 100, 0}, {"SEND", 0, 100, 50},
    {"DECAY", 0, 100, 50}, {"DECAY", 0, 100, 50}, {"OPEN", 0, 100, 50}, {"DRIVE", 0, 100, 0},
    {"PITCH", -12, 12, 0}, {"SPREAD", 0, 100, 50}, {"MOTION", 0, 100, 50}, {"DEPTH", 0, 100, 50},
    {"MORPH", 0, 100, 40},
    {"MODE", 0, 7, 0}, {"LEVEL", 0, 100, 70}, {"OCTAVE", -1, 1, 0}, {"DENSITY", 0, 100, 50},
    {"DENSITY", 0, 100, 50}, {"MUTATE", 0, 100, 50}, {"JUMP", 0, 100, 50}, {"HOLD", 0, 100, 30},
    {"TONE", 0, 100, 40}, {"DECAY", 0, 100, 35}, {"MOD", 0, 100, 0}, {"DRIVE", 0, 100, 50},
};
static int16_t stub_par[P_NPARAMS];
static int stub_par_init = 0;
static void stub_par_reset(void)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++) stub_par[p] = (int16_t)stub_PAR[p].def;
    stub_energy = 50; stub_detail = 50;
    stub_par_init = 1;
}
const ps_param_t *ps_param(int p) { return &stub_PAR[(unsigned)p % P_NPARAMS]; }
int ps_get(int p) { if (p == P_ENERGY) return stub_energy; if (p == P_DETAIL) return stub_detail; if (!stub_par_init) stub_par_reset(); return stub_par[(unsigned)p % P_NPARAMS]; }
void ps_set(int p, int v)
{
    const ps_param_t *d = ps_param(p);
    int c;
    if (!stub_par_init) stub_par_reset();
    c = (v < d->lo ? d->lo : v > d->hi ? d->hi : v);
    stub_par[(unsigned)p % P_NPARAMS] = (int16_t)c;
    if (p == P_ENERGY) stub_energy = c;
    if (p == P_DETAIL) stub_detail = c;
}
int ps_bpm(void) { return 136 + ps_get(P_TEMPO); }   /* v24: the stub tempo follows P_TEMPO, as the real ps_bpm does */
/* wf14: the simulated transport behind the ps_cycle_pos stub.
 * The loop engines read their cycle position from it; the loop
 * tests' render helpers advance it per chunk rendered (the
 * bench's ps_render), at the stub tempo and the host rate, and
 * tests place it with stub_transport_seek(). 384 ticks a cycle. */
static double stub_cycle_ticks = 0.0;
double ps_cycle_pos(void) { return stub_cycle_ticks; }
static void stub_transport_seek(double ticks) { stub_cycle_ticks = ticks; }
static void stub_transport_advance(uint32_t frames)
{
    stub_cycle_ticks += (double)frames * ((double)ps_bpm() * 24.0 / (60.0 * (double)host_audio_rate()));
    if (stub_cycle_ticks >= 384.0) stub_cycle_ticks = fmod(stub_cycle_ticks, 384.0);
}
int ps_world_bpm(int w) { (void)w; return 136; }
void ps_world(int w) { stub_world = w; }
int ps_world_root(int w)
{
    static const int roots[8] = {29, 28, 30, 31, 28, 29, 30, 31};
    return roots[(unsigned)w % 8];
}
static int stub_type[6];
void ps_type(int part, int t) { if (part >= 0 && part < 6) stub_type[part] = t; }
int ps_type_now(int part) { return (part >= 0 && part < 6) ? stub_type[part] : 0; }
static int stub_bass_shape;
void ps_bass_shape(int k) { stub_bass_shape = k; }
int ps_bass_shape_now(void) { return stub_bass_shape; }
static int stub_line_style;
void ps_line_style(int v) { stub_line_style = v; }
int ps_line_style_now(void) { return stub_line_style; }
const char *ps_type_name(int part, int t)
{
    static const char *const N[6][6] = {
        {"SOLID", "HARD", "KNOCK", "ZIP", "CRACK", 0},
        {"ROUND", "BITTEN", "METAL", "HOLLOW", "SNAP", "NASAL"},
        {"HISS", "TIN", "TICK", "GRIT", "SEED", 0},
        {"ACID", "GLASS", "GROWL", "REED", "BEND", "CRUSH"},
        {"ALIVE", "METAL", "LIQUID", "SHARD", "GHOST", "RATCHET"},
        {"MIST", "CHIME", "DRONE", "GRAIN", "PULSE", 0},
    };   /* rows in PART_* order (psy.h: KICK, BASS, PERC, LINE, EVENTS, ATMOS) */
    return (part >= 0 && part < 6 && t >= 0 && t < 6 && N[part][t]) ? N[part][t] : "WORLD";
}
const char *ps_bass_shape_name(int k)
{
    static const char *const N[4] = {"AUTO", "K-B-B-B", "GALLOP", "OFFBEAT"};
    return N[(unsigned)k % 4];
}
const char *ps_line_style_name(int v)
{
    static const char *const N[3] = {"AUTO", "SPARSE", "RIFF"};
    return N[(unsigned)v % 3];
}
const char *ps_echo_time_name(int v)
{
    static const char *const N[4] = {"3/16", "1/8", "1/4T", "3/32"};
    return N[(unsigned)v % 4];
}
const char *ps_phase_name(int p, int v)
{
    static const char *const BRK[5] = {"WORLD", "4", "8", "16", "32"}, *const BLD[3] = {"2", "4", "8"},
                             *const GAP[4] = {"32", "64", "96", "128"};
    if (p == P_BREAK_LEN) return BRK[v < 0 ? 0 : v > 4 ? 4 : v];
    if (p == P_BUILD_LEN) return BLD[v < 0 ? 0 : v > 2 ? 2 : v];
    if (p == P_GAP) return GAP[v < 0 ? 0 : v > 3 ? 3 : v];
    return 0;
}
/* au_genre_apply: the patched rt/app/auto.h's entry point, stubbed
 * here (the test links host.c only, not the engine): record the call
 * so the genre tests can see the running set was moved onto the
 * genre. v25: it takes only the macros — the tempo is never moved
 * (the set's tempo base is the global BPM, and only the TEMPO knob
 * moves it), so there is no bpm to record and no auto_bpm refresh. */
static int stub_au_genre_calls, stub_au_genre_mac[4];
void au_genre_apply(const int mac[4])
{
    int k;
    stub_au_genre_calls++;
    for (k = 0; k < 4; k++) stub_au_genre_mac[k] = mac[k];
}
/* au_dice_reseed: the patched rt/app/auto.h's entry point for the
 * DICE full re-roll (v28), stubbed here — the test links host.c
 * only. Records the seed so the dice tests can see the roll
 * re-seeded the set/hand. */
static int stub_au_dice_reseed_calls;
static uint32_t stub_dice_seed;
void au_dice_reseed(uint32_t s)
{
    stub_au_dice_reseed_calls++;
    stub_dice_seed = s;
}
/* ps_glitch/ps_glitch_now: the MIX GLITCH knob's setter/getter
 * (rt/app/dsp/psy.c), stubbed here — the test links host.c only.
 * The stub records the amount, clamped as the real setter clamps. */
static int stub_glitch_amt;
void ps_glitch(int amt) { stub_glitch_amt = amt < 0 ? 0 : amt > 100 ? 100 : amt; }
int ps_glitch_now(void) { return stub_glitch_amt; }
/* ps_warp_amt/ps_warp_amt_now: the GLOBAL K4 WARP knob's setter/getter
 * (rt/app/dsp/psy.c), stubbed here — the test links host.c only.
 * The stub records the amount, clamped as the real setter clamps,
 * and defaults to 50 (the fx initializer's default). ps_warp_count
 * reads the stub's chop counts — the warplog path never fires in the
 * test binary (the firmware is not linked), so the counts stay 0
 * here; the headless runs prove the real counts. */
static int stub_warp_amt = 50;
void ps_warp_amt(int amt) { stub_warp_amt = amt < 0 ? 0 : amt > 100 ? 100 : amt; }
int ps_warp_amt_now(void) { return stub_warp_amt; }
int ps_warp_count(int t) { (void)t; return 0; }
/* ps_reverb_amt/ps_reverb_amt_now: the BUILD K4 REVERB knob's
 * setter/getter (rt/app/dsp/psy.c), stubbed here — the test links
 * host.c only. The stub records the amount, clamped as the real
 * setter clamps, and defaults to 35 (the fx initializer's
 * default). The plate itself is proven by the headless runs. */
static int stub_reverb_amt = 35;
void ps_reverb_amt(int amt) { stub_reverb_amt = amt < 0 ? 0 : amt > 100 ? 100 : amt; }
int ps_reverb_amt_now(void) { return stub_reverb_amt; }
/* ps_hook_level/mute/voice/meter + their _now getters: the MIX HOOK
 * track's host-side state (rt/app/dsp/psy.c), stubbed here — the
 * test links host.c only. The stubs clamp as the real setters clamp
 * (level 0..100, voice 0..6, meter 0..1) and default to the v25 mix
 * (level 100, unmuted, LUSH). */
static int stub_hook_level = 100, stub_hook_mute, stub_hook_voice;
static float stub_hook_meter;
void ps_hook_level(int v) { stub_hook_level = v < 0 ? 0 : v > 100 ? 100 : v; }
int ps_hook_level_now(void) { return stub_hook_level; }
void ps_hook_mute(int m) { stub_hook_mute = m ? 1 : 0; }
int ps_hook_mute_now(void) { return stub_hook_mute; }
/* ps_out: the engine's part-out (rt/app/dsp/psy.c), stubbed here —
 * the test links host.c only. Records the out state per part so
 * the dice full-roll tests can see LINE/EVENTS held out and
 * released over the 4-bar mix-in. */
static int stub_ps_out[NPART];
void ps_out(int part, int on) { if (part >= 0 && part < NPART) stub_ps_out[part] = on ? 1 : 0; }
void ps_hook_voice(int v) { stub_hook_voice = v < 0 ? 0 : v > 6 ? 6 : v; }
int ps_hook_voice_now(void) { return stub_hook_voice; }
void ps_hook_meter(float m) { stub_hook_meter = m < 0 ? 0 : m > 1 ? 1 : m; }
float ps_hook_meter_now(void) { return stub_hook_meter; }
/* wf13: ps_breaks_level/mute/meter + their _now getters: the MIX
 * BREAKS track's host-side state (rt/app/dsp/psy.c), stubbed here
 * like the HOOK track's above — same clamps (level 0..100, meter
 * 0..1), same defaults (level 100, unmuted). */
static int stub_breaks_level = 100, stub_breaks_mute;
static float stub_breaks_meter;
void ps_breaks_level(int v) { stub_breaks_level = v < 0 ? 0 : v > 100 ? 100 : v; }
int ps_breaks_level_now(void) { return stub_breaks_level; }
void ps_breaks_mute(int m) { stub_breaks_mute = m ? 1 : 0; }
int ps_breaks_mute_now(void) { return stub_breaks_mute; }
void ps_breaks_meter(float m) { stub_breaks_meter = m < 0 ? 0 : m > 1 ? 1 : m; }
float ps_breaks_meter_now(void) { return stub_breaks_meter; }
static int stub_expect_held;   /* v15: the splash test sets the logo state */
static int stub_autoplay;      /* v18: the rotation test sets AUTO PLAY on/off */
static int stub_chapter;       /* v18: the rotation test sets the chapter */
static int stub_meter[6];      /* v33: the cast tests set the part meters */
static int stub_mix_hook;      /* v35: the MIX-hook test sets the HOOK-strip state */
int r36s_expect(const char *what, int *got)
{
    if (!strncmp(what, "meter", 5) && what[5] >= '0' && what[5] <= '5'
        && what[6] == '\0') {
        if (got) *got = stub_meter[what[5] - '0'];
        return 0;
    }
    if (!strcmp(what, "held")) {
        if (got) *got = stub_expect_held;
        return 0;
    }
    if (!strcmp(what, "autoplay")) {
        if (got) *got = stub_autoplay;
        return 0;
    }
    if (!strcmp(what, "chapter")) {
        if (got) *got = stub_chapter;
        return 0;
    }
    if (!strcmp(what, "mix_hook")) {
        if (got) *got = stub_mix_hook;
        return 0;
    }
    if (got) *got = 0;
    return 0;
}
static int stub_autoplay_start_calls;   /* v20: the quit-cancel test counts the restore */
void r36s_autoplay_start(void) { stub_autoplay_start_calls++; }
static int stub_autoplay_on;   /* v18: the PLAY test sets AUTO PLAY on/off */
static int stub_autoplay_stop_calls;   /* v18: counts r36s_autoplay_stop() calls */
int r36s_autoplay_on(void) { return stub_autoplay_on; }
void r36s_autoplay_stop(void) { stub_autoplay_stop_calls++; }
static const char *stub_knob_names[5] = { "ENERGY", "DETAIL", "DARK", "DRIFT", "ENGINE" };
static int stub_knob_count = 4, stub_knob_window = 0;   /* v30: the tests set the count (5 on a track page) */
const char *r36s_knob_name(int k) { return (k >= 0 && k < stub_knob_count) ? stub_knob_names[k] : ""; }
static const char *stub_knob_values[5] = { "50", "50", "50", "50", "CORE" };
void r36s_knob_value(int k, char *buf, int n) { snprintf(buf, (size_t)n, "%s", (k >= 0 && k < stub_knob_count) ? stub_knob_values[k] : ""); }
/* v30 stubs: the knob count/window (app.c's in the real build), the
 * track-engine state and PERFORMANCE (psy.c's in the real build —
 * the name tables and set sizes copied, as the theme names above),
 * and the shed flag (the steering itself is app.c's, proven by the
 * headless perflog/PPM runs). */
int r36s_knob_count(void) { return stub_knob_count; }
int r36s_knob_window(void) { return stub_knob_window; }
/* max2ours stubs: the adopted-page renderer's app accessors. The
 * tests never enable adoption (fw_adopt_enable is main()'s call,
 * and main() is not the test entry), so render_frame() keeps the
 * LCD-copy path here and these exist to link part_fw.c: a zeroed
 * snapshot (page MAIN, nothing lit), white for every colour
 * forward, an empty knob bar. The psy stubs below are the
 * renderer's engine reads, in this file's usual style: ps_lane
 * hands back a fixed 16-step pattern, ps_stat 0, the rest inert
 * names/zeros. The adopted renderer's real output is proven by
 * the headless proof frames, not by these stubs. */
void r36s_adopt_pages(void) {}
void r36s_fw_snapshot(fw_state_t *s) { memset(s, 0, sizeof *s); s->page_name = "MAIN"; s->hue_full = 1536; }
uint16_t r36s_fw_col(int32_t base, int32_t v) { (void)base; (void)v; return 0xFFFF; }
uint16_t r36s_fw_txt(int32_t base, int32_t v) { (void)base; (void)v; return 0xFFFF; }
uint16_t r36s_fw_hsv(int32_t h, int32_t sat, int32_t v) { (void)h; (void)sat; (void)v; return 0xFFFF; }
uint16_t r36s_fw_lift(int32_t h, int32_t sat, int32_t v, int32_t lo) { (void)h; (void)sat; (void)v; (void)lo; return 0xFFFF; }
void r36s_knob_bar(int k, int *pos, int *span) { (void)k; if (pos) *pos = 0; if (span) *span = 0; }
int ps_stat(int which) { (void)which; return 0; }
int ps_lane(int lane, uint8_t out[24]) { (void)lane; for (int i = 0; i < 16; i++) out[i] = (uint8_t)(i % 4 == 0 ? 3 : 0); return 16; }
int ps_line_range(void) { return 12; }
const char *ps_event_name(int type) { (void)type; return "EVENT"; }
int ps_rhythm(void) { return -1; }
const char *ps_rhythm_name(int k) { (void)k; return "RHYTHM"; }
int ps_rec_state(void) { return 0; }
int ps_rec_bar(int *of) { if (of) *of = 4; return 1; }
int ps_ntypes(int part)   /* max2vstep: the real counts (psy.c TYPE_NAME rows); -1 = no part */
{
    static const int n[6] = { 5, 6, 5, 6, 6, 5 };   /* KICK BASS PERC LINE EVENTS ATMOS */
    return (part >= 0 && part < 6) ? n[part] : 1;
}
int ps_line_b_type_now(void) { return 0; }
const char *ps_line_b_type_name(int t) { (void)t; return "LINE2"; }
int ps_echo_kind_now(void) { return 0; }
const char *ps_echo_kind_name(int k) { (void)k; return "ECHO"; }
const char *ps_build_name(int k) { (void)k; return "BUILD"; }
const char *ps_end_name(int k) { (void)k; return "END"; }
/* v36: the selection push (host -> unity layer). The stub records
 * every push so the regression test can prove the selection really
 * travels — in v35 nothing carried it, and the strip window never
 * learned the selection existed. */
static int stub_knob_sel_shadow = -1, stub_knob_sel_pushes = 0;
void r36s_note_knob_sel(int sel) { stub_knob_sel_shadow = sel; stub_knob_sel_pushes++; }
int r36s_knob_sel_shadow(void) { return stub_knob_sel_shadow; }
static int stub_trk_eng[6], stub_trk_snd_[6];
/* v31: the unified list, copied from psy.c's TRK_ENGINES */
static const char *const stub_trk_engines[46] = { "CORE",
    "VA-VCF", "PHASE DIST", "SIXOP BANK 0", "SIXOP BANK 1", "SIXOP BANK 2",
    "WAVE TERRAIN", "STRING MACHINE", "CHIPTUNE", "VIRTUAL ANALOG", "WAVESHAPING",
    "FM", "GRAIN", "ADDITIVE", "WAVETABLE", "CHORD",
    "SPEECH", "SWARM", "NOISE", "PARTICLE", "STRING",
    "MODAL", "BASS DRUM", "SNARE", "HI-HAT",
    "DX9 DRUMS", "DX7 DRUMS", "ACOUSTIC", "BREAKBEAT", "909 KIT", "808 KIT",
    "ACID BASS", "ORGAN", "ANIMAL", "SAMPLER", "FORMANT",
    "WOBBLE", "REESE", "COWBELL", "EP", "GUITAR", "HOOVER", "RIDE KIT",
    "DJEMBE", "INSPIRATION", "BREAKS" };   /* wf12: engine 44 appended; wf13: engine 45 */
/* v36 stubs: the genre grammar (psy.c's in the real build) and
 * the ps_ui counters the grmlog script verb reads. The stub keeps
 * the last grammar set, so the genre tests can read it back. */
ps_ui_t ps_ui;
static ps_grammar_t stub_grammar;
void ps_grammar_set(const ps_grammar_t *g) { if (g) stub_grammar = *g; else memset(&stub_grammar, 0, sizeof stub_grammar); }
/* v39: the plate fault-injection arm (psy.c is not in this binary;
 * the script "fault" action references it). The watcher recovery
 * itself is proven at runtime in the qemu fault-injection run. */
static int stub_fault_armed;
void ps_fault_plate_nan(void) { stub_fault_armed++; }
/* v39: the watcher's psy-side API (part_main.c IS in this binary,
 * psy.c is not) — inert stubs; the recovery proof is the runtime
 * fault-injection run, not this suite. */
void ps_health(ps_health_t *h) { memset(h, 0, sizeof *h); }
void ps_master_reset(void) { }
void ps_engine_reset(void) { }
int ps_play_toggles(void) { return 0; }
void ps_grammar_get(ps_grammar_t *g) { if (g) *g = stub_grammar; }
int ps_track_nengines(int part) { (void)part; return 46; }   /* wf12: + INSPIRATION; wf13: + BREAKS */
void ps_track_engine(int part, int idx)
{
    if (part < 0 || part >= NPART) return;
    stub_trk_eng[part] = idx < 0 ? 0 : idx >= ps_track_nengines(part) ? ps_track_nengines(part) - 1 : idx;
}
int ps_track_engine_now(int part) { return part < 0 || part >= NPART ? 0 : stub_trk_eng[part]; }
int ps_track_snd(int part) { return part < 0 || part >= NPART ? 0 : stub_trk_snd_[part]; }
const char *ps_track_engine_name(int part, int idx)
{
    (void)part;
    if (idx < 0) idx = 0;
    return stub_trk_engines[idx > 45 ? 45 : idx];
}
static int stub_perf = 1, stub_shed;
void ps_perf(int mode) { stub_perf = mode < 0 ? 0 : mode > 2 ? 2 : mode; }
int ps_perf_now(void) { return stub_perf; }
int ps_shedding(void) { return stub_shed; }
/* max2vstep: one right-stick X flick through the real ev_abs
 * path (deflect past the deadzone, back to centre). */
static void vstep_test_flick(int dir)
{
    ev_abs(ABS_RX, dir > 0 ? 25000 : -25000);
    ev_abs(ABS_RX, 0);
}

/* v29e: strip geometry probe — non-zero pixels in one cell of the
 * knob strip's name row (y 390..405), cell k at x 12+k*118. */
static int strip_cell_px(int k)
{
    int n = 0;
    for (int y = 390; y <= 405; y++)
        for (int x = 12 + k * 118; x < 12 + k * 118 + 110; x++)
            if (frame640[y * 640 + x] != 0) n++;
    return n;
}
static int strip_red_px(void)   /* DSv1: the focus colour — amber ch_sel now, was theme red */
{
    int n = 0;
    for (int y = 390; y <= 405; y++)
        for (int x = 0; x < 640; x++)
            if (frame640[y * 640 + x] == ch_sel) n++;
    return n;
}
int r36s_au_nch(void) { return 0; }
int r36s_au_chapter_bpm(int i) { (void)i; return -1; }
/* v14 stubs for the VIS accessors. stub_page is the firmware page the
 * host sees (default GLOBAL = 16, the last page); stub_tick is the
 * engine tick (24 per beat). Part colours return distinct values per
 * part so the render test can tell the bars apart; the world-name
 * colours differ per character index. */
static int stub_page = 16;
static uint32_t stub_tick;
int r36s_page_now(void) { return stub_page; }
int r36s_page_count(void) { return 17; }
const char *r36s_page_name(void) { return stub_page == 16 ? "GLOBAL" : stub_page == 0 ? "MAIN" : "OTHER"; }
uint32_t r36s_beat_tick(void) { return stub_tick; }
uint16_t r36s_vis_part_col(int part, int v) { (void)v; return (uint16_t)(0x1000 + (part & 7) * 0x100); }
uint16_t r36s_vis_hue(int32_t h, int32_t sat, int32_t v) { (void)h; (void)sat; (void)v; return 0xFFFF; }
uint16_t r36s_vis_world_col(int i) { return (uint16_t)(0x2000 + (i & 15) * 0x100); }

/* small CRC-32 (IEEE) for building synthetic FMB1 files */
static uint32_t test_crc32(const uint8_t *p, size_t n)
{
    static uint32_t tab[256];
    static int made = 0;
    if (!made) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            tab[i] = c;
        }
        made = 1;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = tab[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

/* max2: DJEMBE measurement helper — one voice (dsp 42) struck
 * every 16 blocks at (note, vel), neutral page params; returns
 * the struck sound's RMS, peak, mean spectral centroid (Hz)
 * and zero-crossing rate (per second — a robust dominant-pitch
 * proxy at membrane frequencies, where a 256-point FFT's bins
 * are too coarse to separate 70 Hz from 280 Hz cleanly). */
static void test_djembe_measure(float note, float vel, double *rms_out, double *cent_out,
                                double *peak_out, double *zcr_out)
{
    static float ob[256], ab[256], win[256], mags[128];
    static double magacc[128];
    macro_voice_t *v = macro_voice_new();
    double ss = 0, peak = 0, prev = 0;
    long ns = 0, crossings = 0;
    for (int k = 0; k < 128; k++) magacc[k] = 0;
    if (!v) { *rms_out = 0; *cent_out = 0; *peak_out = 0; *zcr_out = 0; return; }
    macro_voice_engine_raw(v, 42);
    macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
    for (int b = 0; b < 240; b++) {
        if (b % 16 == 0) { macro_voice_note(v, note, vel); macro_voice_trigger(v, 0); }
        macro_voice_render(v, ob, ab, 256);
        if (b >= 16) {
            for (int i2 = 0; i2 < 256; i2++) {
                double s = ob[i2];
                double a = s < 0 ? -s : s;
                if (a > peak) peak = a;
                if ((prev < 0 && s >= 0) || (prev >= 0 && s < 0)) crossings++;
                prev = s;
                ss += s * s; ns++;
                win[i2] = (float)s * 32768.0f;
            }
            vis_fft(win, mags);
            for (int k = 1; k < 128; k++) magacc[k] += mags[k];
        }
    }
    macro_voice_free(v);
    {
        double cnum = 0, cden = 0;
        for (int k = 1; k < 128; k++) { cnum += (k * 44100.0 / 256.0) * magacc[k]; cden += magacc[k]; }
        *rms_out = sqrt(ss / (double)(ns ? ns : 1));
        *cent_out = cden > 0 ? cnum / cden : 0;
        *peak_out = peak;
        *zcr_out = ns ? (double)crossings * 44100.0 / (double)ns : 0;
    }
}

/* Build a synthetic FMB1 image (valid RHTD settings record, 148 bytes,
 * world byte as given) into out; returns the image length (184).
 * Shared by the v10 migration test and the v23 legacy-name tests. */
static size_t make_fmb1(uint8_t *out, uint8_t world)
{
    uint8_t rec[148];
    memset(rec, 0, sizeof rec);
    rec[0] = 'R'; rec[1] = 'H'; rec[2] = 'T'; rec[3] = 'D';
    rec[4] = world;  /* world */
    rec[5] = 1;      /* lights */
    rec[142] = 1;    /* auto_len */
    rec[144] = 50;   /* auto_perf */
    uint8_t *w = out;
    memcpy(w, "FMB1", 4); w += 4;
    uint32_t cnt = 2, len = 8 + 148 + 8 + 4;
    memcpy(w, &cnt, 4); w += 4;
    memcpy(w, &len, 4); w += 4;
    uint32_t on = 0, ol = 148;
    memcpy(w, &on, 4); w += 4;
    memcpy(w, &ol, 4); w += 4;
    memcpy(w, rec, 148); w += 148;
    on = 1; ol = 4;
    memcpy(w, &on, 4); w += 4;
    memcpy(w, &ol, 4); w += 4;
    memcpy(w, "PNL!", 4); w += 4;
    uint32_t crc = test_crc32(out, (size_t)(w - out));
    memcpy(w, &crc, 4); w += 4;
    return (size_t)(w - out);
}

/* Write n bytes to a file; 0 on success. */
static int write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t w = fwrite(data, 1, n, f);
    fclose(f);
    return w == n ? 0 : -1;
}

/* The world byte (record offset 4) of a store0 file, or -1. */
static int read_world(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint8_t rec[148];
    size_t n = fread(rec, 1, sizeof rec, f);
    fclose(f);
    return n == 148 ? (int)rec[4] : -1;
}

static int failures;
#define CHECK(cond, ...) do { \
    if (cond) { printf("ok: "); printf(__VA_ARGS__); printf("\n"); } \
    else { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static void set_bit(unsigned long *bits, int code)
{
    bits[code / 64] |= 1UL << (code % 64);
}

/* v7: mocks for alsa_retry_busy(). */
static int mock_calls, mock_busy_left;
static int mock_busy_then_ok(void *ctx)
{
    (void)ctx;
    mock_calls++;
    if (mock_busy_left > 0) { mock_busy_left--; return -EBUSY; }
    return 0;
}
static int mock_always_busy(void *ctx)
{
    (void)ctx;
    mock_calls++;
    return -EBUSY;
}
static int mock_fail_fast(void *ctx)
{
    (void)ctx;
    mock_calls++;
    return -EIO;
}

int main(void)
{
    /* v10 default: gain 1.0x (MASTER is full now — v9's 2.0x boost is
     * gone). Check before the gain tests below mutate audio_gain. */
    CHECK(audio_gain == 1.0, "v10 default gain is 1.0x (was 2.0x in v9)");
    /* --- the v5 bug, exactly: BTN_SOUTH (0x130) and BTN_DPAD_UP (0x220)
     * in a 12-long array must classify as a gamepad. In v5 the array
     * was 4 longs, so both reads were out of bounds (indices 4 and 8)
     * and returned 0 from unpopulated stack. --- */
    unsigned long kb[EV_KEY_LONGS] = {0};
    unsigned long ab[EV_ABS_LONGS] = {0};
    int gamepad, keyboard, anykey, hasabs;
    set_bit(kb, BTN_SOUTH);
    set_bit(kb, BTN_DPAD_UP);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(gamepad == 1, "BTN_SOUTH+BTN_DPAD_UP -> gamepad (v5 bug)");
    CHECK(keyboard == 0, "BTN_SOUTH+BTN_DPAD_UP -> not keyboard");
    CHECK(anykey == 1, "BTN_SOUTH+BTN_DPAD_UP -> anykey");
    CHECK(0x130 / 64 >= 4, "BTN_SOUTH index %d is out of range for v5's 4-long array", 0x130 / 64);
    CHECK(0x220 / 64 >= 4, "BTN_DPAD_UP index %d is out of range for v5's 4-long array", 0x220 / 64);
    CHECK(EV_KEY_LONGS == 12, "EV_KEY_LONGS is 12 (KEY_MAX 0x2ff)");

    /* every other gamepad button also classifies */
    memset(kb, 0, sizeof kb);
    set_bit(kb, BTN_START);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(gamepad == 1, "BTN_START -> gamepad");
    memset(kb, 0, sizeof kb);
    set_bit(kb, BTN_THUMBL);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(gamepad == 1, "BTN_THUMBL (L3) -> gamepad");

    /* keyboard: KEY_A only */
    memset(kb, 0, sizeof kb);
    set_bit(kb, KEY_A);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(keyboard == 1 && gamepad == 0, "KEY_A -> keyboard only");

    /* axes-only device (sticks, no buttons) is accepted via hasabs */
    memset(kb, 0, sizeof kb);
    memset(ab, 0, sizeof ab);
    set_bit(ab, ABS_X);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(hasabs == 1 && anykey == 0, "ABS_X only -> hasabs, not anykey");

    /* empty device is rejected by the caller (anykey==0 && hasabs==0) */
    memset(kb, 0, sizeof kb);
    memset(ab, 0, sizeof ab);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(anykey == 0 && hasabs == 0 && gamepad == 0 && keyboard == 0,
          "empty bits -> nothing set");

    /* top bit: KEY_MAX (0x2ff) fits inside the 12-long array */
    memset(kb, 0, sizeof kb);
    set_bit(kb, KEY_MAX);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(anykey == 1, "KEY_MAX bit fits (no overflow past 12 longs)");

    /* power key: any EV_KEY bit counts for acceptance (rk8xx_pwrkey) */
    memset(kb, 0, sizeof kb);
    set_bit(kb, KEY_POWER);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(anykey == 1 && gamepad == 0, "KEY_POWER -> anykey, not gamepad");

    /* --- ALSA hw_params construction --- */
    struct snd_pcm_hw_params hp;
    alsa_build_hw_params(&hp);
    CHECK(hp.masks[SNDRV_PCM_HW_PARAM_ACCESS].bits[0] == (1u << SNDRV_PCM_ACCESS_RW_INTERLEAVED),
          "access mask = RW_INTERLEAVED (%d)", SNDRV_PCM_ACCESS_RW_INTERLEAVED);
    CHECK(hp.masks[SNDRV_PCM_HW_PARAM_FORMAT].bits[0] == (1u << SNDRV_PCM_FORMAT_S16_LE),
          "format mask = S16_LE (%d)", SNDRV_PCM_FORMAT_S16_LE);
    CHECK(hp.masks[SNDRV_PCM_HW_PARAM_SUBFORMAT].bits[0] == (1u << SNDRV_PCM_SUBFORMAT_STD),
          "subformat mask = STD");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 2 &&
          hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].max == 2,
          "channels = 2");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_RATE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 44100 &&
          hp.intervals[SNDRV_PCM_HW_PARAM_RATE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].max == 44100,
          "rate = 44100");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 1024,
          "period = 1024");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_BUFFER_SIZE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 8192,
          "buffer = 8192");
    CHECK(hp.rmask == ~0u, "rmask = all params");

    /* interval helpers */
    struct snd_interval iv = { .min = 512, .max = 2048, .integer = 1 };
    CHECK(pcm_iv_pick(&iv, 1024) == 1024, "pick inside range");
    CHECK(pcm_iv_pick(&iv, 100) == 512, "pick clamps to min");
    CHECK(pcm_iv_pick(&iv, 9999) == 2048, "pick clamps to max");
    CHECK(pcm_iv_contains(&iv, 1024) && !pcm_iv_contains(&iv, 100),
          "contains() works");

    /* UAPI struct sizes (the _Static_asserts in host.c already check
     * these at compile time; repeat here so the test output shows them) */
    CHECK(sizeof(struct snd_pcm_hw_params) == 608, "hw_params is 608 bytes");
    CHECK(sizeof(struct snd_pcm_sw_params) == 136, "sw_params is 136 bytes");

    /* --- v7: playback-node matcher (the double-probe bug) ---
     * sscanf("pcmC0D0c", "pcmC%uD%up") returns 2 — both %u convert
     * before the trailing literal 'p' fails — so v6 collected the
     * CAPTURE node as a playback candidate and probed pcmC0D0p twice.
     * The matcher must require the trailing 'p' and full consumption. */
    CHECK(alsa_is_playback_node("pcmC0D0p") == 1, "pcmC0D0p is a playback node");
    CHECK(alsa_is_playback_node("pcmC0D0c") == 0, "pcmC0D0c is NOT a playback node (v6 bug)");
    CHECK(alsa_is_playback_node("pcmC10D2p") == 1, "pcmC10D2p is a playback node");
    CHECK(alsa_is_playback_node("pcmC1D0c") == 0, "pcmC1D0c is NOT a playback node");
    CHECK(alsa_is_playback_node("controlC0") == 0, "controlC0 is not a node");
    CHECK(alsa_is_playback_node("pcmC0D0") == 0, "pcmC0D0 (no suffix) is not a node");
    CHECK(alsa_is_playback_node("pcmC0D0pp") == 0, "pcmC0D0pp is not a node");
    CHECK(alsa_is_playback_node("timer") == 0, "timer is not a node");
    CHECK(alsa_is_playback_node("") == 0, "empty name is not a node");

    /* --- v7: scan a fake /dev/snd (the R36S's exact listing) --- */
    {
        char dir[] = "/tmp/v7fakesndXXXXXX";
        CHECK(mkdtemp(dir) != NULL, "mkdtemp for fake /dev/snd");
        const char *entries[] = { "by-path", "pcmC0D0c", "pcmC0D0p", "controlC0", "seq", "timer" };
        for (size_t k = 0; k < sizeof entries / sizeof *entries; k++) {
            char p[128];
            snprintf(p, sizeof p, "%s/%s", dir, entries[k]);
            if (!strcmp(entries[k], "by-path")) mkdir(p, 0755);
            else { int fd = open(p, O_CREAT | O_WRONLY, 0644); if (fd >= 0) close(fd); }
        }
        char nodes[8][64];
        int n = alsa_scan_nodes_dir(dir, nodes, 8);
        CHECK(n == 1, "fake R36S /dev/snd yields exactly 1 candidate (was 2 in v6)");
        if (n == 1) {
            char want[128];
            snprintf(want, sizeof want, "%s/pcmC0D0p", dir);
            CHECK(strcmp(nodes[0], want) == 0, "the 1 candidate is pcmC0D0p");
        }
        /* several cards/devices: sorted, capture nodes ignored */
        char dir2[] = "/tmp/v7fakesndXXXXXX";
        CHECK(mkdtemp(dir2) != NULL, "mkdtemp for second fake /dev/snd");
        const char *e2[] = { "pcmC1D0p", "pcmC0D1p", "pcmC0D0p", "pcmC0D0c", "controlC1" };
        for (size_t k = 0; k < sizeof e2 / sizeof *e2; k++) {
            char p[128];
            snprintf(p, sizeof p, "%s/%s", dir2, e2[k]);
            int fd = open(p, O_CREAT | O_WRONLY, 0644); if (fd >= 0) close(fd);
        }
        n = alsa_scan_nodes_dir(dir2, nodes, 8);
        CHECK(n == 3, "3 playback nodes found, capture ignored");
        if (n == 3) {
            char w0[128], w1[128], w2[128];
            snprintf(w0, sizeof w0, "%s/pcmC0D0p", dir2);
            snprintf(w1, sizeof w1, "%s/pcmC0D1p", dir2);
            snprintf(w2, sizeof w2, "%s/pcmC1D0p", dir2);
            CHECK(strcmp(nodes[0], w0) == 0 && strcmp(nodes[1], w1) == 0 &&
                  strcmp(nodes[2], w2) == 0, "candidates sorted C0D0, C0D1, C1D0");
        }
    }

    /* --- v7: EBUSY retry helper with mocks --- */
    {
        mock_calls = 0; mock_busy_left = 2;
        int rc = alsa_retry_busy(mock_busy_then_ok, NULL, mono_ms() + 10000, "mock-node");
        CHECK(rc == 0 && mock_calls == 3, "EBUSY twice then ok -> success in 3 attempts");
    }
    {
        mock_calls = 0;
        int rc = alsa_retry_busy(mock_always_busy, NULL, mono_ms() + 1200, "mock-node");
        CHECK(rc == -EBUSY && mock_calls >= 3 && mock_calls <= 5,
              "always busy -> -EBUSY at deadline (%d attempts)", mock_calls);
    }
    {
        mock_calls = 0;
        int rc = alsa_retry_busy(mock_fail_fast, NULL, mono_ms() + 10000, "mock-node");
        CHECK(rc == -EIO && mock_calls == 1, "non-EBUSY error -> no retry, 1 attempt");
    }

    /* --- v9: software gain stage ---
     * gain 1.0 must be a bit-identical no-op (the headless
     * regression mode); 2.0 doubles and clamps at full scale. */
    {
        int16_t buf[8] = { 100, -100, 16000, -16000, 20000, -20000, 32767, -32768 };
        int16_t orig[8];
        memcpy(orig, buf, sizeof buf);
        audio_gain = 1.0; gain_clips = 0; gain_peak = 0; gain_sum_sq = 0; gain_frames = 0;
        gain_apply(buf, 4);
        CHECK(memcmp(buf, orig, sizeof buf) == 0, "gain 1.0 leaves samples bit-identical");
        CHECK(gain_clips == 0, "gain 1.0 clips nothing");
        CHECK(gain_peak > 0.999 && gain_peak <= 1.0, "gain 1.0 measures peak %.3f", gain_peak);
        CHECK(gain_frames == 4, "gain 1.0 counts 4 frames");
        memcpy(buf, orig, sizeof buf);
        audio_gain = 2.0; gain_clips = 0; gain_peak = 0; gain_sum_sq = 0; gain_frames = 0;
        gain_apply(buf, 4);
        CHECK(buf[0] == 200 && buf[1] == -200, "gain 2.0 doubles small samples");
        CHECK(buf[2] == 32000 && buf[3] == -32000, "gain 2.0 doubles 16000 -> 32000");
        CHECK(buf[4] == 32767 && buf[5] == -32768, "gain 2.0 clamps 20000 -> full scale");
        CHECK(buf[6] == 32767 && buf[7] == -32768, "gain 2.0 keeps full scale clamped");
        CHECK(gain_clips == 4, "gain 2.0 counts 4 clipped samples (got %llu)",
              (unsigned long long)gain_clips);
        CHECK(gain_peak > 0.999 && gain_peak <= 1.0, "gain 2.0 peak is full scale (%.5f)", gain_peak);
    }

    /* --- v9: slow-tape resampler ---
     * Ramp input (L = i*100, R = -i*100), 128 frames per block. */
    {
        int16_t in[128 * 2], out[TAPE_OUT_FRAMES * 2];
        for (int i = 0; i < 128; i++) { in[i * 2] = i * 100; in[i * 2 + 1] = -i * 100; }
        /* ratio 1.0: identity except the last frame, which is held
         * for the next block (it needs the next frame to interpolate). */
        tape_ratio = 1.0; tape_target = 1.0; tape_active = 0;
        tape_pos = 0.0; tape_base = 0; tape_prev[0] = tape_prev[1] = 0;
        uint32_t n = tape_feed(in, 128, out, TAPE_OUT_FRAMES);
        CHECK(n == 127, "tape ratio 1.0 yields 127 of 128 frames (last held)");
        int ident = 1;
        for (uint32_t i = 0; i < n; i++)
            if (out[i * 2] != in[i * 2] || out[i * 2 + 1] != in[i * 2 + 1]) ident = 0;
        CHECK(ident, "tape ratio 1.0 output == input (identity)");
        /* ratio 2.0: 254 frames, interpolated halfway values. */
        tape_ratio = 2.0; tape_target = 2.0; tape_active = 1;
        tape_pos = 0.0; tape_base = 0; tape_prev[0] = tape_prev[1] = 0;
        n = tape_feed(in, 128, out, TAPE_OUT_FRAMES);
        CHECK(n == 254, "tape ratio 2.0 yields 254 frames from 128 (got %u)", n);
        CHECK(out[0] == 0 && out[1] == 0, "tape 2.0 first frame is in[0]");
        CHECK(out[2] == 50 && out[3] == -50, "tape 2.0 second frame is the 0.5 interpolation");
        CHECK(out[4] == 100 && out[5] == -100, "tape 2.0 third frame is in[1]");
        CHECK(out[2 * 253] == 12650 && out[2 * 253 + 1] == -12650,
              "tape 2.0 last frame is the 126.5 interpolation");
        /* cross-block continuity: the next block continues from the
         * held position, interpolating across the block boundary. */
        int16_t in2[128 * 2];
        for (int i = 0; i < 128; i++) { in2[i * 2] = (128 + i) * 100; in2[i * 2 + 1] = -(128 + i) * 100; }
        n = tape_feed(in2, 128, out, TAPE_OUT_FRAMES);
        CHECK(n == 256, "tape 2.0 second block yields 256 frames (got %u)", n);
        /* After block 1 the stream sits exactly at position 127.0
         * (in[127] = 12700, held for this block), so the first
         * outputs are 12700, 12750 (the -0.5 interpolation across
         * the boundary), 12800 (in2[0]). */
        CHECK(out[0] == 12700 && out[1] == -12700,
              "tape 2.0 first frame of block 2 is the held in[127]");
        CHECK(out[2] == 12750 && out[3] == -12750,
              "tape 2.0 second frame of block 2 interpolates across the boundary (12700/12800)");
        CHECK(out[4] == 12800 && out[5] == -12800,
              "tape 2.0 third frame of block 2 is in2[0]");
    }

    /* --- v9: tempo mode selection (logmsg noise on mode change is
     * expected — it goes to stderr in the test). --- */
    {
        tempo_opt = 0; tape_active = 0; tape_ratio = 1.0; tape_target = 1.0;
        tempo_update(0.5);
        CHECK(tape_active == 1 && tape_target == 2.0, "auto r=0.5 -> tape, ratio 2.0");
        tempo_update(1.0);
        CHECK(tape_active == 0 && tape_target == 1.0, "auto r=1.0 -> full");
        tempo_update(0.85);
        CHECK(tape_active == 1, "auto r=0.85 -> tape (threshold 0.9)");
        tempo_update(0.95);
        CHECK(tape_active == 0, "auto r=0.95 -> full");
        tempo_opt = 1; /* --tempo full */
        tempo_update(0.5);
        CHECK(tape_active == 0 && tape_target == 1.0, "--tempo full never stretches, even at r=0.5");
        tempo_opt = 2; /* --tempo tape */
        tempo_update(1.0);
        CHECK(tape_active == 0 && tape_target == 1.0, "--tempo tape at r=1.0 -> ratio 1 (no stretch needed)");
        tempo_update(0.4);
        CHECK(tape_active == 1 && tape_target == 2.5, "--tempo tape r=0.4 -> ratio 2.5");
        tempo_update(0.1);
        CHECK(tape_target == 4.0, "ratio clamped to 4.0 at r=0.1");
        tempo_opt = 0;
        tempo_update(1.0);
        CHECK(tape_active == 0, "back to auto r=1.0 -> full");
    }

    /* --- v10: virtual headless clock ---
     * plat_ms()/plat_ticks24() read the rendered ms when the virtual
     * clock is on (headless), the wall clock when it is off. Without
     * it the logo (timed by plat_ms) never finished in a headless run
     * and boot_hold silenced everything. */
    {
        plat_set_virt_clock(1, 5000);
        CHECK(plat_ms() == 5000, "virtual clock: plat_ms() == 5000");
        CHECK(plat_ticks24() == 5000u * 24000u, "virtual clock: plat_ticks24() == 5000ms * 24 ticks/us");
        plat_set_virt_clock(1, 0);
        CHECK(plat_ms() == 0 && plat_ticks24() == 0, "virtual clock at 0 reads 0");
        plat_set_virt_clock(0, 0);
        CHECK(plat_ms() > 1000, "virtual clock off: plat_ms() is the wall clock (%u)", plat_ms());
    }

    /* --- v10: live layer latch / momentary ---
     * Quick click (< 350 ms) toggles the latch; long press (>= 350 ms)
     * is momentary and ends off. The boundary is exactly 350 ms. */
    {
        memset(live_latched, 0, sizeof live_latched);
        memset(live_src_active, 0, sizeof live_src_active);
        memset(live_key_down, 0, sizeof live_key_down);
        live_cursor = 0;
        now_ms = 1000; live_press(0, 3);
        now_ms = 1100; live_release(0);
        CHECK(live_latched[3] == 1, "quick click (100 ms) latches cell 3");
        now_ms = 1200; live_press(0, 3);
        now_ms = 1300; live_release(0);
        CHECK(live_latched[3] == 0, "second quick click un-latches cell 3");
        now_ms = 1400; live_press(0, 3);
        now_ms = 2000; live_release(0);
        CHECK(live_latched[3] == 0, "600 ms hold is momentary, ends off");
        now_ms = 2100; live_press(0, 3);
        now_ms = 2449; live_release(0);
        CHECK(live_latched[3] == 1, "349 ms hold still counts as a click (boundary)");
        now_ms = 2500; live_press(0, 3);
        now_ms = 2850; live_release(0);
        CHECK(live_latched[3] == 0, "350 ms hold is momentary (boundary)");
        stub_echo = 1;
        CHECK(live_grid_active() == 1, "grid active when the app is on the ECHO page");
        stub_echo = 0;
        CHECK(live_grid_active() == 0, "grid inactive off the ECHO page");
        CHECK(live_playing() == 1, "live_playing() reads ps_playing()");
    }

    /* --- v10: script punches match the real buttons ---
     * The evdev path is: A punches the cell under the cursor, B/X/Y
     * punch fixed cells 1/2/3 (the G3/A3/B3 white keys). The script
     * models exactly that (kind 6 passes the cursor for A, the
     * button index for B/X/Y). This script moves the cursor to 2
     * then clicks A, B, X, Y in turn: A latches cell 2, B latches
     * cell 1, X un-latches cell 2, Y latches cell 3 — final mask
     * 0x000A. (An earlier draft of this test "fixed" the script to
     * punch the cursor for all four — that was wrong: it diverged
     * from the hardware. Reverted; the v9 script was faithful.) */
    {
        memset(live_latched, 0, sizeof live_latched);
        memset(live_src_active, 0, sizeof live_src_active);
        memset(live_key_down, 0, sizeof live_key_down);
        live_cursor = 0;
        n_script_evs = 0;
        script_parse("100:cur:2:0,200:aclick,300:bclick,400:xclick,500:yclick");
        for (uint32_t ms = 100; ms <= 600; ms++) {
            now_ms = ms;
            script_apply(ms);
        }
        uint32_t mask = 0;
        for (int i = 0; i < 16; i++) if (live_latched[i]) mask |= 1u << i;
        CHECK(mask == 0x000a, "script: A->cursor, B/X/Y->cells 1/2/3 (mask 0x%04x, expected 0x000a)", mask);
        CHECK(live_cursor == 2, "script: cursor is 2 after cur:2:0");
    }

    /* --- v10: FMB1 migration ---
     * A v9 warp.flash (FMB1: magic, count, length, per-object
     * number/length/bytes, CRC-32) beside the binary is copied once
     * into warp.store0. The record here is a valid RHTD
     * settings record (148 bytes incl. struct padding, world 5,
     * all-zero params — 0 is in range for every parameter). */
    {
        char dir[] = "/tmp/v10migtestXXXXXX";
        CHECK(mkdtemp(dir) != NULL, "mkdtemp for migration test");
        snprintf(store_dir, sizeof store_dir, "%s", dir);
        migrate_v9_flash();
        char p0[600];
        snprintf(p0, sizeof p0, "%s/warp.store0", dir);
        CHECK(access(p0, F_OK) != 0, "no flash file -> no store0, no crash");
        uint8_t flash[184];
        size_t flen = make_fmb1(flash, 5);
        CHECK(flen == sizeof flash, "synthetic FMB1 is %zu bytes", flen);
        char fp[600];
        snprintf(fp, sizeof fp, "%s/warp.flash", dir);
        CHECK(write_file(fp, flash, flen) == 0, "synthetic flash written");
        migrate_v9_flash();
        CHECK(access(p0, F_OK) == 0, "valid flash -> store0 created");
        CHECK(read_world(p0) == 5, "store0 is the 148-byte record, world byte 5");
        /* a corrupted flash (one record byte flipped) must not migrate */
        remove(p0);
        FILE *f = fopen(fp, "r+b");
        if (f) { fseek(f, 20, SEEK_SET); uint8_t b = 0xFF; fwrite(&b, 1, 1, f); fclose(f); }
        migrate_v9_flash();
        CHECK(access(p0, F_OK) != 0, "bad CRC -> no store0, no crash");
    }

    /* --- v23: the Warp store names are the only ones read ---
     * warp.store0, when present, is the live settings file and the
     * flash is ignored; a warp.flash migrates only when no store
     * exists; files under any other name in the folder (including
     * the pre-Warp legacy names) are never picked up. */
    {
        uint8_t flash[184];
        char dir[] = "/tmp/v23storetestXXXXXX";
        CHECK(mkdtemp(dir) != NULL, "mkdtemp for v23 store test");
        snprintf(store_dir, sizeof store_dir, "%s", dir);
        char p0[600], p1[600], fp[600], other[600], other0[600];
        snprintf(p0, sizeof p0, "%s/warp.store0", dir);
        snprintf(p1, sizeof p1, "%s/warp.store1", dir);
        snprintf(fp, sizeof fp, "%s/warp.flash", dir);
        snprintf(other, sizeof other, "%s/old-settings.flash", dir);
        snprintf(other0, sizeof other0, "%s/old-settings.store0", dir);
        /* (a) warp.store0 present: the flash is ignored, the store
         * record is left exactly as it was, no store1 appears. */
        uint8_t rec[148];
        memset(rec, 0, sizeof rec);
        rec[0] = 'R'; rec[1] = 'H'; rec[2] = 'T'; rec[3] = 'D';
        rec[4] = 5;
        CHECK(write_file(p0, rec, sizeof rec) == 0, "warp store0 written, world 5");
        size_t flen = make_fmb1(flash, 7);
        CHECK(write_file(fp, flash, flen) == 0, "warp.flash written, world 7");
        migrate_v9_flash();
        CHECK(read_world(p0) == 5, "existing warp.store0 wins over warp.flash (world 5, not 7)");
        CHECK(access(p1, F_OK) != 0, "flash ignored -> no store1 created");
        CHECK(access(fp, F_OK) == 0, "ignored flash left in place");
        /* (b) no store: warp.flash migrates, world byte preserved,
         * and a second migration changes nothing (store now wins). */
        remove(p0);
        migrate_v9_flash();
        CHECK(access(p0, F_OK) == 0, "warp.flash -> warp.store0 created");
        CHECK(read_world(p0) == 7, "migrated store0 is the flash's world 7");
        flen = make_fmb1(flash, 5);
        CHECK(write_file(fp, flash, flen) == 0, "warp.flash rewritten, world 5");
        migrate_v9_flash();
        CHECK(read_world(p0) == 7, "second migrate leaves warp.store0 alone (world 7)");
        CHECK(access(fp, F_OK) == 0, "flash left in place after migration");
        remove(p0); remove(fp);
        /* (c) flash/store files under any other name are not read
         * and are left in place. */
        flen = make_fmb1(flash, 5);
        CHECK(write_file(other, flash, flen) == 0, "differently-named flash written");
        CHECK(write_file(other0, rec, sizeof rec) == 0, "differently-named store written");
        migrate_v9_flash();
        CHECK(access(p0, F_OK) != 0, "differently-named files ignored -> no store0, no crash");
        CHECK(access(p1, F_OK) != 0, "no store1 appears either");
        CHECK(access(other, F_OK) == 0, "differently-named flash left in place");
        CHECK(access(other0, F_OK) == 0, "differently-named store left in place");
    }

    /* --- v13: knob select (L2/R2) + left stick X drives the selected knob --- */
    knob_sel = 0;
    knob_select_next();
    CHECK(knob_sel == 1, "knob next: K1 -> K2");
    knob_select_next();
    CHECK(knob_sel == 2, "knob next: K2 -> K3");
    knob_select_next();
    CHECK(knob_sel == 3, "knob next: K3 -> K4");
    knob_select_next();
    CHECK(knob_sel == 0, "knob next: K4 wraps to K1");
    knob_select_prev();
    CHECK(knob_sel == 3, "knob prev: K1 wraps to K4");
    knob_select_prev();
    CHECK(knob_sel == 2, "knob prev: K4 -> K3");
    /* L2/R2 buttons do the same, and octave is gone: no OCT button held */
    knob_sel = 0;
    buttons_held = 0;
    ev_key(BTN_TR2, 1);
    CHECK(knob_sel == 1, "R2 press selects next knob");
    CHECK((buttons_held & (1u << B_OCTP)) == 0, "R2 no longer presses OCT+");
    ev_key(BTN_TR2, 0);
    ev_key(BTN_TL2, 1);
    CHECK(knob_sel == 0, "L2 press selects previous knob");
    CHECK((buttons_held & (1u << B_OCTM)) == 0, "L2 no longer presses OCT-");
    ev_key(BTN_TL2, 0);
    /* --- v38: the stick repurpose (audit F6) — the left stick is
     * NAVIGATION. This block replaces the v19 block wholesale: the
     * punch-ins it asserted (STAIRS/REVERSE/TAPE/RISER on sources
     * 4..7) no longer exist. On a plain firmware page the stick
     * runs the D-pad's own paths — X the SELECT encoder (page
     * step), Y the PRESET encoder (world) through the page chain —
     * and punches nothing, latches nothing. ECHO keeps the grid
     * cursor, now in BOTH live modes; LINE_SEQ keeps STYLE; the
     * right stick is untouched. --- */
    idle_active = 0;
    vis_active = 0; hooks_active = 0; calib_active = 0;
    genre_active = 0; controls_active = 0; macro_active = 0; dice_active = 0;
    stub_page = 5;   /* KICK: a plain track page — vis_select_enc declines both ways there, so X falls to E_SELECT, as the D-pad does (on GLOBAL, right would open VIS: the D-pad's own behaviour, asserted by the VIS tests below) */
    stub_echo = 0; stub_line_seq = 0;   /* on a firmware page */
    live_mode = LIVE_MACRO;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    memset(live_latched, 0, sizeof live_latched);
    memset(live_key_down, 0, sizeof live_key_down);
    knob_sel = 1;                       /* K2 */
    now_ms = 1000; ev_abs(ABS_Y, -25000);
    CHECK(enc_acc[E_PRESET] == 1 && !live_src_active[4] && !live_key_down[14], "v38 sticks: left stick UP steps the world (PRESET +1), punches nothing");
    now_ms = 1100; ev_abs(ABS_Y, 0);
    CHECK(live_latched[14] == 0 && enc_acc[E_PRESET] == 1, "v38 sticks: the UP flick latched nothing and does not repeat");
    now_ms = 1200; ev_abs(ABS_Y, 25000);
    CHECK(enc_acc[E_PRESET] == 0 && !live_src_active[5] && !live_key_down[11], "v38 sticks: left stick DOWN steps the world back (PRESET -1), punches nothing");
    now_ms = 1300; ev_abs(ABS_Y, 0);
    CHECK(live_latched[11] == 0, "v38 sticks: the DOWN flick latched nothing");
    now_ms = 1400; ev_abs(ABS_X, -25000);
    CHECK(enc_acc[E_SELECT] == -1 && !live_src_active[6] && !live_key_down[12], "v38 sticks: left stick LEFT steps the page back (SELECT -1), punches nothing");
    now_ms = 1500; ev_abs(ABS_X, 0);
    CHECK(live_latched[12] == 0, "v38 sticks: the LEFT flick latched nothing");
    now_ms = 1600; ev_abs(ABS_X, 25000);
    CHECK(enc_acc[E_SELECT] == 0 && !live_src_active[7] && !live_key_down[13], "v38 sticks: left stick RIGHT steps the page forward (SELECT +1), punches nothing");
    now_ms = 1700; ev_abs(ABS_X, 0);
    CHECK(live_latched[13] == 0, "v38 sticks: the RIGHT flick latched nothing");
    /* a 600 ms hold steps exactly once (edge-triggered, like a
     * D-pad tap — the pad has no autorepeat either). */
    now_ms = 2000; ev_abs(ABS_Y, -25000);
    now_ms = 2600; ev_abs(ABS_Y, 0);
    CHECK(enc_acc[E_PRESET] == 1 && live_latched[14] == 0, "v38 sticks: a 600 ms UP hold steps the world once, latches nothing");
    /* the left stick drives no knob, on any page. */
    CHECK(enc_acc[E_K1] == 0 && enc_acc[E_K2] == 0, "v38 sticks: left stick navigation drives no knob");
    /* right stick Y drives the selected knob; right stick X is unused. */
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    now_ms = 3000; ev_abs(ABS_RY, 25000);
    CHECK(enc_acc[E_K1 + knob_sel] == 1, "v19 sticks: right stick Y drives the selected knob (K2)");
    now_ms = 3100; ev_abs(ABS_RY, 0);
    now_ms = 3200; ev_abs(ABS_RY, -25000);
    CHECK(enc_acc[E_K1 + knob_sel] == 0, "v19 sticks: right stick Y the other way drives the knob back");
    now_ms = 3300; ev_abs(ABS_RY, 0);
    /* max2vstep re-scopes the old "right stick X does nothing"
     * check: on a track page RS-X now steps the voice within the
     * engine (here KICK on CORE: the part's TYPE, L1/R1's state),
     * driving no knob. The contexts where it still does nothing
     * — non-track pages, host pages, TESSERACT — are asserted in
     * the vstep block below. Adoption is enabled for the flick
     * only (the suite otherwise never enables it). */
    memset(enc_acc, 0, sizeof enc_acc);
    fw_adopt_flag = 1;
    ps_track_engine(PART_KICK, 0);
    stub_type[PART_KICK] = 0;
    ev_abs(ABS_RX, 25000);
    CHECK(enc_acc[E_K3] == 0 && enc_acc[E_K4] == 0 && stub_type[PART_KICK] == 1,
          "max2vstep sticks: right stick X on KICK/CORE steps the TYPE, drives no knob");
    ev_abs(ABS_RX, 0);
    fw_adopt_flag = 0;
    /* ECHO in GRID mode: the left stick is still the grid cursor (the
     * 19:47 refinement keeps the cursor's home on the ECHO page). */
    stub_echo = 1; live_mode = LIVE_GRID; live_cursor = 0;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    memset(live_latched, 0, sizeof live_latched);
    ev_abs(ABS_X, 25000);
    CHECK(live_cursor == 1 && enc_acc[E_K1] == 0 && enc_acc[E_K2] == 0 && live_src_active[7] == 0,
          "v19 sticks: left stick X on ECHO/GRID moves the cursor, punches nothing");
    ev_abs(ABS_X, 0);
    /* ECHO in MACRO mode: v38 — the cursor lives here too (the grid
     * and its cursor are drawn in both modes; the v19 MACRO-mode
     * punch-in branch is gone). */
    live_mode = LIVE_MACRO;
    memset(stick_state, 0, sizeof stick_state);
    now_ms = 4000; ev_abs(ABS_X, 25000);
    CHECK(live_cursor == 2 && !live_key_down[13] && !live_src_active[7], "v38 sticks: left stick X on ECHO/MACRO moves the cursor, punches nothing");
    now_ms = 4100; ev_abs(ABS_X, 0);
    CHECK(live_latched[13] == 0, "v38 sticks: the ECHO/MACRO flick latched nothing");
    /* LINE_SEQ: the left stick steps the line's STYLE (the pattern
     * slot) through the ALGO encoder. */
    stub_echo = 0; stub_line_seq = 1;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    ev_abs(ABS_X, 25000);
    CHECK(enc_acc[E_ALGO] == 1 && live_src_active[7] == 0, "v19 sticks: left stick RIGHT on LINE_SEQ steps STYLE +1, punches nothing");
    ev_abs(ABS_X, 0);
    ev_abs(ABS_Y, -25000);
    CHECK(enc_acc[E_ALGO] == 0, "v19 sticks: left stick UP on LINE_SEQ steps STYLE -1");
    ev_abs(ABS_Y, 0);
    stub_line_seq = 0;
    /* --- v18 ADC range / deadzone, re-asserted under the v19 remap:
     * the normalisation is unchanged (the old ±20000 threshold never
     * saw a 0..4095 stick), only the ACTION changed — the left stick
     * navigates now (v38: a step on the SELECT encoder), the right
     * stick Y drives the selected knob. Each flick is a 600 ms hold
     * so the sub-tests stay independent. --- */
    {
        /* a fake ADC range on device 0: 0..4095, centre ~2047, flat 0. */
        for (int a = 0; a < 4; a++) {
            ev_abs_have[0][a] = 1;
            ev_abs_min[0][a] = 0;
            ev_abs_max[0][a] = 4095;
            ev_abs_flat[0][a] = 0;
        }
        live_mode = LIVE_MACRO;
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        memset(live_latched, 0, sizeof live_latched);
        memset(live_key_down, 0, sizeof live_key_down);
        knob_sel = 1;   /* K2 */
        now_ms = 5000; ev_abs(ABS_X, 2047);
        CHECK(enc_acc[E_SELECT] == 0 && !live_key_down[13], "v38 sticks: ADC centre (2047) is rest");
        /* full deflection on an ADC stick acts — the old ±20000
         * threshold never saw it (4095 < 20000). */
        now_ms = 5100; ev_abs(ABS_X, 4095);
        CHECK(enc_acc[E_SELECT] == 1 && !live_src_active[7], "v38 sticks: ADC full deflection (4095) steps the page +1");
        now_ms = 5700; ev_abs(ABS_X, 2047);
        CHECK(enc_acc[E_SELECT] == 1 && live_latched[13] == 0, "v38 sticks: the 600 ms hold steps once, latches nothing");
        now_ms = 5800; ev_abs(ABS_X, 0);
        CHECK(enc_acc[E_SELECT] == 0 && !live_src_active[6], "v38 sticks: ADC full deflection the other way (0) steps the page back");
        now_ms = 6400; ev_abs(ABS_X, 2047);
        CHECK(enc_acc[E_SELECT] == 0 && live_latched[12] == 0, "v38 sticks: the other-way hold also steps once only");
        /* deadzone ~0.3: 2600 is 27% deflection (no movement), 2700
         * is 32% (movement). */
        now_ms = 6500; ev_abs(ABS_X, 2600);
        CHECK(enc_acc[E_SELECT] == 0, "v38 sticks: ADC 2600 (27%) is inside the deadzone");
        now_ms = 6600; ev_abs(ABS_X, 2700);
        CHECK(enc_acc[E_SELECT] == 1, "v38 sticks: ADC 2700 (32%) is past the deadzone — the page steps");
        now_ms = 7200; ev_abs(ABS_X, 2047);
        /* ABS_Z is the right stick X on some ADC layouts: max2vstep
         * — on this track page (KICK/CORE) it steps the TYPE like
         * ABS_RX, no knob, no punch. ABS_RZ is the right stick Y:
         * the selected knob (K2 here, not the old fixed K4). */
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        fw_adopt_flag = 1;
        ps_track_engine(PART_KICK, 0);
        stub_type[PART_KICK] = 0;
        ev_abs(ABS_Z, 3000);
        CHECK(enc_acc[E_K3] == 0 && enc_acc[E_K2] == 0 && stub_type[PART_KICK] == 1,
              "max2vstep sticks: ABS_Z (right stick X) steps the TYPE, drives no knob");
        ev_abs(ABS_Z, 2047);
        fw_adopt_flag = 0;
        ev_abs(ABS_RZ, 3000);
        CHECK(enc_acc[E_K2] == 1, "v19 sticks: ABS_RZ drives the selected knob (K2)");
        ev_abs(ABS_RZ, 2047);
        ev_abs(ABS_RZ, 1000);
        CHECK(enc_acc[E_K2] == 0, "v19 sticks: ABS_RZ the other way drives the knob back");
        ev_abs(ABS_RZ, 2047);
        /* the hardware flat widens the deadzone when it is larger
         * than 0.3: flat 1000 on a 0..4095 axis is a 49% deadzone. */
        for (int a = 0; a < 4; a++) ev_abs_flat[0][a] = 1000;
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        memset(live_latched, 0, sizeof live_latched);
        memset(live_key_down, 0, sizeof live_key_down);
        now_ms = 8000; ev_abs(ABS_X, 3000);   /* 46% deflection, inside the 49% flat */
        CHECK(enc_acc[E_SELECT] == 0, "v38 sticks: flat 1000 holds 3000 (46%) inside the deadzone");
        now_ms = 8100; ev_abs(ABS_X, 3100);   /* 51% deflection, past the 49% flat */
        CHECK(enc_acc[E_SELECT] == 1, "v38 sticks: flat 1000 lets 3100 (51%) through — the page steps");
        now_ms = 8700; ev_abs(ABS_X, 2047);
        for (int a = 0; a < 4; a++) ev_abs_flat[0][a] = 0;
        /* the signed range still works, with the new 30% deadzone:
         * 12000 (37%) acts where the old ±20000 did not, 9000 (27%)
         * does not. */
        for (int a = 0; a < 4; a++) {
            ev_abs_min[0][a] = -32768;
            ev_abs_max[0][a] = 32767;
        }
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        memset(live_latched, 0, sizeof live_latched);
        memset(live_key_down, 0, sizeof live_key_down);
        now_ms = 9000; ev_abs(ABS_X, 12000);
        CHECK(enc_acc[E_SELECT] == 1, "v38 sticks: signed 12000 (37%) steps the page (old threshold needed 20000)");
        now_ms = 9600; ev_abs(ABS_X, 0);
        CHECK(enc_acc[E_SELECT] == 1 && !live_key_down[13], "v38 sticks: signed 0 is rest after the release (no second step)");
        now_ms = 9700; ev_abs(ABS_X, 9000);
        CHECK(enc_acc[E_SELECT] == 1, "v38 sticks: signed 9000 (27%) is inside the deadzone (no step)");
        now_ms = 9800; ev_abs(ABS_X, -12000);
        CHECK(enc_acc[E_SELECT] == 0, "v38 sticks: signed -12000 steps the page back");
        now_ms = 10400; ev_abs(ABS_X, 0);
        /* no range at all: the old signed assumption (the v38
         * navigation tests above already cover it — ±25000 steps,
         * 0 rests). */
        for (int a = 0; a < 4; a++) ev_abs_have[0][a] = 0;
    }
    /* --- max2vstep: the right-stick voice stepper. Every flick
     * goes through the real ev_abs path; adoption is enabled for
     * the block (the device always runs adopted) and restored
     * after. The firmware state it steps is the stub's, in this
     * file's usual style; the DSP-facing halves (patch names,
     * landed patches sounding different, beds) run the real
     * macro DSP and sample bank. --- */
    {
        fw_adopt_flag = 1;
        idle_active = 0;
        vis_active = hooks_active = calib_active = 0;
        genre_active = controls_active = macro_active = dice_active = tess_active = 0;
        stub_echo = 0; stub_line_seq = 0;
        memset(stick_state, 0, sizeof stick_state);
        memset(enc_acc, 0, sizeof enc_acc);

        /* CORE on LINE: RS-X steps the TYPE (L1/R1's state),
         * announced by name, wrapping at the ends. */
        stub_page = 10;   /* LINE */
        ps_track_engine(PART_LINE, 0);
        stub_type[PART_LINE] = 0;
        vstep_test_flick(+1);
        CHECK(stub_type[PART_LINE] == 1 && !strcmp(stub_say0, "LINE") &&
              !strcmp(stub_say1, "GLASS"),
              "max2vstep CORE: flick right steps LINE type to GLASS, announced (%s/%s)",
              stub_say0, stub_say1);
        vstep_test_flick(+1);
        CHECK(stub_type[PART_LINE] == 2 && !strcmp(stub_say1, "GROWL"),
              "max2vstep CORE: next flick, next type (GROWL)");
        vstep_test_flick(-1);
        CHECK(stub_type[PART_LINE] == 1 && !strcmp(stub_say1, "GLASS"),
              "max2vstep CORE: flick left steps back (GLASS)");
        /* a held stick steps once: two deflections, no centre */
        ev_abs(ABS_RX, 25000);
        ev_abs(ABS_RX, 25000);
        CHECK(stub_type[PART_LINE] == 2,
              "max2vstep CORE: a held stick steps once, does not machine-gun");
        ev_abs(ABS_RX, 0);
        stub_type[PART_LINE] = 5;
        vstep_test_flick(+1);
        CHECK(stub_type[PART_LINE] == 0 && !strcmp(stub_say1, "ACID"),
              "max2vstep CORE: stepping wraps past the last type");
        vstep_test_flick(-1);
        CHECK(stub_type[PART_LINE] == 5,
              "max2vstep CORE: stepping wraps before the first type");

        /* SIXOP BANK 0 on LINE: the patch index is independent
         * state; the harmonics knob (DRIVE) is never moved by
         * the stepper, and hand-turning it re-derives the index. */
        ps_track_engine(PART_LINE, 3);   /* SIXOP BANK 0 */
        ps_set(P_LINE_DRIVE, 50);
        vstep_idx[PART_LINE][3] = -1;    /* first sight: derive from the knob */
        vstep_test_flick(+1);
        /* knob 50 -> patch 16 (quantise(0.5*32.64)); +1 -> 17 */
        CHECK(vstep_idx[PART_LINE][3] == 17 &&
              !strcmp(stub_say0, "INSERT 1") &&
              !strcmp(stub_say1, "PATCH 18 OF 32"),
              "max2vstep SIXOP: flick lands patch 18 by name (%s/%s)",
              stub_say0, stub_say1);
        CHECK(ps_get(P_LINE_DRIVE) == 50,
              "max2vstep SIXOP: the harmonics knob is unmoved by the stepper");
        vstep_test_flick(+1);
        CHECK(vstep_idx[PART_LINE][3] == 18 && !strcmp(stub_say0, "SPIRAL"),
              "max2vstep SIXOP: next patch, next name (%s)", stub_say0);
        vstep_test_flick(-1);
        CHECK(vstep_idx[PART_LINE][3] == 17 && !strcmp(stub_say0, "INSERT 1"),
              "max2vstep SIXOP: flick left steps the patch back");
        /* hand-turn the knob: the index re-derives from it */
        ps_set(P_LINE_DRIVE, 10);
        vstep_test_flick(+1);
        /* knob 10 -> patch 3 (quantise(0.1*32.64)); +1 -> 4 */
        CHECK(vstep_idx[PART_LINE][3] == 4 && !strcmp(stub_say0, "BASS 3"),
              "max2vstep SIXOP: hand-turned knob re-derives the patch (%s)",
              stub_say0);
        /* two landed patches sound different through the real DSP */
        {
            static float o1[256], a1[256], o2[256], a2[256];
            double diff = 0, energy = 0;
            for (int w = 0; w < 2; w++) {
                macro_voice_t *v = macro_voice_new();
                macro_voice_engine_raw(v, 2);   /* SIXOP BANK 0 */
                macro_voice_params(v, 0.5f,
                                   vstep_landing(VS_SIXOP, 32, w ? 18 : 17),
                                   0.5f, 0.5f);
                macro_voice_note(v, 60.0f, 0.9f);
                macro_voice_trigger(v, 0);
                for (int b = 0; b < 40; b++) {
                    macro_voice_render(v, w ? o2 : o1, w ? a2 : a1, 256);
                    if (b == 39 && w)
                        for (int i = 0; i < 256; i++) {
                            double d = (double)o1[i] - o2[i];
                            diff += d * d;
                            energy += (double)o1[i] * o1[i];
                        }
                }
                macro_voice_free(v);
            }
            CHECK(energy > 0 && diff > energy * 0.01,
                  "max2vstep SIXOP: landed patches 18/19 render differently (diff %.4f of energy %.4f)",
                  diff, energy);
        }
        /* index independence: step CHORD, come back, SIXOP kept
         * its place (the knob never moved). */
        ps_set(P_LINE_DRIVE, 50);
        vstep_idx[PART_LINE][3] = -1;
        vstep_test_flick(+1);            /* SIXOP patch 17 again */
        ps_track_engine(PART_LINE, 15);  /* CHORD */
        vstep_idx[PART_LINE][15] = -1;
        vstep_test_flick(+1);            /* knob 50 -> chord 5 (MIN9); +1 -> 6 */
        CHECK(vstep_idx[PART_LINE][15] == 6 &&
              !strcmp(stub_say0, "CHORD MIN11"),
              "max2vstep CHORD: flick steps the chord type (%s)", stub_say0);
        ps_track_engine(PART_LINE, 3);   /* back to SIXOP BANK 0 */
        vstep_test_flick(+1);
        CHECK(vstep_idx[PART_LINE][3] == 18,
              "max2vstep: the SIXOP index kept its place across an engine change");

        /* the other harmonics selectors */
        ps_track_engine(PART_LINE, 16);  /* SPEECH */
        ps_set(P_LINE_DRIVE, 0);
        vstep_idx[PART_LINE][16] = -1;
        vstep_test_flick(+1);
        CHECK(vstep_idx[PART_LINE][16] == 1 &&
              !strcmp(stub_say0, "SPEECH") &&
              !strcmp(stub_say1, "GROUP 2 OF 6"),
              "max2vstep SPEECH: flick steps the word group (%s)", stub_say1);
        ps_track_engine(PART_LINE, 18);  /* NOISE */
        ps_set(P_LINE_DRIVE, 50);
        vstep_idx[PART_LINE][18] = -1;
        vstep_test_flick(+1);            /* knob 50 = BP; +1 = HP */
        CHECK(vstep_idx[PART_LINE][18] == 2 && !strcmp(stub_say0, "NOISE HP"),
              "max2vstep NOISE: flick steps the mode to HP (%s)", stub_say0);
        vstep_test_flick(+1);
        CHECK(vstep_idx[PART_LINE][18] == 0 && !strcmp(stub_say0, "NOISE LP"),
              "max2vstep NOISE: mode wraps HP -> LP");
        ps_track_engine(PART_LINE, 20);  /* STRING */
        ps_set(P_LINE_DRIVE, 25);
        vstep_idx[PART_LINE][20] = -1;
        vstep_test_flick(+1);            /* knob 25 = dead zone (0); +1 = + */
        CHECK(vstep_idx[PART_LINE][20] == 2 &&
              !strcmp(stub_say1, "STRUCTURE +"),
              "max2vstep STRING: flick steps the structure zone (%s)", stub_say1);
        vstep_test_flick(-1);
        vstep_test_flick(-1);
        CHECK(vstep_idx[PART_LINE][20] == 0 &&
              !strcmp(stub_say1, "STRUCTURE -"),
              "max2vstep STRING: two flicks back to structure -");

        /* ANIMAL on EVENTS: the morph rotation shift */
        stub_page = 8;   /* EVENTS */
        ps_track_engine(PART_EVENTS, 33);
        ps_set(P_EV_SPREAD, 0);
        vstep_idx[PART_EVENTS][33] = -1;
        vstep_test_flick(+1);
        CHECK(vstep_idx[PART_EVENTS][33] == 1 &&
              !strcmp(stub_say0, "ANIMAL") && !strcmp(stub_say1, "SHIFT 1"),
              "max2vstep ANIMAL: flick steps the rotation shift (%s)", stub_say1);
        CHECK(ps_get(P_EV_SPREAD) == 0,
              "max2vstep ANIMAL: the morph knob is unmoved by the stepper");

        /* SAMPLER beds on ATMOS, named by file */
        (void)!system("rm -rf /tmp/warp-test-beds");
        (void)!system("python3 -c \""
            "import wave,struct,math,os\n"
            "base='/tmp/warp-test-beds'\n"
            "os.makedirs(base+'/nasa',exist_ok=True)\n"
            "def w(path,freq):\n"
            "    f=wave.open(path,'wb'); f.setnchannels(1); f.setsampwidth(2); f.setframerate(44100)\n"
            "    f.writeframes(b''.join(struct.pack('<h',int(12000*math.sin(2*math.pi*freq*i/44100))) for i in range(44100)))\n"
            "    f.close()\n"
            "w(base+'/nasa/apollo-radio.wav',220)\n"
            "w(base+'/nasa/mission-control.wav',330)\n"
            "w(base+'/nasa/orbital-hum.wav',440)\n"
            "\"");
        samples_scan("/tmp/warp-test-beds");
        stub_page = 9;   /* ATMOS */
        ps_track_engine(PART_ATMOS, 34);   /* SAMPLER */
        ps_set(P_ATMOS_MOTION, 0);
        vstep_idx[PART_ATMOS][34] = -1;
        CHECK(samples_beds() == 3, "max2vstep SAMPLER: three beds scanned");
        vstep_test_flick(+1);
        CHECK(vstep_idx[PART_ATMOS][34] == 1 &&
              strstr(stub_say1, "BED 2 OF 3") != NULL && stub_say0[0],
              "max2vstep SAMPLER: flick steps the bed, named (%s/%s)",
              stub_say0, stub_say1);
        CHECK(ps_get(P_ATMOS_MOTION) == 0,
              "max2vstep SAMPLER: MOTION is unmoved by the stepper");
        samples_clear();
        vstep_idx[PART_ATMOS][34] = -1;
        vstep_test_flick(+1);
        CHECK(!strcmp(stub_say1, "NO BEDS IN BANK"),
              "max2vstep SAMPLER: an empty bank says so (%s)", stub_say1);

        /* continuous engines and piece engines say so, move nothing */
        stub_page = 10;   /* LINE */
        ps_track_engine(PART_LINE, 11);   /* FM */
        {
            int drive_before = ps_get(P_LINE_DRIVE);
            vstep_test_flick(+1);
            CHECK(!strcmp(stub_say0, "ONE VOICE") &&
                  !strcmp(stub_say1, "THE KNOBS SHAPE IT") &&
                  ps_get(P_LINE_DRIVE) == drive_before,
                  "max2vstep FM: one voice announcement, nothing moved (%s/%s)",
                  stub_say0, stub_say1);
        }
        stub_page = 5;   /* KICK */
        ps_track_engine(PART_KICK, 30);   /* 808 KIT */
        vstep_test_flick(+1);
        CHECK(!strcmp(stub_say0, "808 KIT") &&
              !strcmp(stub_say1, "NOTHING TO STEP"),
              "max2vstep 808 KIT: nothing-to-step announcement (%s/%s)",
              stub_say0, stub_say1);
        stub_page = 8;   /* EVENTS */
        ps_track_engine(PART_EVENTS, 34);   /* SAMPLER one-shots */
        vstep_test_flick(+1);
        CHECK(!strcmp(stub_say1, "NOTHING TO STEP"),
              "max2vstep SAMPLER off ATMOS: nothing to step (pitch class chooses)");

        /* regressions: RS-X is untouched everywhere else */
        {
            int say_before, type_before;
            stub_page = 10;   /* LINE, CORE — would step if it could */
            ps_track_engine(PART_LINE, 0);
            stub_type[PART_LINE] = 2;
            type_before = stub_type[PART_LINE];
            say_before = stub_say_n;
            stub_page = 0;    /* MAIN */
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before && stub_type[PART_LINE] == type_before,
                  "max2vstep regression: RS-X on MAIN does nothing");
            stub_page = 14;   /* MIX */
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before,
                  "max2vstep regression: RS-X on MIX does nothing");
            stub_page = 11;   /* LINE_SEQ (left stick owns STYLE) */
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before,
                  "max2vstep regression: RS-X on LINE_SEQ does nothing");
            stub_page = 15;   /* ECHO */
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before,
                  "max2vstep regression: RS-X on ECHO does nothing");
            stub_page = 10;   /* LINE under a host page */
            macro_active = 1;
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before && stub_type[PART_LINE] == type_before,
                  "max2vstep regression: RS-X on MACRO does nothing");
            macro_active = 0;
            tess_active = 1;
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before && stub_type[PART_LINE] == type_before,
                  "max2vstep regression: RS-X on TESSERACT steers the pad, steps no voice");
            tess_active = 0;
            calib_active = 1;
            vstep_test_flick(+1);
            CHECK(stub_say_n == say_before,
                  "max2vstep regression: RS-X on CALIB does nothing");
            calib_active = 0;
        }

        /* every landing quantises back to its own selection —
         * the band maths, all selectors, all positions */
        {
            static const int kinds[7] = { VS_SIXOP, VS_CHORD, VS_SPEECH,
                                          VS_NOISE, VS_STRING, VS_ANIMAL, VS_BED };
            static const int counts[7] = { 32, 11, 6, 3, 3, 4, 7 };
            int ok = 1;
            for (int k = 0; k < 7 && ok; k++)
                for (int i = 0; i < counts[k]; i++)
                    if (vstep_quantise(kinds[k], counts[k],
                                       vstep_landing(kinds[k], counts[k], i)) != i)
                        ok = 0;
            CHECK(ok, "max2vstep: every landing sits mid-band (quantise(landing(i)) == i)");
        }

        fw_adopt_flag = 0;
        stub_page = 16;
    }

    /* script l2/r2 */
    n_script_evs = 0;
    knob_sel = 0;
    script_parse("0:l2,100:r2,200:r2");
    CHECK(n_script_evs == 3, "script l2/r2 parse to 3 events");
    script_apply(0);
    CHECK(knob_sel == 3, "script l2 selects previous knob");
    script_apply(100);
    CHECK(knob_sel == 0, "script r2 selects next knob (wrap)");
    script_apply(200);
    CHECK(knob_sel == 1, "script r2 selects next knob");
    /* --- bigtext-save: the saved voice picks read and restore
     * through the stepper's own state (plat_voice_now /
     * plat_voice_set, part_track.c), and every hand step is
     * reported to the settings mirror. The record versions
     * themselves (E writes, D loads with defaults) are app.c's and
     * are proven on the real binary; this is the host half. --- */
    {
        fw_adopt_flag = 1;
        idle_active = 0;
        vis_active = hooks_active = calib_active = 0;
        genre_active = controls_active = macro_active = dice_active = tess_active = 0;
        stub_page = 10;   /* LINE */
        stub_voice_changed_n = 0;

        /* a selector engine (SIXOP BANK 0 on LINE): set reads back,
         * out-of-range clamps to the bank, the knob unmoved */
        ps_track_engine(PART_LINE, 3);
        ps_set(P_LINE_DRIVE, 50);
        plat_voice_set(PART_LINE, 3, 7);
        CHECK(vstep_current(PART_LINE, 3) == 7 && plat_voice_now(PART_LINE) == 7,
              "bigtext-save SIXOP: a restored pick reads back (idx %d)", plat_voice_now(PART_LINE));
        CHECK(ps_get(P_LINE_DRIVE) == 50,
              "bigtext-save SIXOP: the restore never moves the knob");
        plat_voice_set(PART_LINE, 3, 99);
        CHECK(plat_voice_now(PART_LINE) == 31,
              "bigtext-save SIXOP: an out-of-range pick clamps to the bank (%d)", plat_voice_now(PART_LINE));

        /* a hand flick from the restored pick steps on from it —
         * and tells the settings mirror */
        plat_voice_set(PART_LINE, 3, 7);
        vstep_test_flick(+1);
        CHECK(vstep_current(PART_LINE, 3) == 8 && stub_voice_changed_n > 0 &&
              stub_voice_changed_part == PART_LINE && stub_voice_changed_voice == 8,
              "bigtext-save SIXOP: a flick steps on from the restored pick and reports it (idx %d, reports %d)",
              vstep_current(PART_LINE, 3), stub_voice_changed_n);

        /* CORE: the voice pick is the type, both ways */
        ps_track_engine(PART_LINE, 0);
        stub_type[PART_LINE] = 0;
        plat_voice_set(PART_LINE, 0, 3);
        CHECK(stub_type[PART_LINE] == 3 && plat_voice_now(PART_LINE) == 3,
              "bigtext-save CORE: a restored pick is the type (type %d)", stub_type[PART_LINE]);
        stub_voice_changed_n = 0;
        vstep_test_flick(+1);
        CHECK(stub_type[PART_LINE] == 4 && stub_voice_changed_n == 1 && stub_voice_changed_voice == 4,
              "bigtext-save CORE: a flick steps the type and reports it (type %d)", stub_type[PART_LINE]);

        /* a continuous engine has no pick: reads 0, restore is a no-op */
        ps_track_engine(PART_LINE, 1);   /* VA-VCF */
        CHECK(plat_voice_now(PART_LINE) == 0,
              "bigtext-save VA-VCF: no selection reads 0");
        plat_voice_set(PART_LINE, 1, 5);
        CHECK(plat_voice_now(PART_LINE) == 0 && vstep_current(PART_LINE, 1) == -1,
              "bigtext-save VA-VCF: a restore is a no-op");

        ps_track_engine(PART_LINE, 0);
        stub_type[PART_LINE] = 0;
    }
    /* --- max2framesfix: TESSERACT — L2/R2 switch knobs there
     * too (the max2tess form first-refusal is reverted), FN
     * cycles the form, SELECT is untouched. All through the
     * real ev_key, the v38 standard. --- */
    {
        tess_active = 1;
        tess_form_loaded = 1;   /* the test drives tess_form directly */
        tess_form = 1;          /* FIELDS */
        knob_sel = 0;
        buttons_held = 0;
        ev_key(BTN_TR2, 1);
        CHECK(knob_sel == 1, "framesfix tess: R2 selects the next knob on TESSERACT");
        CHECK(tess_form == 1, "framesfix tess: R2 leaves the form alone");
        ev_key(BTN_TR2, 0);
        ev_key(BTN_TL2, 1);
        CHECK(knob_sel == 0, "framesfix tess: L2 selects the previous knob on TESSERACT");
        CHECK(tess_form == 1, "framesfix tess: L2 leaves the form alone");
        ev_key(BTN_TL2, 0);
        /* FN cycles the form; the knob selection does not move */
        ev_key(BTN_MODE, 1);
        CHECK(tess_form == 2, "framesfix tess: FN cycles the form (FIELDS -> 24-CELL)");
        CHECK(knob_sel == 0, "framesfix tess: FN leaves the knob selection alone");
        ev_key(BTN_MODE, 0);
        CHECK(tess_form == 2, "framesfix tess: FN release does not cycle again");
        ev_key(BTN_TRIGGER_HAPPY5, 1);   /* the GO-Super FN (0x2c4) */
        CHECK(tess_form == 3, "framesfix tess: GO-Super FN cycles the form too (24-CELL -> ORGANIC)");
        ev_key(BTN_TRIGGER_HAPPY5, 0);
        /* SELECT on TESSERACT: not the form's — the form stays */
        ev_key(BTN_SELECT, 1);
        CHECK(tess_form == 3, "framesfix tess: SELECT does not touch the form");
        ev_key(BTN_SELECT, 0);
        /* off the page: FN is the GLOBAL jump again (B_GLO held),
         * and the form does not move */
        tess_active = 0;
        buttons_held = 0;
        ev_key(BTN_MODE, 1);
        CHECK(tess_form == 3, "framesfix tess: FN off-page does not touch the form");
        CHECK((buttons_held & (1u << B_GLO)) != 0, "framesfix tess: FN off-page still presses GLO (the GLOBAL jump)");
        ev_key(BTN_MODE, 0);
        tess_active = 0;
    }
    /* the red label: render the live panel with K2 selected and check
     * the knob row band — red pixels in K2's column, none in K1's/K3's */
    {
        int red_k2 = 0, red_k1 = 0, red_k3 = 0;
        knob_sel = 1;
        memset(frame640, 0, sizeof frame640);
        render_live();
        for (int y = 388; y < 414; y++)
            for (int x = 0; x < 480; x++) {
                uint16_t px = frame640[y * 640 + x];
                if (px == 0xF800u) {
                    if (x >= 130 && x < 248) red_k2++;
                    else if (x >= 12 && x < 130) red_k1++;
                    else if (x >= 248 && x < 366) red_k3++;
                }
            }
        CHECK(red_k2 > 0, "red label: red pixels in the selected K2 column (got %d)", red_k2);
        CHECK(red_k1 == 0, "red label: no red pixels in the K1 column (got %d)", red_k1);
        CHECK(red_k3 == 0, "red label: no red pixels in the K3 column (got %d)", red_k3);
    }

    /* --- v14: VIS page — FFT, beat pulse, navigation, render --- */
    /* FFT: a sine at exactly bin 8 (8 cycles per 256 samples) peaks
     * in bin 8; silence is ~0 everywhere; an impulse at the window
     * peak is flat across bins. */
    {
        float in[256], mag[128];
        int argmax = -1;
        float mmax = -1.0f;
        for (int n = 0; n < 256; n++)
            in[n] = 16000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)n / 256.0f);
        vis_fft(in, mag);
        for (int k = 0; k < 128; k++)
            if (mag[k] > mmax) { mmax = mag[k]; argmax = k; }
        CHECK(argmax == 8, "FFT: sine at bin 8 peaks in bin 8 (got %d)", argmax);
        CHECK(mag[8] > 4.0f * mag[4], "FFT: bin 8 dominates bin 4 (%.0f vs %.0f)", mag[8], mag[4]);
        for (int n = 0; n < 256; n++) in[n] = 0.0f;
        vis_fft(in, mag);
        CHECK(mag[0] < 1.0f && mag[64] < 1.0f, "FFT: silence is ~0 (bin0 %.2f bin64 %.2f)", mag[0], mag[64]);
        for (int n = 0; n < 256; n++) in[n] = 0.0f;
        in[128] = 32767.0f;
        vis_fft(in, mag);
        {
            float mn = 1e30f, mx = 0.0f;
            for (int k = 0; k < 128; k++) { if (mag[k] < mn) mn = mag[k]; if (mag[k] > mx) mx = mag[k]; }
            CHECK(mx > 0.0f && mx / mn < 1.5f, "FFT: impulse is flat (max/min %.2f)", mx / mn);
        }
        /* bands: the bin-8 sine lights the band that holds bin 8, and
         * leaves the top band dark. */
        for (int n = 0; n < 256; n++)
            in[n] = 16000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)n / 256.0f);
        vis_fft(in, mag);
        memset(vis_bar, 0, sizeof vis_bar);
        vis_bands_update(mag);
        {
            int lit = -1;
            for (int b = 0; b < VIS_BARS; b++)
                if (vis_band_lo[b] <= 8 && 8 < vis_band_hi[b]) lit = b;
            CHECK(lit >= 0 && vis_bar[lit] > 0.5f, "bands: bin 8 lights its band (band %d height %.2f)", lit, lit >= 0 ? vis_bar[lit] : -1.0f);
            CHECK(vis_bar[VIS_BARS - 1] < 0.1f, "bands: top band stays dark (%.2f)", vis_bar[VIS_BARS - 1]);
        }
    }
    /* beat: the pulse fires exactly when tick/24 advances, and the
     * envelope is 1 just after the beat, 0.25 half a beat later. */
    {
        float env = -1.0f;
        vis_beat_seen = 0;
        CHECK(vis_beat_update(0, &env) == 0 && env > 0.99f, "beat: first call at tick 0, env 1.0 (got %.2f)", env);
        CHECK(vis_beat_update(12, &env) == 0 && env > 0.2f && env < 0.3f, "beat: tick 12, no new beat, env 0.25 (got %.2f)", env);
        CHECK(vis_beat_update(24, &env) == 1 && env > 0.99f, "beat: tick 24 advances the beat, env back to 1.0");
        CHECK(vis_beat_update(25, &env) == 0, "beat: tick 25, same beat");
        CHECK(vis_beat_update(48, &env) == 1, "beat: tick 48 advances the beat again");
    }
    /* navigation: VIS sits one SELECT right past GLOBAL (16, the last
     * page); SELECT left from VIS closes it; anywhere else the turn
     * passes through; a firmware page change closes it too. */
    vis_active = 0;
    stub_page = 16;
    CHECK(vis_select_enc(+1) == 1 && vis_active == 1, "VIS: SELECT right past GLOBAL opens VIS");
    CHECK(vis_select_enc(+1) == 1 && vis_active == 1, "VIS: SELECT right while on VIS stays on VIS");
    CHECK(vis_select_enc(-1) == 1 && vis_active == 0, "VIS: SELECT left from VIS closes it");
    stub_page = 0;
    CHECK(vis_select_enc(+1) == 0 && vis_active == 0, "VIS: SELECT right from MAIN passes through (no VIS)");
    vis_active = 0;
    stub_page = 16;
    vis_select_enc(+1);
    CHECK(vis_active == 1, "VIS: open again for the poll test");
    stub_page = 15;
    vis_poll();
    CHECK(vis_active == 0, "VIS: firmware page change (GLOBAL->ECHO) closes VIS");
    stub_page = 16;
    vis_select_enc(+1);
    vis_poll();
    CHECK(vis_active == 1, "VIS: poll with the page unchanged keeps VIS");
    /* D-pad and script go through the same gate.
     * max2frames: D-pad right from VIS opens CALIB (the HOOKS
     * page is gone), and the D-pad U/D hook-selection sequence
     * that stood here — it drove the page's own key handling —
     * is deleted with the page. Hook selection survives through
     * the script route (below) and hooks_cycle_enc, which the
     * ROTATE block drives directly. */
    vis_active = 0; hooks_active = 0; stub_page = 16; hook_sel = HOOK_OFF;
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(vis_active == 1, "HOOKS: D-pad right past GLOBAL opens VIS");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(calib_active == 1 && vis_active == 0, "max2frames: D-pad right from VIS opens CALIB (no HOOKS page)");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(calib_active == 0 && vis_active == 1, "max2frames: D-pad left from CALIB goes back to VIS");
    ev_key(BTN_DPAD_LEFT, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(vis_active == 0, "HOOKS: D-pad left closes VIS");
    ev_key(BTN_DPAD_LEFT, 0);
    /* D-pad U/D off the host pages still drives PRESET, hook untouched */
    hook_sel = HOOK_OFF;
    memset(enc_acc, 0, sizeof enc_acc);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(enc_acc[E_PRESET] == 1 && hook_sel == HOOK_OFF,
          "HOOKS: D-pad up off HOOKS drives PRESET, hook untouched");
    ev_key(BTN_DPAD_UP, 0);
    /* max2frames: hooks_poll no longer watches a page (the poll
     * test that stood here — a firmware page change closing
     * HOOKS — is deleted with the page). */

    /* script "hook:NAME" */
    n_script_evs = 0; hook_sel = HOOK_OFF;
    script_parse("0:hook:FLIM,100:hook:OFF,200:hook:BOGUS");
    CHECK(n_script_evs == 2, "HOOKS: script hook:FLIM/hook:OFF parse to 2 events (BOGUS ignored)");
    script_apply(0);
    CHECK(hook_sel == HOOK_FLIM, "HOOKS: script hook:FLIM selects FLIM");
    script_apply(100);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: script hook:OFF deselects");
    /* v17: a Gen X hook by script name (with a space in it). */
    n_script_evs = 0; hook_sel = HOOK_OFF;
    script_parse("0:hook:THUNDERSTRUCK,100:hook:OFF");
    CHECK(n_script_evs == 2, "HOOKS: script hook:THUNDERSTRUCK parses to 2 events");
    script_apply(0);
    CHECK(hook_sel == HOOK_THUNDERSTRUCK, "HOOKS: script hook:THUNDERSTRUCK selects it");
    script_apply(100);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: script hook:OFF deselects again");
    /* max2frames: the v38 stick-on-HOOKS block and the two HOOKS
     * page render blocks that stood here are deleted with the
     * page — stick page-stepping is covered on VIS (below), and
     * render_hooks() no longer exists. hooks_scroll_to_sel still
     * runs inside hook_select (the machinery keeps its state
     * coherent); nothing displays it. */

    /* --- v14 modes: cycling, the A button, script "vmode", renders.
     * max2frames: THE ROSTER IS FOUR — the dancer visualisations
     * only (the designer's word, 2026-12-14): DANCER, CLUB,
     * GOOMSTAGE, DANCEFLOOR. The 40 deleted modes' cycle checks
     * are gone with them; what remains proves the survivors
     * cycle in order and wrap. --- */
    vis_mode = 0;
    CHECK(strcmp(vis_mode_name(), "DANCER") == 0, "modes: mode 0 is DANCER");
    vis_mode_cycle();
    CHECK(vis_mode == 1 && strcmp(vis_mode_name(), "CLUB") == 0, "modes: cycle 0->1 CLUB");
    vis_mode_cycle();
    CHECK(vis_mode == 2 && strcmp(vis_mode_name(), "GOOMSTAGE") == 0, "modes: cycle 1->2 GOOMSTAGE");
    vis_mode_cycle();
    CHECK(vis_mode == 3 && strcmp(vis_mode_name(), "DANCEFLOOR") == 0, "modes: cycle 2->3 DANCEFLOOR");
    vis_mode_cycle();
    CHECK(vis_mode == 4 && strcmp(vis_mode_name(), "WAREHOUSE RAIN") == 0, "modes: cycle 3->4 WAREHOUSE RAIN");
    vis_mode_cycle();
    CHECK(vis_mode == 5 && strcmp(vis_mode_name(), "CAMPFIRE") == 0, "modes: cycle 4->5 CAMPFIRE");
    vis_mode_cycle();
    CHECK(vis_mode == 6 && strcmp(vis_mode_name(), "DESERT ROADSIDE") == 0, "modes: cycle 5->6 DESERT ROADSIDE");
    vis_mode_cycle();
    CHECK(vis_mode == 7 && strcmp(vis_mode_name(), "LIGHT CATHEDRAL") == 0, "modes: cycle 6->7 LIGHT CATHEDRAL");
    vis_mode_cycle();
    CHECK(vis_mode == 8 && strcmp(vis_mode_name(), "SEAFRONT PIER") == 0, "modes: cycle 7->8 SEAFRONT PIER");
    vis_mode_cycle();
    CHECK(vis_mode == 9 && strcmp(vis_mode_name(), "DANCING CATS") == 0, "modes: cycle 8->9 DANCING CATS");
    vis_mode_cycle();
    CHECK(vis_mode == 10 && strcmp(vis_mode_name(), "WARP FACTOR 11") == 0, "modes: cycle 9->10 WARP FACTOR 11");
    CHECK(VIS_NMODES == 11, "wf11 modes: 11 modes in all (got %d)", VIS_NMODES);
    vis_mode_cycle();
    CHECK(vis_mode == 0, "wf11 modes: cycle wraps 10->0 DANCER");
    /* A on VIS cycles the mode and plays no note; off VIS it does not
     * cycle (it plays its white key as before) */
    vis_active = 1;
    vis_mode = 0;
    keys_held = 0;
    ev_key(BTN_SOUTH, 1);
    CHECK(vis_mode == 1, "modes: A on VIS cycles DANCER->CLUB");
    CHECK((keys_held & 1u) == 0, "modes: A on VIS plays no note (F3 not held)");
    ev_key(BTN_SOUTH, 0);
    CHECK(vis_mode == 1, "modes: A release on VIS does not cycle again");
    vis_active = 0;
    vis_mode = 0;
    keys_held = 0;
    live_mode = LIVE_GRID;   /* max2frames: pin the live layer — the white key is a GRID cell (earlier sections leave it in MACRO) */
    live_cursor = 0;         /* max2frames: and the cursor on the F3 cell (earlier sections leave it elsewhere) */
    ev_key(BTN_SOUTH, 1);
    CHECK(vis_mode == 0, "modes: A off VIS does not cycle the mode");
    CHECK((keys_held & 1u) != 0, "modes: A off VIS still plays its white key (F3 held)");
    ev_key(BTN_SOUTH, 0);
    keys_held = 0;
    /* script "vmode" cycles the mode */
    vis_mode = 0;
    n_script_evs = 0;
    script_parse("0:vmode,100:vmode");
    CHECK(n_script_evs == 2, "modes: script vmode parses to 2 events");
    script_apply(0);
    CHECK(vis_mode == 1, "modes: script vmode cycles to CLUB");
    script_apply(100);
    CHECK(vis_mode == 2, "modes: script vmode cycles to GOOMSTAGE");
    /* every surviving mode renders something audio-driven and
     * distinct: one stereo sine pair, each mode rendered into a
     * fresh frame, hash-checked distinct, and each frame carries
     * real ink in the content area. (max2frames: the deleted
     * modes' signature checks — SCOPE's waveform span, PLASMA's
     * coverage, TUNNEL's rings, the v22 scenes' pictures, the
     * standalone GOOM's HUD — are gone with their modes; the
     * survivors' deep render tests live in their own sections
     * below: DANCER, CLUB, GOOMSTAGE, DANCEFLOOR.) */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            pcm[2 * i] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i + 1] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
        }
        vis_feed(pcm, 256);
        stub_tick = 0;                  /* on the beat: ring at full strength */
        vis_active = 1;
        uint64_t hashes[VIS_NMODES] = { 0 };
        int ink[VIS_NMODES] = { 0 };
        for (int m = 0; m < VIS_NMODES; m++) {
            vis_mode = m;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            uint64_t h = 146959ULL;
            for (int p = 0; p < 640 * 480; p++) {
                h ^= frame640[p]; h *= 1099511628211ULL;
                if (p >= 26 * 640 && p < 362 * 640 && frame640[p] != 0 && frame640[p] != 0x1100u) ink[m]++;
            }
            hashes[m] = h;
        }
        {
            int distinct = 1;
            for (int a = 0; a < VIS_NMODES && distinct; a++)
                for (int b = a + 1; b < VIS_NMODES; b++)
                    if (hashes[a] == hashes[b]) distinct = 0;
            CHECK(distinct, "modes render: all ten modes draw a distinct frame");
        }
        for (int m = 0; m < VIS_NMODES; m++)
            CHECK(ink[m] > 1000, "modes render: %s draws real ink in the content area (%d px)", vis_mode_names[m], ink[m]);
        vis_active = 0;
        vis_mode = 0;
    }
    /* --- VIS rollout: new figures, meld, steering --- */
    {
        int vis_dancer_probe_loops(int fig, int li, const uint8_t **data, int *nfr);
        int vis_dancer_probe_fig(int fig, int *cx, int *h);
        void vis_dancer_probe_reset(void);
        const uint8_t *d = NULL; int nf = 0;
        static const int newfigs[3] = { VDF_GLIDE, VDF_ROBOT, VDF_BREAK };
        for (int t2 = 0; t2 < 3; t2++) {
            for (int li = 0; li < 2; li++) {
                CHECK(vis_dancer_probe_loops(newfigs[t2], li, &d, &nf) > 0 && d && nf == 12,
                      "VIS rollout: figure %d loop %d has 12 frames (got %d)", newfigs[t2], li, nf);
            }
            CHECK(vis_dancer_probe_loops(newfigs[t2], 2, &d, &nf) < 0,
                  "VIS rollout: figure %d has exactly 2 loops", newfigs[t2]);
        }
        CHECK(CATL_NLOOPS == 2 && catl_loops[0].frames == 12 && catl_loops[1].frames == 12,
              "VIS rollout: cat-left has 2 loops x 12 frames");
        CHECK(CATR_NLOOPS == 2 && catr_loops[0].frames == 12 && catr_loops[1].frames == 12,
              "VIS rollout: cat-right has 2 loops x 12 frames");
        /* the new featured solos stage at phrases 15/16/17 */
        vis_active = 1; vis_mode = VIS_DANCER;
        vis_dancer_probe_reset(); stub_tick = 15u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_GLIDE, NULL, NULL), "VIS rollout: phrase 15 is the GLIDE featured solo");
        vis_dancer_probe_reset(); stub_tick = 16u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_ROBOT, NULL, NULL), "VIS rollout: phrase 16 is the ROBOT featured solo");
        vis_dancer_probe_reset(); stub_tick = 17u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_BREAK, NULL, NULL), "VIS rollout: phrase 17 is the BREAK featured solo");
        vis_active = 0; vis_mode = 0;
        /* WF11: the four new traced dancers — loop tables first */
        {
            static const int wf11figs[4] = { VDF_SHUFFLE, VDF_CYBERGOTH, VDF_ZOMBIE, VDF_FESTROBOT };
            static const char *wf11names[4] = { "SHUFFLE", "CYBERGOTH", "ZOMBIE", "FESTIVE ROBOT" };
            for (int t2 = 0; t2 < 4; t2++) {
                for (int li = 0; li < 2; li++) {
                    CHECK(vis_dancer_probe_loops(wf11figs[t2], li, &d, &nf) > 0 && d && nf == 12,
                          "WF11: %s loop %d has 12 frames (got %d)", wf11names[t2], li, nf);
                }
                CHECK(vis_dancer_probe_loops(wf11figs[t2], 2, &d, &nf) < 0,
                      "WF11: %s has exactly 2 loops", wf11names[t2]);
            }
        }
        /* ... then their featured solos at phrases 18/19/20/21 */
        vis_active = 1; vis_mode = VIS_DANCER;
        vis_dancer_probe_reset(); stub_tick = 18u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_SHUFFLE, NULL, NULL), "WF11: phrase 18 is the SHUFFLE featured solo");
        vis_dancer_probe_reset(); stub_tick = 19u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_CYBERGOTH, NULL, NULL), "WF11: phrase 19 is the CYBERGOTH featured solo");
        vis_dancer_probe_reset(); stub_tick = 20u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_ZOMBIE, NULL, NULL), "WF11: phrase 20 is the ZOMBIE featured solo");
        vis_dancer_probe_reset(); stub_tick = 21u * 384u + 48u; render_vis();
        CHECK(vis_dancer_probe_fig(VDF_FESTROBOT, NULL, NULL), "WF11: phrase 21 is the FESTIVE ROBOT featured solo");
        vis_active = 0; vis_mode = 0;
        /* meld: fire rises, hold+decay falls, pull moves points, off is exact */
        vis_meld_probe_set(0.0f);
        vis_meld_probe_fire(0.9f);
        CHECK(vis_meld_env_now() > 0.9f, "VIS rollout meld: fire raises env (got %.2f)", (double)vis_meld_env_now());
        for (int q = 0; q < 40; q++) vis_meld_apply(0, NULL, 0.0f);
        CHECK(vis_meld_env_now() > 0.0f && vis_meld_env_now() < 0.5f,
              "VIS rollout meld: env decays after the hold (got %.2f)", (double)vis_meld_env_now());
        {
            int ox0[64], ox1[64];
            for (int q = 0; q < 64; q++) {
                vd_ix[0][q] = 100 + q; vd_iy[0][q] = 200;
                vd_ix[1][q] = 300 - q; vd_iy[1][q] = 200;
                ox0[q] = vd_ix[0][q]; ox1[q] = vd_ix[1][q];
            }
            vis_meld_probe_set(1.0f);
            vis_meld_apply(2, NULL, 0.0f);
            CHECK(vd_ix[0][0] > ox0[0], "VIS rollout meld: instance 0 pulled toward the mean outline (%d > %d)", vd_ix[0][0], ox0[0]);
            CHECK(vd_ix[1][0] < ox1[0], "VIS rollout meld: instance 1 pulled toward the mean outline (%d < %d)", vd_ix[1][0], ox1[0]);
            CHECK(vis_meld_us_now() < 20000u, "VIS rollout meld: pull cost sane (%u us)", (unsigned)vis_meld_us_now());
            for (int q = 0; q < 64; q++) {
                vd_ix[0][q] = 100 + q; vd_iy[0][q] = 200;
                vd_ix[1][q] = 300 - q; vd_iy[1][q] = 200;
            }
            vis_meld_probe_set(0.0f);
            vis_meld_apply(2, NULL, 0.0f);
            int same = 1;
            for (int q = 0; q < 64; q++) if (vd_ix[0][q] != 100 + q || vd_ix[1][q] != 300 - q) same = 0;
            CHECK(same, "VIS rollout meld: env 0 leaves points bit-identical");
        }
        /* steering: gated on idle, stores while idle, zeroed by idle_exit */
        idle_active = 0;
        vis_steer_lx = vis_steer_ly = vis_steer_rx = vis_steer_ry = 0.0f;
        CHECK(vis_idle_steer(0, 0.5f) == 0, "VIS rollout steer: not idle returns 0");
        CHECK(vis_steer_lx == 0.0f, "VIS rollout steer: not idle stores nothing");
        idle_active = 1;
        CHECK(vis_idle_steer(0, -0.5f) == 1 && vis_steer_lx == -0.5f, "VIS rollout steer: idle LX stored");
        CHECK(vis_idle_steer(3, -1.0f) == 1 && vis_steer_ry == -1.0f, "VIS rollout steer: idle RY stored");
        vis_meld_probe_set(0.2f);
        CHECK(vis_meld_env_now() > 0.9f, "VIS rollout steer: right stick up biases the meld (got %.2f)", (double)vis_meld_env_now());
        vis_meld_probe_set(0.0f);
        idle_exit();
        CHECK(idle_active == 0 && vis_steer_lx == 0.0f && vis_steer_ry == 0.0f,
              "VIS rollout steer: idle_exit zeroes the sticks");
    }
    /* --- v15: WARP splash — the logo header converts cleanly --- */
    stub_expect_held = 0;
    CHECK(warp_splash_on() == 0, "splash: off when the logo is down");
    stub_expect_held = 1;
    CHECK(warp_splash_on() == 1, "splash: on while the logo is up");
    stub_expect_held = 0;
    {
        memset(frame640, 0, sizeof frame640);
        render_warp_splash();
        CHECK(frame640[0] == 0x0000u && frame640[639] == 0x0000u &&
              frame640[479 * 640] == 0x0000u && frame640[479 * 640 + 639] == 0x0000u,
              "splash: corners black");
        /* v28: the new tagline logo is a re-render, so the exact
         * pixels moved — these check properties, not exact values.
         * The W's centre is bright cyan (the resize leaves a hair
         * of red in it); the globe still has a full-cyan highlight
         * in its top band; both orange taglines are present (the
         * sauce line under WARP, the free line along the bottom). */
        {
            uint16_t wpx = frame640[240 * 640 + 320];
            CHECK(((wpx >> 5) & 63) == 63 && (wpx & 31) == 31,
                  "splash: centre of the W is bright cyan (got 0x%04x)", wpx);
        }
        {
            int found = 0;
            for (int y = 0; y < 150 && !found; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] == 0x27FFu) { found = 1; break; }
            CHECK(found, "splash: the globe has a full-cyan highlight in its top band");
        }
        {
            int sauce = 0, free = 0;
            for (int y = 280; y < 360; y++)
                for (int x = 0; x < 640; x++) {
                    uint16_t p = frame640[y * 640 + x];
                    if (((p >> 11) & 31) >= 28 && ((p >> 5) & 63) >= 40 && (p & 31) <= 20) sauce++;
                }
            for (int y = 420; y < 470; y++)
                for (int x = 0; x < 640; x++) {
                    uint16_t p = frame640[y * 640 + x];
                    if (((p >> 11) & 31) >= 28 && ((p >> 5) & 63) >= 40 && (p & 31) <= 20) free++;
                }
            CHECK(sauce > 1000, "splash: the orange sauce tagline is present (%d orange px)", sauce);
            CHECK(free > 500, "splash: the orange free tagline is present (%d orange px)", free);
        }
        int splash_nz = 0;
        for (int i = 0; i < 640 * 480; i++) if (frame640[i]) splash_nz++;
        CHECK(splash_nz > 100000, "splash: %d non-black pixels", splash_nz);
    }

    /* --- v17: HOOKS — full-speed scheduling, loop wrap, clean stop --- */
    /* Full speed, exactly: one engine beat is 480 hook-ticks
     * (v15's half-time 240 was a bad call — device testing showed the
     * half-speed hooks sounded awful). v38 (audit F1): the rate is
     * the LIVE global tempo — hook_tpf() reads ps_bpm() (the stub
     * follows P_TEMPO, as the real one does), clamped 50..250. At
     * the default 136 it is exactly the old fixed constant. */
    CHECK(fabsf(hook_tpf() * 44100.0f * 60.0f / 136.0f - 480.0f) < 0.001f,
          "hook: one engine beat is 480 hook-ticks at 136 (full speed, got %.4f)",
          hook_tpf() * 44100.0f * 60.0f / 136.0f);
    ps_set(P_TEMPO, -36);   /* global 100 BPM */
    CHECK(fabsf(hook_tpf() * 44100.0f * 60.0f / 100.0f - 480.0f) < 0.001f,
          "v38 hooks: at global 100 the hook still maps 480 ticks to a beat (got %.4f)",
          hook_tpf() * 44100.0f * 60.0f / 100.0f);
    ps_set(P_TEMPO, 24);   /* global 160 BPM */
    CHECK(fabsf(hook_tpf() * 44100.0f * 60.0f / 160.0f - 480.0f) < 0.001f,
          "v38 hooks: at global 160 the hook still maps 480 ticks to a beat (got %.4f)",
          hook_tpf() * 44100.0f * 60.0f / 160.0f);
    ps_set(P_TEMPO, 114);   /* the tempo knob's own maximum: 250 BPM */
    CHECK(ps_bpm() == 250 && fabsf(hook_tpf() - 480.0f * 250.0f / (44100.0f * 60.0f)) < 0.0001f,
          "v38 hooks: at the knob's maximum the hook runs at the 250 rate (bpm %d)", ps_bpm());
    ps_set(P_TEMPO, 0);
    {
        int16_t hbuf[512];
        memset(hbuf, 0, sizeof hbuf);
        hook_sel = HOOK_OFF;
        hook_select(HOOK_FLIM);
        CHECK(hook_sel == HOOK_FLIM, "hook: select FLIM");
        hook_mix(hbuf, 256);   /* block 0: the tick-0 pad chord */
        CHECK(hook_note_on(70) && hook_note_on(74), "hook: FLIM first chord (70/74) sounds in block 0");
        CHECK(!hook_note_on(35) && !hook_note_on(42) && !hook_note_on(38) && !hook_note_on(44),
              "hook: drum notes never sound (role 4 skipped)");
        CHECK(hook_voices_active() == 2, "hook: exactly 2 voices for the first chord (got %d)", hook_voices_active());
        /* the second chord is at tick 960: at full speed that is
         * 960 / 6.317 ticks per block = block 152. */
        for (int b = 1; b < 100; b++) hook_mix(hbuf, 256);
        CHECK(!hook_note_on(62) && !hook_note_on(65),
              "hook: second chord NOT sounding after 100 blocks (tick 960 needs 152 — full speed)");
        for (int b = 100; b < 160; b++) hook_mix(hbuf, 256);
        CHECK(hook_note_on(62) && hook_note_on(65), "hook: second chord (62/65) sounds by block 160");
        CHECK(!hook_note_on(70) && !hook_note_on(74), "hook: first chord released by block 160 (gate ends at tick 960)");
        /* a full loop: 15360 ticks / 6.317 ticks per block = 2432 blocks */
        for (int b = 160; b < 2440; b++) hook_mix(hbuf, 256);
        CHECK(hook_loop == 1, "hook: loop count is 1 after a full loop (got %d)", hook_loop);
        CHECK(hook_note_on(70) && hook_note_on(74), "hook: first chord sounds again in loop 2");
        /* deselect: every voice releases, none hangs */
        hook_select(HOOK_OFF);
        CHECK(hook_sel == HOOK_OFF, "hook: deselect sets OFF");
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);   /* 638 ms > 600 ms release (v18) */
        CHECK(hook_voices_active() == 0, "hook: all voices silent 638 ms after deselect (got %d)", hook_voices_active());
        /* v38 (F1): the loop period tracks the global tempo. At 100
         * BPM a full 15360-tick loop takes 15360 / (256 * tpf) =
         * ~3307 blocks of 256 frames (at 136 it was ~2432); at 160
         * it takes ~2067. The windows are +-3%: tight enough that a
         * hook still looping at 136 fails both. */
        ps_set(P_TEMPO, -36);   /* 100 BPM */
        hook_select(HOOK_FLIM);
        { int b = 0; while (hook_loop == 0 && b < 4000) { hook_mix(hbuf, 256); b++; }
          CHECK(hook_loop == 1 && b > 3200 && b < 3420, "v38 hooks: at global 100 the loop wraps after ~3307 blocks (got %d)", b); }
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
        ps_set(P_TEMPO, 24);   /* 160 BPM */
        hook_select(HOOK_FLIM);
        { int b = 0; while (hook_loop == 0 && b < 3000) { hook_mix(hbuf, 256); b++; }
          CHECK(hook_loop == 1 && b > 2000 && b < 2140, "v38 hooks: at global 160 the loop wraps after ~2067 blocks (got %d)", b); }
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
        ps_set(P_TEMPO, 0);   /* back to 136 for everything below */
        /* HELIOSPHAN: tick-0 pad + lead, drums skipped */
        hook_select(HOOK_HELIOSPHAN);
        hook_mix(hbuf, 256);
        CHECK(hook_note_on(41) && hook_note_on(53) && hook_note_on(65),
              "hook: HELIOSPHAN first chord (41/53/65) sounds in block 0");
        CHECK(!hook_note_on(35) && !hook_note_on(42) && !hook_note_on(69),
              "hook: HELIOSPHAN drum notes never sound");
        CHECK(hook_voices_active() == 3, "hook: 3 voices for HELIOSPHAN's first chord (got %d)", hook_voices_active());
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
        CHECK(hook_voices_active() == 0, "hook: HELIOSPHAN voices silent after deselect");
        /* v17: every one of the 24 hooks loads and sounds. The table
         * is sane (events, pitched notes, artist), and each hook
         * produces a voice within one full loop (2432 blocks). */
        CHECK(HOOK_N == 26, "v35 hooks: 25 hooks + OFF = 26 rows (got %d)", HOOK_N);
        for (int h = 1; h < HOOK_N; h++) {
            CHECK(hook_defs[h].n > 0 && hook_defs[h].ev != NULL,
                  "v17 hooks: %s has events (%d)", hook_name(h), hook_defs[h].n);
            CHECK(hook_pitched_count(h) > 0,
                  "v17 hooks: %s has pitched notes (%d)", hook_name(h), hook_pitched_count(h));
            CHECK(hook_artist(h)[0] != 0,
                  "v17 hooks: %s has an artist (%s)", hook_name(h), hook_artist(h));
        }
        {
            hook_sel = HOOK_OFF;
            int sounded = 0;
            for (int h = 1; h < HOOK_N; h++) {
                hook_select(h);
                int on = 0;
                for (int b = 0; b < 2600 && !on; b++) {
                    hook_mix(hbuf, 256);
                    if (hook_voices_active() > 0) on = 1;
                }
                if (on) sounded++;
                else { failures++; printf("FAIL: v17 hooks: %s never sounded in a full loop\n", hook_name(h)); }
                hook_select(HOOK_OFF);
                for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
            }
            CHECK(sounded == 25, "v35 hooks: all 25 hooks sound within a loop (%d/25)", sounded);
        }
        /* the mix actually adds samples: a silent buffer gains energy */
        hook_select(HOOK_FLIM);
        memset(hbuf, 0, sizeof hbuf);
        hook_mix(hbuf, 256);
        int32_t energy = 0;
        for (int i = 0; i < 512; i++) energy += hbuf[i] < 0 ? -hbuf[i] : hbuf[i];
        CHECK(energy > 1000, "hook: the mix writes audible samples into a silent buffer (energy %d)", energy);
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
    }
    /* --- v22 DX7 voices: the six alive DX9 patches as hook voices. --- */
    {
        int16_t hbuf[512];
        /* the default is LUSH (0); the selector and its names. */
        CHECK(hook_dx7_voice == 0, "v22 DX7: default voice is LUSH (got %d)", hook_dx7_voice);
        CHECK(HOOK_DX7_NVOICES == 7, "v22 DX7: 7 voices — LUSH + 6 DX7 (got %d)", HOOK_DX7_NVOICES);
        CHECK(strcmp(hook_dx7_names[0], "LUSH") == 0 && strcmp(hook_dx7_names[1], "DX9.10") == 0
              && strcmp(hook_dx7_names[2], "DX9.18") == 0 && strcmp(hook_dx7_names[3], "DX9.2") == 0
              && strcmp(hook_dx7_names[4], "DX9.8") == 0 && strcmp(hook_dx7_names[5], "DX9.9") == 0
              && strcmp(hook_dx7_names[6], "DX9.14") == 0,
              "v22 DX7: voice names are LUSH, DX9.10, DX9.18, DX9.2, DX9.8, DX9.9, DX9.14");
        /* a DX7 voice sounds through the FM pool, not the lush pool. */
        hook_dx7_set(1);   /* DX9.10 */
        CHECK(hook_dx7_voice == 1, "v22 DX7: hook_dx7_set(1) selects DX9.10");
        hook_select(HOOK_FLIM);
        memset(hbuf, 0, sizeof hbuf);
        hook_mix(hbuf, 256);
        CHECK(dx7_active() > 0, "v22 DX7: DX9.10 sounds in block 0 (FM pool, got %d)", dx7_active());
        CHECK(hook_voices_active() == 0, "v22 DX7: no lush voice sounds while a DX7 voice is selected (got %d)", hook_voices_active());
        /* switching back to LUSH releases the FM pool and the lush
         * voice sounds again. Deselect first (hook_select early-
         * returns when the hook is already selected, so the
         * position would not reset), then re-select FLIM so the
         * first chord fires as lush voices. */
        hook_dx7_set(0);
        hook_select(HOOK_OFF);
        hook_select(HOOK_FLIM);
        memset(hbuf, 0, sizeof hbuf);
        hook_mix(hbuf, 256);
        CHECK(hook_voices_active() > 0, "v22 DX7: the lush voice sounds again after switching back (got %d)", hook_voices_active());
        /* the FM pool takes 1.5 s to fade out — render past it. */
        for (int b = 0; b < 300; b++) hook_mix(hbuf, 256);
        CHECK(!dx7_active(), "v22 DX7: the FM pool is silent 1.7 s after switching to LUSH");
        /* all seven voices render distinct audio for the same hook.
         * Render FLIM for 300 blocks (~1.7 s, several notes) per
         * voice and hash the output — the voices differ in
         * algorithm, ratios and levels, so the hashes must differ. */
        {
            uint32_t hash[HOOK_DX7_NVOICES];
            for (int v = 0; v < HOOK_DX7_NVOICES; v++) {
                hook_dx7_set(v);
                hook_select(HOOK_FLIM);
                uint32_t h = 2166136261u;   /* FNV-1a over the rendered samples */
                for (int b = 0; b < 300; b++) {
                    memset(hbuf, 0, sizeof hbuf);
                    hook_mix(hbuf, 256);
                    for (int i = 0; i < 512; i++) {
                        h ^= (uint32_t)(uint16_t)hbuf[i];
                        h *= 16777619u;
                    }
                }
                hash[v] = h;
                hook_select(HOOK_OFF);
                for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
            }
            hook_dx7_set(0);
            int distinct = 1;
            for (int i = 0; i < HOOK_DX7_NVOICES; i++)
                for (int j = i + 1; j < HOOK_DX7_NVOICES; j++)
                    if (hash[i] == hash[j]) distinct = 0;
            CHECK(distinct, "v22 DX7: all 7 voices render distinct audio for FLIM");
            for (int v = 0; v < HOOK_DX7_NVOICES; v++)
                CHECK(hash[v] != 2166136261u, "v22 DX7: %s renders non-silent audio", hook_dx7_names[v]);
        }
        /* the voice cycles with L1/R1 on HOOKS (wraps), and does
         * nothing when HOOKS is closed (ALGO keeps the turn). */
        hooks_active = 1;
        hook_dx7_set(0);
        CHECK(hooks_voice_enc(+1) == 1 && hook_dx7_voice == 1, "v22 DX7: R1 on HOOKS cycles LUSH -> DX9.10");
        CHECK(hooks_voice_enc(+1) == 1 && hook_dx7_voice == 2, "v22 DX7: R1 on HOOKS cycles DX9.10 -> DX9.18");
        CHECK(hooks_voice_enc(-1) == 1 && hook_dx7_voice == 1, "v22 DX7: L1 on HOOKS cycles DX9.18 -> DX9.10");
        hook_dx7_set(6);
        CHECK(hooks_voice_enc(+1) == 1 && hook_dx7_voice == 0, "v22 DX7: R1 wraps DX9.14 -> LUSH");
        hook_dx7_set(0);
        CHECK(hooks_voice_enc(-1) == 1 && hook_dx7_voice == 6, "v22 DX7: L1 wraps LUSH -> DX9.14");
        hooks_active = 0;
        hook_dx7_set(0);
        CHECK(hooks_voice_enc(+1) == 0 && hook_dx7_voice == 0, "v22 DX7: R1 off HOOKS does not cycle the voice");
        hook_dx7_set(0);
        /* the script "voice:NAME" action parses to a kind-20 event. */
        n_script_evs = 0;
        script_parse("0:voice:DX9.10,100:voice:LUSH,200:voice:BOGUS");
        CHECK(n_script_evs == 2, "v22 DX7: script voice:DX9.10/voice:LUSH parse to 2 events (BOGUS ignored, got %d)", n_script_evs);
        script_apply(0);
        CHECK(hook_dx7_voice == 1, "v22 DX7: script voice:DX9.10 selects DX9.10");
        script_apply(100);
        CHECK(hook_dx7_voice == 0, "v22 DX7: script voice:LUSH selects LUSH");
        hook_dx7_set(0);
        /* cleanup: let the FM release fade finish (1.5 s) so the
         * next test starts with a silent FM pool — otherwise the
         * release tail would pollute the v18 attack measurement. */
        {
            int b;
            for (b = 0; b < 400 && dx7_active(); b++) hook_mix(hbuf, 256);
            CHECK(!dx7_active(), "v22 DX7: the FM pool is silent after the release fade (took %d blocks)", b);
        }
        hook_select(HOOK_OFF);
    }
    /* --- v24: hooks mix lift + key-following --- */
    {
        /* the bus levels did NOT move: the lift is the per-hook trim,
         * not a bus raise. */
        CHECK(HOOK_VOICE_LEVEL == 0.07f, "v24 mix: HOOK_VOICE_LEVEL still 0.07 (got %.3f)", (double)HOOK_VOICE_LEVEL);
        CHECK(DX7_LEVEL == 0.07f, "v24 mix: DX7_LEVEL still 0.07 (got %.3f)", (double)DX7_LEVEL);
        CHECK(HOOK_HARM2 == 0.15f, "v24 mix: 2nd harmonic 0.08 -> 0.15 (got %.3f)", (double)HOOK_HARM2);
        /* the trim + follow-root + key table, all 24 hooks, against
         * mix_proposal.md §1 and key_table.md. The follow root is
         * the tonic for a minor hook and the relative minor tonic
         * (tonic - 3) for a major hook. */
        static const struct { int hook; float trim; int root; const char *key; } v24_expect[25] = {
            { HOOK_FLIM, 1.88f, 31, "G MIN" }, { HOOK_HELIOSPHAN, 0.79f, 24, "EB MAJ" },
            { HOOK_ASSASSIN, 1.55f, 31, "G MIN" }, { HOOK_SUPREMACY, 1.57f, 33, "A MIN" },
            { HOOK_UPRISING, 1.49f, 26, "D MIN" }, { HOOK_SUPERMASSIVE, 1.41f, 28, "E MIN" },
            { HOOK_CLOSE_TO_ME, 1.78f, 32, "B MAJ" }, { HOOK_FRIDAY, 1.50f, 30, "A MAJ" },
            { HOOK_ALONE_WITH_YOU, 0.85f, 27, "EB MIN" }, { HOOK_EVERYTHING_YOU_ARE, 1.73f, 28, "G MAJ" },
            { HOOK_STROBE, 1.80f, 32, "AB MIN" }, { HOOK_SUMMER, 1.21f, 30, "A MAJ" },
            { HOOK_TWO_RIGHTS, 1.35f, 30, "A MAJ" }, { HOOK_AVRIL_14TH, 1.71f, 29, "F MIN" },
            { HOOK_1979, 1.29f, 24, "EB MAJ" }, { HOOK_TONIGHT_TONIGHT, 1.71f, 27, "EB MIN" },
            { HOOK_CHOP_SUEY, 1.25f, 31, "G MIN" }, { HOOK_TOXICITY, 0.95f, 24, "C MIN" },
            { HOOK_KILLING_IN_THE_NAME, 1.43f, 35, "D MAJ" }, { HOOK_BULLS_ON_PARADE, 1.11f, 29, "F MIN" },
            { HOOK_SHE_SELLS_SANCTUARY, 2.39f, 35, "D MAJ" }, { HOOK_FIRE_WOMAN, 1.77f, 28, "G MAJ" },
            { HOOK_BACK_IN_BLACK, 2.09f, 35, "D MAJ" }, { HOOK_THUNDERSTRUCK, 1.38f, 32, "B MAJ" },
            { HOOK_BLUE_MONDAY, 1.07f, 26, "D MIN" },   /* v35: trim measured by the mix pass (E 0.2077, M 0.2252, H 0.0869) */
        };
        for (int i = 0; i < 25; i++) {
            int h = v24_expect[i].hook;
            CHECK(hook_defs[h].trim == v24_expect[i].trim,
                  "v24 mix: %s trim %.2f (got %.2f)", hook_name(h), (double)v24_expect[i].trim, (double)hook_defs[h].trim);
            CHECK(hook_defs[h].follow_root == v24_expect[i].root,
                  "v24 follow: %s follow root %d (got %d)", hook_name(h), v24_expect[i].root, hook_defs[h].follow_root);
            CHECK(!strcmp(hook_defs[h].key, v24_expect[i].key),
                  "v24 follow: %s key %s (got %s)", hook_name(h), v24_expect[i].key, hook_defs[h].key);
            CHECK(hook_defs[h].follow_root >= 24 && hook_defs[h].follow_root <= 35,
                  "v24 follow: %s follow root %d in the engine's 24..35 register", hook_name(h), hook_defs[h].follow_root);
        }
        /* the phaser is 25/75 wet/dry now: the first sample of a
         * fresh phaser (LFO 0, a = 0.5, four all-pass stages) is
         * 0.75*in + 0.25*(-0.5)^4*in = 0.765625*in (50/50 gave
         * 0.53125*in — the fundamental stays put). */
        hook_phaser_reset();
        {
            float ol = 0.0f, orr = 0.0f;
            hook_phaser_process(1.0f, 1.0f, &ol, &orr);
            CHECK(fabsf(ol - 0.765625f) < 0.001f && fabsf(orr - 0.765625f) < 0.001f,
                  "v24 mix: phaser wet/dry 25/75 (first-sample out %.4f, want 0.7656)", (double)ol);
        }
        /* the follow applies on select and restores on release, for
         * every hook: select from a known root, the engine moves to
         * the follow root; deselect, it returns to the saved root. */
        hook_sel = HOOK_OFF; hook_follow_root = 0; stub_bar = 100;
        for (int i = 0; i < 25; i++) {
            int h = v24_expect[i].hook;
            stub_root = 28;   /* a known pre-select root */
            hook_select(h);
            CHECK(ps_root() == v24_expect[i].root,
                  "v24 follow: select %s moves the root to %d (got %d)", hook_name(h), v24_expect[i].root, ps_root());
            CHECK(hook_follow_root == v24_expect[i].root && hook_follow_release_root == 28,
                  "v24 follow: %s follow state root %d release %d", hook_name(h), hook_follow_root, hook_follow_release_root);
            CHECK(hook_trim_live == v24_expect[i].trim,
                  "v24 mix: select %s loads trim %.2f (got %.2f)", hook_name(h), (double)v24_expect[i].trim, (double)hook_trim_live);
            hook_select(HOOK_OFF);
            CHECK(ps_root() == 28,
                  "v24 follow: deselect %s restores the saved root 28 (got %d)", hook_name(h), ps_root());
            CHECK(hook_follow_root == 0,
                  "v24 follow: deselect %s clears the follow", hook_name(h));
        }
        /* the poll re-asserts after a chapter change, and the release
         * then restores the CURRENT chapter root, not the stale one
         * from select time. */
        hooks_active = 1; stub_bar = 100; stub_root = 30;
        hook_select(HOOK_FLIM);
        CHECK(ps_root() == 31, "v24 follow: FLIM selects root 31 (got %d)", ps_root());
        stub_root = 27;   /* a chapter change staged root 27 */
        hook_follow_poll();
        CHECK(ps_root() == 31, "v24 follow: poll re-asserts 31 after the root moved to 27 (got %d)", ps_root());
        CHECK(hook_follow_release_root == 27,
              "v24 follow: poll saved the chapter root 27 as the release root (got %d)", hook_follow_release_root);
        hook_select(HOOK_OFF);
        CHECK(ps_root() == 27,
              "v24 follow: release restores the current chapter root 27 (got %d)", ps_root());
        /* the ROOT-knob yield: a turn of the knob named ROOT holds
         * the user's root for 32 bars; a turn of any other knob does
         * not. (The stub knob names are the MAIN page's macros; the
         * test renames K2 to ROOT, as the GROOVE page would.) */
        stub_bar = 100; stub_root = 30;
        hook_select(HOOK_FLIM);
        CHECK(ps_root() == 31, "v24 follow: FLIM re-selects root 31 (got %d)", ps_root());
        panel_enc(E_K1, 1);   /* K1 is ENERGY here, not ROOT */
        CHECK(hook_follow_hold_bar == 0,
              "v24 follow: a non-ROOT knob turn sets no hold (hold bar %d)", hook_follow_hold_bar);
        stub_knob_names[1] = "ROOT";
        panel_enc(E_K2, 1);   /* the GROOVE page's K2 */
        CHECK(hook_follow_hold_bar == 132,
              "v24 follow: a ROOT turn holds until bar 132 (got %d)", hook_follow_hold_bar);
        stub_root = 32; stub_bar = 110;   /* the user's ROOT turn moved the root to 32 */
        hook_follow_poll();
        CHECK(ps_root() == 32,
              "v24 follow: poll does NOT re-assert during the 32-bar hold (root %d)", ps_root());
        CHECK(hook_follow_release_root == 32,
              "v24 follow: the release root tracked the user's root 32 during the hold (got %d)", hook_follow_release_root);
        hook_select(HOOK_OFF);
        CHECK(ps_root() == 32,
              "v24 follow: deselect during the hold restores the user's root 32 (got %d)", ps_root());
        hook_select(HOOK_FLIM);   /* a fresh selection clears the stale hold */
        CHECK(hook_follow_hold_bar == 0,
              "v24 follow: selecting a hook clears a stale hold (hold bar %d)", hook_follow_hold_bar);
        stub_root = 27; stub_bar = 200;   /* past the hold now */
        hook_follow_poll();
        CHECK(ps_root() == 31, "v24 follow: poll re-asserts 31 once the hold has expired (got %d)", ps_root());
        hook_select(HOOK_OFF);
        stub_knob_names[1] = "DETAIL";   /* the stub names back as they were */
        hooks_active = 0; stub_root = 30; stub_bar = 0;
        /* the trim reaches the mix: FLIM's bus is 1.88x, so the same
         * first chord renders ~1.88x the energy of the untrimmed
         * bus. Render block 0 twice — once at the live trim, once
         * with the trim forced to 1.0 — and compare. */
        {
            int16_t hbuf[512];
            hook_dx7_set(0);
            hook_select(HOOK_FLIM);
            memset(hbuf, 0, sizeof hbuf);
            hook_mix(hbuf, 256);
            double e_trim = 0.0;
            for (int i = 0; i < 512; i++) e_trim += (double)hbuf[i] * (double)hbuf[i];
            hook_select(HOOK_OFF);
            for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
            hook_trim_live = 1.0f;   /* the untrimmed bus, same hook */
            hook_select(HOOK_FLIM);
            hook_trim_live = 1.0f;   /* select reloads the trim — force it back */
            memset(hbuf, 0, sizeof hbuf);
            hook_mix(hbuf, 256);
            double e_plain = 0.0;
            for (int i = 0; i < 512; i++) e_plain += (double)hbuf[i] * (double)hbuf[i];
            hook_select(HOOK_OFF);
            for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
            CHECK(e_plain > 0.0 && fabs(sqrt(e_trim / e_plain) - 1.88) < 0.05,
                  "v24 mix: the trim scales the FLIM bus 1.88x (energy ratio %.3f)", sqrt(e_trim / e_plain));
            hook_trim_live = 1.0f;
        }
        /* the soft clip never engages on a normal passage: FLIM's
         * first chord plus a loud engine sample stays unclipped. */
        hook_select(HOOK_FLIM);
        {
            int16_t hbuf[512];
            for (int i = 0; i < 512; i++) hbuf[i] = 28000;   /* a loud engine, 0.854 */
            hook_mix(hbuf, 256);
            CHECK(hook_clamp_hits == 0,
                  "v24 mix: no int16 clamp on FLIM over a loud engine (hits %d)", hook_clamp_hits);
        }
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) { int16_t hbuf[512]; memset(hbuf, 0, sizeof hbuf); hook_mix(hbuf, 256); }
        hook_trim_live = 1.0f;
    }
    /* navigation: GLOBAL -> VIS -> CALIB -> MACRO -> DICE -> GENRE -> TESSERACT -> CONTROLS (max2frames: HOOKS is out of the ring), and leaving
     * the pages keeps the hook playing (v26: the hook is a track now, not a page effect). */
    vis_active = 0; hooks_active = 0; calib_active = 0; macro_active = 0; dice_active = 0; genre_active = 0; controls_active = 0; tess_active = 0; stub_page = 16; hook_sel = HOOK_OFF;
    CHECK(hostpage_select_enc(+1) == 1 && vis_active == 1 && hooks_active == 0,
          "HOOKS: SELECT right past GLOBAL opens VIS");
    CHECK(hostpage_select_enc(+1) == 1 && vis_active == 0 && calib_active == 1,
          "max2frames nav: SELECT right from VIS opens CALIB (the HOOKS page is gone)");
    CHECK(hostpage_select_enc(+1) == 1 && calib_active == 0 && macro_active == 1,
          "CALIB: SELECT right from CALIB opens MACRO (v24-p1)");
    CHECK(hostpage_select_enc(+1) == 1 && macro_active == 0 && dice_active == 1,
          "MACRO: SELECT right from MACRO opens DICE (v24-p1)");
    CHECK(hostpage_select_enc(+1) == 1 && dice_active == 0 && genre_active == 1,
          "DICE: SELECT right from DICE opens GENRE (v24)");
    CHECK(hostpage_select_enc(+1) == 1 && genre_active == 0 && tess_active == 1,
          "max2 nav: SELECT right from GENRE opens TESSERACT");
    CHECK(hostpage_select_enc(+1) == 1 && tess_active == 0 && scope_active == 1,
          "wf11 nav: SELECT right from TESSERACT opens OSCILLOSCOPE");
    CHECK(hostpage_select_enc(+1) == 1 && scope_active == 0 && breaks_active == 1,
          "wf13 nav: SELECT right from OSCILLOSCOPE opens BREAKS");
    CHECK(hostpage_select_enc(+1) == 1 && breaks_active == 0 && controls_active == 1,
          "wf13 nav: SELECT right from BREAKS opens CONTROLS (the cycle's last page)");
    CHECK(hostpage_select_enc(-1) == 1 && controls_active == 0 && breaks_active == 1,
          "wf13 nav: SELECT left from CONTROLS goes back to BREAKS");
    CHECK(hostpage_select_enc(-1) == 1 && breaks_active == 0 && scope_active == 1,
          "wf13 nav: SELECT left from BREAKS goes back to OSCILLOSCOPE");
    CHECK(hostpage_select_enc(-1) == 1 && scope_active == 0 && tess_active == 1,
          "wf11 nav: SELECT left from OSCILLOSCOPE goes back to TESSERACT");
    CHECK(hostpage_select_enc(-1) == 1 && tess_active == 0 && genre_active == 1,
          "max2 nav: SELECT left from TESSERACT goes back to GENRE");
    CHECK(hostpage_select_enc(-1) == 1 && genre_active == 0 && dice_active == 1,
          "v24 nav: SELECT left from GENRE goes back to DICE");
    CHECK(hostpage_select_enc(-1) == 1 && dice_active == 0 && macro_active == 1,
          "DICE: SELECT left from DICE goes back to MACRO (v24-p1)");
    CHECK(hostpage_select_enc(-1) == 1 && macro_active == 0 && calib_active == 1,
          "MACRO: SELECT left from MACRO goes back to CALIB (v24-p1)");
    hook_select(HOOK_FLIM);
    CHECK(hostpage_select_enc(-1) == 1 && calib_active == 0 && vis_active == 1,
          "max2frames nav: SELECT left from CALIB goes back to VIS (no HOOKS step)");
    CHECK(hook_sel == HOOK_FLIM, "max2frames nav: leaving pages keeps the hook playing (v26)");
    CHECK(hostpage_select_enc(-1) == 1 && vis_active == 0 && hooks_active == 0,
          "HOOKS: SELECT left from VIS closes it");
    /* D-pad and script go through the same gate.
     * max2frames: D-pad right from VIS opens CALIB (the HOOKS
     * page is gone), and the D-pad U/D hook-selection sequence
     * that stood here — it drove the page's own key handling —
     * is deleted with the page. Hook selection survives through
     * the script route (below) and hooks_cycle_enc, which the
     * ROTATE block drives directly. */
    vis_active = 0; hooks_active = 0; stub_page = 16; hook_sel = HOOK_OFF;
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(vis_active == 1, "HOOKS: D-pad right past GLOBAL opens VIS");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(calib_active == 1 && vis_active == 0, "max2frames: D-pad right from VIS opens CALIB (no HOOKS page)");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(calib_active == 0 && vis_active == 1, "max2frames: D-pad left from CALIB goes back to VIS");
    ev_key(BTN_DPAD_LEFT, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(vis_active == 0, "HOOKS: D-pad left closes VIS");
    ev_key(BTN_DPAD_LEFT, 0);
    /* D-pad U/D off the host pages still drives PRESET, hook untouched */
    hook_sel = HOOK_OFF;
    memset(enc_acc, 0, sizeof enc_acc);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(enc_acc[E_PRESET] == 1 && hook_sel == HOOK_OFF,
          "HOOKS: D-pad up off HOOKS drives PRESET, hook untouched");
    ev_key(BTN_DPAD_UP, 0);
    /* max2frames: hooks_poll no longer watches a page (the poll
     * test that stood here — a firmware page change closing
     * HOOKS — is deleted with the page). */

    /* script "hook:NAME" */
    n_script_evs = 0; hook_sel = HOOK_OFF;
    script_parse("0:hook:FLIM,100:hook:OFF,200:hook:BOGUS");
    CHECK(n_script_evs == 2, "HOOKS: script hook:FLIM/hook:OFF parse to 2 events (BOGUS ignored)");
    script_apply(0);
    CHECK(hook_sel == HOOK_FLIM, "HOOKS: script hook:FLIM selects FLIM");
    script_apply(100);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: script hook:OFF deselects");
    /* v17: a Gen X hook by script name (with a space in it). */
    n_script_evs = 0; hook_sel = HOOK_OFF;
    script_parse("0:hook:THUNDERSTRUCK,100:hook:OFF");
    CHECK(n_script_evs == 2, "HOOKS: script hook:THUNDERSTRUCK parses to 2 events");
    script_apply(0);
    CHECK(hook_sel == HOOK_THUNDERSTRUCK, "HOOKS: script hook:THUNDERSTRUCK selects it");
    script_apply(100);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: script hook:OFF deselects again");
    /* max2frames: the v38 stick-on-HOOKS block that stood here is
     * deleted with the page (stick page-stepping is covered
     * on VIS). */
    /* max2frames: the two HOOKS page render blocks that stood
     * here are deleted with the page (render_hooks() is
     * gone). The scroll-follows-selection machinery check
     * survives on its own: */
    {
        hook_sel = HOOK_OFF; hooks_scroll = 0;
        hook_select(HOOK_BLUE_MONDAY);
        CHECK(hooks_scroll == HOOK_N - HOOKS_ROWS_VISIBLE,
              "max2frames hooks: selecting BLUE MONDAY still scrolls the (undisplayed) window to %d", hooks_scroll);
        hook_sel = HOOK_OFF;
        hooks_scroll = 0;
    }


    /* --- v18: hook rotation, the lush/dreamy voice, the battery
     * reader, and the idle screensaver. (The dark-red border is
     * already checked above, in the VIS render test.) --- */
    /* Rotation: a chapter change picks a random hook; no immediate
     * repeat across many simulated changes; ROTATE OFF leaves the
     * hook untouched; a manual pick still works with ROTATE on; the
     * HOOKS page renders the ROTATE state. */
    {
        hooks_active = 1; hook_sel = HOOK_OFF; hooks_rotate = 1;
        hooks_last_chapter = -1; hooks_rng = 0;
        stub_autoplay = 1; stub_chapter = 0;
        hooks_rotate_poll();
        CHECK(hook_sel != HOOK_OFF, "v18 rotate: first chapter picks a hook (%s)", hook_name(hook_sel));
        int prev = hook_sel, repeats = 0, off_picks = 0;
        int seen[HOOK_N] = { 0 };
        seen[hook_sel] = 1;
        for (int c = 1; c <= 50; c++) {
            stub_chapter = c;
            hooks_rotate_poll();
            if (hook_sel == HOOK_OFF) off_picks++;
            if (hook_sel == prev) repeats++;
            prev = hook_sel;
            seen[hook_sel] = 1;
        }
        CHECK(repeats == 0, "v18 rotate: no immediate repeat across 50 chapter changes (%d repeats)", repeats);
        CHECK(off_picks == 0, "v18 rotate: OFF is never picked (%d OFF picks)", off_picks);
        int distinct = 0;
        for (int h = 1; h < HOOK_N; h++) if (seen[h]) distinct++;
        CHECK(distinct > 10, "v18 rotate: picks vary across chapters (%d distinct hooks in 51 picks)", distinct);
        /* ROTATE OFF: a chapter change leaves the hook untouched. */
        hooks_rotate_set(0);
        int held = hook_sel;
        stub_chapter = 51;
        hooks_rotate_poll();
        CHECK(hook_sel == held, "v18 rotate: ROTATE OFF leaves the hook untouched (%s)", hook_name(hook_sel));
        /* AUTO PLAY off: rotation does nothing (even with ROTATE on). */
        hooks_rotate_set(1);
        stub_autoplay = 0;
        stub_chapter = 52;
        hooks_rotate_poll();
        CHECK(hook_sel == held, "v18 rotate: AUTO PLAY off leaves the hook untouched");
        stub_autoplay = 1;
        /* A manual pick while ROTATE is on: it plays until the next
         * chapter change, and it does not turn ROTATE off. (Step
         * forward — or back from the last hook: +1 from THUNDERSTRUCK
         * wraps to OFF, and the re-arm poll would then pick a random
         * hook for the empty chapter, which is the poll working as
         * designed, not the manual pick being kept. Before this, the
         * test flaked ~1 run in 24, when the loop's last random pick
         * was THUNDERSTRUCK.) */
        hooks_cycle_enc(held == HOOK_THUNDERSTRUCK ? -1 : +1);
        int manual = hook_sel;
        if (manual == HOOK_OFF) {   /* v24: +1 from THUNDERSTRUCK wraps to OFF — the re-arm branch is specified to pick a hook when nothing is selected, so a manual pick of OFF failed the next CHECK by seed (a pre-existing flake: the RNG is time+pid seeded, and OFF comes up ~1 run in 24), not by behaviour. Cycle once more so the manual pick is a real hook. */
            hooks_cycle_enc(+1);
            manual = hook_sel;
        }
        CHECK(hooks_rotate == 1, "v18 rotate: a manual pick does not turn ROTATE off");
        CHECK(hooks_rotate_auto == 0, "v18 rotate: a manual pick is not marked as rotation-picked");
        stub_chapter = 52;
        hooks_rotate_poll();   /* re-arm: remember chapter 52, manual pick keeps playing */
        CHECK(hook_sel == manual, "v18 rotate: re-arming after AUTO PLAY keeps the manual pick");
        stub_chapter = 53;
        hooks_rotate_poll();
        CHECK(hook_sel != manual, "v18 rotate: the next chapter change replaces a manual pick (%s -> %s)", hook_name(manual), hook_name(hook_sel));
        CHECK(hooks_rotate_auto == 1, "v18 rotate: the chapter-change pick is marked as rotation-picked");
        /* max2frames: the HOOKS-page ROTATE render check that
         * stood here is deleted with the page — ROTATE itself is
         * exercised by every check around this note, and its only
         * surviving display is the MIX page's HOOK strip. */
        /* the ROTATE toggle (A) works: off, then on again. */
        hooks_rotate_toggle();
        CHECK(hooks_rotate == 0, "v18 rotate: A toggles ROTATE off");
        hooks_rotate_toggle();
        CHECK(hooks_rotate == 1, "v18 rotate: A toggles ROTATE back on");
        stub_autoplay = 0; stub_chapter = 0;
        hooks_active = 0; hook_sel = HOOK_OFF;
    }
    /* The lush, dreamy voice: a slow 60 ms attack (the note is still
     * blooming 20 ms in), a long 600 ms release (still sounding 300
     * ms after the gate ends, silent by 700 ms), a quiet 2nd harmonic,
     * and a phaser that resets when the hook stops. */
    {
        CHECK(HOOK_ATK_SAMPS == 2646u, "v18 voice: attack is 60 ms (%u samples)", HOOK_ATK_SAMPS);
        CHECK(HOOK_REL_SAMPS == 26460u, "v18 voice: release is 600 ms (%u samples)", HOOK_REL_SAMPS);
        CHECK(HOOK_HARM2 == 0.15f, "v24 voice: 2nd harmonic is 0.15 (was 0.08 in v18)");
        CHECK(HOOK_VOICE_LEVEL == 0.07f, "v18 voice: mix level is 0.07 (was 0.18)");
        int16_t hbuf[512];
        memset(hbuf, 0, sizeof hbuf);
        hook_sel = HOOK_OFF;
        hook_select(HOOK_FLIM);
        /* render 10 blocks (2560 samples) and compare the level in
         * the first 20 ms (attack still rising) with the steady
         * level at 1500..2500 samples. */
        int16_t vbuf[2560 * 2];
        memset(vbuf, 0, sizeof vbuf);
        for (int b = 0; b < 10; b++) hook_mix(vbuf + b * 512, 256);
        double early = 0.0, late = 0.0;
        for (int i = 0; i < 344 * 2; i++) early += (double)vbuf[i] * vbuf[i];
        for (int i = 1500 * 2; i < 2500 * 2; i++) late += (double)vbuf[i] * vbuf[i];
        early = sqrt(early / (344.0 * 2.0));
        late = sqrt(late / (1000.0 * 2.0));
        CHECK(late > 0.0 && early / late < 0.4, "v18 voice: slow attack — first 20 ms RMS %.0f vs steady %.0f (ratio %.2f)", early, late, late > 0.0 ? early / late : 9.9);
        /* release: still sounding 300 ms after deselect, silent by 700 ms. */
        hook_select(HOOK_OFF);
        for (int b = 0; b < 52; b++) hook_mix(hbuf, 256);   /* 300 ms */
        CHECK(hook_voices_active() > 0, "v18 voice: notes still sounding 300 ms after deselect (long release)");
        for (int b = 0; b < 70; b++) hook_mix(hbuf, 256);   /* 700 ms total */
        CHECK(hook_voices_active() == 0, "v18 voice: all voices silent 700 ms after deselect");
        /* the phaser resets when the hook stops: no tail leaks into
         * the next hook. */
        hook_select(HOOK_FLIM);
        for (int b = 0; b < 10; b++) hook_mix(hbuf, 256);   /* phaser state builds up */
        CHECK(hook_ph_lfo != 0.0f, "v18 voice: the phaser LFO advances while a hook plays");
        hook_select(HOOK_OFF);
        CHECK(hook_ph_lfo == 0.0f && hook_ph_x[0][0] == 0.0f && hook_ph_y[0][0] == 0.0f,
              "v18 voice: the phaser state resets when the hook stops");
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
    }
    /* The battery reader, against a fake sysfs tree. */
    {
        system("rm -rf /tmp/batt-test && mkdir -p /tmp/batt-test/power_supply/battery /tmp/batt-test/power_supply/AC");
        FILE *f;
        f = fopen("/tmp/batt-test/power_supply/battery/type", "w"); fputs("Battery\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/battery/capacity", "w"); fputs("78\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/battery/status", "w"); fputs("Discharging\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/battery/voltage_now", "w"); fputs("4100000\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/AC/type", "w"); fputs("Mains\n", f); fclose(f);
        int pct = -1; char st[16] = ""; long v = -1;
        CHECK(battery_read_at("/tmp/batt-test/power_supply", &pct, st, sizeof st, &v) == 0,
              "v18 battery: reads a battery node from a fake sysfs tree");
        CHECK(pct == 78, "v18 battery: capacity 78%% (got %d)", pct);
        CHECK(!strcmp(st, "Discharging"), "v18 battery: status Discharging (got '%s')", st);
        CHECK(v == 4100000L, "v18 battery: voltage 4100000 uV (got %ld)", v);
        CHECK(battery_read_at("/tmp/batt-test/power_supply/AC", &pct, st, sizeof st, &v) != 0,
              "v18 battery: absent when no battery node exists");
        CHECK(battery_read_at("/tmp/does-not-exist", &pct, st, sizeof st, &v) != 0,
              "v18 battery: absent when the sysfs tree does not exist");
        system("rm -rf /tmp/batt-test");
    }
    /* The idle screensaver: 60 s with no input jumps to VIS and cycles
     * the mode every 30 s; any input exits and restores the page. */
    {
        vis_active = 0; hooks_active = 0; stub_page = 0;   /* on MAIN */
        hook_sel = HOOK_OFF; vis_mode = VIS_DANCER;
        idle_active = 0; now_ms = 0; idle_last_input_ms = 0;
        now_ms = 59999; idle_poll(now_ms);
        CHECK(!idle_active, "v18 idle: no screensaver before 60 s");
        now_ms = 60000; idle_poll(now_ms);
        CHECK(idle_active && vis_active, "v18 idle: 60 s no input jumps to VIS");
        CHECK(idle_prev_vis == 0 && idle_prev_mode == VIS_DANCER, "v18 idle: remembers the previous page/mode");
        int m0 = vis_mode;
        now_ms = 89999; idle_poll(now_ms);
        CHECK(vis_mode == m0, "v18 idle: no auto-cycle before 30 s");
        now_ms = 90000; idle_poll(now_ms);
        CHECK(vis_mode != m0, "v18 idle: auto-cycles the mode every 30 s (%s -> %s)", vis_mode_names[m0], vis_mode_names[vis_mode]);
        int m1 = vis_mode;
        now_ms = 90000;
        /* wf12 s8: A is a meld pulse now (mode stepping moved to
         * D-pad L/R and B); it stays in idle and resets the timer. */
        vis_meld_probe_set(0.0f);
        CHECK(idle_on_input(BTN_SOUTH, 1) == 1, "v18 idle: A is consumed while idle");
        CHECK(idle_active && vis_mode == m1, "wf12 s8: A pulses the meld, the mode is held");
        CHECK(vis_meld_env_now() > 0.5f, "wf12 s8: A's pulse raised the meld env (got %.2f)", (double)vis_meld_env_now());
        int m2 = vis_mode;
        now_ms = 119999; idle_poll(now_ms);
        CHECK(vis_mode == m2, "v18 idle: the manual A reset the cycle timer (no cycle before 30 s)");
        now_ms = 120000; idle_poll(now_ms);
        CHECK(vis_mode != m2, "v18 idle: the cycle fires 30 s after the manual A");
        now_ms = 120000;
        /* wf12 s8: D-pad RIGHT steps the mode and STAYS in idle */
        {
            int mm = vis_mode;
            CHECK(idle_on_input(BTN_DPAD_RIGHT, 1) == 1, "wf12 s8: D-pad R is consumed while idle");
            CHECK(idle_active && vis_mode == (mm + 1) % VIS_NMODES, "wf12 s8: D-pad R stepped the mode, still idle");
            CHECK(idle_on_input(BTN_DPAD_LEFT, 1) == 1, "wf12 s8: D-pad L is consumed while idle");
            CHECK(idle_active && vis_mode == mm, "wf12 s8: D-pad L stepped back, still idle");
        }
        CHECK(idle_on_input(BTN_DPAD_UP, 1) == 1, "v18 idle: a non-listed input is consumed while idle");
        CHECK(!idle_active && !vis_active && vis_mode == VIS_DANCER, "v18 idle: input exits and restores the previous page/mode");
        now_ms = 120000 + 59999; idle_poll(now_ms);
        CHECK(!idle_active, "v18 idle: the timer resets on input");
        now_ms = 120000 + 60000; idle_poll(now_ms);
        CHECK(idle_active, "v18 idle: 60 s after the last input it fires again");
        idle_exit();
        vis_active = 0; hooks_active = 0; hook_sel = HOOK_OFF;
    }

    /* v18: PLAY (START) — the latch + AUTO PLAY off. The bug: a quick
     * tap could press+release between two input() calls (the interactive
     * loop skips input() while the renderer runs ahead and catches up),
     * so the firmware never saw the B_PLAY down-edge and the music would
     * not stop. */
    {
        /* the latch: press+release with no sample in between — the
         * firmware would have missed it; buttons_held must still show it. */
        buttons_held = 0; buttons_want = 0;
        panel_press_button(B_PLAY);
        panel_release_button(B_PLAY);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: a press+release with no sample in between stays latched");
        CHECK((buttons_want & (1u << B_PLAY)) == 0, "v18 play: the true state is released");
        plat_buttons_sync();   /* input() has now sampled it once */
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v18 play: after the sample the release applies");
        /* a genuinely held button survives the sync. */
        panel_press_button(B_PLAY);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: a held button survives plat_buttons_sync");
        panel_release_button(B_PLAY);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: the release is latched until the next sample");
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v18 play: the release applies on the next sample");
        buttons_held = 0; buttons_want = 0;
        /* AUTO PLAY off on stop: playing + AUTO PLAY on -> au_stop called. */
        stub_playing = 1; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        panel_press_button(B_PLAY);
        CHECK(stub_autoplay_stop_calls == 1, "v18 play: PLAY while playing with AUTO PLAY on turns AUTO PLAY off");
        plat_buttons_sync();
        /* starting the music leaves AUTO PLAY alone. */
        stub_playing = 0; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        panel_press_button(B_PLAY);
        CHECK(stub_autoplay_stop_calls == 0, "v18 play: PLAY while resting does not touch AUTO PLAY");
        plat_buttons_sync();
        /* AUTO PLAY already off: nothing to turn off. */
        stub_playing = 1; stub_autoplay_on = 0; stub_autoplay_stop_calls = 0;
        panel_press_button(B_PLAY);
        CHECK(stub_autoplay_stop_calls == 0, "v18 play: PLAY with AUTO PLAY already off does not call au_stop");
        plat_buttons_sync();
        stub_playing = 1; stub_autoplay_on = 0;
        buttons_held = 0; buttons_want = 0;
        /* the media-key STARTs map to B_PLAY, like BTN_START/KEY_ENTER. */
        ev_key(KEY_PLAYPAUSE, 1);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: KEY_PLAYPAUSE presses B_PLAY");
        ev_key(KEY_PLAYPAUSE, 0);
        ev_key(KEY_PLAY, 1);
        CHECK((buttons_want & (1u << B_PLAY)) != 0, "v18 play: KEY_PLAY presses B_PLAY");
        ev_key(KEY_PLAY, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v18 play: the media-key releases apply after the sample");
        buttons_held = 0; buttons_want = 0;
    }


    /* --- v19: CALIB — the button/axis diagnostic page --- */
    {
        idle_active = 0;
        vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16;
        calib_nev = 0; calib_nheld = 0;
        /* opening by the page chain, and by the script kind. */
        hostpage_select_enc(+1); hostpage_select_enc(+1);
        CHECK(calib_active == 1, "max2frames: GLOBAL -> VIS -> CALIB by SELECT right (no HOOKS step)");
        calib_close();
        n_script_evs = 0;
        script_parse("0:calib");
        CHECK(n_script_evs == 1, "CALIB: script \"calib\" parses to 1 event");
        script_apply(0);
        CHECK(calib_active == 1, "CALIB: script \"calib\" opens the page");
        /* every key is recorded, with its evdev code, and held keys
         * are tracked — including a key the host does not map. */
        int n0 = calib_nev;
        now_ms = 20000;
        ev_key(BTN_START, 1);
        CHECK(calib_nev == n0 + 1 && calib_evs[calib_nev - 1].code == BTN_START && calib_evs[calib_nev - 1].value == 1,
              "CALIB: START press is recorded with its code");
        CHECK(calib_nheld == 1 && calib_held_code[0] == BTN_START, "CALIB: START shows as held");
        ev_key(BTN_START, 0);
        CHECK(calib_nev == n0 + 2 && calib_nheld == 0, "CALIB: START release is recorded and clears the held list");
        ev_key(0x123, 1);   /* an unmapped key: recorded as 0x123, not dropped */
        CHECK(calib_nev == n0 + 3 && calib_evs[calib_nev - 1].code == 0x123,
              "CALIB: an unmapped key (0x123) is recorded, not dropped");
        ev_key(0x123, 0);
        /* axes are recorded on state change only, with the range the
         * handler read — and the live readout follows every event. */
        for (int a = 0; a < 4; a++) {
            ev_abs_have[0][a] = 1; ev_abs_min[0][a] = 0; ev_abs_max[0][a] = 4095; ev_abs_flat[0][a] = 0;
        }
        int na = calib_nev;
        ev_abs(ABS_X, 4095);
        CHECK(calib_nev == na + 1 && calib_evs[calib_nev - 1].is_abs && calib_evs[calib_nev - 1].mn == 0 && calib_evs[calib_nev - 1].mx == 4095,
              "CALIB: axis state change is recorded with its 0..4095 range");
        CHECK(calib_ax_val[ABS_X - ABS_X] == 4095 && calib_ax_state[ABS_X - ABS_X] == 1,
              "CALIB: live axis readout shows LX 4095 (+)");
        ev_abs(ABS_X, 4095);   /* same state again: no new event */
        CHECK(calib_nev == na + 1, "CALIB: a held stick does not flood the list");
        ev_abs(ABS_X, 2047);
        CHECK(calib_nev == na + 2, "CALIB: returning to rest is recorded");
        CHECK(calib_active == 1, "v38 sticks: wiggling the stick on CALIB leaves the page open (the stick is the exhibit there)");
        for (int a = 0; a < 4; a++) ev_abs_have[0][a] = 0;
        /* A on CALIB clears the list; a firmware page change closes it. */
        ev_key(BTN_SOUTH, 1);
        CHECK(calib_nev == 0, "CALIB: A clears the event list");
        ev_key(BTN_SOUTH, 0);
        stub_page = 15;
        calib_poll();
        CHECK(calib_active == 0, "CALIB: firmware page change closes the page");
        stub_page = 16;
        /* render: the title and a recorded event both draw. */
        calib_open();
        ev_key(BTN_START, 1); ev_key(BTN_START, 0);
        memset(frame640, 0, sizeof frame640);
        render_calib();
        int title_px = 0, list_px = 0;
        for (int y = 6; y < 26; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x]) title_px++;
        for (int y = 64; y < 76; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x]) list_px++;
        CHECK(title_px > 20, "CALIB render: title row drawn (got %d px)", title_px);
        CHECK(list_px > 20, "CALIB render: recorded event drawn (got %d px)", list_px);
        /* v23: the credit line at the bottom of the page, in amber. */
        int credit_px = 0, credit_amber = 0;
        for (int y = 464; y < 470; y++)
            for (int x = 8; x < 130; x++) {
                if (frame640[y * 640 + x]) credit_px++;
                if (frame640[y * 640 + x] == 0xFDE0u) credit_amber++;
            }
        CHECK(credit_px > 20, "CALIB render: credit line drawn (got %d px)", credit_px);
        CHECK(credit_amber > 20, "CALIB render: credit is amber (got %d px)", credit_amber);
        calib_close();
    }

    /* --- v19: USB MIDI clock out — 24 ppq from the beat tick --- */
    {
        /* no /dev/snd/midi* on this machine: the probe falls back to
         * the file, and the clock bytes are read back from it. */
        midi_probe();
        int have_file = midi_file != NULL;
        stub_playing = 1; stub_tick = 0;
        midi_clock_poll();   /* START: 0xFA, tick seeded, no ticks yet */
        CHECK(midi_ticks == 0, "midi: first poll sends START, no ticks yet");
        stub_tick = 24; midi_clock_poll();   /* one beat = 24 ticks */
        CHECK(midi_ticks == 24, "midi: one beat advances 24 ticks (24 ppq)");
        stub_tick = 48; midi_clock_poll();
        CHECK(midi_ticks == 48, "midi: second beat advances 24 more");
        stub_tick = 248; midi_clock_poll();   /* a 200-tick jump: capped at 96 */
        CHECK(midi_ticks == 144, "midi: tick jump capped at 96 (no burst-flood)");
        stub_playing = 0; midi_clock_poll();   /* STOP: 0xFC */
        midi_clock_close();
        if (have_file) {
            FILE *f = fopen("midi-clock.bin", "rb");
            CHECK(f != NULL, "midi: midi-clock.bin exists to read back");
            uint8_t buf[512];
            size_t n = f ? fread(buf, 1, sizeof buf, f) : 0;
            if (f) fclose(f);
            int f8 = 0;
            for (size_t i = 0; i < n; i++) if (buf[i] == 0xF8) f8++;
            CHECK(n == 146 && buf[0] == 0xFA && buf[n - 1] == 0xFC && f8 == 144,
                  "midi: file is 0xFA + 144 x 0xF8 + 0xFC (%zu bytes, %d ticks)", n, f8);
            remove("midi-clock.bin");
        }
        stub_playing = 1;
    }

    /* max2frames: the v19 render block (MATRIX / CONWAY / SYNTHWAVE) is
     * deleted with its modes — the survivors' render proof is the
     * four-mode section above. */

    /* --- v20: two-step quit + play/pause indicator --- */
    {
        idle_active = 0;
        vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16;
        quit_confirm_armed = 0; quit_flag = 0; quit_cause = NULL;
        buttons_held = 0; buttons_want = 0;
        stub_playing = 1; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        stub_autoplay_start_calls = 0;
        now_ms = 1000;
        /* first dual press arms the confirmation, does NOT quit. */
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_flag == 0, "v20 quit: first START+SELECT arms, does not quit");
        CHECK(quit_confirm_armed == 1, "v20 quit: first dual press arms the confirmation");
        CHECK(quit_confirm_until == 1000 + 5000, "v20 quit: the window is 5 s (until %u)", quit_confirm_until);
        CHECK(quit_arm_playing == 1 && quit_arm_autoplay == 1, "v20 quit: the arm records playing + AUTO PLAY");
        /* the confirmation draws: a red-bordered box with the text. */
        memset(frame640, 0, sizeof frame640);
        quit_confirm_draw();
        int q_red = 0, q_white = 0;
        for (int y = 200; y < 260; y++)
            for (int x = 90; x < 550; x++) {
                uint16_t px = frame640[y * 640 + x];
                if (px == 0xF800u) q_red++;
                if (px == ch_text) q_white++;   /* DSv1: the text ink is the single palette's ink, not pure white */
            }
        CHECK(q_red > 100, "v20 quit: the confirmation box has a red border (got %d px)", q_red);
        CHECK(q_white > 10, "v20 quit: the confirmation text draws (got %d px)", q_white);
        /* a lone START or SELECT release does not cancel it. */
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        CHECK(quit_confirm_armed == 1, "v20 quit: releasing START/SELECT does not cancel the confirmation");
        /* second dual press within the window quits. */
        now_ms = 2000;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_flag == 1 && quit_cause && !strcmp(quit_cause, "START+SELECT"),
              "v20 quit: second START+SELECT within 5 s quits (cause %s)", quit_cause ? quit_cause : "?");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0;
        /* other input cancels and restores the transport. Re-arm,
         * then simulate the firmware having stopped (the START press
         * that armed it toggled play off and AUTO PLAY off). */
        now_ms = 10000;
        stub_playing = 1; stub_autoplay_on = 1;
        stub_autoplay_stop_calls = 0; stub_autoplay_start_calls = 0;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1, "v20 quit: re-arm for the cancel test");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        buttons_held = 0; buttons_want = 0;   /* clear the arm's own presses */
        stub_playing = 0; stub_autoplay_on = 0;   /* the firmware stopped */
        stub_autoplay_start_calls = 0;
        ev_key(BTN_SOUTH, 1);   /* A — other input */
        CHECK(quit_confirm_armed == 0, "v20 quit: another key cancels the confirmation");
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v20 quit: cancelling restores play (B_PLAY pressed)");
        CHECK(stub_autoplay_start_calls == 1, "v20 quit: cancelling restores AUTO PLAY");
        ev_key(BTN_SOUTH, 0);
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0;
        /* expiry cancels via quit_poll (and restores the transport). */
        now_ms = 20000;
        stub_playing = 1; stub_autoplay_on = 1;
        stub_autoplay_start_calls = 0;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1, "v20 quit: re-arm for the expiry test");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        quit_poll(20000 + 4000);   /* inside the window: still armed */
        CHECK(quit_confirm_armed == 1, "v20 quit: quit_poll inside the window does not cancel");
        buttons_held = 0; buttons_want = 0;
        stub_playing = 0; stub_autoplay_on = 0;
        stub_autoplay_start_calls = 0;
        quit_poll(20000 + 5000);   /* at the deadline: cancels */
        CHECK(quit_confirm_armed == 0, "v20 quit: quit_poll at the 5 s deadline cancels");
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v20 quit: expiry restores play");
        CHECK(stub_autoplay_start_calls == 1, "v20 quit: expiry restores AUTO PLAY");
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0;
        /* a single START or SELECT alone never arms. */
        quit_confirm_armed = 0; quit_flag = 0;
        now_ms = 30000;
        ev_key(BTN_START, 1);
        CHECK(quit_confirm_armed == 0, "v20 quit: START alone does not arm");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 0, "v20 quit: SELECT alone does not arm");
        ev_key(BTN_SELECT, 0);
        /* a second dual press AFTER the window re-arms instead of quitting. */
        now_ms = 40000;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v20 quit: a dual press arms again");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        now_ms = 46000;   /* past the 5 s window */
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_flag == 0 && quit_confirm_armed == 1, "v20 quit: a dual press after expiry re-arms, does not quit");
        CHECK(quit_confirm_until == 46000 + 5000, "v20 quit: the re-arm sets a fresh 5 s window");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        quit_confirm_armed = 0; quit_flag = 0; quit_cause = NULL;
        buttons_held = 0; buttons_want = 0;
        /* ESC still quits immediately (unchanged). */
        ev_key(KEY_ESC, 1);
        CHECK(quit_flag == 1 && quit_cause && !strcmp(quit_cause, "ESC key"), "v20 quit: ESC still quits immediately");
        quit_flag = 0; quit_cause = NULL;
        ev_key(KEY_ESC, 0);
        buttons_held = 0; buttons_want = 0;
        /* a real stick deflection cancels the confirmation. */
        now_ms = 50000;
        stub_playing = 1; stub_autoplay_on = 1;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1, "v20 quit: re-arm for the stick test");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        buttons_held = 0; buttons_want = 0;
        stub_playing = 0; stub_autoplay_on = 0;
        stub_autoplay_start_calls = 0;
        for (int a = 0; a < 4; a++) { ev_abs_have[0][a] = 1; ev_abs_min[0][a] = 0; ev_abs_max[0][a] = 4095; ev_abs_flat[0][a] = 0; }
        ev_abs(ABS_X, 4095);   /* full deflection: state 1 */
        CHECK(quit_confirm_armed == 0, "v20 quit: a stick deflection cancels the confirmation");
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v20 quit: stick cancel restores play");
        CHECK(stub_autoplay_start_calls == 1, "v20 quit: stick cancel restores AUTO PLAY");
        for (int a = 0; a < 4; a++) ev_abs_have[0][a] = 0;
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0;
        ev_abs(ABS_X, 2047);   /* back to rest (state 0) — no effect */
        /* the play/pause indicator: green triangle + PLAYING while
         * playing, red circle + STOPPED while resting. */
        stub_playing = 1;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        int ind_green = 0, ind_red = 0;
        for (int i = 0; i < 640 * 480; i++) {
            if (frame640[i] == 0x07E0u) ind_green++;
            if (frame640[i] == 0xF800u) ind_red++;
        }
        CHECK(ind_green > 10 && ind_red == 0, "v20 play: playing draws a green triangle + PLAYING (got %d green, %d red)", ind_green, ind_red);
        stub_playing = 0;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        ind_green = 0; ind_red = 0;
        for (int i = 0; i < 640 * 480; i++) {
            if (frame640[i] == 0x07E0u) ind_green++;
            if (frame640[i] == 0xF800u) ind_red++;
        }
        CHECK(ind_red > 10 && ind_green == 0, "v20 play: resting draws a red circle + STOPPED (got %d red, %d green)", ind_red, ind_green);
        /* the indicator is in the live panel (firmware pages). */
        stub_playing = 1;
        memset(frame640, 0, sizeof frame640);
        render_live();
        int live_green = 0;
        for (int y = 420; y < 435; y++)
            for (int x = 486; x < 640; x++)
                if (frame640[y * 640 + x] == 0x07E0u) live_green++;
        CHECK(live_green > 10, "v20 play: the live panel shows the green PLAYING indicator (got %d px)", live_green);
        stub_playing = 0;
        memset(frame640, 0, sizeof frame640);
        render_live();
        int live_red = 0;
        for (int y = 420; y < 435; y++)
            for (int x = 486; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) live_red++;
        CHECK(live_red > 10, "v20 play: the live panel shows the red STOPPED indicator (got %d px)", live_red);
        /* the VIS page carries the indicator on its BPM line. */
        {
            int16_t pcm[512];
            for (int i = 0; i < 256; i++) {
                int16_t s = (int16_t)(12000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
                pcm[2 * i] = s; pcm[2 * i + 1] = s;
            }
            vis_feed(pcm, 256);
            stub_tick = 0;
            vis_active = 1; vis_mode = 0;
            stub_playing = 1;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            int vis_green = 0;
            for (int y = 372; y < 387; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] == 0x07E0u) vis_green++;
            CHECK(vis_green > 10, "v20 play: the VIS page shows the green PLAYING indicator (got %d px)", vis_green);
            stub_playing = 0;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            int vis_red = 0;
            for (int y = 372; y < 387; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] == 0xF800u) vis_red++;
            CHECK(vis_red > 10, "v20 play: the VIS page shows the red STOPPED indicator (got %d px)", vis_red);
            vis_active = 0; vis_mode = 0;
        }
        /* the script "start"/"select" actions drive the real evdev
         * path (the headless quit proof uses them). */
        n_script_evs = 0;
        script_parse("0:start,0:select,1000:start,1000:select");
        CHECK(n_script_evs == 8, "v20 script: \"start\"/\"select\" parse to 8 events (got %d)", n_script_evs);
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0;
        stub_playing = 1; stub_autoplay_on = 1;
        now_ms = 0;
        script_apply(0);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v20 script: the first dual press arms (no quit)");
        now_ms = 1000;
        script_apply(1000);
        CHECK(quit_flag == 1, "v20 script: the second dual press within 5 s quits");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0;
        stub_playing = 1; stub_autoplay_on = 0;
    }

    /* --- v21: the GO-Super Gamepad's system buttons (0x2c0..0x2c4) --- */
    {
        idle_active = 0;
        vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16;
        quit_confirm_armed = 0; quit_flag = 0; quit_cause = NULL;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        stub_playing = 1; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        stub_autoplay_start_calls = 0;
        now_ms = 1000;
        /* 0x2c1 (START) presses B_PLAY, exactly like BTN_START —
         * including the AUTO PLAY off on stop. */
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v21 map: 0x2c1 (START) presses B_PLAY");
        CHECK(stub_autoplay_stop_calls == 1, "v21 map: 0x2c1 (START) while playing with AUTO PLAY on turns AUTO PLAY off");
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v21 map: 0x2c1 (START) release applies after the sample");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* 0x2c0 (SELECT) presses B_SAVE, like BTN_SELECT. */
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK((buttons_held & (1u << B_SAVE)) != 0, "v21 map: 0x2c0 (SELECT) presses B_SAVE");
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_SAVE)) == 0, "v21 map: 0x2c0 (SELECT) release applies after the sample");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* the standard codes still work (a pad that sends them, e.g. ArkOS). */
        ev_key(BTN_START, 1);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v21 map: BTN_START still presses B_PLAY");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 1);
        CHECK((buttons_held & (1u << B_SAVE)) != 0, "v21 map: BTN_SELECT still presses B_SAVE");
        ev_key(BTN_SELECT, 0);
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* the dual press on the GO-Super codes arms and quits, like
         * the standard codes — and a single one never arms. */
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v21 quit: first 0x2c1+0x2c0 dual press arms, does not quit");
        CHECK(quit_confirm_until == 1000 + 5000, "v21 quit: the GO-Super arm window is 5 s (until %u)", quit_confirm_until);
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        CHECK(quit_confirm_armed == 1, "v21 quit: releasing the GO-Super pair does not cancel the confirmation");
        now_ms = 2000;
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK(quit_flag == 1 && quit_cause && !strcmp(quit_cause, "START+SELECT"),
              "v21 quit: second 0x2c1+0x2c0 dual press within 5 s quits (cause %s)", quit_cause ? quit_cause : "?");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        now_ms = 3000;
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        CHECK(quit_confirm_armed == 0, "v21 quit: a lone 0x2c1 (START) never arms");
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        CHECK(quit_confirm_armed == 0, "v21 quit: a lone 0x2c0 (SELECT) never arms");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* FN (0x2c4) cancels the confirmation (it is other input)
         * and fires B_GLO, like BTN_MODE. */
        now_ms = 4000;
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK(quit_confirm_armed == 1, "v21 quit: re-arm for the FN cancel test");
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        ev_key(BTN_TRIGGER_HAPPY5, 1);
        CHECK(quit_confirm_armed == 0, "v21 quit: 0x2c4 (FN) cancels the confirmation");
        CHECK((buttons_held & (1u << B_GLO)) != 0, "v21 map: 0x2c4 (FN) presses B_GLO");
        ev_key(BTN_TRIGGER_HAPPY5, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_GLO)) == 0, "v21 map: 0x2c4 (FN) release applies after the sample");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* L3 (0x2c2) toggles GRID/MACRO, like BTN_THUMBL. */
        live_mode = LIVE_GRID;
        ev_key(BTN_TRIGGER_HAPPY3, 1);
        CHECK(live_mode == LIVE_MACRO, "v21 map: 0x2c2 (L3) toggles GRID -> MACRO");
        ev_key(BTN_TRIGGER_HAPPY3, 0);
        ev_key(BTN_TRIGGER_HAPPY3, 1);
        CHECK(live_mode == LIVE_GRID, "v21 map: 0x2c2 (L3) toggles MACRO -> GRID");
        ev_key(BTN_TRIGGER_HAPPY3, 0);
        /* R3 (0x2c3) jumps to the ECHO page, like BTN_THUMBR. */
        ev_key(BTN_TRIGGER_HAPPY4, 1);
        CHECK((buttons_held & (1u << B_FX)) != 0, "v21 map: 0x2c3 (R3) presses B_FX (ECHO jump)");
        ev_key(BTN_TRIGGER_HAPPY4, 0);
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* CALIB names the GO-Super codes. */
        CHECK(calib_key_name(0x2c0) && !strcmp(calib_key_name(0x2c0), "SELECT"), "v21 calib: 0x2c0 is named SELECT");
        CHECK(calib_key_name(0x2c1) && !strcmp(calib_key_name(0x2c1), "START"), "v21 calib: 0x2c1 is named START");
        CHECK(calib_key_name(0x2c2) && !strcmp(calib_key_name(0x2c2), "L3"), "v21 calib: 0x2c2 is named L3");
        CHECK(calib_key_name(0x2c3) && !strcmp(calib_key_name(0x2c3), "R3"), "v21 calib: 0x2c3 is named R3");
        CHECK(calib_key_name(0x2c4) && !strcmp(calib_key_name(0x2c4), "MENU"), "v21 calib: 0x2c4 is named MENU");
        /* CALIB records a GO-Super press with its code, and the page
         * renders it (the event row draws). The list caps at 18, so
         * check the newest slot, not the count. */
        calib_open();
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        CHECK(calib_evs[calib_nev - 1].code == BTN_TRIGGER_HAPPY2 && calib_evs[calib_nev - 1].value == 1,
              "v21 calib: a 0x2c1 press is recorded with its code");
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        memset(frame640, 0, sizeof frame640);
        render_calib();
        int calib_px = 0;
        for (int i = 0; i < 640 * 480; i++) if (frame640[i]) calib_px++;
        CHECK(calib_px > 100, "v21 calib: the page renders with the recorded event (got %d px)", calib_px);
        calib_close();
        /* a pad that only sends the TRIGGER_HAPPY codes still
         * classifies as a gamepad. */
        memset(kb, 0, sizeof kb);
        set_bit(kb, BTN_TRIGGER_HAPPY1);
        set_bit(kb, BTN_TRIGGER_HAPPY2);
        ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
        CHECK(gamepad == 1, "v21 classify: TRIGGER_HAPPY-only bits -> gamepad");
        /* the script actions drive the GO-Super codes through the
         * real ev_key path (the headless proof uses them). */
        n_script_evs = 0;
        script_parse("0:gstart,0:gselect,1000:gstart,1000:gselect");
        CHECK(n_script_evs == 8, "v21 script: \"gstart\"/\"gselect\" parse to 8 events (got %d)", n_script_evs);
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        stub_playing = 1; stub_autoplay_on = 1;
        now_ms = 0;
        script_apply(0);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v21 script: the first GO-Super dual press arms (no quit)");
        now_ms = 1000;
        script_apply(1000);
        CHECK(quit_flag == 1, "v21 script: the second GO-Super dual press within 5 s quits");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        n_script_evs = 0;
        script_parse("0:gmenu,0:gl3,0:gr3");
        CHECK(n_script_evs == 6, "v21 script: \"gmenu\"/\"gl3\"/\"gr3\" parse to 6 events (got %d)", n_script_evs);
        live_mode = LIVE_GRID;
        script_apply(0);
        CHECK((buttons_held & (1u << B_GLO)) != 0, "v21 script: \"gmenu\" presses B_GLO");
        CHECK(live_mode == LIVE_MACRO, "v21 script: \"gl3\" toggles GRID -> MACRO");
        CHECK((buttons_held & (1u << B_FX)) != 0, "v21 script: \"gr3\" presses B_FX");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        stub_playing = 1; stub_autoplay_on = 0;
    }

    /* --- v24-p1: the MACRO track, the DICE page, the crossfades. --- */
    /* Engine select: the subset table is {0 VA-VCF, 4 SixOp bank 2,
     * 8 Virtual Analog, 9 Waveshaping, 13 Wavetable, 14 Chord,
     * 19 String, 5 Wave Terrain} — v29 appends {20 Modal, 3 SixOp
     * bank 1, 12 Additive, 1 Phase Distortion}; the names are
     * non-empty and distinct; the aux-mix flags match ENGINES.md
     * §(c) plus the v29 aux measurements (mix both for
     * 0/5/8/9/12/1, out-only for the rest). */
    {
        static const int want_idx[MACRO_NENGINES] = { 0, 4, 8, 9, 13, 14, 19, 5, 20, 3, 12, 1 };   /* v29: + MODAL, SIXOP BANK 1, ADDITIVE, PHASE DISTORTION */
        static const int want_aux[MACRO_NENGINES] = { 1, 0, 1, 1, 0, 0, 0, 1, 0, 0, 1, 1 };
        for (int s = 0; s < MACRO_NENGINES; s++) {
            CHECK(macro_engine_index(s) == want_idx[s], "v24-p1 engine: subset %d -> engine %d", s, macro_engine_index(s));
            CHECK(macro_engine_name(s) && macro_engine_name(s)[0], "v24-p1 engine: subset %d has a name (%s)", s, macro_engine_name(s));
            CHECK(macro_voice_aux_mix(s) == want_aux[s], "v24-p1 engine: %s aux-mix %d", macro_engine_name(s), macro_voice_aux_mix(s));
        }
        /* v29: the real macro-oscillator DSP is vendored and built
         * here. Every engine must render non-silent, finite output
         * shortly after a trigger. The window is 8 blocks (2048
         * samples, ~46 ms): the stub sine sounded instantly, but real
         * engines have real attacks — the SixOp bank-2 patch swells
         * in and the string model needs its exciter to circulate
         * (both reach peak > 0.5 by block 4, measured). */
        for (int s = 0; s < MACRO_NENGINES; s++) {
            macro_voice_t *v = macro_voice_new();
            macro_voice_engine(v, s);
            macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
            macro_voice_note(v, 64.0f, 0.8f);
            macro_voice_trigger(v, 0);
            float out[256], aux[256];
            float peak = 0.0f;
            int finite = 1;
            for (int b = 0; b < 8; b++) {
                macro_voice_render(v, out, aux, 256);
                for (int i = 0; i < 256; i++) {
                    if (!isfinite(out[i]) || !isfinite(aux[i])) finite = 0;
                    if (fabsf(out[i]) > peak) peak = fabsf(out[i]);
                }
            }
            CHECK(finite && peak > 0.01f, "v24-p1 engine: %s renders (peak %.3f)", macro_engine_name(s), peak);
            macro_voice_free(v);
        }
    }
    /* Dice roll/settle: every face lands on itself, with the
     * expected settled alignment (0.918); a re-roll mid-tumble
     * restarts and lands on the new face. */
    {
        float expect = dice_settle_align_expected();
        CHECK(fabsf(expect - 0.918f) < 0.005f, "v24-p1 dice: settled alignment %.3f (expected 0.918)", expect);
        for (int face = 1; face <= 6; face++) {
            dice_roll(face);
            CHECK(dice_state == DICE_ROLL, "v24-p1 dice: roll %d starts tumbling", face);
            int settled = 0;
            for (int t = 0; t < 300 && !settled; t++) {
                now_ms += 33;
                dice_tick();
                if (dice_state == DICE_HOLD) settled = 1;
            }
            float align = 0.0f;
            int top = dice_top_face(&align);
            CHECK(settled, "v24-p1 dice: face %d settles", face);
            CHECK(top == face, "v24-p1 dice: face %d lands on %d", face, top);
            CHECK(fabsf(align - expect) < 0.01f, "v24-p1 dice: face %d alignment %.3f (expected %.3f)", face, align, expect);
        }
        /* re-roll mid-tumble restarts on the new face. */
        dice_roll(3);
        for (int t = 0; t < 10; t++) { now_ms += 33; dice_tick(); }
        CHECK(dice_state == DICE_ROLL, "v24-p1 dice: still tumbling 10 ticks in");
        dice_roll(5);
        int settled = 0;
        for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; }
        CHECK(settled && dice_top_face(NULL) == 5, "v24-p1 dice: re-roll mid-tumble lands on 5");
    }
    /* v28 DICE full re-roll: settling a roll re-rolls EVERYTHING.
     * A fixed face (the script's roll:N) draws a fixed genre, a
     * fixed MACRO engine and a fixed seed from the face's RNG
     * stream, so a second identical-face run reproduces the roll;
     * LINE and EVENTS are held out at the settle and come back
     * over 4 bars (EVENTS at 2 bars, LINE at 4); the tempo never
     * moves. */
    {
        int g0, eng0, seed0, g1, eng1, seed1, bpm0, settled;
        genre_select(1);
        macro_track_set(1);
        bpm0 = ps_bpm();
        stub_au_dice_reseed_calls = 0;   /* the dice tests above already settled 7 rolls */
        /* roll:N parses to kind 36 (clamped 1..6). */
        n_script_evs = 0;
        script_parse("0:roll:3");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 36 && script_evs[0].a == 3, "v28 dice: \"roll:3\" parses to kind 36 (got %d evs, kind %d, a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
        n_script_evs = 0;
        script_parse("0:roll:9");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 36 && script_evs[0].a == 6, "v28 dice: \"roll:9\" clamps to face 6 (a=%d)", n_script_evs ? script_evs[0].a : -1);
        /* roll to face 3 and let it settle. */
        n_script_evs = 0;
        script_parse("0:roll:3");
        script_apply(0);
        CHECK(macro_rolling == 1 && dice_state == DICE_ROLL, "v28 dice: roll:3 starts tumbling");
        settled = 0;
        for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; }
        CHECK(settled && dice_top_face(NULL) == 3, "v28 dice: roll:3 settles on 3");
        g0 = genre_sel; eng0 = macro_last_sub; seed0 = (int)stub_dice_seed;
        CHECK(g0 >= 1 && g0 <= 60, "v28 dice: the full roll picks a genre 1..60 (got %d)", g0);
        /* v36: genre 1 was selected with GENRE-LOCK at its default
         * ON, so the roll is BOUND to genre 1 — the v28 expectation
         * (the roll always moves off) died with the lock-bypass.
         * The lock-off draw is exercised below. */
        CHECK(g0 == 1, "v36 dice: GENRE-LOCK on binds the roll to the locked genre (got %d)", g0);
        CHECK(genre_locked_now() == 1, "v36 dice: the lock reads as binding with a genre selected");
        CHECK(stub_au_dice_reseed_calls == 1, "v28 dice: the full roll re-seeds once (got %d)", stub_au_dice_reseed_calls);
        CHECK(ps_bpm() == bpm0, "v28 dice: the full roll never moves the tempo (%d -> %d)", bpm0, ps_bpm());
        CHECK(stub_ps_out[PART_LINE] == 1 && stub_ps_out[PART_EVENTS] == 1, "v28 dice: LINE and EVENTS are held out at the settle (line %d events %d)", stub_ps_out[PART_LINE], stub_ps_out[PART_EVENTS]);
        CHECK(dice_fade_active == 1, "v28 dice: the 4-bar mix-in is running");
        /* 2 bars in (at 136 BPM a bar is ~1765 ms): EVENTS is back,
         * LINE still out. */
        for (int t = 0; t < 110; t++) { now_ms += 33; dice_tick(); }
        CHECK(stub_ps_out[PART_EVENTS] == 0 && stub_ps_out[PART_LINE] == 1, "v28 dice: EVENTS back at 2 bars, LINE still out (events %d line %d)", stub_ps_out[PART_EVENTS], stub_ps_out[PART_LINE]);
        /* 4 bars in: LINE is back and the mix-in is done. */
        for (int t = 0; t < 110; t++) { now_ms += 33; dice_tick(); }
        CHECK(stub_ps_out[PART_LINE] == 0 && dice_fade_active == 0, "v28 dice: LINE back at 4 bars, mix-in done (line %d active %d)", stub_ps_out[PART_LINE], dice_fade_active);
        /* v36 dice-voices: with the lock still on, more faces
         * re-draw the tracks' engines inside genre 1's palette —
         * the genre never moves, the voices do (the v30 isolation
         * rule is dead), and every draw is a real bank index. */
        {
            int seen[48] = { 0 }, distinct = 0, inrange = 1, stayed = 1, f;   /* wf12: sized for the 45-engine bank */
            for (f = 3; f <= 6; f++) {
                char scr[16];
                snprintf(scr, sizeof scr, "0:roll:%d", f);
                n_script_evs = 0;
                script_parse(scr);
                script_apply(0);
                settled = 0;
                for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; }
                if (genre_sel != 1) stayed = 0;
                for (int p = 0; p < 6; p++) {
                    int e = ps_track_engine_now(p);
                    if (e < 0 || e > 44) inrange = 0;   /* wf12: the bank is 45 now (was 0..35 in v36's day) */
                    else if (!seen[e]) { seen[e] = 1; distinct++; }
                }
                for (int t = 0; t < 220; t++) { now_ms += 33; dice_tick(); }   /* release the mix-in */
            }
            CHECK(stayed, "v36 dice: four locked rolls never leave genre 1");
            CHECK(inrange, "v36 dice: every drawn engine is a bank index 0..44 (wf12: the bank grew)");
            CHECK(distinct >= 2, "v36 dice: the locked rolls re-draw the voices (%d distinct engines seen)", distinct);
            CHECK(ps_bpm() == bpm0, "v36 dice: the tempo still never moves (%d)", ps_bpm());
        }
        /* determinism: the same face reproduces the same roll. */
        genre_select(1);
        macro_track_set(1);
        stub_au_dice_reseed_calls = 0;
        n_script_evs = 0;
        script_parse("0:roll:3");
        script_apply(0);
        settled = 0;
        for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; }
        g1 = genre_sel; eng1 = macro_last_sub; seed1 = (int)stub_dice_seed;
        CHECK(settled && g1 == g0 && eng1 == eng0 && seed1 == seed0, "v28 dice: face 3 reproduces the roll (genre %d->%d engine %d->%d seed %d->%d)", g0, g1, eng0, eng1, seed0, seed1);
        /* clean up: release the outs the second roll set, restore
         * genre 1, remove the store the selects saved. */
        for (int t = 0; t < 220; t++) { now_ms += 33; dice_tick(); }
        genre_select(1);
        unlink("warp.store2");
    }
    /* Crossfade gains: cos/sin equal-power, power sum 1 at every
     * angle; a change mid-fade re-bases without a gain jump; the
     * fade completes in 2 beats and retires the outgoing slot. */
    {
        macro_track_set(1);   /* loads the current engine on slot 0, fades in */
        CHECK(macro_v_live[0] == 1 && macro_slot_gain(0) == 1.0f, "v24-p1 xf: track on, slot 0 at full gain");
        CHECK(macro_slot_gain(1) == 0.0f, "v24-p1 xf: idle slot at gain 0");
        macro_start_engine_change(3);
        CHECK(macro_xf_active == 1, "v24-p1 xf: an engine change starts a fade");
        CHECK(macro_slot_gain(0) == 1.0f && macro_slot_gain(1) == 0.0f, "v24-p1 xf: theta 0 -> (1, 0)");
        macro_xf_theta = (float)M_PI_4;
        float g0 = macro_slot_gain(0), g1 = macro_slot_gain(1);
        CHECK(fabsf(g0 - 0.7071f) < 0.001f && fabsf(g1 - 0.7071f) < 0.001f, "v24-p1 xf: theta pi/4 -> equal gains (%.4f, %.4f)", g0, g1);
        CHECK(fabsf(g0 * g0 + g1 * g1 - 1.0f) < 0.001f, "v24-p1 xf: power sum 1 mid-fade (%.4f)", g0 * g0 + g1 * g1);
        /* a second change mid-fade: no gain jump, power sum still 1. */
        macro_start_engine_change(5);
        float h0 = macro_slot_gain(0), h1 = macro_slot_gain(1);
        CHECK(fabsf(h0 - g0) < 0.001f && fabsf(h1 - g1) < 0.001f, "v24-p1 xf: mid-fade change keeps gains (%.4f, %.4f)", h0, h1);
        CHECK(fabsf(h0 * h0 + h1 * h1 - 1.0f) < 0.001f, "v24-p1 xf: power sum 1 after re-base (%.4f)", h0 * h0 + h1 * h1);
        /* run the fade out through macro_mix (2 beats = 960 ticks). */
        int16_t buf[512];
        memset(buf, 0, sizeof buf);
        stub_playing = 1;
        for (int b = 0; b < 200 && macro_xf_active; b++) macro_mix(buf, 256);
        CHECK(macro_xf_active == 0, "v24-p1 xf: the fade completes within 200 blocks");
        CHECK(macro_v_live[macro_v_active] == 1, "v24-p1 xf: the new voice stays live");
        int other = 1 - macro_v_active;
        CHECK(macro_v_live[other] == 0, "v24-p1 xf: the outgoing slot is retired (gain 0)");
        CHECK(macro_slot_gain(other) == 0.0f, "v24-p1 xf: the retired slot renders nothing");
    }
    /* Sequencer timing: 16 steps a bar on the hook-tick clock
     * (120 ticks a step, 1920 a bar); the pattern's notes sit in
     * [root+24, root+24+22]; density follows Energy/Detail and
     * clamps to [0.15, 0.90]. */
    {
        stub_root = 30;   /* FROSTWIRE */
        stub_energy = 50; stub_detail = 50;
        macro_gen_pattern();
        CHECK(fabsf(macro_density - 0.45f) < 0.001f, "v24-p1 seq: density 0.45 at Energy/Detail 50/50 (%.3f)", macro_density);
        stub_energy = 100; stub_detail = 100;
        macro_gen_pattern();
        CHECK(fabsf(macro_density - 0.90f) < 0.001f, "v24-p1 seq: density clamps to 0.90 at 100/100 (%.3f)", macro_density);
        stub_energy = 0; stub_detail = 0;
        macro_gen_pattern();
        CHECK(fabsf(macro_density - 0.15f) < 0.001f, "v24-p1 seq: density clamps to 0.15 at 0/0 (%.3f)", macro_density);
        stub_energy = 50; stub_detail = 50;
        macro_gen_pattern();
        int lo = 30 + 24, hi = 30 + 24 + 22;
        int inrange = 1;
        for (int i = 0; i < MACRO_NSTEPS; i++) {
            int n = macro_pat_note(i);
            if (n < lo || n > hi) inrange = 0;
        }
        CHECK(inrange, "v24-p1 seq: all 16 step notes in [%d, %d]", lo, hi);
        CHECK(macro_pat_gate[0] == 1, "v24-p1 seq: step 0 always sounds");
        /* one bar at 136 BPM: 1920 ticks / (480*136/(44100*60))
         * ticks-per-frame = ~305 blocks of 256 frames; the tick
         * position wraps exactly once. */
        macro_track_set(1);
        stub_playing = 1;
        macro_tick_pos = 0.0f; macro_step = 0; macro_next_step = 0.0f;   /* step 0 fires at tick 0 */
        int16_t buf[512];
        memset(buf, 0, sizeof buf);
        int wraps = 0, steprange = 1;
        float prev = 0.0f;
        for (int b = 0; b < 305; b++) {
            macro_mix(buf, 256);
            if (macro_tick_pos < prev) wraps++;
            prev = macro_tick_pos;
            if (macro_step < 0 || macro_step >= MACRO_NSTEPS) steprange = 0;
        }
        CHECK(steprange == 1, "v24-p1 seq: the step stays in 0..15 across a bar");
        CHECK(wraps == 1, "v24-p1 seq: one bar wraps exactly once in 305 blocks (%d wraps)", wraps);
        CHECK(macro_tick_pos < 100.0f, "v24-p1 seq: tick position near the bar start after one bar (%.1f)", macro_tick_pos);
        CHECK(macro_cur_root == 30, "v24-p1 seq: the sounding note's root is the live root (%d)", macro_cur_root);
    }
    /* Chapter re-roll: a chapter change re-rolls the engine/config
     * with a crossfade while the track is on; with the track off
     * nothing changes, and the chapter is remembered (no stale
     * re-roll when it comes back on). */
    {
        macro_track_set(1);
        stub_autoplay = 1; stub_chapter = 0;
        macro_last_chapter = -1;
        macro_chapter_poll();
        CHECK(macro_last_chapter == 0, "v24-p1 chapter: first poll remembers chapter 0");
        stub_chapter = 1;
        macro_chapter_poll();
        CHECK(macro_last_chapter == 1, "v24-p1 chapter: the chapter change is remembered");
        CHECK(macro_xf_active == 1, "v24-p1 chapter: a chapter change starts a crossfade");
        /* let the fade finish before the off test. */
        int16_t buf[512];
        memset(buf, 0, sizeof buf);
        stub_playing = 1;
        for (int b = 0; b < 200 && macro_xf_active; b++) macro_mix(buf, 256);
        CHECK(macro_xf_active == 0, "v24-p1 chapter: the re-roll fade completes");
        macro_track_set(0);
        int eng_off = macro_p[MACRO_P_ENGINE];
        stub_chapter = 2;
        macro_chapter_poll();
        CHECK(macro_p[MACRO_P_ENGINE] == eng_off, "v24-p1 chapter: no re-roll while the track is off");
        CHECK(macro_last_chapter == 2, "v24-p1 chapter: the chapter is remembered while off");
        macro_track_set(1);
        stub_chapter = 2;
        macro_chapter_poll();
        CHECK(macro_xf_active == 0, "v24-p1 chapter: no stale re-roll on track-on");
    }
    /* Page cycle: from GLOBAL, one SELECT right each to VIS,
     * CALIB, MACRO, DICE, GENRE, TESSERACT, CONTROLS; lefts go
     * back. (max2frames: HOOKS is out of the ring — CALIB is 18,
     * MACRO 19, DICE 20, GENRE 21, TESSERACT 22, CONTROLS 23;
     * v29d: the cycle wraps — see the v29d block at the end.) */
    {
        vis_active = 0; hooks_active = 0; calib_active = 0;
        macro_active = 0; dice_active = 0; controls_active = 0; tess_active = 0;
        stub_page = 16; stub_expect_held = 0;
        CHECK(hostpage_select_enc(+1) == 1 && vis_active == 1, "v24-p1 pages: GLOBAL +1 -> VIS");
        CHECK(hostpage_select_enc(+1) == 1 && calib_active == 1 && vis_active == 0, "max2frames pages: VIS +1 -> CALIB (HOOKS page removed)");
        CHECK(hostpage_select_enc(+1) == 1 && macro_active == 1 && calib_active == 0, "v24-p1 pages: CALIB +1 -> MACRO");
        CHECK(hostpage_select_enc(+1) == 1 && dice_active == 1 && macro_active == 0, "v24-p1 pages: MACRO +1 -> DICE");
        CHECK(hostpage_select_enc(+1) == 1 && genre_active == 1 && dice_active == 0, "v24-p1 pages: DICE +1 -> GENRE (part 3 landed)");
        CHECK(hostpage_select_enc(+1) == 1 && tess_active == 1 && genre_active == 0, "max2 pages: GENRE +1 -> TESSERACT");
        CHECK(hostpage_select_enc(+1) == 1 && scope_active == 1 && tess_active == 0, "wf11 pages: TESSERACT +1 -> OSCILLOSCOPE");
        CHECK(hostpage_select_enc(+1) == 1 && breaks_active == 1 && scope_active == 0, "wf13 pages: OSCILLOSCOPE +1 -> BREAKS");
        CHECK(hostpage_select_enc(+1) == 1 && controls_active == 1 && breaks_active == 0, "wf13 pages: BREAKS +1 -> CONTROLS");
        CHECK(hostpage_select_enc(-1) == 1 && breaks_active == 1 && controls_active == 0, "wf13 pages: CONTROLS -1 -> BREAKS");
        CHECK(hostpage_select_enc(-1) == 1 && scope_active == 1 && breaks_active == 0, "wf13 pages: BREAKS -1 -> OSCILLOSCOPE");
        CHECK(hostpage_select_enc(-1) == 1 && tess_active == 1 && scope_active == 0, "wf11 pages: OSCILLOSCOPE -1 -> TESSERACT");
        CHECK(hostpage_select_enc(-1) == 1 && genre_active == 1 && tess_active == 0, "max2 pages: TESSERACT -1 -> GENRE");
        CHECK(hostpage_select_enc(-1) == 1 && dice_active == 1 && genre_active == 0, "v24-p1 pages: GENRE -1 -> DICE");
        CHECK(hostpage_select_enc(-1) == 1 && macro_active == 1 && dice_active == 0, "v24-p1 pages: DICE -1 -> MACRO");
        CHECK(hostpage_select_enc(-1) == 1 && calib_active == 1 && macro_active == 0, "v24-p1 pages: MACRO -1 -> CALIB");
        CHECK(hostpage_select_enc(-1) == 1 && vis_active == 1 && calib_active == 0, "max2frames pages: CALIB -1 -> VIS (no HOOKS step)");
        CHECK(r36s_page_count() == 17, "v24-p1 pages: 17 firmware pages (16 rights MAIN -> GLOBAL)");
        vis_active = 0; hooks_active = 0; calib_active = 0; macro_active = 0; dice_active = 0;
    }

    /* --- v24: the 60-genre system (part_genre.c). Runs last, so the
     * earlier tests see pristine stubs; the genre tests set their own
     * stub state (stub_autoplay / stub_chapter / stub_par_reset) at
     * the start of each block. genre_select writes warp.store2 in
     * the working directory — unlinked at the start and the end. --- */
    {
        /* the store tests before this block point store_dir at a /tmp
         * migration dir and never restore it — point it back at the
         * working directory, so the genre saves land in ./warp.store2
         * (as on the device) and the unlinks below remove them. */
        snprintf(store_dir, sizeof store_dir, ".");
        unlink("warp.store2");
        /* the table: 61 rows (OFF + 60), 9 families, the fit counts
         * (v38, audit F4: NATIVE 10, STRETCH 50, SKETCH 0 — the 26
         * v36 sketches were completed and re-graded) and 12
         * feel-driven genres. */
        CHECK(GENRE_N == 61, "v24 table: 61 rows (OFF + 60, got %d)", GENRE_N);
        CHECK(GEN_FAM_N == 9, "v24 table: 9 families (got %d)", GEN_FAM_N);
        {
            int nat = 0, str = 0, sk = 0, feel = 0, g;
            for (g = 1; g < GENRE_N; g++) {
                if (genre_defs[g].fit == GEN_FIT_NATIVE) nat++;
                else if (genre_defs[g].fit == GEN_FIT_STRETCH) str++;
                else if (genre_defs[g].fit == GEN_FIT_SKETCH) sk++;
                if (genre_defs[g].tag == GEN_TAG_FEEL) feel++;
            }
            CHECK(nat == 10 && str == 50 && sk == 0, "v38 table: fit NATIVE 10 / STRETCH 50 / SKETCH 0 (got %d/%d/%d)", nat, str, sk);
            { int needs_left = 0; for (g = 1; g < GENRE_N; g++) if (genre_defs[g].needs) needs_left++;
              CHECK(needs_left == 0, "v38 table: no genre still carries a needs note (got %d)", needs_left); }
            CHECK(feel == 12, "v24 table: 12 feel-driven genres (got %d)", feel);
        }
        /* every genre's bundle is in range: the world exists, the BPM
         * maps onto P_TEMPO (-86..+114), the root onto P_ROOT
         * (-5..+6), every override inside its parameter's lo..hi, and
         * the echo time fits the tempo — the engine clamps the echo
         * delay at ECHO_N (20480 samples = 0.464 s), so a slow genre
         * on a long echo would lose the echo. The floors (psy.c
         * ECHO_TICKS vs ECHO_N, 3/16 1/8 1/4T 3/32): 97, 65, 86,
         * 48 BPM. */
        {
            int g, bad = 0, badg = -1;
            static const int echo_floor[4] = {97, 65, 86, 48};
            for (g = 1; g < GENRE_N && !bad; g++) {
                const genre_def_t *d = &genre_defs[g];
                int i;
                if (d->world > 7) bad = 1;
                if (d->bpm - 136 < -86 || d->bpm - 136 > 114) bad = 1;
                if (d->root < -5 || d->root > 6) bad = 1;
                for (i = 0; i < 10 && d->ov[i].p >= 0; i++) {
                    const ps_param_t *pd = ps_param(d->ov[i].p);
                    if (d->ov[i].v < pd->lo || d->ov[i].v > pd->hi) bad = 1;
                }
                if (d->bpm < echo_floor[genre_echo_time(g)]) bad = 1;
                if (bad) badg = g;
            }
            if (bad) CHECK(0, "v24 table: genre row %d (%s) is out of range", badg, genre_name(badg));
            else CHECK(1, "v24 table: all 60 bundles in range (world/BPM/root/overrides/echo floor)");
        }
        /* select, wrap, family jump — on the page, and not off it. */
        stub_autoplay = 0; stub_chapter = 0;
        stub_par_reset();
        genre_sel = GENRE_OFF; genre_lock = 1; genre_modified = 0;
        genre_open();
        CHECK(genre_active == 1, "v24 page: genre_open opens the GENRE page");
        CHECK(genre_cycle_enc(+1) == 1 && genre_sel == 1, "v24 cycle: D-pad down from OFF selects PSYTRANCE (row %d)", genre_sel);
        CHECK(genre_cycle_enc(-1) == 1 && genre_sel == 0, "v24 cycle: D-pad up from PSYTRANCE wraps to OFF");
        CHECK(genre_cycle_enc(-1) == 1 && genre_sel == 60, "v24 cycle: D-pad up from OFF wraps to the last genre (%s)", genre_name(genre_sel));
        CHECK(genre_cycle_enc(+1) == 1 && genre_sel == 0, "v24 cycle: D-pad down from the last wraps to OFF");
        genre_close();
        CHECK(genre_active == 0, "v24 page: genre_close closes the GENRE page");
        CHECK(genre_cycle_enc(+1) == 0 && genre_sel == 0, "v24 cycle: D-pad off the page does not cycle the genre");
        CHECK(genre_family_enc(+1) == 0, "v24 family: L1/R1 off the page does not jump family");
        genre_open();
        genre_select(GENRE_OFF);
        CHECK(genre_family_enc(+1) == 1 && genre_sel == 1, "v24 family: R1 from OFF jumps to PSY's first (row %d)", genre_sel);
        CHECK(genre_family_enc(+1) == 1 && genre_sel == 8, "v24 family: R1 from PSY jumps to TECHNO's first (row %d)", genre_sel);
        CHECK(genre_family_enc(-1) == 1 && genre_sel == 1, "v24 family: L1 from TECHNO jumps back to PSY's first");
        genre_select(60);
        CHECK(genre_family_enc(+1) == 1 && genre_sel == 1, "v24 family: R1 from FEEL wraps to PSY's first");
        genre_select(1);
        CHECK(genre_family_enc(-1) == 1 && genre_sel == 55, "v24 family: L1 from PSY wraps to FEEL's first (row %d)", genre_sel);
        CHECK(genre_family_enc(+1) == 1 && genre_sel == 1, "v24 family: R1 from FEEL's first wraps to PSY");
        /* GENRE-LOCK: default ON, A toggles it, OFF has nothing to
         * lock, and A off the page does nothing. */
        genre_select(1);
        CHECK(genre_lock == 1 && genre_lock_on == 1, "v24 lock: default ON after selecting a genre (lock=%d on=%d)", genre_lock, genre_lock_on);
        genre_lock_toggle();
        CHECK(genre_lock == 0 && genre_lock_on == 0, "v24 lock: A turns the lock OFF");
        genre_lock_toggle();
        CHECK(genre_lock == 1 && genre_lock_on == 1, "v24 lock: A turns the lock back ON");
        genre_select(GENRE_OFF);
        CHECK(genre_lock_on == 0, "v24 lock: OFF has the lock off (on=%d)", genre_lock_on);
        genre_lock_toggle();
        CHECK(genre_sel == GENRE_OFF && genre_lock == 1 && genre_lock_on == 0, "v24 lock: A with OFF selected does not toggle the lock");
        genre_close();
        genre_select(1);
        genre_lock_toggle();
        CHECK(genre_lock == 1, "v24 lock: A off the page does not toggle the lock");
        genre_open();
        /* preset application: every genre, reset-then-apply. The stub
         * engine records what the preset wrote; the check compares it
         * against the table (world/root/macros, bass shape, line
         * style, the six part types, the breaks, the echo) and every
         * override. v25: the tempo is NOT in the bundle — a pick
         * leaves the global BPM exactly as it was (bpm_before), and
         * the echo TIME is the fitted one (genre_echo_time_fit
         * against the global BPM). With AUTO PLAY off there is no set
         * to move (au_genre_apply is not called) and the auto root is
         * cleared. */
        {
            int g, bad = 0, badg = -1, p;
            for (g = 1; g < GENRE_N && !bad; g++) {
                const genre_def_t *d = &genre_defs[g];
                int i, bpm_before;
                stub_par_reset();
                stub_world = 2; stub_bass_shape = 0; stub_line_style = 0;
                for (p = 0; p < 6; p++) stub_type[p] = -1;
                stub_auto_root = -1; stub_au_genre_calls = 0;
                stub_autoplay = 0;
                bpm_before = ps_bpm();
                genre_select(g);
                /* an override wins over the macro it names (GLITCH:
                 * DETAIL 85 over M 80) — the expected macro value is
                 * the override where one names it. */
                int exp_mac[4], m;
                for (m = 0; m < 4; m++) {
                    exp_mac[m] = d->mac[m];
                    for (i = 0; i < 10 && d->ov[i].p >= 0; i++)
                        if (d->ov[i].p == P_ENERGY + m) exp_mac[m] = d->ov[i].v;
                }
                if (ps_bpm() != bpm_before || ps_world_now() != d->world ||
                    ps_get(P_ROOT) != d->root ||
                    ps_get(P_ENERGY) != exp_mac[0] || ps_get(P_DETAIL) != exp_mac[1] ||
                    ps_get(P_DARK) != exp_mac[2] || ps_get(P_DRIFT) != exp_mac[3] ||
                    stub_bass_shape != d->shape || stub_line_style != d->style ||
                    stub_type[PART_KICK] != d->type[0] || stub_type[PART_BASS] != d->type[1] ||
                    stub_type[PART_LINE] != d->type[2] || stub_type[PART_PERC] != d->type[3] ||
                    stub_type[PART_EVENTS] != d->type[4] || stub_type[PART_ATMOS] != d->type[5] ||
                    ps_get(P_BREAKS) != d->brk || ps_get(P_BREAK_LEN) != d->brk_len ||
                    ps_get(P_BUILD_LEN) != d->bld_len ||
                    ps_get(P_ECHO_FB) != genre_echo_fb(g) ||
                    ps_get(P_ECHO_TIME) != genre_echo_time_fit(genre_echo_time(g), bpm_before) ||
                    ps_get(P_ECHO_LEVEL) != genre_echo_level(g) ||
                    stub_auto_root != 0 || stub_au_genre_calls != 0) { bad = 1; badg = g; break; }
                for (i = 0; i < 10 && d->ov[i].p >= 0; i++)
                    if (ps_get(d->ov[i].p) != d->ov[i].v) { bad = 1; badg = g; break; }
            }
            if (bad) CHECK(0, "v25 apply: genre row %d (%s) did not apply its bundle (or moved the tempo)", badg, genre_name(badg));
            else CHECK(1, "v25 apply: all 60 genres apply their bundle and leave the global BPM untouched (world/root/macros/types/shape/style/breaks/echo/overrides)");
        }
        /* reset-then-apply: A then B is exactly B alone — a parameter
         * A sets that B does not touch returns to its PAR default.
         * The pair is picked from the table (most vs fewest overrides)
         * so the check cannot be vacuous. Both directions. */
        {
            int most = 1, fewest = 1, mc = -1, fc = 99, g, p;
            for (g = 1; g < GENRE_N; g++) {
                int c = 0;
                for (int i = 0; i < 10 && genre_defs[g].ov[i].p >= 0; i++) c++;
                if (c > mc) { mc = c; most = g; }
                if (c < fc) { fc = c; fewest = g; }
            }
            int found = -1;
            for (p = 0; p < P_NPARAMS && found < 0; p++) {
                int in_a = 0, in_b = 0;
                for (int i = 0; i < 10 && genre_defs[most].ov[i].p >= 0; i++) if (genre_defs[most].ov[i].p == p) in_a = 1;
                for (int i = 0; i < 10 && genre_defs[fewest].ov[i].p >= 0; i++) if (genre_defs[fewest].ov[i].p == p) in_b = 1;
                if (in_a && !in_b) found = p;
            }
            CHECK(found >= 0, "v24 reset: the pair (%s/%s) has a distinguishing parameter", genre_name(most), genre_name(fewest));
            int16_t snap[P_NPARAMS];
            int w1, s1, l1, t1[6];
            stub_par_reset(); stub_autoplay = 0;
            genre_select(most);
            genre_select(fewest);
            for (p = 0; p < P_NPARAMS; p++) snap[p] = stub_par[p];
            w1 = stub_world; s1 = stub_bass_shape; l1 = stub_line_style;
            for (p = 0; p < 6; p++) t1[p] = stub_type[p];
            CHECK(found < 0 || snap[found] == ps_param(found)->def, "v24 reset: %s then %s leaves %s at its default (%d)", genre_name(most), genre_name(fewest), ps_param(found >= 0 ? found : 0)->name, found >= 0 ? snap[found] : -1);
            stub_par_reset();
            stub_world = 2; stub_bass_shape = 0; stub_line_style = 0;
            for (p = 0; p < 6; p++) stub_type[p] = -1;
            genre_select(fewest);
            int same = 1;
            for (p = 0; p < P_NPARAMS; p++) if (stub_par[p] != snap[p]) same = 0;
            for (p = 0; p < 6; p++) if (stub_type[p] != t1[p]) same = 0;
            CHECK(same && stub_world == w1 && stub_bass_shape == s1 && stub_line_style == l1, "v24 reset: %s then %s == %s alone (full snapshot)", genre_name(most), genre_name(fewest), genre_name(fewest));
            stub_par_reset();
            genre_select(fewest);
            genre_select(most);
            for (p = 0; p < P_NPARAMS; p++) snap[p] = stub_par[p];
            w1 = stub_world; s1 = stub_bass_shape; l1 = stub_line_style;
            for (p = 0; p < 6; p++) t1[p] = stub_type[p];
            stub_par_reset();
            stub_world = 2; stub_bass_shape = 0; stub_line_style = 0;
            for (p = 0; p < 6; p++) stub_type[p] = -1;
            genre_select(most);
            same = 1;
            for (p = 0; p < P_NPARAMS; p++) if (stub_par[p] != snap[p]) same = 0;
            for (p = 0; p < 6; p++) if (stub_type[p] != t1[p]) same = 0;
            CHECK(same && stub_world == w1 && stub_bass_shape == s1 && stub_line_style == l1, "v24 reset: %s then %s == %s alone (full snapshot)", genre_name(fewest), genre_name(most), genre_name(most));
        }
        /* the "*" flag: a hand change after a pick marks the genre
         * modified; re-selecting re-applies cleanly. PSYTRANCE is
         * world 2, 145 BPM design, root 0, so a world change and a
         * root change move it — but a tempo nudge does not: the tempo
         * is the global BPM, the user's, not the genre's. */
        stub_autoplay = 0; stub_chapter = 0;
        stub_par_reset();
        genre_select(1);
        CHECK(genre_modified == 0 && !strcmp(genre_status_name(), "PSYTRANCE"), "v25 flag: a fresh pick is unmodified (%s)", genre_status_name());
        genre_poll();
        CHECK(genre_modified == 0, "v25 flag: the poll right after a pick does not flag");
        ps_set(P_TEMPO, ps_get(P_TEMPO) + 10);
        genre_poll();
        CHECK(genre_modified == 0 && !strcmp(genre_status_name(), "PSYTRANCE"), "v25 flag: a hand tempo change does NOT mark * (%s)", genre_status_name());
        int bpm_kept = ps_bpm();
        genre_select(1);
        CHECK(genre_modified == 0 && ps_bpm() == bpm_kept, "v25 flag: re-selecting re-applies cleanly and keeps the hand's tempo (bpm %d)", ps_bpm());
        ps_world(3);
        genre_poll();
        CHECK(genre_modified == 1, "v25 flag: a hand world change marks *");
        genre_select(1);
        ps_set(P_ROOT, ps_get(P_ROOT) + 1);
        genre_poll();
        CHECK(genre_modified == 1, "v25 flag: a hand root change marks *");
        genre_select(1);
        /* AUTO PLAY on: a mid-set pick moves the set's macros
         * (au_genre_apply) and stages the genre's root — but NOT the
         * tempo: the set's tempo base stays the global BPM. With the
         * lock off a chapter change marks *, with it on it does not. */
        stub_autoplay = 1; stub_chapter = 0;
        stub_au_genre_calls = 0; stub_auto_root = -1;
        stub_par_reset();
        int bpm_before_mid = ps_bpm();
        genre_select(2);
        {
            int rn = ps_world_root(genre_defs[2].world) + genre_defs[2].root;
            if (rn < 27) rn = 27;
            if (rn > 33) rn = 33;
            CHECK(stub_au_genre_calls == 1, "v25 autoplay: a mid-set pick moves the set (calls %d)", stub_au_genre_calls);
            CHECK(ps_bpm() == bpm_before_mid, "v25 autoplay: a mid-set pick does NOT move the tempo (bpm %d, genre design %d)", ps_bpm(), genre_defs[2].bpm);
            CHECK(stub_au_genre_mac[0] == genre_defs[2].mac[0] && stub_au_genre_mac[1] == genre_defs[2].mac[1] && stub_au_genre_mac[2] == genre_defs[2].mac[2] && stub_au_genre_mac[3] == genre_defs[2].mac[3], "v24 autoplay: a mid-set pick moves the set's macros (%d/%d/%d/%d)", stub_au_genre_mac[0], stub_au_genre_mac[1], stub_au_genre_mac[2], stub_au_genre_mac[3]);
            CHECK(stub_auto_root == rn, "v24 autoplay: a mid-set pick stages the genre's root (note %d)", stub_auto_root);
        }
        CHECK(genre_lock_on == 1, "v24 autoplay: the lock is on for the chapter test");
        genre_poll();
        stub_chapter = 1;
        genre_poll();
        CHECK(genre_modified == 0, "v24 autoplay: with the lock on, a chapter change does not mark *");
        genre_lock = 0; genre_lock_sync();
        CHECK(genre_lock_on == 0, "v24 autoplay: the lock is off for the chapter test");
        genre_poll();
        stub_chapter = 2;
        genre_poll();
        CHECK(genre_modified == 1, "v24 autoplay: with the lock off, a chapter change marks *");
        genre_lock = 1; genre_lock_sync();
        stub_autoplay = 0;
        /* OFF leaves the engine as it was. */
        stub_par_reset();
        stub_world = 5; stub_bass_shape = 2; stub_line_style = 1;
        ps_set(P_TEMPO, 20); ps_set(P_ENERGY, 77);
        {
            int16_t snap[P_NPARAMS];
            int p, same = 1;
            for (p = 0; p < P_NPARAMS; p++) snap[p] = stub_par[p];
            genre_select(GENRE_OFF);
            for (p = 0; p < P_NPARAMS; p++) if (stub_par[p] != snap[p]) same = 0;
            CHECK(same && stub_world == 5 && stub_bass_shape == 2 && stub_line_style == 1, "v24 off: OFF leaves the engine as it was");
            CHECK(genre_lock_on == 0, "v24 off: OFF has the lock off");
        }
        /* settings: pack/unpack round-trips, save/load round-trips
         * through warp.store2, and boot re-applies the stored genre. */
        {
            genre_store_t st;
            int g2 = -1, l2 = -1;
            CHECK(genre_store_pack(7, 1, &st) == 0 && genre_store_unpack(&st, sizeof st, &g2, &l2) == 0 && g2 == 7 && l2 == 1, "v24 store: pack/unpack round-trips (genre %d lock %d)", g2, l2);
            CHECK(genre_store_pack(61, 1, &st) != 0, "v24 store: pack rejects a genre out of range");
            CHECK(genre_store_unpack(&st, 2, &g2, &l2) != 0, "v24 store: unpack rejects a short read");
        }
        unlink("warp.store2");
        stub_autoplay = 0;
        genre_select(7);
        stub_par_reset(); stub_world = 2;
        genre_sel = GENRE_OFF; genre_lock = 1; genre_lock_on = 0;
        genre_boot();
        CHECK(genre_sel == 7 && ps_bpm() == 136, "v25 store: boot re-applies the stored genre and keeps the global BPM (row %d, bpm %d)", genre_sel, ps_bpm());
        unlink("warp.store2");
        genre_sel = GENRE_OFF; genre_lock = 1; genre_lock_on = 0;
        genre_boot();
        CHECK(genre_sel == GENRE_OFF, "v24 store: boot with no store leaves OFF");
        /* SELECT steps CALIB -> MACRO -> DICE -> GENRE and back; a
         * firmware page change closes it. (The GENRE page may still
         * be open from the blocks above — close it first.) */
        stub_page = 16;
        genre_select(GENRE_OFF);
        genre_close();
        controls_close();
        calib_open();
        CHECK(hostpage_select_enc(+1) == 1 && macro_active == 1 && calib_active == 0, "v24 nav: SELECT right from CALIB opens MACRO");
        CHECK(hostpage_select_enc(+1) == 1 && dice_active == 1 && macro_active == 0, "v24 nav: SELECT right from MACRO opens DICE");
        CHECK(hostpage_select_enc(+1) == 1 && genre_active == 1 && dice_active == 0, "v24 nav: SELECT right from DICE opens GENRE");
        CHECK(hostpage_select_enc(+1) == 1 && tess_active == 1 && genre_active == 0, "max2 nav: SELECT right from GENRE opens TESSERACT");
        CHECK(hostpage_select_enc(+1) == 1 && scope_active == 1 && tess_active == 0, "wf11 nav: SELECT right from TESSERACT opens OSCILLOSCOPE");
        CHECK(hostpage_select_enc(+1) == 1 && breaks_active == 1 && scope_active == 0, "wf13 nav: SELECT right from OSCILLOSCOPE opens BREAKS");
        CHECK(hostpage_select_enc(+1) == 1 && controls_active == 1 && breaks_active == 0, "wf13 nav: SELECT right from BREAKS opens CONTROLS");
        CHECK(hostpage_select_enc(-1) == 1 && breaks_active == 1 && controls_active == 0, "wf13 nav: SELECT left from CONTROLS returns to BREAKS");
        CHECK(hostpage_select_enc(-1) == 1 && scope_active == 1 && breaks_active == 0, "wf13 nav: SELECT left from BREAKS returns to OSCILLOSCOPE");
        CHECK(hostpage_select_enc(-1) == 1 && tess_active == 1 && scope_active == 0, "wf11 nav: SELECT left from OSCILLOSCOPE returns to TESSERACT");
        CHECK(hostpage_select_enc(-1) == 1 && genre_active == 1 && tess_active == 0, "max2 nav: SELECT left from TESSERACT returns to GENRE");
        CHECK(hostpage_select_enc(-1) == 1 && genre_active == 0 && dice_active == 1, "v24 nav: SELECT left from GENRE returns to DICE");
        dice_close();
        genre_open();
        stub_page = 0;
        genre_poll();
        CHECK(genre_active == 0, "v24 poll: a firmware page change closes GENRE");
        stub_page = 16;
        genre_close();
        /* the page renders (nonzero pixels). */
        genre_select(1);
        genre_open();
        memset(frame640, 0, sizeof frame640);
        render_genre();
        {
            int gpx = 0;
            for (int i = 0; i < 640 * 480; i++) if (frame640[i]) gpx++;
            CHECK(gpx > 1000, "v24 render: the GENRE page draws (got %d px)", gpx);
        }
    }
    /* --- v36: genre traits — every genre carries a rhythm
     * grammar and a voice palette, and the anchors Ian named
     * hold: AMBIENT and CLASSICAL play with NO drums, BAILE FUNK
     * and TRIBAL run the polyrhythm layer, JAZZ swings hard and
     * walks, TWO-STEP shuffles, PSYTRANCE keeps the engine's
     * home groove. The palette draw is a pure function, held to
     * account statistically over a fixed LCG stream. --- */
    {
        int gi, ok = 1;
        for (gi = 1; gi < GENRE_N; gi++) {
            const genre_gram_t *gr = &genre_gram[gi];
            if (gr->drum_w > 2 || gr->swing > 50 || gr->open > 100 || gr->hat_prob > 100 || gr->spread > 100)
                ok = 0;
            if (gr->drum_w == 0 && (gr->kick || gr->hat || gr->clap))
                ok = 0;   /* no drums means no drum masks */
            if (gr->drum_w > 0 && !gr->kick)
                ok = 0;   /* a drummed genre always has a kick language */
        }
        CHECK(ok, "v36 genres: all 60 grammars are in range and self-consistent");
        CHECK(genre_gram[58].drum_w == 0, "v36 genres: AMBIENT has no drums (weight %d)", genre_gram[58].drum_w);
        CHECK(genre_gram[55].drum_w == 0, "v36 genres: CLASSICAL has no drums (weight %d)", genre_gram[55].drum_w);
        CHECK(genre_gram[49].poly == 1 && genre_gram[50].poly == 1, "v36 genres: BAILE FUNK and TRIBAL run polyrhythm");
        CHECK(genre_gram[57].swing >= 20 && genre_gram[57].off == GRAM_OFF_WALK, "v36 genres: JAZZ swings (%d) and walks", genre_gram[57].swing);
        CHECK(genre_gram[51].swing >= 20, "v36 genres: TWO-STEP shuffles (swing %d)", genre_gram[51].swing);
        CHECK(genre_gram[1].kick == 0x1111 && genre_gram[1].swing == 0 && genre_gram[1].drum_w == 2,
              "v36 genres: PSYTRANCE keeps the home groove (four-floor, no swing, full drums)");
        CHECK(genre_gram[33].kick == 0x0401, "v36 genres: DnB's kick is the two-step pair, not four-floor (%04x)", genre_gram[33].kick);
        CHECK(genre_gram[32].kick == 0x0681, "v38 genres: BREAKBEAT's kick is chopped (0x0681, got %04x)", genre_gram[32].kick);
        CHECK(genre_gram[33].kick != genre_gram[36].kick || genre_gram[33].off != genre_gram[36].off,
              "v38 genres: UK DRUM AND BASS and NEUROFUNK no longer share a kick language");
        { int gi2, gj2, shared = 0; for (gi2 = 1; gi2 < GENRE_N; gi2++) for (gj2 = gi2 + 1; gj2 < GENRE_N; gj2++) {
              const genre_gram_t *a = &genre_gram[gi2], *b = &genre_gram[gj2];
              if (a->kick == b->kick && a->hat == b->hat && a->clap == b->clap && a->bass == b->bass &&
                  a->hat_prob == b->hat_prob && a->off == b->off && a->swing == b->swing &&
                  a->drum_w == b->drum_w && a->poly == b->poly && a->open == b->open && a->spread == b->spread) shared++;
          }
          CHECK(shared == 1, "v38 genres: exactly one shared grammar tuple remains (HI-TECH/RAVE, pre-existing; got %d)", shared); }
        /* selecting a genre pushes its grammar into the engine */
        genre_select(57);
        CHECK(stub_grammar.on == 1 && stub_grammar.swing == genre_gram[57].swing &&
              stub_grammar.kick_mask == genre_gram[57].kick && stub_grammar.drum_w == 1,
              "v36 genres: selecting JAZZ sets its grammar (swing %d drumw %d)", stub_grammar.swing, stub_grammar.drum_w);
        genre_select(GENRE_OFF);
        CHECK(stub_grammar.on == 0, "v36 genres: OFF clears the grammar — the native groove is the default");
        /* v38 (audit F7): a hand pick preserves the performer's
         * engines; only the dice path (genre_select_draw) draws. */
        { static const int keep[6] = { 5, 5, 5, 5, 5, 5 };
          int p, same = 1, changed = 0;
          for (p = 0; p < 6; p++) ps_track_engine(p, keep[p]);
          genre_select(33);   /* a hand pick of UK DRUM AND BASS */
          for (p = 0; p < 6; p++) if (ps_track_engine_now(p) != keep[p]) same = 0;
          CHECK(same && stub_grammar.on == 1, "v38 F7: a hand genre pick applies the grammar and keeps all six engines");
          genre_select_draw(33);   /* the dice path */
          for (p = 0; p < 6; p++) if (ps_track_engine_now(p) != keep[p]) changed++;
          CHECK(changed >= 4, "v38 F7: the dice path draws the palette (changed %d of 6)", changed);
          genre_select(GENRE_OFF);
        }
        /* the palette draw: JAZZ PERC is headed by the ride kit */
        CHECK(genre_palette_engine(57, PART_PERC, 50) == 42, "v39 palette probe: r=50 -> RIDE KIT (got %d, PART_PERC=%d)", genre_palette_engine(57, PART_PERC, 50), PART_PERC);
        {
            uint32_t st = 0x12345678u;
            int draws = 600, heads = 0, core = 0, other = 0, e;
            for (int i = 0; i < draws; i++) {
                st = st * 1664525u + 1013904223u;
                e = genre_palette_engine(57, PART_PERC, st >> 8);
                if (e == 42 || e == 27 || e == 26) heads++;
                else if (e == 0) core++;
                else other++;
            }
            CHECK(heads > draws / 3, "v39 palette: JAZZ PERC draws its kit heads (RIDE KIT/ACOUSTIC/DX7 DRUMS) %d/%d times", heads, draws);
            CHECK(other > 0, "v36 palette: the full list still gets through — preferences, not fences (%d other)", other);
            (void)core;
        }
        /* and DnB's BASS is headed by reese, not the dubstep growl */
        {
            uint32_t st = 0x87654321u;
            int draws = 600, heads = 0, e;
            for (int i = 0; i < draws; i++) {
                st = st * 1664525u + 1013904223u;
                e = genre_palette_engine(33, PART_BASS, st >> 8);
                if (e == 37 || e == 11 || e == 31) heads++;
            }
            CHECK(heads > draws / 3, "v39 palette: DnB BASS draws its reese heads (REESE/FM/ACID BASS) %d/%d times", heads, draws);
        }
        /* v39 genre-truth traits: the audit's fixed rows carry the
         * actual musical signatures, not just names. genre_pal rows
         * here are in table order K/B/L/P/E/A. */
        genre_select(42);
        CHECK(stub_grammar.kick_mask == 0x0100 && stub_grammar.clap_mask == 0x0100,
              "v39 genres: REGGAE is a true one-drop (kick %04x clap %04x)", stub_grammar.kick_mask, stub_grammar.clap_mask);
        genre_select(52);
        CHECK(stub_grammar.bass_mask == 0x0421 && stub_grammar.swing_hats == 1 && genre_pal[52][1][0] == 32,
              "v39 genres: UK GARAGE restores ORGAN bass, sparse and hats-only swing (bass %04x head %d)", stub_grammar.bass_mask, genre_pal[52][1][0]);
        genre_select(51);
        CHECK(stub_grammar.bass_mask == 0x0481 && stub_grammar.swing_hats == 1,
              "v39 genres: TWO-STEP has sparse staccato bass and hats-only swing (bass %04x)", stub_grammar.bass_mask);
        genre_select(37);
        CHECK(stub_grammar.bass_mask == 0x0849, "v39 genres: GRIME bass is sparse and syncopated (%04x)", stub_grammar.bass_mask);
        genre_select(31);
        CHECK(genre_pal[31][1][0] == 36, "v39 genres: DUBSTEP BASS is headed by additive WOBBLE (%d)", genre_pal[31][1][0]);
        genre_select(33);
        CHECK(genre_pal[33][1][0] == 37 && genre_pal[33][1][0] != 10 && stub_grammar.ghost_mask == 0x8480,
              "v39 genres: UK DRUM AND BASS is headed by REESE with ghost snares (head %d ghost %04x)", genre_pal[33][1][0], stub_grammar.ghost_mask);
        genre_select(34);
        CHECK(stub_grammar.bass_mask == 0x0101 && stub_grammar.bass_off[8] == 5 && stub_grammar.pat4 == 1 &&
              stub_grammar.p4_kick[0] == 0x0C05 && stub_grammar.p4_kick[1] == 0x0C05 &&
              stub_grammar.p4_kick[2] == 0x040C && stub_grammar.p4_kick[3] == 0x0405,
              "v39 genres: JUNGLE thins the sub and chops the Amen (bass %04x off9 %+d)", stub_grammar.bass_mask, stub_grammar.bass_off[8]);
        genre_select(40);
        CHECK(genre_pal[40][2][0] == 38 && stub_grammar.clap_mask == 0x0100 && genre_defs[40].bpm == 100,
              "v39 genres: PHONK has a COWBELL lead and a half-time frame at 100 BPM (head %d clap %04x bpm %d)", genre_pal[40][2][0], stub_grammar.clap_mask, genre_defs[40].bpm);
        genre_select(18);
        CHECK(stub_grammar.pat4 == 1 && stub_grammar.p4_kick[0] == 0x1111 && genre_pal[18][2][0] == 41 && genre_pal[18][3][0] == 28,
              "v39 genres: RAVE layers the break under four-floor kick, HOOVER and BREAKBEAT (L %d P %d)", genre_pal[18][2][0], genre_pal[18][3][0]);
        genre_select(57);
        CHECK(stub_grammar.mode == 2 && stub_grammar.swing_mode == 1 && stub_grammar.ride_mask == 0xDDDD &&
              stub_grammar.chord[0] == 0 && stub_grammar.chord[1] == 5 && stub_grammar.chord[2] == 7 && stub_grammar.chord[3] == 0 &&
              genre_pal[57][3][0] == 42,
              "v39 genres: JAZZ has Dorian triplet swing, the spang-a-lang ride and RIDE KIT (mode %d ride %04x P %d)", stub_grammar.mode, stub_grammar.ride_mask, genre_pal[57][3][0]);
        genre_select(32);
        CHECK(stub_grammar.pat4 == 1 &&
              stub_grammar.p4_kick[0] == 0x0C05 && stub_grammar.p4_kick[1] == 0x0C05 && stub_grammar.p4_kick[2] == 0x0405 && stub_grammar.p4_kick[3] == 0x040C &&
              stub_grammar.p4_snare[0] == 0x1010 && stub_grammar.p4_snare[1] == 0x1010 && stub_grammar.p4_snare[2] == 0x4010 && stub_grammar.p4_snare[3] == 0x4010 &&
              stub_grammar.p4_hat[0] == 0x5555 && stub_grammar.p4_hat[1] == 0x5555 && stub_grammar.p4_hat[2] == 0x5555 && stub_grammar.p4_hat[3] == 0x5155 &&
              stub_grammar.p4_ghost[0] == 0x8280 && stub_grammar.p4_ghost[1] == 0x8280 && stub_grammar.p4_ghost[2] == 0x0280 && stub_grammar.p4_ghost[3] == 0x0282,
              "v39 amen: BREAKBEAT carries the canonical four-bar Amen grid exactly");
        genre_select(1);
        CHECK(stub_grammar.line_poly == 12, "v39 genres: PSYTRANCE line layers on a 12-step polyrhythm");
        genre_select(2);
        CHECK(stub_grammar.line_poly == 12, "v39 genres: GOA line layers on a 12-step polyrhythm");
        genre_select(26);
        CHECK(stub_grammar.mode == 1 && stub_grammar.bass_lead == 1, "v39 genres: GOTH puts the bass in the lead role");
        genre_select(27);
        CHECK(stub_grammar.mode == 1 && stub_grammar.bass_lead == 0 && stub_grammar.chord[1] == 8,
              "v39 genres: DARKWAVE is separated from GOTH as the moving synth twin");
        CHECK(genre_defs[3].shape == GSH_ROLL, "v39 genres: FULL-ON uses ROLL, not GALLOP");
        CHECK(genre_defs[5].bpm == 185, "v39 genres: HI-TECH design BPM is 185 (got %d)", genre_defs[5].bpm);
        genre_select(7);
        CHECK(stub_grammar.bass_mask == 0x2222, "v39 genres: PROGRESSIVE PSY uses the offbeat bass mask (%04x)", stub_grammar.bass_mask);
        genre_select(49);
        CHECK(stub_grammar.hat_mask == 0x2222 && genre_pal[49][3][0] == 27,
              "v39 genres: BAILE FUNK hats are sparse and PERC leans ACOUSTIC (hat %04x P %d)", stub_grammar.hat_mask, genre_pal[49][3][0]);
        genre_select(GENRE_OFF);
        unlink("warp.store2");
        genre_close();
        /* the script drives a genre select (the headless proof uses
         * it): "genre:NAME" selects, "genre:OFF" clears, an unknown
         * name parses to nothing. */
        n_script_evs = 0;
        stub_autoplay = 0; stub_par_reset();
        script_parse("0:genre:DOOM METAL,1000:genre:OFF");
        CHECK(n_script_evs == 2, "v24 script: \"genre:NAME\" parses to 2 events (got %d)", n_script_evs);
        script_apply(0);
        CHECK(genre_sel != GENRE_OFF && !strcmp(genre_name(genre_sel), "DOOM METAL"), "v24 script: \"genre:DOOM METAL\" selects it (row %d)", genre_sel);
        now_ms = 1000;
        script_apply(1000);
        CHECK(genre_sel == GENRE_OFF, "v24 script: \"genre:OFF\" selects OFF");
        n_script_evs = 0;
        script_parse("0:genre:BOGUS");
        CHECK(n_script_evs == 0, "v24 script: an unknown genre name parses to nothing (got %d)", n_script_evs);
        /* --- v25: one global BPM, default hook OFF, the GLITCH knob. --- */
        /* A genre pick leaves the global BPM exactly as it was, at two
         * global BPMs (136 and 100), for the slowest (DOOM METAL, 65)
         * and the fastest (HI-TECH, 176) genres and one more. */
        {
            int doom = -1, hitech = -1, g;
            for (g = 1; g < GENRE_N; g++) {
                if (!strcmp(genre_name(g), "DOOM METAL")) doom = g;
                if (!strcmp(genre_name(g), "HI-TECH")) hitech = g;
            }
            CHECK(doom > 0 && hitech > 0, "v25 tempo: DOOM METAL (row %d) and HI-TECH (row %d) found", doom, hitech);
            int bpms[2] = { 136, 100 };
            for (int bi = 0; bi < 2; bi++) {
                stub_autoplay = 0;
                stub_par_reset();
                ps_set(P_TEMPO, bpms[bi] - 136);
                int rows[3] = { doom, hitech, 1 };
                for (int ri = 0; ri < 3; ri++) {
                    int before = ps_bpm();
                    genre_select(rows[ri]);
                    CHECK(ps_bpm() == before, "v25 tempo: picking %s at global %d leaves it %d (got %d)", genre_name(rows[ri]), bpms[bi], before, ps_bpm());
                }
            }
        }
        /* The echo TIME fallback, by code and by pick. */
        {
            CHECK(genre_echo_time_fit(0, 136) == 0 && genre_echo_time_fit(0, 97) == 0, "v25 echo: 3/16 fits at 136 and at 97");
            CHECK(genre_echo_time_fit(0, 96) == 2, "v25 echo: 3/16 at 96 falls back to 1/4T (got %s)", ps_echo_time_name(genre_echo_time_fit(0, 96)));
            CHECK(genre_echo_time_fit(0, 85) == 1, "v25 echo: 3/16 at 85 falls back to 1/8 (got %s)", ps_echo_time_name(genre_echo_time_fit(0, 85)));
            CHECK(genre_echo_time_fit(0, 64) == 3 && genre_echo_time_fit(0, 50) == 3, "v25 echo: 3/16 at 64 and 50 falls back to 3/32");
            CHECK(genre_echo_time_fit(2, 86) == 2 && genre_echo_time_fit(2, 85) == 1, "v25 echo: 1/4T fits at 86, falls back to 1/8 at 85");
            CHECK(genre_echo_time_fit(1, 65) == 1 && genre_echo_time_fit(1, 64) == 3, "v25 echo: 1/8 fits at 65, falls back to 3/32 at 64");
            CHECK(genre_echo_time_fit(3, 50) == 3, "v25 echo: 3/32 fits at 50");
            int t316 = -1;
            for (int g = 1; g < GENRE_N; g++) if (genre_echo_time(g) == 0) { t316 = g; break; }
            CHECK(t316 > 0, "v25 echo: a genre with TIME 3/16 found (row %d)", t316);
            stub_autoplay = 0; stub_par_reset();
            ps_set(P_TEMPO, 65 - 136);
            genre_select(t316);
            CHECK(ps_get(P_ECHO_TIME) == 1, "v25 echo: picking a 3/16 genre at global 65 applies 1/8 (got %s)", ps_echo_time_name(ps_get(P_ECHO_TIME)));
            stub_par_reset();
            ps_set(P_TEMPO, 136 - 136);
            genre_select(t316);
            CHECK(ps_get(P_ECHO_TIME) == 0, "v25 echo: the same pick at global 136 keeps 3/16 (got %s)", ps_echo_time_name(ps_get(P_ECHO_TIME)));
        }
        /* ROTATE defaults OFF: no hook auto-starts across chapter
         * changes; turning it on resumes rotation. */
        {
            hooks_active = 1; hook_sel = HOOK_OFF;
            hooks_rotate = 0;   /* the v25 default */
            hooks_last_chapter = -1; hooks_rng = 0;
            stub_autoplay = 1; stub_chapter = 0;
            hooks_rotate_poll();
            CHECK(hook_sel == HOOK_OFF, "v25 rotate: ROTATE off, first chapter picks nothing");
            for (int c = 1; c <= 5; c++) {
                stub_chapter = c;
                hooks_rotate_poll();
                if (hook_sel != HOOK_OFF) break;
            }
            CHECK(hook_sel == HOOK_OFF, "v25 rotate: ROTATE off, no hook across 5 chapter changes");
            hooks_rotate_set(1);
            stub_chapter = 6;
            hooks_rotate_poll();
            CHECK(hook_sel != HOOK_OFF, "v25 rotate: ROTATE on resumes rotation (%s)", hook_name(hook_sel));
            hooks_rotate_set(0);
            hook_sel = HOOK_OFF;
        }
        /* The GLITCH knob: the script, the setter's clamp, and the
         * STUTTER slice table. */
        {
            n_script_evs = 0; stub_glitch_amt = -1;
            script_parse("0:glitch:50");
            CHECK(n_script_evs == 1 && script_evs[0].kind == 27 && script_evs[0].a == 50, "v25 glitch: \"glitch:50\" parses to kind 27 a=50 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
            script_apply(0);
            CHECK(stub_glitch_amt == 50, "v25 glitch: script_apply sets the amount to 50 (got %d)", stub_glitch_amt);
            n_script_evs = 0;
            script_parse("0:glitch:150");
            CHECK(n_script_evs == 1 && script_evs[0].a == 100, "v25 glitch: \"glitch:150\" clamps to 100 (got %d)", n_script_evs ? script_evs[0].a : -1);
            n_script_evs = 0;
            script_parse("0:glitch:-5");
            CHECK(n_script_evs == 1 && script_evs[0].a == 0, "v25 glitch: \"glitch:-5\" clamps to 0 (got %d)", n_script_evs ? script_evs[0].a : -1);
            n_script_evs = 0;
            script_parse("0:glitchlog");
            CHECK(n_script_evs == 1 && script_evs[0].kind == 28, "v25 glitch: \"glitchlog\" parses to kind 28 (got %d evs, kind %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1);
            ps_glitch(150);
            CHECK(stub_glitch_amt == 100, "v25 glitch: the setter clamps 150 to 100 (got %d)", stub_glitch_amt);
            ps_glitch(-3);
            CHECK(stub_glitch_amt == 0, "v25 glitch: the setter clamps -3 to 0 (got %d)", stub_glitch_amt);
            ps_glitch(50);
            CHECK(ps_glitch_now() == 50, "v25 glitch: the getter reads the amount (got %d)", ps_glitch_now());
            CHECK(glitch_slice_for(0) == 0, "v25 glitch: slice 0 at amount 0 (no glitch)");
            CHECK(glitch_slice_for(1) == 24 && glitch_slice_for(25) == 24, "v25 glitch: slice 24 (1/4) at 1..25");
            CHECK(glitch_slice_for(26) == 12 && glitch_slice_for(50) == 12, "v25 glitch: slice 12 (1/8) at 26..50");
            CHECK(glitch_slice_for(51) == 6 && glitch_slice_for(75) == 6, "v25 glitch: slice 6 (1/16) at 51..75");
            CHECK(glitch_slice_for(76) == 3 && glitch_slice_for(100) == 3 && glitch_slice_for(150) == 3, "v25 glitch: slice 3 (1/32) at 76..100");
            ps_glitch(0);
        }
        /* --- v26: rotation on any page, the hook keeps sounding, the 7th MIX track. --- */
        /* Rotation picks on a non-HOOKS page (hooks_active = 0) — at
         * the first sight of a chapter and at every chapter change;
         * ROTATE off still picks nothing there. */
        {
            hooks_active = 0; hook_sel = HOOK_OFF;
            hooks_rotate = 1; hooks_last_chapter = -1; hooks_rng = 0;
            stub_autoplay = 1; stub_chapter = 0;
            hooks_rotate_poll();
            CHECK(hook_sel != HOOK_OFF, "v26 rotate: first chapter picks a hook with HOOKS closed (%s)", hook_name(hook_sel));
            hooks_last_chapter = 0; stub_chapter = 0;
            hooks_rotate_poll();
            CHECK(hook_sel != HOOK_OFF, "v26 rotate: no new pick when the chapter has not changed");
            stub_chapter = 1;
            hooks_rotate_poll();
            CHECK(hook_sel != HOOK_OFF, "v26 rotate: a chapter change picks a hook with HOOKS closed (%s)", hook_name(hook_sel));
            stub_chapter = 2;
            hooks_rotate_poll();
            CHECK(hook_sel != HOOK_OFF, "v26 rotate: the next chapter picks again (%s)", hook_name(hook_sel));
            hook_sel = HOOK_OFF; hooks_rotate = 0; hooks_last_chapter = 0;
            stub_chapter = 3;
            hooks_rotate_poll();
            CHECK(hook_sel == HOOK_OFF, "v26 rotate: ROTATE off picks nothing on a non-HOOKS page");
            hooks_rotate = 0; hook_sel = HOOK_OFF; stub_autoplay = 0; stub_chapter = 0;
        }
        /* Rotation survives the 60 s screensaver: entering idle with a
         * hook selected leaves it selected, a chapter change while
         * idle still picks, and exiting restores the page and the hook. */
        {
            hook_select(1);   /* FLIM */
            hooks_active = 1;
            idle_active = 0; now_ms = 0; idle_last_input_ms = 0;
            idle_poll(60000);
            CHECK(idle_active && !hooks_active, "v26 idle: 60 s no input still jumps to the VIS screensaver");
            CHECK(hook_sel == 1, "v26 idle: the screensaver leaves the selected hook alone (%s)", hook_name(hook_sel));
            hooks_rotate = 1; hooks_last_chapter = 0; hooks_rng = 0;
            stub_autoplay = 1; stub_chapter = 1;
            hooks_rotate_poll();
            CHECK(hook_sel != HOOK_OFF, "v26 idle: rotation still picks while the screensaver is on (%s)", hook_name(hook_sel));
            idle_exit();
            CHECK(!idle_active && hooks_active, "v26 idle: input exits and restores HOOKS");
            CHECK(hook_sel != HOOK_OFF, "v26 idle: the hook is still selected after the screensaver (%s)", hook_name(hook_sel));
            hooks_rotate = 0; hook_sel = HOOK_OFF; hooks_active = 0; stub_autoplay = 0; stub_chapter = 0;
        }
        /* max2frames: a selected hook keeps playing with no HOOKS
         * page at all — the page is gone from the ring; the hook
         * is selected by the script route or ROTATE, and leaving
         * pages never stops it. SELECT left from CALIB (the page
         * that followed HOOKS in the old ring) opens VIS, and
         * selecting OFF still stops it. */
        {
            hook_select(1);
            calib_active = 1; vis_active = 0;
            dice_active = 0; macro_active = 0; genre_active = 0; hooks_active = 0;
            hostpage_select_enc(-1);
            CHECK(!calib_active && vis_active, "max2frames sound: SELECT back from CALIB opens VIS (no HOOKS step)");
            CHECK(hook_sel == 1, "max2frames sound: page changes leave the hook selected (%s)", hook_name(hook_sel));
            hook_select(HOOK_OFF);
            CHECK(hook_sel == HOOK_OFF, "v26 sound: selecting OFF still stops the hook");
            vis_active = 0; hooks_active = 0; stub_page = 16;
        }
        /* The HOOK track's host side: the level/mute/voice setters
         * the MIX knobs drive (the firmware's knob_turn/knob_value/
         * draw_mix are proven by the headless runs instead — the test
         * TU stubs the firmware, it cannot reach them), the voice as
         * one state shared with the HOOKS page's L1/R1 selector in
         * both directions, and the script kinds for the headless proof. */
        {
            /* The level, 0..100, default 100 (the v25 mix). */
            ps_hook_level(100);
            CHECK(ps_hook_level_now() == 100, "v26 mix: the HOOK level defaults to 100 (the v25 mix)");
            ps_hook_level(60);
            CHECK(ps_hook_level_now() == 60, "v26 mix: the level setter stores 60 (got %d)", ps_hook_level_now());
            ps_hook_level(150);
            CHECK(ps_hook_level_now() == 100, "v26 mix: the level setter clamps 150 to 100 (got %d)", ps_hook_level_now());
            ps_hook_level(-5);
            CHECK(ps_hook_level_now() == 0, "v26 mix: the level setter clamps -5 to 0 (got %d)", ps_hook_level_now());
            /* The voice, 0..6, clamped; the meter, 0..1, clamped. */
            ps_hook_voice(3);
            CHECK(ps_hook_voice_now() == 3, "v26 mix: the voice setter stores DX9.2 (got %s)", ps_hook_voice_name(ps_hook_voice_now()));
            ps_hook_voice(9);
            CHECK(ps_hook_voice_now() == 6, "v26 mix: the voice setter clamps 9 to 6 (got %d)", ps_hook_voice_now());
            ps_hook_voice(-2);
            CHECK(ps_hook_voice_now() == 0, "v26 mix: the voice setter clamps -2 to 0 (got %d)", ps_hook_voice_now());
            ps_hook_meter(0.5f);
            CHECK(ps_hook_meter_now() > 0.49f && ps_hook_meter_now() < 0.51f, "v26 mix: the meter setter stores 0.5 (got %.2f)", ps_hook_meter_now());
            ps_hook_meter(2.0f);
            CHECK(ps_hook_meter_now() == 1.0f, "v26 mix: the meter setter clamps 2.0 to 1.0 (got %.2f)", ps_hook_meter_now());
            CHECK(!strcmp(ps_hook_voice_name(0), "LUSH") && !strcmp(ps_hook_voice_name(1), "DX9.10") && !strcmp(ps_hook_voice_name(6), "DX9.14"), "v26 mix: the voice names read LUSH/DX9.10/DX9.14");
            /* The voice is one state: the firmware's K3 and the
             * HOOKS page's selector mirror each other. */
            hook_dx7_voice = 0;
            ps_hook_voice(3);
            hooks_voice_poll();
            CHECK(hook_dx7_voice == 3, "v26 mix: the poll applies the firmware's voice to the hook (%s)", hook_dx7_names[hook_dx7_voice]);
            hook_dx7_set(5);
            CHECK(stub_hook_voice == 5 && hook_dx7_voice == 5, "v26 mix: the HOOKS selector mirrors back to the firmware (voice %d, firmware %d)", hook_dx7_voice, stub_hook_voice);
            hooks_voice_poll();
            CHECK(hook_dx7_voice == 5, "v26 mix: the poll is a no-op when the voice already matches");
            /* The mute. */
            ps_hook_mute(0);
            CHECK(ps_hook_mute_now() == 0, "v26 mix: the hook bus starts unmuted");
            ps_hook_mute(1);
            CHECK(ps_hook_mute_now() == 1, "v26 mix: the mute setter mutes the hook bus");
            ps_hook_mute(0);
            CHECK(ps_hook_mute_now() == 0, "v26 mix: the mute setter unmutes it");
            /* The script kinds, for the headless proof. */
            n_script_evs = 0; ps_hook_level(100);
            script_parse("0:hooklevel:50");
            CHECK(n_script_evs == 1 && script_evs[0].kind == 29 && script_evs[0].a == 50, "v26 mix: \"hooklevel:50\" parses to kind 29 a=50 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
            script_apply(0);
            CHECK(stub_hook_level == 50, "v26 mix: script_apply sets the hook level to 50 (got %d)", stub_hook_level);
            n_script_evs = 0;
            script_parse("0:hookmute:on");
            CHECK(n_script_evs == 1 && script_evs[0].kind == 30 && script_evs[0].a == 1, "v26 mix: \"hookmute:on\" parses to kind 30 a=1 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
            script_apply(0);
            CHECK(stub_hook_mute == 1, "v26 mix: script_apply mutes the hook bus (got %d)", stub_hook_mute);
            n_script_evs = 0;
            script_parse("0:hookmute:off");
            script_apply(0);
            CHECK(stub_hook_mute == 0, "v26 mix: \"hookmute:off\" unmutes it (got %d)", stub_hook_mute);
            n_script_evs = 0;
            script_parse("0:hookvoice:DX9.2");
            CHECK(n_script_evs == 1 && script_evs[0].kind == 31 && script_evs[0].a == 3, "v26 mix: \"hookvoice:DX9.2\" parses to kind 31 a=3 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
            script_apply(0);
            CHECK(stub_hook_voice == 3, "v26 mix: script_apply sets the firmware voice to DX9.2 (got %d)", stub_hook_voice);
            n_script_evs = 0;
            script_parse("0:hooklog");
            CHECK(n_script_evs == 1 && script_evs[0].kind == 32, "v26 mix: \"hooklog\" parses to kind 32 (got %d evs, kind %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1);
            /* The status line draws (and draws nothing when no hook
             * is selected) without crashing. */
            hook_sel = 1;
            hook_status_draw(0, 0, 1, 0);
            hook_sel = HOOK_OFF;
            hook_status_draw(0, 0, 1, 0);
            CHECK(1, "v26 mix: the hook status line draws with and without a hook selected");
            ps_hook_level(100); ps_hook_mute(0); ps_hook_voice(0);
            hook_dx7_voice = 0;
        }
    /* --- v27: idle VIS is pure picture, and the idle timeout knob --- */
    /* (a) The idle VIS hides the title row, the info block and the
     * beat border; the normal VIS shows all three. SPECTRUM's picture
     * lives in y 26..360, so the title strip (y 0..25) and the info
     * strip (y 364..479) are the background tint (0x1100) when idle.
     * Waking restores the HUD exactly. */
    {
        int title_px, info_px, ring_px, y, x;
        vis_mode = VIS_DANCER; vis_active = 1; stub_tick = 0;
        memset(vis_bar, 0, sizeof vis_bar);
        idle_active = 0;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        title_px = 0; info_px = 0; ring_px = 0;
        for (y = 0; y < 26; y++)
            for (x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == C_TEXT) title_px++;
        for (y = 364; y < 480; y++)
            for (x = 0; x < 640; x++)
                if (frame640[y * 640 + x] != 0x1100u && frame640[y * 640 + x] != 0) info_px++;
        for (y = 4; y < 476; y++)
            if (frame640[y * 640 + 5] == VIS_BEAT_BORDER_COL) ring_px++;
        CHECK(title_px > 0, "v27 idle VIS: title text shows when not idle (got %d white px)", title_px);
        CHECK(info_px > 0, "v27 idle VIS: info text shows when not idle (got %d non-tint px)", info_px);
        CHECK(ring_px > 100, "v27 idle VIS: beat border shows when not idle (got %d px)", ring_px);
        idle_active = 1;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        title_px = 0; info_px = 0; ring_px = 0;
        for (y = 0; y < 26; y++)
            for (x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == C_TEXT) title_px++;
        /* max2frames: the info measure is TEXT ink (C_TEXT), not
         * non-tint — mode 0 is the DANCER now, whose picture
         * fills the info region; what idle must remove is the
         * text, and the picture carries no C_TEXT ink. */
        for (y = 364; y < 480; y++)
            for (x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == C_TEXT) info_px++;
        for (y = 4; y < 476; y++)
            if (frame640[y * 640 + 5] == VIS_BEAT_BORDER_COL || frame640[y * 640 + 5] == dim565(VIS_BEAT_BORDER_COL)) ring_px++;
        CHECK(title_px == 0, "v27 idle VIS: no title text while idle (got %d white px)", title_px);
        CHECK(info_px == 0, "v27 idle VIS: no info text while idle (got %d text px)", info_px);
        CHECK(ring_px == 0, "v27 idle VIS: no beat border while idle (got %d px)", ring_px);
        idle_active = 0;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        title_px = 0;
        for (y = 0; y < 26; y++)
            for (x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == C_TEXT) title_px++;
        CHECK(title_px > 0, "v27 idle VIS: the title comes back on wake (got %d white px)", title_px);
        /* max2frames: the FOREST and GOOM sub-checks that stood here
         * (full-frame scenes and the standalone GOOM's HUD strips)
         * are deleted with their modes. */
        idle_active = 0; vis_active = 0; vis_mode = VIS_DANCER;
    }
    /* (b) The idle timeout knob: steps, wrap/clamp, default 60 s,
     * OFF disables the screensaver, persistence round-trips through
     * the store, and the CALIB page drives it through the real
     * ev_key path. */
    {
        idle_timeout_set_idx(2);   /* the default, whatever ran before */
        CHECK(idle_timeout_idx_now() == 2 && idle_timeout_ms_now() == 60000u, "v27 timeout: default 60 s (idx %d, %u ms)", idle_timeout_idx_now(), idle_timeout_ms_now());
        CHECK(strcmp(idle_timeout_name_now(), "60s") == 0, "v27 timeout: default name is 60s (got %s)", idle_timeout_name_now());
        idle_timeout_step(+1);
        CHECK(idle_timeout_idx_now() == 3 && idle_timeout_ms_now() == 120000u && strcmp(idle_timeout_name_now(), "2min") == 0, "v27 timeout: step up to 2min (idx %d)", idle_timeout_idx_now());
        idle_timeout_step(+1);
        CHECK(idle_timeout_idx_now() == 4 && strcmp(idle_timeout_name_now(), "5min") == 0, "v27 timeout: step up to 5min (idx %d)", idle_timeout_idx_now());
        idle_timeout_step(+1);
        CHECK(idle_timeout_idx_now() == 5 && strcmp(idle_timeout_name_now(), "10min") == 0, "v27 timeout: step up to 10min (idx %d)", idle_timeout_idx_now());
        idle_timeout_step(+1);
        CHECK(idle_timeout_idx_now() == 0 && strcmp(idle_timeout_name_now(), "OFF") == 0, "v27 timeout: step wraps 10min -> OFF (idx %d)", idle_timeout_idx_now());
        idle_timeout_step(-1);
        CHECK(idle_timeout_idx_now() == 5, "v27 timeout: step down wraps OFF -> 10min (idx %d)", idle_timeout_idx_now());
        idle_timeout_set_idx(99);
        CHECK(idle_timeout_idx_now() == 5, "v27 timeout: set clamps high to 10min (idx %d)", idle_timeout_idx_now());
        idle_timeout_set_idx(-3);
        CHECK(idle_timeout_idx_now() == 0, "v27 timeout: set clamps low to OFF (idx %d)", idle_timeout_idx_now());
        /* OFF disables the screensaver entirely. */
        idle_timeout_set_idx(0);
        idle_active = 0; now_ms = 0; idle_last_input_ms = 0;
        now_ms = 3600000; idle_poll(now_ms);
        CHECK(!idle_active, "v27 timeout: OFF never enters the screensaver (even after an hour)");
        /* 30 s drives entry at 30 s. */
        idle_timeout_set_idx(1);
        idle_active = 0; now_ms = 0; idle_last_input_ms = 0;
        now_ms = 29999; idle_poll(now_ms);
        CHECK(!idle_active, "v27 timeout: 30 s does not fire before 30 s");
        now_ms = 30000; idle_poll(now_ms);
        CHECK(idle_active && vis_active, "v27 timeout: 30 s enters the screensaver at 30 s");
        idle_exit();
        /* v28: the idle VIS must survive vis_poll when idle enters
         * from a page other than MAIN or VIS. idle_enter anchors
         * the VIS to the page it entered from (vis_enter_page);
         * without that, vis_poll closed the VIS on the next frame
         * — the v28 proof caught it entering idle from GLOBAL
         * (the screensaver logged on, then "VIS page off" one
         * line later, and the end-of-run PPM showed GLOBAL). */
        idle_timeout_set_idx(1);
        stub_page = 16;   /* GLOBAL, as the timeout knob now lives there */
        idle_active = 0; vis_active = 0; now_ms = 0; idle_last_input_ms = 0;
        now_ms = 30000; idle_poll(now_ms);
        CHECK(idle_active && vis_active, "v28 timeout: idle enters from GLOBAL (vis on)");
        vis_poll();
        CHECK(idle_active && vis_active, "v28 timeout: the idle VIS survives vis_poll from GLOBAL (vis %d)", vis_active);
        CHECK(vis_enter_page == 16, "v28 timeout: idle anchors the VIS to GLOBAL (enter page %d)", vis_enter_page);
        idle_exit();
        CHECK(!idle_active && !vis_active, "v28 timeout: waking from idle restores the page (vis %d)", vis_active);
        /* persistence: pack/unpack round-trip, then the real
         * save/load through warp.store3, then the boot re-apply. */
        {
            idle_timeout_store_t st;
            int got = -1, cyc = -1;
            CHECK(idle_timeout_store_pack(4, 0, &st) == 0 && st.idx == 4, "v27 timeout: pack 5min");
            CHECK(idle_timeout_store_unpack(&st, sizeof st, &got, &cyc) == 0 && got == 4, "v27 timeout: unpack 5min (got %d)", got);
            st.idx = 9;
            CHECK(idle_timeout_store_unpack(&st, sizeof st, &got, &cyc) != 0, "v27 timeout: unpack rejects an out-of-range index");
            CHECK(idle_timeout_store_pack(9, 0, &st) != 0, "v27 timeout: pack rejects an out-of-range index");
            idle_timeout_set_idx(4);
            idle_timeout_save();
            got = -1;
            CHECK(idle_timeout_load_saved(&got, &cyc) == 0 && got == 4, "v27 timeout: save/load round-trips 5min through warp.store3 (got %d)", got);
            idle_timeout_idx = 2;   /* simulate a fresh boot */
            idle_timeout_boot();
            CHECK(idle_timeout_idx_now() == 4, "v27 timeout: boot re-applies the stored 5min (idx %d)", idle_timeout_idx_now());
        }
        /* v28: CALIB no longer consumes D-pad U/D — the idle timeout
         * knob moved to the GLOBAL page, K1. The turn falls through
         * to the firmware PRESET encoder (the world) and the timeout
         * does not move. */
        {
            calib_active = 0;
            CHECK(calib_cycle_enc(+1) == 0, "v28 timeout: D-pad passes through when CALIB is closed");
            calib_open();
            CHECK(calib_cycle_enc(+1) == 0, "v28 timeout: D-pad passes through when CALIB is open too");
            idle_timeout_set_idx(2);
            memset(enc_acc, 0, sizeof enc_acc);
            ev_key(BTN_DPAD_UP, 1);
            CHECK(idle_timeout_idx_now() == 2, "v28 timeout: D-pad up on CALIB leaves the timeout at 60s (idx %d)", idle_timeout_idx_now());
            CHECK(enc_acc[E_PRESET] == 1, "v28 timeout: D-pad up on CALIB falls through to PRESET (+1, got %d)", (int)enc_acc[E_PRESET]);
            ev_key(BTN_DPAD_UP, 0);
            ev_key(BTN_DPAD_DOWN, 1);
            CHECK(idle_timeout_idx_now() == 2, "v28 timeout: D-pad down on CALIB leaves the timeout at 60s (idx %d)", idle_timeout_idx_now());
            CHECK(enc_acc[E_PRESET] == 0, "v28 timeout: D-pad down on CALIB falls through to PRESET (back to 0, got %d)", (int)enc_acc[E_PRESET]);
            ev_key(BTN_DPAD_DOWN, 0);
            calib_close();
        }
        /* script "timeout:N" parses to kind 33 and applies. */
        n_script_evs = 0;
        script_parse("0:timeout:1");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 33 && script_evs[0].a == 1, "v27 timeout: \"timeout:1\" parses to kind 33 a=1 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
        script_apply(0);
        CHECK(idle_timeout_idx_now() == 1, "v27 timeout: script_apply sets 30s (idx %d)", idle_timeout_idx_now());
        n_script_evs = 0;
        script_parse("0:timeout:99");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 33 && script_evs[0].a == 5, "v27 timeout: \"timeout:99\" clamps to 10min (a=%d)", n_script_evs ? script_evs[0].a : -1);
        /* v28: the WARP amount — the default, the clamp, the ECHO
         * grid cell's name, and the script "warp:N"/"warplog"
         * kinds (34/35). */
        ps_warp_amt(50);
        CHECK(ps_warp_amt_now() == 50, "v28 warp: the amount defaults to 50 (got %d)", ps_warp_amt_now());
        ps_warp_amt(150);
        CHECK(ps_warp_amt_now() == 100, "v28 warp: the amount clamps high to 100 (got %d)", ps_warp_amt_now());
        ps_warp_amt(-3);
        CHECK(ps_warp_amt_now() == 0, "v28 warp: the amount clamps low to 0 (got %d)", ps_warp_amt_now());
        ps_warp_amt(0);
        CHECK(ps_fx_name(10) && strcmp(ps_fx_name(10), "WARP") == 0, "v28 warp: the ECHO grid cell is WARP now (got %s)", ps_fx_name(10));
        n_script_evs = 0;
        script_parse("0:warp:50");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 34 && script_evs[0].a == 50, "v28 warp: \"warp:50\" parses to kind 34 a=50 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
        script_apply(0);
        CHECK(ps_warp_amt_now() == 50, "v28 warp: script_apply sets the amount to 50 (got %d)", ps_warp_amt_now());
        n_script_evs = 0;
        script_parse("0:warp:250");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 34 && script_evs[0].a == 100, "v28 warp: \"warp:250\" clamps to 100 (a=%d)", n_script_evs ? script_evs[0].a : -1);
        n_script_evs = 0;
        script_parse("0:warplog");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 35, "v28 warp: \"warplog\" parses to kind 35 (got %d evs, kind %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1);
        script_apply(0);   /* warplog only logs; it must not crash the stub */
        ps_warp_amt(50);
        /* v29: the REVERB amount (BUILD K4, the performer's pick of the
         * BUILD page's spare slot) — the default, the clamp, and
         * the script "reverb:N"/"reverblog" kinds (37/38). */
        ps_reverb_amt(35);
        CHECK(ps_reverb_amt_now() == 35, "v29 reverb: the amount defaults to 35 (got %d)", ps_reverb_amt_now());
        ps_reverb_amt(150);
        CHECK(ps_reverb_amt_now() == 100, "v29 reverb: the amount clamps high to 100 (got %d)", ps_reverb_amt_now());
        ps_reverb_amt(-3);
        CHECK(ps_reverb_amt_now() == 0, "v29 reverb: the amount clamps low to 0 (got %d)", ps_reverb_amt_now());
        n_script_evs = 0;
        script_parse("0:reverb:60");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 37 && script_evs[0].a == 60, "v29 reverb: \"reverb:60\" parses to kind 37 a=60 (got %d evs, kind %d a %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
        script_apply(0);
        CHECK(ps_reverb_amt_now() == 60, "v29 reverb: script_apply sets the amount to 60 (got %d)", ps_reverb_amt_now());
        n_script_evs = 0;
        script_parse("0:reverb:250");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 37 && script_evs[0].a == 100, "v29 reverb: \"reverb:250\" clamps to 100 (a=%d)", n_script_evs ? script_evs[0].a : -1);
        n_script_evs = 0;
        script_parse("0:reverblog");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 38, "v29 reverb: \"reverblog\" parses to kind 38 (got %d evs, kind %d)", n_script_evs, n_script_evs ? script_evs[0].kind : -1);
        script_apply(0);   /* reverblog only logs; it must not crash the stub */
        ps_reverb_amt(35);
        /* v28: the four new THEME's — the count, the names, and the
         * v27 migration property: a stored theme index from v27
         * (0..4) still selects the same theme, because the new rows
         * are appended after MONO. The names are the copied table
         * above (build.sh guards the real one); the firmware itself
         * is proven by the headless runs. */
        CHECK(stub_ntheme == 10, "v32 themes: there are 10 themes now (got %d)", stub_ntheme);
        CHECK(!strcmp(stub_theme_names[0], "NEON") && !strcmp(stub_theme_names[1], "ACID") &&
              !strcmp(stub_theme_names[2], "INFRA") && !strcmp(stub_theme_names[3], "ICE") &&
              !strcmp(stub_theme_names[4], "MONO"),
              "v28 themes: a stored v27 index (0..4) still selects NEON/ACID/INFRA/ICE/MONO");
        CHECK(!strcmp(stub_theme_names[5], "EMBER") && !strcmp(stub_theme_names[6], "VIOLET") &&
              !strcmp(stub_theme_names[7], "FOREST") && !strcmp(stub_theme_names[8], "BLOOD"),
              "v28 themes: the appended themes are EMBER/VIOLET/FOREST/BLOOD (got %s/%s/%s/%s)",
              stub_theme_names[5], stub_theme_names[6], stub_theme_names[7], stub_theme_names[8]);
        CHECK(!strcmp(stub_theme_names[9], "SOLAR"),
              "v32 themes: the tenth theme, appended at 9, is SOLAR (got %s)", stub_theme_names[9]);
        /* restore the default and clean up the store file. */
        idle_timeout_set_idx(2);
        unlink("warp.store3");
        idle_active = 0; vis_active = 0;
    }

    /* --- v32: theming v2 — the theme verb, the host chrome, the
     * plate fallback. The chrome table and the plate machinery are
     * host code (part_theme.c), so this TU reaches the real ones;
     * the theme itself is the stub above. The suite runs with no
     * plates/ directory beside it, which is exactly the fallback
     * case: every family must report stock and nothing may crash. */
    {
        n_script_evs = 0;
        script_parse("0:theme:9");
        CHECK(n_script_evs == 1 && script_evs[0].kind == 45 && script_evs[0].a == 9,
              "v32 theme: \"theme:9\" parses to kind 45 a=9 (got %d evs, kind %d a %d)",
              n_script_evs, n_script_evs ? script_evs[0].kind : -1, n_script_evs ? script_evs[0].a : -1);
        script_apply(0);
        CHECK(r36s_theme() == 9, "v32 theme: script_apply lands on SOLAR (got %d)", r36s_theme());
        r36s_theme_set(42);
        CHECK(r36s_theme() == 9, "v32 theme: the setter clamps at 9 — the K2 span is the ten themes (got %d)", r36s_theme());
        theme_applied = -1;   /* force the poll to re-apply */
        host_theme_poll();
        CHECK(ch_text == THEME_CHROME[9].text && ch_dim == THEME_CHROME[9].dim &&
              ch_sel == THEME_CHROME[9].sel && ch_border == THEME_CHROME[9].border &&
              ch_style == CH_PLAIN,
              "DSv1 chrome: the poll applies the single brutalist palette at every index (themes retired)");
        /* max2frames: the plates are RETIRED — plate_have /
         * plate_bg / plate_panel no longer exist; the themes
         * dress the FRAMES instead. Proof: with SOLAR applied,
         * the GENRE page's LIST frame border is drawn in
         * SOLAR's border colour by the frame system. */
        memset(frame640, 0, sizeof frame640);
        genre_active = 1;
        render_genre();
        genre_active = 0;
        CHECK(frame640[56 * 640 + 100] == ch_border && ch_border == THEME_CHROME[9].border,
              "max2frames frames: the LIST frame border wears the applied theme's border colour");
        for (int a = 0; a < 10; a++)
            for (int b = a + 1; b < 10; b++)
                CHECK(THEME_CHROME[a].sel == THEME_CHROME[b].sel &&
                      THEME_CHROME[a].text == THEME_CHROME[b].text,
                      "DSv1 chrome: retired-theme indices %d and %d must share the one look", a, b);
        r36s_theme_set(0);
        host_theme_poll();
        CHECK(ch_sel == 0xFD80u && ch_border == 0x2987u && ch_style == CH_PLAIN,
              "DSv1 chrome: index 0 is the brutalist palette (amber focus, rule border)");
    }

    /* --- DSv1 (reapproach): the brutalist templates — the old
     * pages map onto the 8 templates, the palette is the draft's,
     * and the skeleton paints header/focus/footer frames. --- */
    {
        const char *sub = "";
        vis_active = 0; idle_active = 0; tess_active = 0; calib_active = 0;
        controls_active = 0; genre_active = 0; macro_active = 0; dice_active = 0; hooks_active = 0;
        stub_page = 0;
        CHECK(brutal_template(&sub) == TPL_SEQ, "DSv1: MAIN presents as SEQ");
        stub_page = 5;
        CHECK(brutal_template(&sub) == TPL_TRACK, "DSv1: KICK presents as TRACK");
        stub_page = 11;
        CHECK(brutal_template(&sub) == TPL_TRACK, "DSv1: LINE_SEQ is a TRACK sub-page");
        stub_page = 14;
        CHECK(brutal_template(&sub) == TPL_MIX, "DSv1: MIX presents as MIX");
        stub_page = 15;
        CHECK(brutal_template(&sub) == TPL_FX, "DSv1: ECHO presents as FX");
        stub_page = 4;
        CHECK(brutal_template(&sub) == TPL_GEN, "DSv1: AUTO presents as GEN");
        stub_page = 16;
        CHECK(brutal_template(&sub) == TPL_SYS, "DSv1: GLOBAL presents as SYS");
        controls_active = 1;
        CHECK(brutal_template(&sub) == TPL_SYS, "DSv1: CONTROLS is a SYS sub-page");
        controls_active = 0; tess_active = 1;
        CHECK(brutal_template(&sub) == TPL_TESS, "DSv1: TESSERACT is its own template");
        tess_active = 0; calib_active = 1;
        CHECK(brutal_template(&sub) == TPL_CALIB, "DSv1: CALIB stays its own page");
        calib_active = 0;
        CHECK(BR_AMBER == C565(0xFF, 0xB0, 0x00) && BR_FIELD == C565(0x0B, 0x0E, 0x11) &&
              BR_HUE[0] == C565(0xFF, 0x54, 0x70) && BR_HUE[4] == C565(0x7B, 0xD8, 0x8F),
              "DSv1: palette matches DESIGN-SYSTEM-v1 \u00a72 exactly");
        memset(frame640, 0, sizeof frame640);
        stub_page = 0;
        brutal_compose();
        CHECK(frame640[2 * 640 + 100] == BR_PANEL, "DSv1: HEADER frame paints the panel tone");
        CHECK(frame640[450 * 640 + 100] == BR_PANEL, "DSv1: FOCUS BAR frame paints the panel tone");
        CHECK(frame640[378 * 640 + 460] == BR_FIELD, "DSv1: FIELD frame paints the field tone");
        stub_page = 16;
    }

    /* --- v32: the tiny dancer play indicator. She draws into
     * frame640 through frect; her slot at (100,100) scale 2 is
     * x 100..122, y 85..113 (the word starts at x+24). PLAYING
     * must draw her in the latch green and MOVE with the beat
     * tick; STOPPED must draw her in the stop red and NOT move. */
    {
        uint32_t sum_a = 0, sum_b = 0, sum_r = 0, sum_r2 = 0;
        int lit_a = 0, lit_b = 0, lit_r = 0, bad = 0;
        stub_playing = 1; stub_tick = 0;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        for (int yy = 80; yy < 118; yy++)
            for (int xx = 100; xx < 123; xx++) {
                uint16_t px = frame640[yy * 640 + xx];
                if (px == 0x07E0u) { lit_a++; sum_a += (uint32_t)(xx * 3 + yy * 7); }
                else if (px != 0) bad++;
            }
        CHECK(bad == 0, "v32 indicator: a playing dancer draws only latch green (%d stray px)", bad);
        CHECK(lit_a > 30, "v32 indicator: she is really drawn while playing (%d green px)", lit_a);
        stub_tick = 24;   /* half a loop on: morph frame 6 of 12 */
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        for (int yy = 80; yy < 118; yy++)
            for (int xx = 100; xx < 123; xx++)
                if (frame640[yy * 640 + xx] == 0x07E0u) { lit_b++; sum_b += (uint32_t)(xx * 3 + yy * 7); }
        CHECK(lit_b > 30 && sum_a != sum_b,
              "v32 indicator: she moves with the beat (sums %u vs %u)", sum_a, sum_b);
        stub_playing = 0; stub_tick = 0; bad = 0;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        for (int yy = 80; yy < 118; yy++)
            for (int xx = 100; xx < 123; xx++) {
                uint16_t px = frame640[yy * 640 + xx];
                if (px == 0xF800u) { lit_r++; sum_r += (uint32_t)(xx * 3 + yy * 7); }
                else if (px != 0) bad++;
            }
        CHECK(bad == 0, "v32 indicator: a stopped dancer draws only stop red (%d stray px)", bad);
        CHECK(lit_r > 30, "v32 indicator: she is really drawn while stopped (%d red px)", lit_r);
        stub_tick = 24;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        for (int yy = 80; yy < 118; yy++)
            for (int xx = 100; xx < 123; xx++)
                if (frame640[yy * 640 + xx] == 0xF800u) sum_r2 += (uint32_t)(xx * 3 + yy * 7);
        CHECK(sum_r == sum_r2,
              "v32 indicator: stopped means frozen — the pose does not move with the tick");
        stub_playing = 1; stub_tick = 0;
    }
        genre_select(GENRE_OFF);
        genre_close();
        stub_autoplay = 0; stub_chapter = 0; stub_page = 16;
        unlink("warp.store2");   /* last: the cleanup select above re-saved it */
    }

    /* --- v29d: wrap-around paging, the page indicator, the GLOBAL
     * flippers and the CONTROLS page --- */
    {
        vis_active = 0; hooks_active = 0; calib_active = 0; macro_active = 0;
        dice_active = 0; genre_active = 0; controls_active = 0; tess_active = 0;
        scope_active = 0;
        wrap_pending_controls = 0; stub_expect_held = 0;

        /* the indicator: firmware pages count from MAIN, the host
         * pages continue the count, CONTROLS is last of 24. */
        stub_page = 0;
        CHECK(strcmp(page_pos_text(), "0/26") == 0, "max2 pos: MAIN is 0/26 (got %s)", page_pos_text());
        stub_page = 16;
        CHECK(strcmp(page_pos_text(), "16/26") == 0, "max2 pos: GLOBAL is 16/26 (got %s)", page_pos_text());
        vis_active = 1;
        CHECK(strcmp(page_pos_text(), "17/26") == 0, "max2 pos: VIS is 17/26 (got %s)", page_pos_text());
        vis_active = 0; macro_active = 1;
        CHECK(strcmp(page_pos_text(), "19/26") == 0, "max2frames pos: MACRO is 19/26 (got %s)", page_pos_text());
        macro_active = 0; tess_active = 1;
        CHECK(strcmp(page_pos_text(), "22/26") == 0, "max2frames pos: TESSERACT is 22/26 (got %s)", page_pos_text());
        tess_active = 0; scope_active = 1;
        CHECK(strcmp(page_pos_text(), "23/26") == 0, "wf11 pos: OSCILLOSCOPE is 23/26 (got %s)", page_pos_text());
        scope_active = 0; breaks_active = 1;
        CHECK(strcmp(page_pos_text(), "24/26") == 0, "wf13 pos: BREAKS is 24/26 (got %s)", page_pos_text());
        breaks_active = 0; controls_active = 1;
        CHECK(strcmp(page_pos_text(), "25/26") == 0, "max2frames pos: CONTROLS is 25/26 (got %s)", page_pos_text());
        CHECK(page_cycle_total() == 26, "wf13 pos: the cycle totals 26 pages (BREAKS added)");
        controls_active = 0;

        /* MAIN -> left -> CONTROLS: the turn is consumed, the
         * firmware is sent to GLOBAL, and hooks_poll opens
         * CONTROLS once it has landed there. */
        stub_page = 0;
        memset(enc_acc, 0, sizeof enc_acc);
        CHECK(hostpage_select_enc(-1) == 1 && wrap_pending_controls == 1 && controls_active == 0,
              "v29d wrap: MAIN left is consumed and arms the wrap");
        CHECK(plat_enc(E_SELECT) == 16, "v29d wrap: MAIN left injects the 16 turns to GLOBAL");
        stub_page = 16;   /* the app consumed them */
        hooks_poll();
        CHECK(controls_active == 1 && wrap_pending_controls == 0,
              "v29d wrap: landing on GLOBAL opens CONTROLS");

        /* CONTROLS -> right -> MAIN. */
        memset(enc_acc, 0, sizeof enc_acc);
        CHECK(hostpage_select_enc(+1) == 1 && controls_active == 0,
              "v29d wrap: CONTROLS right closes CONTROLS");
        CHECK(plat_enc(E_SELECT) == -16, "v29d wrap: CONTROLS right injects the 16 turns back to MAIN");

        /* the full loop: 24 SELECT rights from MAIN return to
         * MAIN, visiting every position exactly once (max2frames:
         * the loop is 24 — the HOOKS page is out). Unconsumed
         * turns step the stub firmware page (page_go); consumed
         * wrap turns are drained from the encoder accumulator and
         * applied to it. */
        {
            int seen[26] = { 0 };
            int pos_ok = 1;
            stub_page = 0;
            vis_active = hooks_active = calib_active = macro_active = 0;
            dice_active = genre_active = controls_active = tess_active = scope_active = breaks_active = 0;
            for (int step = 0; step < 26; step++) {
                int idx = controls_active ? 25 : breaks_active ? 24 : scope_active ? 23 : tess_active ? 22 : genre_active ? 21 : dice_active ? 20 :
                          macro_active ? 19 : calib_active ? 18 :
                          vis_active ? 17 : stub_page;
                if (idx != step) pos_ok = 0;
                seen[idx]++;
                if (!hostpage_select_enc(+1)) {
                    if (stub_page < 16) stub_page++;
                } else {
                    int e = (int)plat_enc(E_SELECT);
                    if (e) { stub_page += e; if (stub_page < 0) stub_page = 0; if (stub_page > 16) stub_page = 16; }
                }
                hooks_poll();
            }
            CHECK(pos_ok, "wf13 wrap: 26 rights visit positions 0..25 in order");
            int all_once = 1;
            for (int i = 0; i < 26; i++) if (seen[i] != 1) all_once = 0;
            CHECK(all_once, "wf13 wrap: every position visited exactly once");
            CHECK(stub_page == 0 && !vis_active && !hooks_active && !calib_active && !macro_active &&
                  !dice_active && !genre_active && !controls_active && !tess_active && !scope_active && !breaks_active,
                  "wf13 wrap: 26 rights return to MAIN");
        }

        /* the GLOBAL flippers: on GLOBAL, L1/R1 cycle the MACRO
         * engine (the shared state, in step with the MACRO page);
         * anywhere else they keep their jobs. */
        stub_page = 16;
        {
            int e0 = macro_p[MACRO_P_ENGINE];
            CHECK(global_engine_enc(+1) == 1 && macro_p[MACRO_P_ENGINE] == (e0 + 1) % MACRO_NENGINES,
                  "v29d global: R1 on GLOBAL cycles the MACRO engine");
            CHECK(global_engine_enc(-1) == 1 && macro_p[MACRO_P_ENGINE] == e0,
                  "v29d global: L1 on GLOBAL cycles it back");
            for (int i = 0; i < MACRO_NENGINES; i++) global_engine_enc(+1);
            CHECK(macro_p[MACRO_P_ENGINE] == e0, "v29d global: the engine wraps through the whole selectable set");
            stub_page = 0;
            CHECK(global_engine_enc(+1) == 0 && macro_p[MACRO_P_ENGINE] == e0,
                  "v29d global: off GLOBAL the flippers keep their ALGO job");
            stub_page = 16; hooks_active = 1;
            CHECK(global_engine_enc(+1) == 0, "v29d global: on HOOKS the voice keeps the flippers");
            hooks_active = 0;
        }

        /* CONTROLS scrolling: consumed only on the page, clamped
         * at both ends. */
        controls_open();
        CHECK(controls_active == 1 && controls_scroll == 0, "v29d controls: opens at the top");
        CHECK(controls_scroll_enc(+1) == 1 && controls_scroll == 3, "v29d controls: D-pad down scrolls (v36: three lines a press)");
        for (int i = 0; i < 200; i++) controls_scroll_enc(+1);
        CHECK(controls_scroll == controls_scroll_max(), "v29d controls: scroll clamps at the end");
        for (int i = 0; i < 200; i++) controls_scroll_enc(-1);
        CHECK(controls_scroll == 0, "v29d controls: scroll clamps at the top");
        controls_close();
        CHECK(controls_scroll_enc(+1) == 0, "v29d controls: U/D falls through off the page");
        stub_page = 16;
    }

    /* --- v29e: CYCLE (the VIS idle auto-cycle gate), the unified
     * lower knob strip, DICE SIDES, and the DANCER's two new
     * glitch layers (RGB SPLIT, DATAMOSH SMEAR). --- */
    {
        /* CYCLE: on by default; B on the VIS page toggles it
         * through the real ev_key path; B anywhere else does not. */
        vis_cycle = 1;
        CHECK(vis_cycle_on() == 1, "v29e cycle: on by default (v29d behaviour)");
        vis_active = 1; hooks_active = 0; calib_active = 0; macro_active = 0;
        dice_active = 0; genre_active = 0; controls_active = 0;
        ev_key(BTN_EAST, 1); ev_key(BTN_EAST, 0);
        CHECK(vis_cycle_on() == 0, "v29e cycle: B on the VIS page turns CYCLE off");
        ev_key(BTN_EAST, 1); ev_key(BTN_EAST, 0);
        CHECK(vis_cycle_on() == 1, "v29e cycle: B on the VIS page turns CYCLE back on");
        vis_active = 0;
        ev_key(BTN_EAST, 1); ev_key(BTN_EAST, 0);
        CHECK(vis_cycle_on() == 1, "v29e cycle: B off the VIS page leaves CYCLE alone");

        /* Idle semantics: CYCLE off holds the picture across any
         * number of cycle ticks; B steps by hand without waking
         * in both states (and resets the cycle timer, like A);
         * CYCLE on resumes the v29d auto-cycle; A is unchanged;
         * any other input still wakes. */
        idle_timeout_set_idx(1);   /* 30 s */
        vis_active = 0; hooks_active = 0; stub_page = 0;
        hook_sel = HOOK_OFF; vis_mode = VIS_DANCER;
        vis_cycle = 0;
        idle_active = 0; now_ms = 0; idle_last_input_ms = 0;
        now_ms = 30000; idle_poll(now_ms);
        CHECK(idle_active && vis_active, "v29e cycle: the saver still enters with CYCLE off");
        int cm0 = vis_mode;
        now_ms = 60000; idle_poll(now_ms);
        CHECK(vis_mode == cm0, "v29e cycle: CYCLE off — no auto-cycle at +30 s");
        now_ms = 3600000; idle_poll(now_ms);
        CHECK(vis_mode == cm0 && idle_active, "v29e cycle: CYCLE off — the picture holds indefinitely");
        CHECK(idle_on_input(BTN_EAST, 1) == 1, "v29e cycle: B is consumed while idle (CYCLE off)");
        CHECK(idle_active && vis_mode != cm0, "v29e cycle: B steps without waking (CYCLE off)");
        int cm1 = vis_mode;
        vis_cycle = 1;   /* toggled back on from the VIS page, in spirit */
        now_ms = 3629999; idle_poll(now_ms);
        CHECK(vis_mode == cm1, "v29e cycle: the B step reset the cycle timer (no jump at +29.999 s)");
        now_ms = 3630000; idle_poll(now_ms);
        CHECK(vis_mode != cm1, "v29e cycle: CYCLE on — the auto-cycle resumes 30 s after the step");
        int cm2 = vis_mode;
        CHECK(idle_on_input(BTN_EAST, 1) == 1, "v29e cycle: B is consumed while idle (CYCLE on)");
        CHECK(idle_active && vis_mode != cm2, "v29e cycle: B steps without waking (CYCLE on)");
        int cm3 = vis_mode;
        CHECK(idle_on_input(BTN_SOUTH, 1) == 1, "v29e cycle: A is still consumed while idle");
        CHECK(idle_active && vis_mode == cm3, "wf12 s8: A pulses without stepping (its old cycle job moved to D-pad/B)");
        CHECK(idle_on_input(BTN_DPAD_UP, 1) == 1, "v29e cycle: another key is consumed as the wake");
        CHECK(!idle_active, "v29e cycle: another key still wakes the saver");
        vis_cycle = 1;

        /* Persistence + migration: a v29d store3 (idx + zeroed
         * reserved bytes) loads with the timeout intact and CYCLE
         * defaulting ON; CYCLE off then round-trips. */
        {
            char dir[] = "/tmp/v29ecycleXXXXXX";
            CHECK(mkdtemp(dir) != NULL, "v29e cycle: mkdtemp");
            snprintf(store_dir, sizeof store_dir, "%s", dir);
            char p3[600];
            snprintf(p3, sizeof p3, "%s/warp.store3", dir);
            uint8_t rec[4] = { 4, 0, 0, 0 };   /* v29d: idx 4 (5 min), reserved zeros */
            CHECK(write_file(p3, rec, sizeof rec) == 0, "v29e cycle: v29d store3 written");
            idle_timeout_idx = 2; vis_cycle = 0;   /* poison both */
            idle_timeout_boot();
            CHECK(idle_timeout_idx_now() == 4, "v29e cycle: v29d store migrates — timeout intact (idx %d)", idle_timeout_idx_now());
            CHECK(vis_cycle_on() == 1, "v29e cycle: v29d store migrates — CYCLE defaults ON");
            vis_cycle_toggle();   /* off, and saved */
            CHECK(vis_cycle_on() == 0, "v29e cycle: the toggle turns CYCLE off");
            idle_timeout_idx = 2; vis_cycle = 1;   /* simulate a fresh boot */
            idle_timeout_boot();
            CHECK(vis_cycle_on() == 0 && idle_timeout_idx_now() == 4,
                  "v29e cycle: CYCLE off persists through warp.store3 (cycle %d, idx %d)", vis_cycle_on(), idle_timeout_idx_now());
            vis_cycle_toggle();   /* restore on */
            snprintf(store_dir, sizeof store_dir, ".");
            char rm[640];
            snprintf(rm, sizeof rm, "rm -rf %s", dir);
            (void)!system(rm);
        }
        idle_timeout_set_idx(2);

        /* The unified strip: every host page renders it — all
         * four name cells non-blank at the firmware geometry, the
         * selected knob's name in red; VIS adds the CYCLE cell. */
        knob_sel = 0; idle_active = 0; stub_page = 16;
        vis_active = 1; vis_mode = VIS_DANCER;
        memset(frame640, 0, sizeof frame640); render_vis();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(1) > 0 && strip_cell_px(2) > 0 && strip_cell_px(3) > 0,
              "v29e strip: VIS renders all four knob cells");
        CHECK(strip_red_px() > 0, "v29e strip: VIS shows the selected knob in the focus colour (DSv1 amber)");
        {
            int cyc = 0;
            for (int y = 390; y <= 405; y++)
                for (int x = 486; x < 600; x++)
                    if (frame640[y * 640 + x] != 0) cyc++;
            CHECK(cyc > 0, "v29e strip: VIS carries the CYCLE cell");
        }
        vis_active = 0;
        genre_active = 1;
        memset(frame640, 0, sizeof frame640); render_genre();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(3) > 0 && strip_red_px() > 0, "max2frames strip: GENRE renders the strip (the HOOKS page's strip check, reseated)");
        genre_active = 0;
        calib_active = 1;
        memset(frame640, 0, sizeof frame640); render_calib();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(3) > 0 && strip_red_px() > 0, "v29e strip: CALIB renders the strip");
        calib_active = 0;
        macro_active = 1;
        memset(frame640, 0, sizeof frame640); render_macro();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(3) > 0 && strip_red_px() > 0, "v29e strip: MACRO renders the strip (param window)");
        macro_active = 0;
        dice_active = 1; dice_sides_idx = 1;
        memset(frame640, 0, sizeof frame640); render_dice();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(3) > 0 && strip_red_px() > 0, "v29e strip: DICE renders the strip (SIDES in K1)");
        dice_active = 0;
        genre_active = 1; genre_sel = GENRE_OFF;
        memset(frame640, 0, sizeof frame640); render_genre();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(3) > 0 && strip_red_px() > 0, "v29e strip: GENRE renders the strip");
        genre_active = 0;
        controls_active = 1; controls_scroll = 0;
        memset(frame640, 0, sizeof frame640); render_controls();
        CHECK(strip_cell_px(0) > 0 && strip_cell_px(3) > 0 && strip_red_px() > 0, "v29e strip: CONTROLS renders the strip");
        controls_active = 0;

        /* DICE SIDES: the cycle wraps through the whole set; the
         * adjust only fires on DICE with K1 selected; the strip
         * cell names it. */
        dice_sides_idx = 1;
        CHECK(dice_sides_now() == 6, "v29e sides: default 6 (the cube)");
        dice_active = 1; knob_sel = 0;
        CHECK(dice_sides_adjust(+1) == 1 && dice_sides_now() == 8, "v29e sides: 6 -> 8");
        CHECK(dice_sides_adjust(+1) == 1 && dice_sides_now() == 12, "v29e sides: 8 -> 12");
        CHECK(dice_sides_adjust(+1) == 1 && dice_sides_now() == 20, "v29e sides: 12 -> 20");
        CHECK(dice_sides_adjust(+1) == 1 && dice_sides_now() == 4, "v29e sides: 20 wraps -> 4");
        CHECK(dice_sides_adjust(+1) == 1 && dice_sides_now() == 6, "v29e sides: 4 -> 6");
        CHECK(dice_sides_adjust(-1) == 1 && dice_sides_now() == 4, "v29e sides: 6 steps down -> 4");
        dice_sides_set_idx(1);
        knob_sel = 1;
        CHECK(dice_sides_adjust(+1) == 0 && dice_sides_now() == 6, "v29e sides: the stick only sets SIDES with K1 selected");
        knob_sel = 0; dice_active = 0;
        CHECK(dice_sides_adjust(+1) == 0 && dice_sides_now() == 6, "v29e sides: the stick only sets SIDES on the DICE page");
        {
            const char *nm = NULL; char val[16]; int sel = 0;
            dice_active = 1;
            CHECK(host_strip_cell(0, &nm, val, sizeof val, &sel) == 1 && nm && strcmp(nm, "SIDES") == 0 && strcmp(val, "6") == 0,
                  "v29e sides: the strip's K1 cell on DICE is SIDES 6 (got %s %s)", nm ? nm : "?", val);
            dice_active = 0;
            nm = NULL;
            CHECK(host_strip_cell(0, &nm, val, sizeof val, &sel) == 0, "v29e sides: off DICE/MACRO the strip cell is the standard knob");
        }

        /* SIDES persistence: store4 round-trip; no store4 (a
         * v29d install) boots at 6; a corrupt record is rejected. */
        {
            char dir[] = "/tmp/v29esidesXXXXXX";
            CHECK(mkdtemp(dir) != NULL, "v29e sides: mkdtemp");
            snprintf(store_dir, sizeof store_dir, "%s", dir);
            dice_sides_idx = 1;   /* the fresh-process default */
            dice_sides_boot();
            CHECK(dice_sides_now() == 6, "v29e sides: no store4 -> boots at 6 (v29d migration)");
            dice_sides_set_idx(3);   /* 12, saved */
            char p4[600];
            snprintf(p4, sizeof p4, "%s/warp.store4", dir);
            CHECK(access(p4, F_OK) == 0, "v29e sides: setting SIDES writes warp.store4");
            dice_sides_idx = 1;   /* simulate a fresh boot */
            dice_sides_boot();
            CHECK(dice_sides_now() == 12, "v29e sides: 12 persists through warp.store4 (got %d)", dice_sides_now());
            uint8_t bad[4] = { 9, 0, 0, 0 };
            CHECK(write_file(p4, bad, sizeof bad) == 0, "v29e sides: corrupt store4 written");
            dice_sides_idx = 1;
            dice_sides_boot();
            CHECK(dice_sides_now() == 6, "v29e sides: an out-of-range store4 is rejected (boots at 6)");
            dice_sides_idx = 1;
            snprintf(store_dir, sizeof store_dir, ".");
            char rm[640];
            snprintf(rm, sizeof rm, "rm -rf %s", dir);
            (void)!system(rm);
        }

        /* Every solid settles on every face, at the same settle
         * alignment as the cube; the landed face seeds the stream
         * reproducibly per count. (Default 6 behaviour is the
         * v24-p1/v28 blocks above — this adds the other solids
         * and the dispatch.) */
        {
            float expect = dice_settle_align_expected();
            float expect_poly = dice_settle_align_expected_poly();
            for (int si = 0; si < DICE_SIDES_N; si++) {
                dice_sides_idx = si;
                int n = dice_sides_now();
                float expct = (n == 6) ? expect : expect_poly;   /* the polyhedra settle flatter (see dice_target_mat_poly) */
                for (int face = 1; face <= n; face++) {
                    dice_roll(face);
                    int settled = 0;
                    for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; }
                    float align = 0.0f;
                    int top = dice_top_face_cur(&align);
                    CHECK(settled && top == face, "v29e dice: d%d face %d settles on itself (top %d)", n, face, top);
                    CHECK(fabsf(align - expct) < 0.01f, "v29e dice: d%d face %d alignment %.3f (expected %.3f)", n, face, align, expct);
                }
                /* the stream: the same face twice reproduces the
                 * full re-roll (genre, engine, seed). */
                int f = n;   /* the top face of this solid */
                int ga, ea, sa, gb, eb, sb;
                macro_roll_face(f);
                { int settled = 0; for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; } }
                ga = genre_sel; ea = macro_last_sub; sa = (int)stub_dice_seed;
                macro_roll_face(f);
                { int settled = 0; for (int t = 0; t < 300 && !settled; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) settled = 1; } }
                gb = genre_sel; eb = macro_last_sub; sb = (int)stub_dice_seed;
                CHECK(ga == gb && ea == eb && sa == sb, "v29e dice: d%d face %d seeds the stream reproducibly (genre %d/%d engine %d/%d seed %d/%d)", n, f, ga, gb, ea, eb, sa, sb);
                CHECK(ga >= 1 && ga <= 60, "v29e dice: d%d face %d picks a genre in 1..60 (got %d)", n, f, ga);
            }
            /* invalid faces clamp / randomise into range. */
            dice_sides_idx = 0;   /* d4 */
            macro_roll_face(99);
            CHECK(dice_target == 4, "v29e dice: roll:99 on a d4 clamps to 4 (got %d)", dice_target);
            dice_roll(0);
            CHECK(dice_target >= 1 && dice_target <= 4, "v29e dice: an out-of-range roll lands in 1..4 (got %d)", dice_target);
            dice_sides_idx = 1;   /* restore the cube */
        }

        /* The DANCER's new layers: RGB SPLIT follows the bass;
         * the SMEAR arms on fast centroid travel only. */
        {
            for (int i = 0; i < 24; i++) vis_bar[i] = 0.0f;
            CHECK(vis_dancer_rgb_offset() == 0, "v29e dancer: RGB SPLIT closed with no bass");
            vis_bar[0] = vis_bar[1] = vis_bar[2] = vis_bar[3] = 0.5f;
            CHECK(vis_dancer_rgb_offset() == 5, "v29e dancer: RGB SPLIT at half bass is 5 px (got %d)", vis_dancer_rgb_offset());
            vis_bar[0] = vis_bar[1] = vis_bar[2] = vis_bar[3] = 1.0f;
            CHECK(vis_dancer_rgb_offset() == 11, "v29e dancer: RGB SPLIT at full bass is 11 px (got %d)", vis_dancer_rgb_offset());
            for (int i = 0; i < 24; i++) vis_bar[i] = 0.0f;

            int px[DFR_POINTS], py[DFR_POINTS];
            for (int i = 0; i < DFR_POINTS; i++) { px[i] = 100 + (i % 8) * 10; py[i] = 100 + (i / 8) * 10; }
            vis_dancer_smear_age = 0; vis_dancer_prev_cx = -1;
            vis_dancer_smear_update(px, py);
            CHECK(vis_dancer_smear_age == 0, "v29e dancer: SMEAR does not arm on the first frame");
            vis_dancer_smear_update(px, py);
            CHECK(vis_dancer_smear_age == 0, "v29e dancer: SMEAR does not arm when the figure is still");
            for (int i = 0; i < DFR_POINTS; i++) px[i] += 3;
            vis_dancer_smear_update(px, py);
            CHECK(vis_dancer_smear_age == 0, "v29e dancer: SMEAR does not arm on a slow move (3 px)");
            for (int i = 0; i < DFR_POINTS; i++) px[i] += 20;
            vis_dancer_smear_update(px, py);
            CHECK(vis_dancer_smear_age == VD_SMEAR_FRAMES, "v29e dancer: SMEAR arms on a fast move (20 px), %d frames", vis_dancer_smear_age);
            vis_dancer_smear_age = 0; vis_dancer_prev_cx = -1;
        }
    }


    /* --- v31: the DANCER cast joins the main line. Guest outline
     * data is sane (in the shared box, non-degenerate, morph-
     * coherent with an honest seam bound per figure) and the
     * rotation stages the right figures at the right
     * places/scales — including the MOON GUEST, who takes the
     * guest slot once in four cycles (cycle % 4 == 3), OUTLINE
     * only. v34: the rotation is 14 phrases and the cast gained
     * the new blood (ids 5..12, same data discipline — bounds
     * measured from the emitted headers, not wished). The cast's
     * internals are static to part_vis.c, so the tests drive it
     * through its probe hooks. Figure ids: 0 HER, 1 HER 2,
     * 2 HIM, 3 BEAVIS, 4 MOON, 5 DUET-L, 6 DUET-R, 7 PAIR-M,
     * 8 PAIR-F, 9 SOLO-F, 10 DJ, 11 PODIUM-L, 12 PODIUM-R
     * (part_vis.c's VDF_*). --- */
    {
        int vis_dancer_probe_loops(int fig, int li, const uint8_t **data, int *nfr);
        int vis_dancer_probe_fig(int fig, int *cx, int *h);
        int vis_dancer_probe_inst(int inst, int *x0, int *x1);
        void vis_dancer_probe_reset(void);
        static const struct { int fig; const char *tag; float maxstep, maxseam; } vd_tabs[13] = {
            { 0, "HER", 25.0f, 45.0f },   /* her shipped loop-0 seam measures 39.5 */
            { 1, "HER2", 25.0f, 30.0f },
            { 2, "HIM", 30.0f, 45.0f },
            { 3, "BEAVIS", 40.0f, 130.0f },
            { 4, "MOON", 25.0f, 30.0f },  /* traced seam measures 19.7 */
            { 5, "DUET-L", 25.0f, 45.0f },    /* v34: seams 29.4 / 31.5 */
            { 6, "DUET-R", 25.0f, 40.0f },    /* 25.6 / 29.7 */
            { 7, "PAIR-M", 25.0f, 32.0f },    /* 21.4 / 22.6 */
            { 8, "PAIR-F", 25.0f, 30.0f },    /* 11.0 / 20.9 */
            { 9, "SOLO-F", 25.0f, 42.0f },    /* 25.5 / 32.4 */
            { 10, "DJ", 25.0f, 60.0f },       /* torso: 33.4 / 49.9 */
            { 11, "PODIUM-L", 25.0f, 47.0f }, /* 14.9 / 26.6 / 37.1 */
            { 12, "PODIUM-R", 25.0f, 28.0f }, /* 18.0 / 11.8 */
        };
        for (int t = 0; t < 13; t++) {
            for (int li = 0; ; li++) {
                const uint8_t *d = NULL;
                int nf = 0;
                if (vis_dancer_probe_loops(vd_tabs[t].fig, li, &d, &nf) < 0) break;
                int inok = 1, degen = 0;
                float step_sum = 0.0f, seam = 0.0f;
                for (int k = 0; k < nf; k++) {
                    int x0 = 999, x1 = -1, y0 = 999, y1 = -1;
                    for (int p = 0; p < 64; p++) {
                        int y = d[(k * 64 + p) * 2], x = d[(k * 64 + p) * 2 + 1];
                        if (y >= 256 || x >= 208) inok = 0;
                        if (x < x0) x0 = x; if (x > x1) x1 = x;
                        if (y < y0) y0 = y; if (y > y1) y1 = y;
                    }
                    if (x1 - x0 < 12 || y1 - y0 < 150) degen = 1;
                    int k2 = (k + 1) % nf;
                    float sm = 0.0f;
                    for (int p = 0; p < 64; p++) {
                        float dx = (float)d[(k2 * 64 + p) * 2 + 1] - (float)d[(k * 64 + p) * 2 + 1];
                        float dy = (float)d[(k2 * 64 + p) * 2] - (float)d[(k * 64 + p) * 2];
                        sm += sqrtf(dx * dx + dy * dy);
                    }
                    if (k + 1 < nf) step_sum += sm / 64.0f; else seam = sm / 64.0f;
                }
                CHECK(inok, "v31 cast: %s loop %d stays in the 208x256 box", vd_tabs[t].tag, li);
                CHECK(!degen, "v31 cast: %s loop %d frames are non-degenerate", vd_tabs[t].tag, li);
                CHECK(step_sum / (float)(nf - 1) < vd_tabs[t].maxstep,
                      "v31 cast: %s loop %d morph-coherent (mean step %.1f)", vd_tabs[t].tag, li, step_sum / (float)(nf - 1));
                CHECK(seam < vd_tabs[t].maxseam, "v31 cast: %s loop %d seam bounded (%.1f)", vd_tabs[t].tag, li, seam);
            }
        }
    }
    {
        /* rotation: reset the cast's stage record, render one frame
         * inside the phrase, see who is on stage. */
        int vis_dancer_probe_fig(int fig, int *cx, int *h);
        int vis_dancer_probe_inst(int inst, int *x0, int *x1);
        void vis_dancer_probe_reset(void);
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            pcm[2 * i] = (int16_t)(20000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i + 1] = (int16_t)(20000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
        }
        for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
        stub_page = 16;
        vis_active = 1;
        vis_mode = VIS_DANCER;
        int him_solo_h = 0, cx_her = 0, cx_him = 0, h_tmp = 0;
#define VD_STAGE(phrase) do { \
            vis_dancer_probe_reset(); \
            stub_tick = (uint32_t)((phrase) * 384 + 48); \
            memset(frame640, 0, sizeof frame640); \
            render_vis(); \
        } while (0)
        VD_STAGE(0);
        CHECK(vis_dancer_probe_fig(0, NULL, NULL) && !vis_dancer_probe_fig(2, NULL, NULL)
              && !vis_dancer_probe_fig(1, NULL, NULL) && !vis_dancer_probe_fig(3, NULL, NULL),
              "v31 cast: phrase 0 is HER solo");
        VD_STAGE(1);
        CHECK(vis_dancer_probe_fig(2, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(1, NULL, NULL) && !vis_dancer_probe_fig(3, NULL, NULL),
              "v31 cast: phrase 1 is HIM solo");
        vis_dancer_probe_fig(2, NULL, &him_solo_h);
        VD_STAGE(2);
        CHECK(vis_dancer_probe_fig(1, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(2, NULL, NULL) && !vis_dancer_probe_fig(3, NULL, NULL),
              "v31 cast: phrase 2 is HER 2 solo");
        VD_STAGE(3);
        CHECK(vis_dancer_probe_fig(0, NULL, NULL) && vis_dancer_probe_fig(2, NULL, NULL)
              && !vis_dancer_probe_fig(1, NULL, NULL) && !vis_dancer_probe_fig(3, NULL, NULL),
              "v31 cast: phrase 3 is DUET A (HER + HIM)");
        vis_dancer_probe_fig(0, &cx_her, NULL);
        vis_dancer_probe_fig(2, &cx_him, NULL);
        CHECK(cx_her < cx_him, "v31 cast: duet A — HER stage-left of HIM (%d < %d)", cx_her, cx_him);
        VD_STAGE(4);
        CHECK(vis_dancer_probe_fig(3, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(2, NULL, NULL) && !vis_dancer_probe_fig(1, NULL, NULL)
              && !vis_dancer_probe_fig(4, NULL, NULL),
              "v31 cast: phrase 4 is the guest solo (not the moon guest)");
        VD_STAGE(6);
        CHECK(vis_dancer_probe_fig(1, NULL, NULL) && vis_dancer_probe_fig(2, NULL, NULL)
              && !vis_dancer_probe_fig(0, NULL, NULL) && !vis_dancer_probe_fig(3, NULL, NULL),
              "v31 cast: phrase 6 is DUET B (HER 2 + HIM)");
        VD_STAGE(8);
        CHECK(vis_dancer_probe_fig(0, NULL, NULL) && vis_dancer_probe_fig(1, NULL, NULL)
              && vis_dancer_probe_fig(2, NULL, NULL) && !vis_dancer_probe_fig(3, NULL, NULL),
              "v31 cast: phrase 8 is the ENSEMBLE (HER + HER 2 + HIM)");
        {
            int hs[3], mn, mx;
            vis_dancer_probe_fig(0, NULL, &hs[0]);
            vis_dancer_probe_fig(1, NULL, &hs[1]);
            vis_dancer_probe_fig(2, NULL, &hs[2]);
            mn = mx = hs[0];
            for (int q = 1; q < 3; q++) { if (hs[q] < mn) mn = hs[q]; if (hs[q] > mx) mx = hs[q]; }
            CHECK(mx > mn * 7 / 5 && hs[0] != hs[1] && hs[1] != hs[2] && hs[0] != hs[2],
                  "v31 cast: ensemble figures at differing scales (heights %d/%d/%d)", hs[0], hs[1], hs[2]);
        }
        VD_STAGE(9);
        CHECK(vis_dancer_probe_fig(0, NULL, NULL) && !vis_dancer_probe_fig(2, NULL, NULL),
              "v31 cast: phrase 9 (cycle 0) is the HER chorus");
        {
            int a0 = 0, a1 = 0, b0 = 0, b1 = 0;
            CHECK(vis_dancer_probe_inst(0, &a0, &a1) && vis_dancer_probe_inst(4, &b0, &b1),
                  "v31 cast: chorus stages five instances");
            CHECK(a0 < 170 && b1 > 470, "v31 cast: chorus spans the stage (outer clones %d..%d, %d..%d)", a0, a1, b0, b1);
        }
        VD_STAGE(5);
        CHECK(vis_dancer_probe_fig(5, NULL, NULL) && vis_dancer_probe_fig(6, NULL, NULL)
              && !vis_dancer_probe_fig(0, NULL, NULL) && !vis_dancer_probe_fig(2, NULL, NULL)
              && !vis_dancer_probe_fig(1, NULL, NULL),
              "v34 cast: phrase 5 is the SILHOUETTE DUET (DUET-L + DUET-R)");
        {
            int cx_l = 0, cx_r = 0;
            vis_dancer_probe_fig(5, &cx_l, NULL);
            vis_dancer_probe_fig(6, &cx_r, NULL);
            CHECK(cx_l < cx_r, "v34 cast: silhouette duet — L stage-left of R (%d < %d)", cx_l, cx_r);
        }
        VD_STAGE(10);
        CHECK(vis_dancer_probe_fig(9, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(2, NULL, NULL),
              "v34 cast: phrase 10 is SOLO-F's featured solo");
        VD_STAGE(11);
        CHECK(vis_dancer_probe_fig(7, NULL, NULL) && vis_dancer_probe_fig(8, NULL, NULL)
              && !vis_dancer_probe_fig(0, NULL, NULL) && !vis_dancer_probe_fig(2, NULL, NULL),
              "v34 cast: phrase 11 is the PAIR DUET");
        {
            int hm = 0, hf = 0;
            vis_dancer_probe_fig(7, NULL, &hm);
            vis_dancer_probe_fig(8, NULL, &hf);
            CHECK(hf < hm && hf > hm * 2 / 3,
                  "v34 cast: pair duet keeps her at ~0.85x his height (%d vs %d)", hf, hm);
        }
        VD_STAGE(12);
        CHECK(vis_dancer_probe_fig(1, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(2, NULL, NULL),
              "v34 cast: phrase 12 is HER 2's second solo (moved from slot 5)");
        VD_STAGE(13);
        CHECK(vis_dancer_probe_fig(0, NULL, NULL) && !vis_dancer_probe_fig(2, NULL, NULL)
              && !vis_dancer_probe_fig(1, NULL, NULL),
              "v34 cast: phrase 13 is HER's bookend solo");
        VD_STAGE(31);
        CHECK(vis_dancer_probe_fig(2, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL),
              "v34 cast: phrase 31 (slot 9, cycle 1) is the HIM zoom solo (WF11: 22-phrase map; phrase 31's beat window carries the zoom growth)");
        vis_dancer_probe_fig(2, NULL, &h_tmp);
        CHECK(h_tmp > him_solo_h * 9 / 8,
              "v34 cast: zoom soloist grows across the phrase (%d vs solo %d)", h_tmp, him_solo_h);
        VD_STAGE(48);
        CHECK(vis_dancer_probe_fig(3, NULL, NULL) && !vis_dancer_probe_fig(4, NULL, NULL),
              "v34 cast: phrase 48 (cycle 2) guest slot is the regular guest (WF11 22-phrase map)");
        VD_STAGE(70);
        CHECK(vis_dancer_probe_fig(4, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(1, NULL, NULL) && !vis_dancer_probe_fig(2, NULL, NULL)
              && !vis_dancer_probe_fig(3, NULL, NULL),
              "v34 cast: phrase 70 (cycle 3) guest slot is the MOON GUEST's occasional turn (WF11 22-phrase map)");
        VD_STAGE(92);
        CHECK(vis_dancer_probe_fig(3, NULL, NULL) && !vis_dancer_probe_fig(4, NULL, NULL),
              "v34 cast: phrase 92 (cycle 4) guest slot is the regular guest again (WF11 22-phrase map)");
        /* v36: phrase 14 is THE STAGE — the CLUB trio (DJ + both
         * podiums) staged in the DANCER rotation, no soloist. */
        VD_STAGE(14);
        CHECK(vis_dancer_probe_fig(10, NULL, NULL) && vis_dancer_probe_fig(11, NULL, NULL)
              && vis_dancer_probe_fig(12, NULL, NULL) && !vis_dancer_probe_fig(0, NULL, NULL)
              && !vis_dancer_probe_fig(2, NULL, NULL),
              "v36 cast: phrase 14 is THE STAGE (DJ + podium dancers, no soloist)");
        {
            int hdj = 0, hpdl = 0;
            vis_dancer_probe_fig(10, NULL, &hdj);
            vis_dancer_probe_fig(11, NULL, &hpdl);
            CHECK(hdj > hpdl,
                  "v36 cast: on THE STAGE the DJ stands taller than the podium dancers (%d vs %d)", hdj, hpdl);
        }
#undef VD_STAGE
        vis_active = 0;
        vis_mode = 0;
    }

    /* --- v30: per-track engines + GLOBAL K3 PERFORMANCE ---
     * The stub TU covers the host-side pieces: the fifth knob's
     * selection cycle, the engine sets' sizes/clamps/names, and
     * the glue rendering real bank voices into trk_buf. The
     * engine-side behaviour (all-CORE identity, the crossfade,
     * genre/dice isolation, the shed steering) is proven by the
     * headless runs of the real binary (proof-v30). */
    {
        /* the knob selection wraps over the page's count */
        stub_knob_count = 5;
        knob_sel = 0;
        knob_select_next(); CHECK(knob_sel == 1, "v30 knobs: K5 count, next -> K2");
        knob_select_next(); knob_select_next(); knob_select_next();
        CHECK(knob_sel == 4, "v30 knobs: next x3 -> K5 (ENGINE)");
        knob_select_next();
        CHECK(knob_sel == 0, "v30 knobs: K5 wraps round to K1");
        knob_select_prev();
        CHECK(knob_sel == 4, "v30 knobs: prev from K1 wraps to K5");
        stub_knob_count = 4;
        knob_select_log();
        CHECK(knob_sel == 0, "v30 knobs: on a 4-knob page a stale K5 selection clamps to K1");
        knob_select_next(); knob_select_next(); knob_select_next();
        CHECK(knob_sel == 3, "v30 knobs: 4-count next x3 -> K4");
        knob_select_next();
        CHECK(knob_sel == 0, "v30 knobs: 4-count wraps K4 -> K1");
        knob_sel = 0;

        /* --- v36: the K5 selection regression. v35 shipped two
         * breaks the v30 tests could not see (they stub the count):
         * the real r36s_knob_count stopped at PG_LINE (K5 dead on
         * LINE SEQ / LINE B / LINE BS), and the strip window never
         * followed the selection. The real count is guarded in
         * build.sh (a grep gate on unity_r36s.c) and proven end to
         * end by the evdev rig on the built binary; what this TU
         * CAN prove is the chain this TU owns: with a 5-knob page,
         * R2 stepping reaches K5, and every selection change is
         * PUSHED to the unity layer (r36s_note_knob_sel) so the
         * window can follow it — the push the v35 host never made. */
        {
            stub_knob_count = 5;
            stub_knob_sel_shadow = -1; stub_knob_sel_pushes = 0;
            knob_sel = 0;
            knob_select_log();
            CHECK(stub_knob_sel_shadow == 0 && stub_knob_sel_pushes == 1,
                  "v36 k5: the selection is pushed to the unity layer (K1)");
            knob_select_next(); knob_select_next(); knob_select_next(); knob_select_next();
            CHECK(knob_sel == 4, "v36 k5: R2 x4 from K1 reaches K5 on a 5-knob page");
            CHECK(stub_knob_sel_shadow == 4, "v36 k5: the push carries K5 — the window can follow the selection");
            CHECK(stub_knob_sel_pushes == 5, "v36 k5: every selection change pushes (5 for 5)");
            knob_select_prev();
            CHECK(knob_sel == 3 && stub_knob_sel_shadow == 3, "v36 k5: L2 steps back and pushes K4");
            stub_knob_count = 4;
            knob_sel = 0;
        }

        /* the engine list: v31's ONE unified list — sizes, clamps,
         * wrap, names (CORE at 0), identical on every track */
        {
            int p, ok = 1;
            for (p = 0; p < NPART; p++)
                if (ps_track_nengines(p) != 46) ok = 0;
            CHECK(ok, "max2 engines: every track has 46 (CORE + the full bank of 45)");
            ok = 1;
            for (p = 0; p < NPART; p++)
                if (strcmp(ps_track_engine_name(p, 7), "STRING MACHINE") ||
                    strcmp(ps_track_engine_name(p, 16), "SPEECH") ||
                    strcmp(ps_track_engine_name(p, 22), "BASS DRUM") ||
                    strcmp(ps_track_engine_name(p, 24), "HI-HAT"))
                    ok = 0;
            CHECK(ok, "v31 engines: the list is identical on every track");
        }
        ps_track_engine(PART_KICK, 99);
        CHECK(ps_track_engine_now(PART_KICK) == 45, "wf13 engines: KICK clamps at BREAKS (45) (wf13: appended)");
        ps_track_engine(PART_PERC, -1);
        CHECK(ps_track_engine_now(PART_PERC) == 0, "v31 engines: PERC clamps at CORE");
        ps_track_engine(PART_BASS, 35);
        CHECK(ps_track_engine_now(PART_BASS) == 35, "v35 engines: BASS reaches FORMANT (35)");
        /* the K5 wrap at the unified count (app.c's turn arithmetic:
         * (now + 1) % nengines, and (now - 1) wrapped positive) */
        {
            int n = ps_track_nengines(PART_KICK), v;
            v = (45 + 1) % n;
            CHECK(v == 0, "wf13 engines: K5 wraps 45 -> CORE at the unified count");
            v = (0 - 1) % n; if (v < 0) v += n;
            CHECK(v == 45, "wf13 engines: K5 wraps CORE -> 45 backwards (wf13)");
        }
        CHECK(!strcmp(ps_track_engine_name(PART_KICK, 20), "STRING"), "v31 engines: KICK 20 is STRING (a melodic engine on the kick)");
        CHECK(!strcmp(ps_track_engine_name(PART_PERC, 15), "CHORD"), "v31 engines: PERC 15 is CHORD (a melodic engine on the perc)");
        CHECK(!strcmp(ps_track_engine_name(PART_KICK, 22), "BASS DRUM"), "v31 engines: KICK 22 is BASS DRUM");
        CHECK(!strcmp(ps_track_engine_name(PART_PERC, 18), "NOISE"), "v31 engines: PERC 18 is NOISE");
        CHECK(!strcmp(ps_track_engine_name(PART_LINE, 0), "CORE"), "v31 engines: index 0 is CORE");
        CHECK(!strcmp(ps_track_engine_name(PART_ATMOS, 3), "SIXOP BANK 0"), "v31 engines: 3 is SIXOP BANK 0 (never offered before v31)");
        CHECK(!strcmp(ps_track_engine_name(PART_KICK, 25), "DX9 DRUMS"), "v35 engines: 25 is DX9 DRUMS (the native kits join the bank)");
        CHECK(!strcmp(ps_track_engine_name(PART_PERC, 31), "ACID BASS"), "v35 engines: 31 is ACID BASS on PERC too (every voice on every track)");
        CHECK(!strcmp(ps_track_engine_name(PART_LINE, 35), "FORMANT"), "v35 engines: 35 is FORMANT");
        CHECK(!strcmp(ps_track_engine_name(PART_LINE, 36), "WOBBLE") &&
              !strcmp(ps_track_engine_name(PART_LINE, 37), "REESE") &&
              !strcmp(ps_track_engine_name(PART_LINE, 38), "COWBELL") &&
              !strcmp(ps_track_engine_name(PART_LINE, 39), "EP") &&
              !strcmp(ps_track_engine_name(PART_LINE, 40), "GUITAR") &&
              !strcmp(ps_track_engine_name(PART_LINE, 41), "HOOVER") &&
              !strcmp(ps_track_engine_name(PART_LINE, 42), "RIDE KIT"),
              "v39 engines: 36-42 are WOBBLE/REESE/COWBELL/EP/GUITAR/HOOVER/RIDE KIT");
        CHECK(!strcmp(ps_track_engine_name(PART_KICK, 43), "DJEMBE") &&
              !strcmp(ps_track_engine_name(PART_LINE, 43), "DJEMBE"),
              "max2 engines: 43 is DJEMBE on every track");
        ps_track_engine(PART_KICK, 0); ps_track_engine(PART_BASS, 0);

        /* PERFORMANCE: three settings, clamped, AUTO at boot */
        CHECK(ps_perf_now() == 1, "v30 perf: AUTO at boot");
        ps_perf(0); CHECK(ps_perf_now() == 0, "v30 perf: FULL is 0");
        ps_perf(2); CHECK(ps_perf_now() == 2, "v30 perf: ECONOMY is 2");
        ps_perf(7); CHECK(ps_perf_now() == 2, "v30 perf: clamps at ECONOMY");
        ps_perf(1);

        /* the glue: banked parts render into trk_buf; CORE parts
         * are never touched */
        {
            int p, i, b;
            float peak;
            trk_buf[PART_LINE][0][0] = 0.123f;
            stub_trk_snd_[PART_LINE] = 0;
            trk_prep(256);
            CHECK(trk_buf[PART_LINE][0][0] == 0.123f, "v31 glue: a CORE part's buffer is untouched");
            struct { int part, snd, note; float vel, minpeak; } cases[7] = {
                { PART_BASS, 3, 45, 0.9f, 0.02f },     /* SIXOP BANK 0 — never offered before v31 */
                { PART_KICK, 22, 36, 1.0f, 0.02f },    /* BASS DRUM */
                { PART_PERC, 23, 50, 0.9f, 0.02f },    /* SNARE */
                { PART_ATMOS, 21, 48, 0.55f, 0.005f }, /* MODAL */
                { PART_KICK, 20, 36, 1.0f, 0.005f },   /* STRING — a melodic engine on the kick */
                { PART_PERC, 15, 50, 0.9f, 0.005f },   /* CHORD — a melodic engine on the perc */
                { PART_EVENTS, 16, 60, 0.8f, 0.005f }, /* SPEECH — beyond the curated twelve */
            };
            for (p = 0; p < 7; p++) {
                stub_trk_snd_[cases[p].part] = cases[p].snd;
                trk_note_in(cases[p].part, cases[p].note, cases[p].vel);
                peak = 0.0f;
                for (b = 0; b < 40; b++) {
                    trk_prep(256);
                    for (i = 0; i < 256; i++) {
                        float a = trk_buf[cases[p].part][0][i];
                        if (a < 0) a = -a;
                        if (a > peak) peak = a;
                    }
                }
                CHECK(peak > cases[p].minpeak, "v31 glue: part %d on engine %d sounds (peak %.3f)", cases[p].part, cases[p].snd, peak);
                CHECK(trk_send[cases[p].part][0] == trk_buf[cases[p].part][0][0], "v31 glue: part %d's send follows its voice", cases[p].part);
                stub_trk_snd_[cases[p].part] = 0;
            }
            /* a strike taken while CORE is dropped (the voice
             * waits for the next strike after the engine engages,
             * as it does on the device). PART_LINE is the fresh
             * part here: its voice has never been created in this
             * run, so nothing can sound but the dropped strike —
             * a part whose voice already played (EVENTS above)
             * legitimately keeps its held note and gate, exactly
             * as the MACRO track's voices do. */
            trk_note_in(PART_LINE, 60, 0.8f);
            trk_prep(256);
            stub_trk_snd_[PART_LINE] = 1;
            trk_prep(256);   /* the engine loads */
            peak = 0.0f;
            for (b = 0; b < 10; b++) {
                trk_prep(256);
                for (i = 0; i < 256; i++) {
                    float a = trk_buf[PART_LINE][0][i];
                    if (a < 0) a = -a;
                    if (a > peak) peak = a;
                }
            }
            CHECK(peak < 0.005f, "v31 glue: no phantom strike from before the engine engaged (peak %.3f)", peak);
            trk_note_in(PART_LINE, 60, 0.8f);
            peak = 0.0f;
            for (b = 0; b < 40; b++) {
                trk_prep(256);
                for (i = 0; i < 256; i++) {
                    float a = trk_buf[PART_LINE][0][i];
                    if (a < 0) a = -a;
                    if (a > peak) peak = a;
                }
            }
            CHECK(peak > 0.005f, "v31 glue: a banked LINE voice sounds after its strike (peak %.3f)", peak);
            stub_trk_snd_[PART_EVENTS] = 0;
        }
        /* v35: the native engines sound — every one of dsp 24..34
         * renders on par at neutral params (the SAMPLER is the one
         * honest exception: with an empty bank it is silent, like a
         * sampler with no card). Then the bank itself: a tiny bank
         * on disk scans, classifies, and the SAMPLER speaks from
         * both roles (EVENTS one-shot, ATMOS bed). */
        {
            static float ob2[256], ab2[256];
            for (int dsp = 24; dsp <= 34; dsp++) {
                macro_voice_t *v = macro_voice_new();
                if (!v) { CHECK(0, "v35 native: voice alloc (dsp %d)", dsp); continue; }
                macro_voice_engine_raw(v, dsp);
                macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
                double ss = 0, peak = 0;
                long ns = 0;
                for (int b = 0; b < 430; b++) {
                    if (b % 8 == 0) {
                        int note = (dsp >= 30 && dsp != 33) ? 41 + (b / 8) % 12 : 36 + (b / 8) % 12;
                        macro_voice_note(v, (float)note, 0.9f);
                        macro_voice_trigger(v, 0);
                    }
                    macro_voice_render(v, ob2, ab2, 256);
                    if (b >= 30)
                        for (int i2 = 0; i2 < 256; i2++) {
                            double s = ob2[i2];
                            ss += s * s; ns++;
                            double a = s < 0 ? -s : s;
                            if (a > peak) peak = a;
                        }
                }
                double rms = sqrt(ss / (double)(ns ? ns : 1));
                if (dsp == 33)
                    CHECK(rms == 0.0, "v35 native: SAMPLER with an empty bank is silent (truthful)");
                else
                    CHECK(rms > 0.05 && peak < 1.6, "v35 native: dsp %d sounds on par (rms %.3f peak %.2f)", dsp, rms, peak);
                macro_voice_free(v);
            }
            /* max2: DJEMBE (dsp 42) sounds on par in every
             * register, and the stroke map is measurable in the
             * sound itself: BASS's dominant pitch (zero-crossing
             * rate) sits well below TONE's; SLAP's spectral
             * centroid (the dry noise crack) sits far above
             * TONE's; and an accent (vel 0.95) at the mid note
             * speaks SLAP, not TONE — its centroid jumps. */
            {
                double r_b, c_b, p_b, z_b, r_t, c_t, p_t, z_t;
                double r_s, c_s, p_s, z_s, r_a, c_a, p_a, z_a;
                test_djembe_measure(36.0f, 0.6f, &r_b, &c_b, &p_b, &z_b);
                test_djembe_measure(60.0f, 0.6f, &r_t, &c_t, &p_t, &z_t);
                test_djembe_measure(84.0f, 0.6f, &r_s, &c_s, &p_s, &z_s);
                test_djembe_measure(60.0f, 0.95f, &r_a, &c_a, &p_a, &z_a);
                CHECK(r_b > 0.03 && r_t > 0.03 && r_s > 0.03 && p_b < 1.6 && p_t < 1.6 && p_s < 1.6,
                      "max2 djembe: all three strokes sound on par (rms %.3f/%.3f/%.3f, peaks %.2f/%.2f/%.2f)",
                      r_b, r_t, r_s, p_b, p_t, p_s);
                CHECK(z_b < z_t * 0.6,
                      "max2 djembe: BASS's dominant pitch sits well below TONE's (zcr %.0f vs %.0f /s)",
                      z_b, z_t);
                CHECK(c_s > c_t * 3.0,
                      "max2 djembe: SLAP's crack sits far above TONE in the spectrum (%.0f vs %.0f Hz)",
                      c_s, c_t);
                CHECK(c_a > c_t * 1.3,
                      "max2 djembe: an accent at a mid note speaks SLAP (%.0f Hz vs tone %.0f Hz)",
                      c_a, c_t);
            }
            /* a tiny bank on disk: two one-shots (one is the sting)
             * in orations/, one bed in nasa/ */
            (void)!system("rm -rf /tmp/warp-test-samples");
            (void)!system("python3 -c \""
                "import wave,struct,math,os\n"
                "base='/tmp/warp-test-samples'\n"
                "for d in ('orations','nasa'): os.makedirs(base+'/'+d,exist_ok=True)\n"
                "def w(path,secs,freq):\n"
                "    f=wave.open(path,'wb'); f.setnchannels(1); f.setsampwidth(2); f.setframerate(44100)\n"
                "    f.writeframes(b''.join(struct.pack('<h',int(12000*math.sin(2*math.pi*freq*i/44100))) for i in range(int(44100*secs))))\n"
                "    f.close()\n"
                "w(base+'/orations/test-tone.wav',0.5,440)\n"
                "w(base+'/orations/11-warp-factor.wav',0.3,880)\n"
                "w(base+'/nasa/bed-tone.wav',1.0,220)\n"
                "\"");
            samples_scan("/tmp/warp-test-samples");
            CHECK(samples_beds() == 1, "v35 samples: one bed scanned (nasa/ is a bed)");
            CHECK(samples_oneshots() == 2, "v35 samples: two one-shots scanned (orations/)");
            {
                int slen = 0;
                const int16_t *sd = samples_sting_data(&slen);
                CHECK(sd && slen > 0, "v35 samples: the warp-factor file is held as the sting");
            }
            /* the sting flag: request, take once, then empty */
            samples_request_sting();
            CHECK(samples_take_sting() == 1, "v35 samples: a requested sting is taken once");
            CHECK(samples_take_sting() == 0, "v35 samples: the sting does not repeat");
            /* EVENTS sampler (part hint 4) speaks a one-shot */
            {
                macro_voice_t *v = macro_voice_new();
                macro_voice_engine_raw(v, 33);
                macro_voice_part_hint(v, 4);
                macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
                macro_voice_note(v, 60.0f, 0.9f);
                macro_voice_trigger(v, 0);
                double ss = 0;
                long ns = 0;
                for (int b = 0; b < 60; b++) {
                    macro_voice_render(v, ob2, ab2, 256);
                    for (int i2 = 0; i2 < 256; i2++) { double s = ob2[i2]; ss += s * s; ns++; }
                }
                CHECK(sqrt(ss / (double)ns) > 0.05, "v35 samples: the EVENTS sampler speaks a one-shot");
                macro_voice_free(v);
            }
            /* ATMOS sampler (part hint 5) loops the bed */
            {
                macro_voice_t *v = macro_voice_new();
                macro_voice_engine_raw(v, 33);
                macro_voice_part_hint(v, 5);
                macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
                macro_voice_note(v, 60.0f, 0.9f);
                macro_voice_trigger(v, 0);
                double ss = 0;
                long ns = 0;
                for (int b = 0; b < 200; b++) {
                    macro_voice_render(v, ob2, ab2, 256);
                    if (b >= 100)
                        for (int i2 = 0; i2 < 256; i2++) { double s = ob2[i2]; ss += s * s; ns++; }
                }
                CHECK(sqrt(ss / (double)ns) > 0.05, "v35 samples: the ATMOS sampler loops its bed");
                macro_voice_free(v);
            }
            samples_clear();
            CHECK(samples_beds() == 0 && samples_oneshots() == 0, "v35 samples: clear empties the bank");
        }
        /* v35 measurement probe (NAT_PROBE=1 in the env): the
         * native engines (dsp 24..34) measured the way the tracks
         * drive them — kits struck across all twelve pitch
         * classes in rotation, the melodic voices given a figure;
         * RMS / peak at neutral page params (0.5). The evidence
         * behind the native engines' gain constants. Prints only. */
        if (getenv("NAT_PROBE")) {
            static float ob[256], ab[256];
            for (int dsp = 24; dsp <= 34; dsp++) {
                macro_voice_t *v = macro_voice_new();
                if (!v) continue;
                macro_voice_engine_raw(v, dsp);
                macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
                double ss = 0, peak = 0;
                long ns = 0;
                for (int b = 0; b < 430; b++) {
                    if (b % 8 == 0) {
                        int note = (dsp >= 30 && dsp != 33) ? 41 + (b / 8) % 12 : 36 + (b / 8) % 12;
                        macro_voice_note(v, (float)note, 0.9f);
                        macro_voice_trigger(v, 0);
                    }
                    macro_voice_render(v, ob, ab, 256);
                    if (b >= 30)
                        for (int i2 = 0; i2 < 256; i2++) {
                            double s = ob[i2];
                            ss += s * s; ns++;
                            double a = s < 0 ? -s : s;
                            if (a > peak) peak = a;
                        }
                }
                fprintf(stderr, "NATPROBE dsp %2d  rms %.4f  peak %.3f\n",
                        dsp, sqrt(ss / (double)(ns ? ns : 1)), peak);
                macro_voice_free(v);
            }
        }
        /* v31 measurement probe (TRK_AUX_PROBE=1 in the env): per-
         * DSP-engine out/aux RMS + correlation through the raw
         * track path — the evidence behind part_track.c's
         * trk_aux_dsp table. Prints only; never checks. */
        if (getenv("TRK_AUX_PROBE")) {
            static float ob[256], ab[256];
            int dsp, b, i2;
            for (dsp = 0; dsp < 24; dsp++) {
                macro_voice_t *v = macro_voice_new();
                double so = 0, sa = 0, soa = 0, soo = 0, saa = 0;
                long n = 0;
                if (!v) continue;
                macro_voice_engine_raw(v, dsp);
                macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
                macro_voice_note(v, 45.0f, 0.9f);
                macro_voice_trigger(v, 0);
                for (b = 0; b < 60; b++) {
                    macro_voice_render(v, ob, ab, 256);
                    if (b >= 20)
                        for (i2 = 0; i2 < 256; i2++) {
                            so += ob[i2]; sa += ab[i2];
                            soa += (double)ob[i2] * ab[i2];
                            soo += (double)ob[i2] * ob[i2];
                            saa += (double)ab[i2] * ab[i2];
                            n++;
                        }
                    if (b == 29) { macro_voice_note(v, 45.0f, 0.9f); macro_voice_trigger(v, 0); }
                }
                {
                    double mo = so / n, ma = sa / n;
                    double cov = soa / n - mo * ma, vo = soo / n - mo * mo, va = saa / n - ma * ma;
                    double corr = (vo > 1e-12 && va > 1e-12) ? cov / sqrt(vo * va) : 0.0;
                    fprintf(stderr, "AUXPROBE dsp %2d  rms_out %.4f  rms_aux %.4f  ratio %.2f  corr %+.3f\n",
                            dsp, sqrt(vo > 0 ? vo : 0), sqrt(va > 0 ? va : 0),
                            vo > 1e-12 ? sqrt(va / vo) : 0.0, corr);
                }
                macro_voice_free(v);
            }
        }
    }

    /* --- v35: the MACRO random-pool audit probe (MACRO_AUDIT=1 in
     * the env). Every one of the 12 subset engines rendered at the
     * settings the randomisation actually lands on: the chapter /
     * dice stream reproduced draw-for-draw (seed by face, the
     * engine draw consumed first, then the four config draws
     * inside the engine's sweet-spot ranges — macro_dice_apply_len's
     * own arithmetic), plus the page defaults (50/50/50/50).
     * RMS / peak / spectral centroid of the voice's mixed output
     * (out + aux per the engine's aux policy), playing a figure
     * in the line's own register (root 29 + 24, pentatonic, one
     * step per half beat at 136 BPM). Prints only; never checks —
     * the evidence behind the pool curation in part_macro.c. --- */
    if (getenv("MACRO_AUDIT")) {
        static float ob[256], ab[256];
        static const int pent5[5] = { 0, 3, 5, 7, 10 };
        static const int fig[8] = { 0, 2, 4, 7, 9, 7, 4, 2 };
        for (int sub = 0; sub < MACRO_NENGINES; sub++) {
            double rms_sum = 0, peak_max = 0, cent_sum = 0;
            int nset = 0;
            for (int draw = -1; draw < 6; draw++) {
                int T, H, M, D;
                if (draw < 0) { T = H = M = D = 50; }
                else {
                    const macro_ranges_t *r = macro_engine_ranges(sub);
                    macro_rng_seed((uint32_t)(draw + 1));
                    (void)macro_rand();   /* the stream's engine draw, spent as the real draw spends it */
                    T = (int)(100.0f * (r->timbre_lo + macro_rand01() * (r->timbre_hi - r->timbre_lo)) + 0.5f);
                    H = (int)(100.0f * (r->harm_lo + macro_rand01() * (r->harm_hi - r->harm_lo)) + 0.5f);
                    M = (int)(100.0f * (r->morph_lo + macro_rand01() * (r->morph_hi - r->morph_lo)) + 0.5f);
                    D = (int)(100.0f * (r->decay_lo + macro_rand01() * (r->decay_hi - r->decay_lo)) + 0.5f);
                }
                macro_voice_t *v = macro_voice_new();
                if (!v) continue;
                macro_voice_engine(v, sub);
                macro_voice_params(v, T / 100.0f, H / 100.0f, M / 100.0f, D / 100.0f);
                int mix = macro_voice_aux_mix(sub);
                double ss = 0, peak = 0;
                long ns = 0;
                static float win[256];
                static float mags[128];
                static double magacc[128];
                for (int k = 0; k < 128; k++) magacc[k] = 0;
                for (int step = 0; step < 32; step++) {
                    int deg = fig[step % 8];
                    int note = 53 + (deg / 5) * 12 + pent5[deg % 5];
                    macro_voice_note(v, (float)note, 0.9f);
                    macro_voice_trigger(v, 0);
                    for (int b = 0; b < 38; b++) {
                        macro_voice_render(v, ob, ab, 256);
                        if (step < 4) continue;   /* settle */
                        for (int i2 = 0; i2 < 256; i2++) {
                            double s = ob[i2] + (mix ? ab[i2] : 0.0);
                            ss += s * s; ns++;
                            double a = s < 0 ? -s : s;
                            if (a > peak) peak = a;
                            win[i2] = (float)s * 32768.0f;
                        }
                        vis_fft(win, mags);
                        for (int k = 1; k < 128; k++) magacc[k] += mags[k];
                    }
                }
                double rms = sqrt(ss / (double)(ns ? ns : 1));
                double cnum = 0, cden = 0;
                for (int k = 1; k < 128; k++) { cnum += (k * 44100.0 / 256.0) * magacc[k]; cden += magacc[k]; }
                double cent = cden > 0 ? cnum / cden : 0;
                fprintf(stderr, "AUDIT sub %2d %-16s draw %2d  T%3d H%3d M%3d D%3d  rms %.4f  peak %.3f  centroid %5.0f Hz\n",
                        sub, macro_engine_name(sub), draw, T, H, M, D, rms, peak, cent);
                rms_sum += rms; if (peak > peak_max) peak_max = peak; cent_sum += cent; nset++;
                macro_voice_free(v);
            }
            fprintf(stderr, "AUDIT sub %2d %-16s MEAN  rms %.4f  peakmax %.3f  centroid %.0f Hz\n",
                    sub, macro_engine_name(sub), rms_sum / nset, peak_max, cent_sum / nset);
        }
    }

    /* --- v33: SCENE LIFE — the cast is wired to the tracks.
     * The renderers are driven directly (same TU), with the
     * part meters set through the r36s_expect stub: a member's
     * motion must actually follow its track's meter. --- */
    {
        int vis_club_probe_lead(void);
        void vis_dancer_probe_set_trt(int t);
        int vis_dancer_probe_goom_blocks(void);
        int i, x0 = 0, x1 = 0, walking = 0, state = -1;

        /* the MACRO meter: the accessor holds what it is fed
         * (macro_mix feeds it in the real build). */
        ps_macro_meter(0.63f);
        CHECK(ps_macro_meter_now() > 0.62f && ps_macro_meter_now() < 0.64f,
              "v33 cast: the MACRO meter holds the bus peak (%.3f)", ps_macro_meter_now());
        ps_macro_meter(0.0f);

        /* the treatment cycle has five members now (GOOM joined) */
        CHECK(VDTRT_N == 5 && VDTRT_GOOM == 4,
              "v33 goom: the treatment cycle is 5, GOOM last (N=%d)", VDTRT_N);

        /* max2frames: the DESERT camel and FARM chicken story blocks
         * that stood here are deleted with their modes (the roster
         * cut); their cast probes went with the scenes. */
        /* CLUB: the company is on stage — a traced lead dances. */
        vis_dancer_probe_reset();
        vis_render_club(0.6f, 0);
        CHECK(vis_club_probe_lead() >= 0,
              "v33 club: a traced lead is on the CLUB stage (fig %d)", vis_club_probe_lead());
        CHECK(vis_dancer_probe_fig(vis_club_probe_lead(), NULL, NULL),
              "v33 club: the lead's outline is staged (fig %d)", vis_club_probe_lead());

        /* max2 CLUB: the WHOLE STAGE as one actor (the designer's
         * correction: the stage GIF is one complete actor, not
         * separate pieces — the v34 tableau placement checks are
         * retired with the composition they verified). The
         * actor's frame advances with the beat, its two inks
         * land in the top half, and the conversation routine
         * (which shares the page) still triggers, performs (her
         * squat measured below) and completes. */
        {
            int vis_club_probe_conv(void);
            int vis_club_probe_conv_runs(void);
            int vis_stage_frame_now(void);
            int vis_stage_drawn(void);
            for (i = 0; i < 6; i++) stub_meter[i] = 0;
            ps_hook_meter(0.0f);
            stub_playing = 1;
            stub_tick = 0;
            vis_dancer_probe_reset();
            int drawn0 = vis_stage_drawn();
            vis_render_club(0.6f, 0);
            CHECK(vis_stage_drawn() > drawn0,
                  "max2 club: the whole-stage actor is drawn");
            CHECK(vis_stage_frame_now() == 0,
                  "max2 club: the actor starts at frame 0 (got %d)", vis_stage_frame_now());
            {
                int fill = 0, edge = 0;
                uint16_t cf = vis_hsv(268, 175, 64), ce = vis_hsv(265, 150, 62);
                for (int y = 8; y < 250; y++)
                    for (int x = 80; x < 560; x++) {
                        if (frame640[y * 640 + x] == cf) fill++;
                        if (frame640[y * 640 + x] == ce) edge++;
                    }
                CHECK(fill > 2000, "max2 club: the stage mass fills the top half (%d px)", fill);
                CHECK(edge > 100, "max2 club: the stage edge is drawn (%d px)", edge);
            }
            stub_tick += 24 * 8;
            vis_render_club(0.6f, 0);
            CHECK(vis_stage_frame_now() == 48,
                  "max2 club: the actor's frame advances with the beat (got %d)", vis_stage_frame_now());
            /* the hook peaks: the rising edge starts the
             * conversation — let it run out before testing it
             * deliberately. */
            ps_hook_meter(0.9f);
            for (i = 0; i < 10; i++) { stub_tick += 24; vis_render_club(0.6f, 0); }
            for (i = 0; i < 24 && vis_club_probe_conv() >= 0; i++) {
                stub_tick += 24; vis_render_club(0.6f, 0);
            }
            CHECK(vis_club_probe_conv_runs() == 1,
                  "v34 club: the hook-entry conversation ran to completion (runs %d)",
                  vis_club_probe_conv_runs());
            /* deliberate run: past the cooldown, a fresh hook
             * entry starts it again; her squat is measured. */
            ps_hook_meter(0.0f);
            stub_tick = 5 * 384;
            vis_render_club(0.6f, 0);
            CHECK(vis_club_probe_conv() < 0,
                  "v34 club: no routine without a trigger");
            ps_hook_meter(0.8f);
            stub_tick += 24;
            vis_render_club(0.6f, 0);
            CHECK(vis_club_probe_conv() >= 0,
                  "v34 club: a hook entry starts the conversation");
            CHECK(vis_club_probe_lead() == 7,
                  "v34 club: during the conversation the pair leads (lead %d)",
                  vis_club_probe_lead());
            {
                int h_stand = 0, h_squat = 0, guard = 0;
                while (guard++ < 40) {
                    int f = vis_club_probe_conv();
                    if (f < 0) break;
                    if (f >= 4 && f <= 12 && !h_stand)
                        vis_dancer_probe_fig(8, NULL, &h_stand);
                    if (f >= 36 && f <= 46 && !h_squat)
                        vis_dancer_probe_fig(8, NULL, &h_squat);
                    stub_tick += 24;
                    vis_render_club(0.6f, 0);
                }
                CHECK(h_stand > 100,
                      "v34 club: she stands tall in the Point beat (h %d)", h_stand);
                CHECK(h_squat > 0 && h_squat < h_stand * 4 / 5,
                      "v34 club: her squat collapses her height (%d vs standing %d)",
                      h_squat, h_stand);
                CHECK(vis_club_probe_conv() < 0 && vis_club_probe_conv_runs() == 2,
                      "v34 club: the second conversation completed (runs %d)",
                      vis_club_probe_conv_runs());
            }
            ps_hook_meter(0.0f);
        }

        /* DANCER: GOOM FILL paints real blocks from the Goom
         * buffer inside the silhouette (driven the v31 way:
         * render_vis on the DANCER mode, phrase 0 = HER solo). */
        {
            int16_t pcm[512];
            for (i = 0; i < 256; i++) {
                pcm[2 * i] = (int16_t)(20000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
                pcm[2 * i + 1] = (int16_t)(20000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
            }
            for (i = 0; i < 8; i++) vis_feed(pcm, 256);
            stub_page = 16;
            vis_active = 1;
            vis_mode = VIS_DANCER;
            stub_playing = 1;
            vis_dancer_probe_reset();
            vis_dancer_probe_set_trt(4);   /* VDTRT_GOOM */
            stub_tick = 48;
            for (i = 0; i < 30; i++) render_vis();
            CHECK(vis_dancer_probe_goom_blocks() > 200,
                  "v33 goom: GOOM FILL painted %d blocks inside the dancer",
                  vis_dancer_probe_goom_blocks());
            vis_dancer_probe_set_trt(0);
            vis_active = 0;
        }
        for (i = 0; i < 6; i++) stub_meter[i] = 0;
    }

    /* --- v35: big type, Blue Monday, GOOMSTAGE (max2frames: no
     * GOOMCUBE — deleted with the roster), the
     * panel TYPE + ENGINE lines, the MIX hook voice, MACRO
     * RANGE (OCTAVE in v35) + APPLY and the dice-draw guards. --- */
    {
        int i;
        /* CONTROLS: all lines reachable by scrolling, the last
         * line renders at max scroll, the count line is present.
         * (v36: the text re-wrapped to 38 columns for the size-4
         * face — 105 lines became 168, wording unchanged. v39:
         * the AUDIO section adds 8 lines — 176 — the last of them
         * the watcher's live reset counter.) */
        CHECK(CONTROLS_NLINES == 203, "max2vstep controls: 203 lines (got %d)", CONTROLS_NLINES);
        {
            static unsigned char seen_line[256];
            int maxs = controls_scroll_max();
            CHECK(maxs == CONTROLS_NLINES - CONTROLS_ROWS_VISIBLE,
                  "v35 controls: scroll max %d = lines %d - visible %d",
                  maxs, CONTROLS_NLINES, CONTROLS_ROWS_VISIBLE);
            for (int s = 0; s <= maxs; s++)
                for (int r = 0; r < CONTROLS_ROWS_VISIBLE && s + r < CONTROLS_NLINES; r++)
                    seen_line[s + r] = 1;
            int covered = 0;
            for (int l = 0; l < CONTROLS_NLINES; l++) covered += seen_line[l];
            CHECK(covered == CONTROLS_NLINES,
                  "v35 controls: every line reachable by scrolling (%d/%d)", covered, CONTROLS_NLINES);
            controls_active = 1; controls_scroll = maxs;
            memset(frame640, 0, sizeof frame640);
            render_controls();
            int band = 0, y0 = CONTROLS_TOP_Y + (CONTROLS_ROWS_VISIBLE - 1) * CONTROLS_PITCH;
            for (int y = y0; y < y0 + 11; y++)
                for (int x = 8; x < 400; x++)
                    if (frame640[y * 640 + x] == ch_text) band++;
            CHECK(band > 40, "v35 controls: the last line renders at max scroll (%d text px)", band);
            int found = 0, foundctr = 0;
            for (int l = 0; l < CONTROLS_NLINES; l++) {
                if (controls_lines[l].s && strstr(controls_lines[l].s, "310 VOICES")) found = 1;
                if (!controls_lines[l].s) foundctr = 1;   /* v39: the NULL counter sentinel */
            }
            CHECK(found, "v39 controls: the honest count line is on the page (304 voices)");
            CHECK(foundctr && strstr(controls_counter_text(), "AUDIO RESETS SO FAR:"),
                  "v39 controls: the AUDIO RESETS counter line renders (%s)", controls_counter_text());
            controls_active = 0; controls_scroll = 0;
        }
        /* Blue Monday: sounds while selected, stops cleanly. */
        {
            static float bm[256];
            hook_select(HOOK_BLUE_MONDAY);
            for (i = 0; i < 200; i++) hook_mix(bm, 256);
            CHECK(hook_voices_active() > 0, "v35 blue monday: voices sound while selected");
            hook_select(HOOK_OFF);
            for (i = 0; i < 200; i++) hook_mix(bm, 256);
            CHECK(hook_voices_active() == 0, "v35 blue monday: deselect stops it cleanly");
        }
        /* GOOMSTAGE: the silhouette body reads over the field. */
        {
            int16_t pcm[512];
            for (i = 0; i < 256; i++) {
                pcm[2 * i] = (int16_t)(20000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
                pcm[2 * i + 1] = (int16_t)(20000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
            }
            for (i = 0; i < 8; i++) vis_feed(pcm, 256);
            stub_page = 16; vis_active = 1; vis_mode = VIS_GOOMSTAGE;
            stub_playing = 1;
            vis_dancer_probe_reset();
            stub_tick = 48;
            for (i = 0; i < 30; i++) render_vis();
            uint16_t silh = vis_hsv(268, 200, 10);
            int dark = 0;
            for (int y = 60; y < 348; y++)
                for (int x = 100; x < 560; x++)
                    if (frame640[y * 640 + x] == silh) dark++;
            CHECK(dark > 500, "v35 goomstage: the silhouette body reads over the field (%d dark px)", dark);
            vis_active = 0;
        }
        /* max2frames: the GOOMCUBE block is deleted with its mode
         * (the cube went with the roster cut; its subject was
         * the cube, not the dancers). */
        /* The panel TYPE + ENGINE lines: visible with K1 selected,
         * follow the selections, absent off the track pages. */
        {
            stub_page = 5;   /* KICK */
            knob_sel = 0;    /* K1 selected — the lines must show anyway */
            stub_type[PART_KICK] = 2;   /* KNOCK */
            ps_track_engine(PART_KICK, 0);   /* CORE */
            memset(frame640, 0, sizeof frame640);
            render_live();
            int eng_core = 0, type_knock = 0;
            for (int y = 390; y < 401; y++) for (int x = 486; x < 633; x++)
                if (frame640[y * 640 + x] == ch_text) eng_core++;
            for (int y = 376; y < 387; y++) for (int x = 486; x < 633; x++)
                if (frame640[y * 640 + x] == ch_text) type_knock++;
            CHECK(type_knock > 10, "v35 panel: TYPE name shows with K1 selected (%d px)", type_knock);
            CHECK(eng_core > 10, "v35 panel: ENGINE name shows with K1 selected (%d px)", eng_core);
            ps_track_engine(PART_KICK, 9);   /* VIRTUAL ANALOG */
            memset(frame640, 0, sizeof frame640);
            render_live();
            int eng_va = 0;
            for (int y = 390; y < 401; y++) for (int x = 486; x < 633; x++)
                if (frame640[y * 640 + x] == ch_text) eng_va++;
            CHECK(eng_va > eng_core, "v35 panel: the ENGINE line follows the selection (%d -> %d px)", eng_core, eng_va);
            stub_page = 0;   /* MAIN */
            memset(frame640, 0, sizeof frame640);
            render_live();
            int eng_main = 0;
            for (int y = 390; y < 401; y++) for (int x = 486; x < 633; x++)
                if (frame640[y * 640 + x] == ch_text) eng_main++;
            CHECK(eng_main == 0, "v35 panel: no ENGINE line off the track pages (%d px)", eng_main);
            ps_track_engine(PART_KICK, 0);
        }
        /* MIX hook voice: dead off the strip, live on it, audible. */
        {
            hook_select(HOOK_OFF);
            hook_dx7_set(0);
            stub_mix_hook = 0;
            CHECK(mix_hook_voice_enc(+1) == 0 && ps_hook_voice_now() == 0,
                  "v35 mix: L1/R1 is not the hook voice off the MIX HOOK strip");
            stub_mix_hook = 1;
            CHECK(mix_hook_voice_enc(+1) == 1 && ps_hook_voice_now() == 1,
                  "v35 mix: on the MIX HOOK strip, R1 cycles the hook voice (now %d)", ps_hook_voice_now());
            static float ha[256 * 40], hb[256 * 40];
            hook_select(HOOK_FLIM); hook_dx7_set(0);
            for (i = 0; i < 40; i++) hook_mix(ha + i * 256, 256);
            hook_select(HOOK_OFF); hook_select(HOOK_FLIM); hook_dx7_set(1);
            for (i = 0; i < 40; i++) hook_mix(hb + i * 256, 256);
            CHECK(memcmp(ha, hb, sizeof ha) != 0,
                  "v35 mix: the cycled voice changes the rendered hook");
            hook_select(HOOK_OFF);
            stub_mix_hook = 0;
        }
        /* MACRO RANGE (v39; was OCTAVE ±1 in v35): transposes the
         * sounded note across ±8 — 17 positions — clamps at both
         * ends, and the dice never touch it. 0 is exactly the v38
         * behaviour (the identity gate's setting). */
        {
            macro_active = 1;
            macro_p[MACRO_P_RANGE] = 0;
            macro_cur_note = 64;
            CHECK(macro_note_sounded() == 64, "v39 range: 0 sounds the written note");
            macro_p_sel = MACRO_P_RANGE;
            CHECK(!strcmp(macro_p_names[MACRO_P_RANGE], "RANGE"), "v39 range: the slot is labelled RANGE");
            macro_param_adjust(+1, 1);
            CHECK(macro_p[MACRO_P_RANGE] == 1 && macro_note_sounded() == 76,
                  "v39 range: +1 sounds an octave up (%d)", macro_note_sounded());
            for (int k = 0; k < 10; k++) macro_param_adjust(+1, 1);
            CHECK(macro_p[MACRO_P_RANGE] == 8 && macro_note_sounded() == 64 + 96,
                  "v39 range: clamps at +8, eight octaves up (%d)", macro_note_sounded());
            for (int k = 0; k < 20; k++) macro_param_adjust(-1, 1);
            CHECK(macro_p[MACRO_P_RANGE] == -8 && macro_note_sounded() == 64 - 96,
                  "v39 range: clamps at -8, eight octaves down (%d)", macro_note_sounded());
            macro_param_adjust(-1, 1);
            CHECK(macro_p[MACRO_P_RANGE] == -8, "v39 range: -8 is a real stop (no wrap)");
            macro_p[MACRO_P_RANGE] = 0;
            macro_active = 0;
        }
        /* GLOBAL APPLY: the page's engine goes out to all six
         * tracks through the K5 setter; nothing else moves. */
        {
            for (int p = 0; p < 6; p++) ps_track_engine(p, 0);
            macro_p[MACRO_P_ENGINE] = 5;   /* CHORD (subset) */
            macro_p_sel = MACRO_P_APPLY;
            macro_active = 1;
            CHECK(macro_param_adjust(+1, 1) == 1, "v35 apply: adjusting APPLY fires it");
            int want = macro_engine_index(5);
            int allset = 1;
            for (int p = 0; p < 6; p++) if (ps_track_engine_now(p) != want) allset = 0;
            CHECK(allset, "v35 apply: all six tracks take the page's engine (bank %d)", want);
            CHECK(macro_apply_bar == macro_bar, "v35 apply: the SENT flash is armed");
            /* a per-track change afterwards still wins (K5 untouched) */
            ps_track_engine(2, 3);
            CHECK(ps_track_engine_now(2) == 3 && ps_track_engine_now(0) == want,
                  "v35 apply: per-track K5 still rules its own track afterwards");
            macro_active = 0;
        }
        /* The dice guards: STRING's floor stays out of the dead
         * zone; every face lands in range; manual cycling still
         * reaches all 12 engines. */
        {
            const macro_ranges_t *sr = macro_engine_ranges(6);
            CHECK(sr->morph_lo >= 0.55f,
                  "v35 audit: STRING's MORPH floor stays out of the dead zone (%.2f)", (double)sr->morph_lo);
            int ok = 1;
            for (int face = 1; face <= 24 && ok; face++) {
                macro_dice_apply(face);
                int e = macro_p[MACRO_P_ENGINE];
                if (e < 0 || e >= MACRO_NENGINES) ok = 0;
                else {
                    const macro_ranges_t *r = macro_engine_ranges(e);
                    if (macro_p[MACRO_P_TIMBRE] < (int)(r->timbre_lo * 100.0f) - 1 || macro_p[MACRO_P_TIMBRE] > (int)(r->timbre_hi * 100.0f) + 1) ok = 0;
                    if (macro_p[MACRO_P_HARM] < (int)(r->harm_lo * 100.0f) - 1 || macro_p[MACRO_P_HARM] > (int)(r->harm_hi * 100.0f) + 1) ok = 0;
                    if (macro_p[MACRO_P_MORPH] < (int)(r->morph_lo * 100.0f) - 1 || macro_p[MACRO_P_MORPH] > (int)(r->morph_hi * 100.0f) + 1) ok = 0;
                    if (macro_p[MACRO_P_DECAY] < (int)(r->decay_lo * 100.0f) - 1 || macro_p[MACRO_P_DECAY] > (int)(r->decay_hi * 100.0f) + 1) ok = 0;
                }
                if (macro_p[MACRO_P_RANGE] != 0) ok = 0;
            }
            CHECK(ok, "v35 dice: every face lands in its engine's ranges, RANGE untouched");
            /* the draw's structure, pinned: salting the stream with
             * the face, then exactly five draws — engine first,
             * then TIMBRE/HARM/MORPH/DECAY through the ranges. */
            macro_rng = 0x00C0FFEEu;
            macro_dice_apply(7);
            int de = macro_p[MACRO_P_ENGINE], dt = macro_p[MACRO_P_TIMBRE],
                dh = macro_p[MACRO_P_HARM], dm = macro_p[MACRO_P_MORPH], dd = macro_p[MACRO_P_DECAY];
            uint32_t rng_after = macro_rng;
            macro_rng = 0x00C0FFEEu;
            macro_rng_seed(7u);
            int sub2 = (int)(macro_rand() % (uint32_t)MACRO_NENGINES);
            const macro_ranges_t *r2 = macro_engine_ranges(sub2);
            int t2 = (int)(100.0f * (r2->timbre_lo + macro_rand01() * (r2->timbre_hi - r2->timbre_lo)) + 0.5f);
            int h2 = (int)(100.0f * (r2->harm_lo + macro_rand01() * (r2->harm_hi - r2->harm_lo)) + 0.5f);
            int m2 = (int)(100.0f * (r2->morph_lo + macro_rand01() * (r2->morph_hi - r2->morph_lo)) + 0.5f);
            int d2 = (int)(100.0f * (r2->decay_lo + macro_rand01() * (r2->decay_hi - r2->decay_lo)) + 0.5f);
            CHECK(de == sub2 && dt == t2 && dh == h2 && dm == m2 && dd == d2 && macro_rng == rng_after,
                  "v35 dice: the draw is seed-salt + engine + four config draws, in order");
            macro_p[MACRO_P_ENGINE] = 0;
            int visited = 0;
            for (int k = 0; k < MACRO_NENGINES; k++) {
                visited |= 1 << macro_p[MACRO_P_ENGINE];
                macro_engine_cycle(+1);
            }
            CHECK(visited == (1 << MACRO_NENGINES) - 1 && macro_p[MACRO_P_ENGINE] == 0,
                  "v35 macro: manual cycling still reaches all 12 engines");
        }

        /* max2frames: the SCENE STORIES block (the DESERT
         * conversation restaging, the FARM Standoff) is deleted
         * with its modes. */
    }

    /* --- v37: DANCEFLOOR — the stage trio up top full-time, the
     * crowd at one uniform scale below, the muted mirror ball,
     * the Goom back wall. The findability lesson, applied to the
     * tests: assert the LAYERS are on stage, not just that the
     * mode exists. --- */
    {
        int i;
        /* reachable from DANCER by the A-cycle path: three A
         * presses (CLUB, GOOMSTAGE, DANCEFLOOR — max2frames:
         * the roster is four, so it is still three presses) */
        vis_active = 1;
        vis_mode = VIS_DANCER;
        keys_held = 0;
        for (i = 0; i < 3; i++) { ev_key(BTN_SOUTH, 1); ev_key(BTN_SOUTH, 0); }
        CHECK(vis_mode == VIS_DANCEFLOOR && strcmp(vis_mode_name(), "DANCEFLOOR") == 0,
              "v37 dancefloor: A on VIS cycles DANCER->...->DANCEFLOOR (got %d)", vis_mode);

        /* render it, playing, with audio fed */
        {
            int16_t pcm[512];
            for (i = 0; i < 256; i++) {
                pcm[2 * i] = (int16_t)(22000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
                pcm[2 * i + 1] = (int16_t)(22000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
            }
            for (i = 0; i < 8; i++) vis_feed(pcm, 256);
            stub_page = 16; vis_active = 1; vis_mode = VIS_DANCEFLOOR;
            stub_playing = 1;
            stub_tick = 48;
            for (i = 0; i < 30; i++) { render_vis(); stub_tick += 2; }

            int crowd = 0, stage = 0, ball = 0, goom = 0;
            float scales[6] = { 0 };
            vis_df_probe(&crowd, scales, &stage, &ball, &goom);
            CHECK(stage == 1, "max2 dancefloor: the whole stage is staged (one actor)");
            CHECK(ball == 1, "v37 dancefloor: the mirror ball is up");
            CHECK(goom == 1, "v37 dancefloor: the Goom back wall is lit");
            CHECK(crowd == 6, "v37 dancefloor: six crowd dancers staged (got %d)", crowd);
            {
                int uniform = crowd == 6 && scales[0] > 0.0f;
                for (i = 1; i < 6; i++) if (scales[i] != scales[0]) uniform = 0;
                CHECK(uniform, "v37 dancefloor: the crowd shares ONE uniform scale (%.3f)", scales[0]);
            }
            /* the set's line art is drawn in the upper band */
            {
                uint16_t setc = vis_hsv(265, 150, 62);
                int n = 0;
                for (int y = 30; y < 246; y++)
                    for (int x = 120; x < 520; x++)
                        if (frame640[y * 640 + x] == setc) n++;
                CHECK(n > 100, "v37 dancefloor: the stage set reads up top (%d set px)", n);
            }
            /* max2: the whole stage's mass fills the upper
             * band (one actor — stage, DJ and podiums together,
             * in the actor's stage-lit ink) */
            {
                uint16_t body = vis_hsv(268, 175, 64);
                int n = 0;
                for (int y = 36; y < 160; y++)
                    for (int x = 200; x < 480; x++)
                        if (frame640[y * 640 + x] == body) n++;
                CHECK(n > 400, "max2 dancefloor: the whole stage reads up top (%d body px)", n);
            }
            /* the ball: its dim silver is present at top centre —
             * and nothing in its disc is bright (muted is law) */
            {
                uint16_t disc = vis_hsv(0, 0, 50);
                int n = 0, bright = 0;
                for (int y = 30; y < 60; y++)
                    for (int x = 300; x < 340; x++) {
                        uint16_t px = frame640[y * 640 + x];
                        if (px == disc) n++;
                        if (px == vis_hsv(0, 0, 200) || px == vis_hsv(0, 0, 255)) bright++;
                    }
                CHECK(n > 10, "v37 dancefloor: the muted ball hangs at top centre (%d disc px)", n);
                CHECK(bright == 0, "v37 dancefloor: the ball stays muted (no bright silver in its disc)");
            }
            /* the crowd: every dancer's floor slot carries figure
             * pixels (not the bare floor) — six slots, six dancers */
            {
                uint16_t floorc = vis_hsv(265, 200, 16);
                int slots_hit = 0;
                for (i = 0; i < 6; i++) {
                    int cx = 72 + i * 102, n = 0;
                    for (int y = 290; y < 430; y++)
                        for (int x = cx - 45; x < cx + 45; x++)
                            if (frame640[y * 640 + x] != floorc) n++;
                    if (n > 40) slots_hit++;
                }
                CHECK(slots_hit >= 4, "v37 dancefloor: at least four crowd dancers on the floor (%d/6 slots)", slots_hit);
                CHECK(slots_hit == 6, "v37 dancefloor: all six crowd slots occupied (%d/6)", slots_hit);
            }
            /* non-blank overall: the room is full of colour */
            {
                int distinct = 0;
                static uint16_t seen[4096];
                int ns = 0;
                for (int y = 30; y < 440 && ns < 4096; y += 3)
                    for (int x = 0; x < 640 && ns < 4096; x += 3) {
                        uint16_t px = frame640[y * 640 + x];
                        int dup = 0;
                        for (int s = 0; s < ns; s++) if (seen[s] == px) { dup = 1; break; }
                        if (!dup) seen[ns++] = px;
                    }
                distinct = ns;
                CHECK(distinct > 40, "v37 dancefloor: the room renders rich and non-blank (%d colours sampled)", distinct);
            }
            vis_active = 0;
            vis_mode = 0;
        }
    }

    /* --- max2: the mini-viz (max2nf: the page frame is
     * retired), the TESSERACT, the DICE ARM toggles and the
     * scaled present --- */
    {
        vis_active = 0; hooks_active = 0; calib_active = 0; macro_active = 0;
        dice_active = 0; genre_active = 0; controls_active = 0; tess_active = 0;
        idle_active = 0;
        stub_page = 0;

        /* NO-FRAME (max2nf) -> DSv1 (reapproach): the max2nf law
         * (compose leaves the page pixel-identical outside the
         * mini-viz) is SUPERSEDED by the design system: compose
         * now restyles the page into the one grid. What is
         * asserted now: the KNOB STRIP zone (y 382..441) stays
         * pixel-identical under compose (the strip is the
         * controls' own frame), the mini-viz rides in its fixed
         * strip under the header, and VIS carries no skeleton. */
        memset(frame640, 0, sizeof frame640);
        render_frame();
        {
            static uint16_t snap[640 * 480];
            memcpy(snap, frame640, sizeof snap);
            frame_compose();
            int diff = 0;
            for (int y = 382; y < 442; y++)
                for (int x = 0; x < 472; x++)
                    if (frame640[y * 640 + x] != snap[y * 640 + x]) diff++;
            CHECK(diff == 0, "DSv1: compose leaves the four knob cells pixel-identical (the panel column's status cell is restyled) (%d px differ)", diff);
        }
        frame_compose();   /* the second compose refreshes the viz */
        {
            int nz = 0;
            for (int y = 28; y < 140; y++)
                for (int x = 476; x < 636; x++)
                    if (frame640[y * 640 + x]) nz++;
            CHECK(nz > 500, "DSv1: the mini-viz window is alive in its strip under the header (%d px)", nz);
        }
        vis_active = 1;
        memset(frame640, 0, sizeof frame640);
        frame_compose();
        {
            int nz = 0;
            for (int i = 0; i < 640 * 480; i++) if (frame640[i]) nz++;
            CHECK(nz == 0, "max2nf: VIS carries no frame and no mini-viz");
        }
        vis_active = 0;

        /* the scaled present: the composite lands aspect-fit —
         * full-bleed on a 4:3 panel, letterboxed on a wider
         * one. (max2nf: coverage is measured against the page
         * itself now — no frame filling the surround. The old
         * "frame reaches the far corner" and "corner screw
         * lands" checks are retired with the frame; poked page
         * corners assert the same mapping directly.) */
        {
            static uint32_t fakefb[1024 * 768];
            memset(fakefb, 0, sizeof fakefb);
            memset(frame640, 0, sizeof frame640);
            render_frame();
            frame_compose();
            int nzp = 0;
            for (int i = 0; i < 640 * 480; i++) if (frame640[i]) nzp++;
            frame640[0] = frame640[639] = 0xFFFF;
            frame640[479 * 640] = frame640[479 * 640 + 639] = 0xFFFF;
            frame640[16 * 640 + 16] = 0xFFFF;
            frame_present_scale((uint8_t *)fakefb, 1024, 768, 32, 1024 * 4);
            int nz = 0;
            for (int i = 0; i < 1024 * 768; i++) if (fakefb[i]) nz++;
            CHECK(nz >= nzp, "max2 present: the scaled present loses no page pixel (%d of %d px)", nz, nzp);
            CHECK(fakefb[0] != 0 && fakefb[1023] != 0 &&
                  fakefb[767 * 1024] != 0 && fakefb[767 * 1024 + 1023] != 0,
                  "max2 present: the page reaches all four panel corners (not the old LCD-only crop)");
            static uint32_t widefb[800 * 480];
            memset(widefb, 0, sizeof widefb);
            frame_present_scale((uint8_t *)widefb, 800, 480, 32, 800 * 4);
            CHECK(widefb[0] == 0 && widefb[479 * 800 + 799] == 0,
                  "max2 present: a wider panel is letterboxed (black corners)");
            CHECK(widefb[16 * 800 + 96] != 0,
                  "max2 present: inside the letterbox, the page's (16,16) pixel lands");
        }

        /* TESSERACT (max2tess): the four bipolar axes drive the
         * four parameters as MOMENTARY OFFSETS on the entry
         * snapshot; centre applies nothing, and leaving the page
         * spring-returns all four to the snapshot. */
        ps_warp_amt(50); ps_reverb_amt(50); ps_glitch(50); ps_set(P_ECHO_FB, 45);
        tess_open();
        CHECK(tess_active == 1 && page_cycle_index() == 22 && page_cycle_total() == 26,
              "max2frames: TESSERACT is page 22 of 26 (HOOKS page removed; wf13: BREAKS added)");
        CHECK(ps_warp_amt_now() == 50 && ps_reverb_amt_now() == 50 &&
              ps_glitch_now() == 50 && ps_get(P_ECHO_FB) == 45,
              "max2tess: centred arrival applies nothing (the entry snapshot holds)");
        tess_set_xy(100, 0);
        CHECK(ps_warp_amt_now() == 100 && ps_reverb_amt_now() == 50,
              "max2tess: X full right offsets WARP 50 -> 100, Y centred leaves REVERB at base (got %d/%d)",
              ps_warp_amt_now(), ps_reverb_amt_now());
        tess_set_xy(0, 100);
        CHECK(ps_reverb_amt_now() == 100 && ps_warp_amt_now() == 50,
              "max2tess: Y full up offsets REVERB 50 -> 100, X centred returns WARP to base (got %d/%d)",
              ps_reverb_amt_now(), ps_warp_amt_now());
        tess_set_wz(0, -100);
        CHECK(ps_glitch_now() == 0 && ps_get(P_ECHO_FB) == 45,
              "max2tess: Z full left offsets GLITCH 50 -> 0 (bipolar, no |.| law), W centred leaves ECHO FB at base (got %d/%d)",
              ps_glitch_now(), ps_get(P_ECHO_FB));
        tess_set_wz(100, 0);
        CHECK(ps_get(P_ECHO_FB) == 90,
              "max2tess: W full up offsets ECHO FB 45 -> 90 (got %d)", ps_get(P_ECHO_FB));
        CHECK(tess_form_cycle(+1) == 1 && dice_store_reserved_shadow == (uint8_t)(tess_form + 1),
              "max2tess: L2/R2 cycle the form and shadow the store4 reserved byte");
        tess_set_xy(37, -52); tess_set_wz(-25, 61);
        tess_close();
        CHECK(ps_warp_amt_now() == 50 && ps_reverb_amt_now() == 50 &&
              ps_glitch_now() == 50 && ps_get(P_ECHO_FB) == 45,
              "max2tess: leaving the page spring-returns all four to the snapshot");
        /* reapproach-morph: the axes DEFORM the forms, not merely
         * rotate them. Cube: centre deformation is exactly
         * identity; a W sweep stretches the W dimension and the
         * projected inner/outer cell ratio moves. Fields: the
         * configuration follows the axes (and returns exactly at
         * centre). Organic: X pulls the blobs differentially. */
        {
            static const int DC[4] = { 0, 0, 0, 0 };
            static const int DWP[4] = { 0, 0, 0, 80 };
            static const int DWM[4] = { 0, 0, 0, -80 };
            float pc[16][3], wc[16], pp[16][3], wp[16], pm[16][3], wm[16];
            tess_cube_points(DC, 0.70f, pc, wc);
            CHECK(tess_deform_pct == 0, "morph cube: centre deformation is exactly identity (DEFORM %d)", tess_deform_pct);
            tess_cube_points(DWP, 0.70f, pp, wp);
            int dpos = tess_deform_pct;
            tess_cube_points(DWM, 0.70f, pm, wm);
            float maxd = 0.0f;
            for (int n = 0; n < 16; n++)
                for (int k = 0; k < 3; k++) {
                    float dd = pp[n][k] - pc[n][k]; if (dd < 0) dd = -dd;
                    if (dd > maxd) maxd = dd;
                }
            CHECK(maxd > 0.20f && dpos > 20, "morph cube: W+80 deforms the projected vertices (max move %.3f, DEFORM %d)", maxd, dpos);
            /* inner (w<0) vs outer (w>0) projected radius ratio, per W sign */
            float ratio[2] = { 0.0f, 0.0f };
            const float (*pts[2])[3] = { pm, pp };
            const float *ws[2] = { wm, wp };
            for (int s = 0; s < 2; s++) {
                float ri = 0.0f, ro = 0.0f; int ni = 0, no = 0;
                for (int n = 0; n < 16; n++) {
                    float r = sqrtf(pts[s][n][0] * pts[s][n][0] + pts[s][n][1] * pts[s][n][1]);
                    if (ws[s][n] < 0) { ri += r; ni++; } else { ro += r; no++; }
                }
                ratio[s] = ni && no ? (ri / ni) / (ro / no) : 0.0f;
            }
            CHECK(ratio[0] > 0.0f && ratio[1] > 0.0f && (ratio[0] - ratio[1] > 0.10f || ratio[1] - ratio[0] > 0.10f),
                  "morph cube: the inner/outer cell ratio moves through the W sweep (%.3f vs %.3f)", ratio[0], ratio[1]);
            float inv = 1.0f / sqrtf(0.3f * 0.3f + 0.8f * 0.8f + 0.52f * 0.52f);
            tess_field_cfg_setup(DC);
            float f0 = tess_field_disp(0.3f * inv, 0.8f * inv, 0.52f * inv, 1.45f);
            static const int DX[4] = { 100, 0, 0, 0 };
            tess_field_cfg_setup(DX);
            float f1 = tess_field_disp(0.3f * inv, 0.8f * inv, 0.52f * inv, 1.45f);
            tess_field_cfg_setup(DC);
            float f2 = tess_field_disp(0.3f * inv, 0.8f * inv, 0.52f * inv, 1.45f);
            CHECK(f1 - f0 > 0.05f || f0 - f1 > 0.05f, "morph fields: X+100 reconfigures the field (disp %.3f -> %.3f)", f0, f1);
            CHECK(f2 == f0, "morph fields: centre configuration returns exactly (%.6f vs %.6f)", f2, f0);
            tess_org_setup(DC);
            float bx0 = tess_org_blob[0][0], bx3 = tess_org_blob[3][0];
            static const int DOX[4] = { 100, 0, 0, 0 };
            tess_org_setup(DOX);
            float sh0 = tess_org_blob[0][0] - bx0, sh3 = tess_org_blob[3][0] - bx3;
            CHECK(sh3 - sh0 > 0.10f, "morph organic: X+100 pulls blobs differentially (blob0 %+.3f, blob3 %+.3f)", sh0, sh3);
        }
        tess_form = 3;
        memset(frame640, 0, sizeof frame640);
        render_tess();
        {
            int nz = 0;
            for (int i = 0; i < 640 * 480; i++) if (frame640[i]) nz++;
            CHECK(nz > 20000, "max2tess: the ORGANIC form renders (the raymarched body) (%d px)", nz);
        }
        tess_form = 1;
        memset(frame640, 0, sizeof frame640);
        render_tess();
        {
            int nz = 0;
            for (int i = 0; i < 640 * 480; i++) if (frame640[i]) nz++;
            CHECK(nz > 20000, "max2tess: the page renders (the shape, columns, strip) (%d px)", nz);
        }
        /* wf11: the 24-CELL — 24 vertices, 96 edges by the
         * canonical (±1,±1,0,0) table; centre is identity; the
         * axes deform it; the form renders exactly 96 segments. */
        {
            static const int DC[4] = { 0, 0, 0, 0 };
            static const int DWP[4] = { 0, 0, 0, 80 };
            tess_cell24_setup();
            int ne = 0;
            for (int i = 0; i < 24; i++)
                for (int j = i + 1; j < 24; j++) {
                    float d2 = 0.0f;
                    for (int k = 0; k < 4; k++) {
                        float dd = tess_cell24_verts[i][k] - tess_cell24_verts[j][k];
                        d2 += dd * dd;
                    }
                    if (d2 > 1.9f && d2 < 2.1f) ne++;
                }
            CHECK(ne == 96, "wf11 24-cell: the vertex table yields 96 edges (got %d)", ne);
            float c24[24][3], w24[24], p24[24][3], wp24[24];
            tess_cell24_points(DC, 0.70f, c24, w24);
            CHECK(tess_deform_pct == 0, "wf11 24-cell: centre deformation is exactly identity (DEFORM %d)", tess_deform_pct);
            tess_cell24_points(DWP, 0.70f, p24, wp24);
            float m24 = 0.0f;
            for (int n = 0; n < 24; n++)
                for (int k = 0; k < 3; k++) {
                    float dd = p24[n][k] - c24[n][k]; if (dd < 0) dd = -dd;
                    if (dd > m24) m24 = dd;
                }
            CHECK(m24 > 0.20f && tess_deform_pct > 20, "wf11 24-cell: W+80 deforms it (max move %.3f, DEFORM %d)", m24, tess_deform_pct);
            tess_form = 2;
            memset(frame640, 0, sizeof frame640);
            render_tess();
            CHECK(tess_segs == 96, "wf11 24-cell: the form draws all 96 edges (got %d)", tess_segs);
            CHECK(strcmp(tess_form_names[2], "24-CELL") == 0, "wf11 24-cell: the form's name is 24-CELL");
        }
        /* wf11: ORGANIC's blobs sit further apart — the minimum
         * pairwise centre distance at rest is well beyond the
         * old merged cluster's. */
        {
            static const int DC0[4] = { 0, 0, 0, 0 };
            tess_org_setup(DC0);
            float mind = 1e9f;
            for (int i = 0; i < 7; i++)
                for (int j = i + 1; j < 7; j++) {
                    float dx = tess_org_blob[i][0] - tess_org_blob[j][0];
                    float dy = tess_org_blob[i][1] - tess_org_blob[j][1];
                    float dz = tess_org_blob[i][2] - tess_org_blob[j][2];
                    float dd = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (dd < mind) mind = dd;
                }
            CHECK(mind > 0.80f, "wf11 organic: blobs are separated at rest (min centre distance %.3f)", mind);
        }
        /* wf11: WARP FACTOR 11 — the inject hook lands the cast
         * in the buffer the zoom reads, and the mode renders a
         * living field at 640x480. */
        {
            static Pixel ibuf[640 * 480];
            memset(ibuf, 0, sizeof ibuf);
            memset(vis_wf11_cast, 0, sizeof vis_wf11_cast);
            vis_wf11_cast[100] = 0xF800u;   /* one red pixel of cast */
            vis_wf11_cast[640 * 200 + 320] = 0x07E0u;
            vis_wf11_inject(ibuf, 640, 480, NULL);
            CHECK(ibuf[100].val != 0 && ibuf[640 * 200 + 320].val != 0 && ibuf[101].val == 0,
                  "wf11: the inject hook writes the cast into the zoom's source buffer");
            memset(vis_wf11_cast, 0, sizeof vis_wf11_cast);
            vis_mode = VIS_WF11;
            for (int f = 0; f < 8; f++) vis_render_wf11(0.5f, f == 0);
            CHECK(vis_wf11_ready && vis_wf11 != NULL, "wf11: the engine instance is up");
            int ink = 0;
            for (int i = 0; i < 640 * 480; i++) if (vis_wf11_buf[i]) ink++;
            CHECK(ink > 5000, "wf11: the 640x480 field is alive (%d px)", ink);
            vis_mode = 0;
        }

        /* wf11 scope: the OSCILLOSCOPE page — the FN instrument
         * cycle (page-local), the colour law (trace = the active
         * theme's accent: NEON green, BLOOD red), a living trace,
         * phosphor decay, and the SELECT walk to its neighbours. */
        {
            r36s_theme_set(0);   /* NEON */
            scope_open();
            CHECK(scope_active == 1 && page_cycle_index() == 23 && page_cycle_total() == 26,
                  "wf13 scope: the page sits at 23/26, after TESSERACT");
            CHECK(scope_mode == 0 && scope_fn(1, 0) == 1 && scope_mode == 1,
                  "wf11 scope: FN cycles the instrument on this page only");
            CHECK(scope_fn(1, 0) == 1 && scope_mode == 0, "wf11 scope: FN cycles back to WAVEFORM");
            uint16_t neon = scope_trace_col();
            CHECK(neon == r36s_theme_pal(4),
                  "wf11 scope: the trace IS the active theme's accent stop (NEON 0x%04x)", neon);
            r36s_theme_set(7);   /* FOREST */
            uint16_t forest = scope_trace_col();
            CHECK(forest == r36s_theme_pal(4) && ((forest >> 5) & 63) > ((forest >> 11) & 31) * 2,
                  "wf11 scope: on FOREST the trace is the phosphor green (0x%04x)", forest);
            r36s_theme_set(8);   /* BLOOD */
            uint16_t blood = scope_trace_col();
            CHECK(blood == r36s_theme_pal(4) && ((blood >> 11) & 31) >= 24 && ((blood >> 5) & 63) < 24,
                  "wf11 scope: on BLOOD the trace is the night red (0x%04x)", blood);
            r36s_theme_set(0);
            for (int i = 0; i < VIS_WAVE_N; i++) {
                vis_wave_l[i] = (gint16)(20000.0 * sin(i * 0.05));
                vis_wave_r[i] = (gint16)(20000.0 * cos(i * 0.05));
            }
            vis_wave_wr = VIS_WAVE_N - 1;
            memset(frame640, 0, sizeof frame640);
            render_scope();
            int tpix = 0;
            for (int i = 0; i < 640 * 480; i++) if (frame640[i] == neon) tpix++;
            CHECK(tpix > 300, "wf11 scope: the waveform trace draws in the theme colour (%d px)", tpix);
            long e0 = 0, e1 = 0;
            for (int i = 0; i < SCOPE_SW * SCOPE_SH; i++) e0 += scope_buf[i];
            memset(vis_wave_l, 0, sizeof vis_wave_l);
            memset(vis_wave_r, 0, sizeof vis_wave_r);
            render_scope();
            render_scope();
            for (int i = 0; i < SCOPE_SW * SCOPE_SH; i++) e1 += scope_buf[i];
            CHECK(e1 < e0, "wf11 scope: the phosphor decays toward black (%ld -> %ld)", e0, e1);
            scope_select_enc(1);
            CHECK(scope_active == 0 && breaks_active == 1, "wf13 scope: SELECT right walks on to BREAKS");
            breaks_select_enc(1);
            CHECK(breaks_active == 0 && controls_active == 1, "wf13 scope: and BREAKS right walks on to CONTROLS");
            controls_active = 0;
            scope_open();
            scope_select_enc(-1);
            CHECK(scope_active == 0 && tess_active == 1, "wf11 scope: SELECT left walks back to TESSERACT");
            tess_active = 0;
            CHECK(scope_fn(1, 0) == 0, "wf11 scope: off the page, FN is not the scope's");
        }
        ps_warp_amt(50); ps_reverb_amt(50); ps_glitch(0); ps_set(P_ECHO_FB, 42);

        /* DICE ARM: the mask persists in warp.store4 (v39
         * records load all-armed), and a held track survives a
         * full roll untouched. */
        dice_arm_mask = 0x3F;
        dice_sides_save();
        {
            dice_sides_store_t st;
            int n = plat_store_load(OBJ_DICE, &st, sizeof st);
            CHECK(n == (int)sizeof st && dice_store_mask(&st) == 0x3F,
                  "max2 dice arm: the mask persists in warp.store4");
            dice_sides_store_t v39;
            memset(&v39, 0, sizeof v39);
            v39.idx = 2;
            CHECK(dice_store_mask(&v39) == 0x3F,
                  "max2 dice arm: a v39 record (no magic) loads as all-armed");
        }
        genre_select(1);
        stub_page = 16;
        dice_open();
        dice_arm_sel = 1;   /* the BASS row */
        dice_arm_toggle();
        CHECK((dice_arm_mask & (1 << PART_BASS)) == 0, "max2 dice arm: X holds BASS");
        {
            int bass_eng = ps_track_engine_now(PART_BASS);
            int bass_lvl = ps_get(P_BASS_LEVEL);
            int bass_type = ps_type_now(PART_BASS);
            int reseeds = stub_au_dice_reseed_calls;
            int stl = 0;
            n_script_evs = 0;
            script_parse("0:roll:3");
            script_apply(0);
            for (int t = 0; t < 300 && !stl; t++) { now_ms += 33; dice_tick(); if (dice_state == DICE_HOLD) stl = 1; }
            CHECK(stl, "max2 dice arm: the roll settles with BASS held");
            CHECK(stub_au_dice_reseed_calls > reseeds,
                  "max2 dice arm: the roll really ran (reseeded)");
            CHECK(ps_track_engine_now(PART_BASS) == bass_eng &&
                  ps_get(P_BASS_LEVEL) == bass_lvl &&
                  ps_type_now(PART_BASS) == bass_type,
                  "max2 dice arm: held BASS keeps its engine, level and type");
            for (int t = 0; t < 220; t++) { now_ms += 33; dice_tick(); }
        }
        dice_arm_sel = 1;
        dice_arm_toggle();   /* re-arm for the next reader */
        dice_close();
        unlink("warp.store4");
        unlink("warp.store2");
    }

    /* --- max2frames: the frame stack contains what it frames,
     * and the dice roll's -2 octave register behaves. --- */
    {
        /* containment: push a small frame, draw a rect far
         * bigger than it — nothing lands outside. */
        memset(frame640, 0, sizeof frame640);
        frm_push(100, 100, 50, 40);
        frect(0, 0, 640, 480, 0xFFFFu);
        frm_pop();
        int outside = 0, inside = 0;
        for (int y = 0; y < 480; y++)
            for (int x = 0; x < 640; x++) {
                int in = (x >= 100 && x < 150 && y >= 100 && y < 140);
                if (frame640[y * 640 + x] && !in) outside++;
                if (frame640[y * 640 + x] && in) inside++;
            }
        CHECK(outside == 0 && inside == 50 * 40,
              "max2frames frames: a framed draw is clipped to its frame (%d outside, %d inside)", outside, inside);
        /* nested containment: the inner clip is the intersection */
        memset(frame640, 0, sizeof frame640);
        frm_push_clip(100, 100, 100, 100);
        frm_push_clip(150, 150, 100, 100);
        frect(0, 0, 640, 480, 0xFFFFu);
        frm_pop();
        frm_pop();
        outside = 0; inside = 0;
        for (int y = 0; y < 480; y++)
            for (int x = 0; x < 640; x++) {
                int in = (x >= 150 && x < 200 && y >= 150 && y < 200);
                if (frame640[y * 640 + x] && !in) outside++;
                if (frame640[y * 640 + x] && in) inside++;
            }
        CHECK(outside == 0 && inside == 50 * 50,
              "max2frames frames: nested frames clip to the intersection (%d outside, %d inside)", outside, inside);
        CHECK(frm_depth == 0, "max2frames frames: the frame stack balances (depth %d)", frm_depth);

        /* the roll register: set by the full re-roll, read by
         * every generated voice's root; a hand genre pick clears
         * it; the range clamps at -24..0. */
        ps_roll_oct(0);
        int base_root = ps_root_gen();
        ps_roll_oct(-24);
        CHECK(ps_roll_oct_now() == -24 && ps_root_gen() == base_root - 24,
              "max2frames roll: -2 octaves moves the generated root (%d -> %d)", base_root, ps_root_gen());
        ps_roll_oct(-30);
        CHECK(ps_roll_oct_now() == -24, "max2frames roll: the register clamps at -24 (%d)", ps_roll_oct_now());
        ps_roll_oct(4);
        CHECK(ps_roll_oct_now() == 0, "max2frames roll: the register never goes above 0 (%d)", ps_roll_oct_now());
        ps_roll_oct(-24);
        genre_select(GENRE_OFF);
        CHECK(ps_roll_oct_now() == 0, "max2frames roll: a hand genre pick clears the register (%d)", ps_roll_oct_now());
    }

    /* --- darkos510: the writer thread ------------------------------
     * The ring is a single-producer/single-consumer handoff now
     * and the PCM device has one owner. What the suite can prove
     * dynamically, it proves here: the ring's wrap arithmetic
     * (no device), then — against the ALSA null device, the
     * bench's accepting device as in the max2flow runs — the
     * writer draining real pushes to a real stream with no
     * main-loop help, the watcher's step-3 reset and the toggle
     * prime being EXECUTED by the writer after a bare request,
     * and a clean start/stop. What it cannot prove is thread
     * OWNERSHIP of every device call: that is by construction
     * (in part_main.c the only post-startup callers of
     * audio_ring_drain / pcm_do_* are in pcm_writer_main; the
     * watcher's and toggle's main-loop code only stores requests
     * and reads snapshots) and is verified by inspection of the
     * shipped source, not asserted here. */
    {
        /* the ring's wrap arithmetic, no device: fill partway,
         * consume partway by hand (the ring's statics are in
         * this TU), then push across the wrap and read the
         * sequence back in order. */
        static int16_t pat_a[6000 * 2], pat_b[4000 * 2];
        for (int i = 0; i < 6000; i++) { pat_a[i * 2] = (int16_t)i; pat_a[i * 2 + 1] = (int16_t)-i; }
        for (int i = 0; i < 4000; i++) { pat_b[i * 2] = (int16_t)(10000 + i); pat_b[i * 2 + 1] = (int16_t)-(10000 + i); }
        atomic_store(&aring_rd, 0); atomic_store(&aring_wr, 0);
        atomic_store(&aring_level_frames, 0); atomic_store(&aring_starve, 0);
        aring_dropped = 0;
        audio_ring_push(pat_a, 6000);
        CHECK(atomic_load(&aring_level_frames) == 6000,
              "darkos510 ring: a push accounts its frames (level %u)", atomic_load(&aring_level_frames));
        atomic_store(&aring_rd, 4000);            /* consume 4000 by hand, as the writer would */
        atomic_fetch_sub(&aring_level_frames, 4000);
        audio_ring_push(pat_b, 4000);             /* wraps the write index */
        CHECK(atomic_load(&aring_level_frames) == 6000,
              "darkos510 ring: the level survives a wrapping push (%u)", atomic_load(&aring_level_frames));
        int seq_ok = 1;
        for (int i = 0; i < 6000; i++) {
            uint32_t idx = (4000u + (uint32_t)i) % ARING_FRAMES;
            int16_t want = i < 2000 ? pat_a[(4000 + i) * 2] : pat_b[(i - 2000) * 2];
            if (aring[idx * 2] != want) { seq_ok = 0; break; }
        }
        CHECK(seq_ok, "darkos510 ring: the wrapped sequence reads back in order");
        audio_ring_push(pat_b, 4000);             /* only 2192 of these fit */
        CHECK(atomic_load(&aring_level_frames) == ARING_FRAMES && aring_dropped == 4000 - 2192,
              "darkos510 ring: an over-capacity push drops and counts, never overruns (dropped %u, level %u)",
              aring_dropped, atomic_load(&aring_level_frames));
        atomic_store(&aring_rd, 0); atomic_store(&aring_wr, 0);
        atomic_store(&aring_level_frames, 0); aring_dropped = 0;

        /* the device half. The test writes its own ALSA config
         * (default = the null plugin) and points ALSA_CONFIG_PATH
         * at it before the process's first real open, so the
         * suite carries no environment assumptions. */
        char acfg[] = "/tmp/warp-test-asound-XXXXXX";
        int afd = mkstemp(acfg);
        if (afd >= 0) {
            const char *txt = "pcm.!default { type null }\nctl.!default { type null }\n";
            ssize_t wrc = write(afd, txt, strlen(txt)); (void)wrc;
            close(afd);
            setenv("ALSA_CONFIG_PATH", acfg, 1);
        }
        int saved_backend = alsa_backend;
        CHECK(libpcm == NULL, "darkos510 writer: no stream is live before the writer tests");
        int orc = alsa_open("default");
        CHECK(orc == 0 && libpcm != NULL, "darkos510 writer: the null device opens through alsa_open (rc %d)", orc);
        if (orc == 0 && libpcm) {
            CHECK(alsa_period_frames == 1024,
                  "darkos510 writer: the chain granted the branch's period (got %u, want 1024)", alsa_period_frames);
            pcm_writer_start();
            CHECK(pcm_thread_started && !pcm_writer_fallback,
                  "darkos510 writer: the writer thread started");
            static int16_t blk[256 * 2];
            for (int i = 0; i < 16; i++) audio_ring_push(blk, 256);
            int drained = 0;
            for (int w = 0; w < 200 && !drained; w++) {
                if (atomic_load(&aring_level_frames) == 0) drained = 1;
                else { struct timespec ts = { 0, 10 * 1000 * 1000 }; nanosleep(&ts, NULL); }
            }
            CHECK(drained, "darkos510 writer: the writer drained 4096 pushed frames with no main-loop help");
            CHECK(alsa_xruns == 0, "darkos510 writer: no xruns on the accepting device (%u)", alsa_xruns);
            /* the watcher's step 3 is a request; the writer executes it */
            uint32_t resets0 = atomic_load(&pcm_resets_done);
            aw_stream_reset();
            int reset_done = 0;
            for (int w = 0; w < 200 && !reset_done; w++) {
                if (atomic_load(&pcm_resets_done) > resets0) reset_done = 1;
                else { struct timespec ts = { 0, 10 * 1000 * 1000 }; nanosleep(&ts, NULL); }
            }
            CHECK(reset_done, "darkos510 writer: a requested stream reset was executed by the writer");
            /* the reset leaves the stream PREPARED, so a prime
             * request now executes a real prepare on the writer */
            uint32_t primes0 = atomic_load(&pcm_primes_done);
            atomic_store(&pcm_prime_req, 1);
            int prime_done = 0;
            for (int w = 0; w < 200 && !prime_done; w++) {
                if (atomic_load(&pcm_primes_done) > primes0) prime_done = 1;
                else { struct timespec ts = { 0, 10 * 1000 * 1000 }; nanosleep(&ts, NULL); }
            }
            CHECK(prime_done, "darkos510 writer: a requested prime was executed by the writer");
            /* and the stream still plays after both */
            for (int i = 0; i < 8; i++) audio_ring_push(blk, 256);
            drained = 0;
            for (int w = 0; w < 200 && !drained; w++) {
                if (atomic_load(&aring_level_frames) == 0) drained = 1;
                else { struct timespec ts = { 0, 10 * 1000 * 1000 }; nanosleep(&ts, NULL); }
            }
            CHECK(drained, "darkos510 writer: the stream still drains after reset + prime");
            /* a clean stop: signal + join, nothing left running */
            pcm_writer_stop();
            CHECK(!pcm_thread_started, "darkos510 writer: the writer stopped and joined cleanly");
            snd_pcm_close(libpcm);
            libpcm = NULL;
            alsa_backend = saved_backend;
        }
        if (afd >= 0) unlink(acfg);
    }


    /* ================================================================
     * wf12: the follow-on build — breaks, FX grid, Plaits polish,
     * INSPIRATION, render mode, scope strip, VIS steer + controls.
     * ================================================================ */
    {
#define wr32le(p, v) do { unsigned char *_q = (p); uint32_t _v = (v); _q[0] = (unsigned char)_v; _q[1] = (unsigned char)(_v >> 8); _q[2] = (unsigned char)(_v >> 16); _q[3] = (unsigned char)(_v >> 24); } while (0)
#define wr16le(p, v) do { unsigned char *_q = (p); uint32_t _v = (v); _q[0] = (unsigned char)_v; _q[1] = (unsigned char)(_v >> 8); } while (0)
        extern double warp_break_loop_frames(int bpm);
        extern int warp_break_slice_for_pc(int pc);

        /* --- s1/s4: the bank's new categories + the 48k loader --- */
        {
            char dir[] = "/tmp/wf12bankXXXXXX";
            CHECK(mkdtemp(dir) != NULL, "wf12 bank: mkdtemp");
            char sub[700];
            snprintf(sub, sizeof sub, "%s/breaks", dir);
            mkdir(sub, 0777);
            snprintf(sub, sizeof sub, "%s/orations", dir);
            mkdir(sub, 0777);
            /* a tiny WAV writer (PCM, any rate/bits/channels) */
            {
                char p1[700], p2[700], p3[700];
                snprintf(p1, sizeof p1, "%s/breaks/brk48.wav", dir);
                snprintf(p2, sizeof p2, "%s/breaks/brk44.wav", dir);
                snprintf(p3, sizeof p3, "%s/orations/01-test.wav", dir);
                FILE *f = fopen(p1, "wb");   /* 48 kHz 24-bit stereo, 3.0 s of sine */
                if (f) {
                    int frames = 144000, data = frames * 2 * 3;
                    unsigned char h[44];
                    memcpy(h, "RIFF", 4); wr32le(h + 4, (uint32_t)(36 + data)); memcpy(h + 8, "WAVEfmt ", 8);
                    wr32le(h + 16, 16); wr16le(h + 20, 1); wr16le(h + 22, 2); wr32le(h + 24, 48000);
                    wr32le(h + 28, 48000 * 6); wr16le(h + 32, 6); wr16le(h + 34, 24);
                    memcpy(h + 36, "data", 4); wr32le(h + 40, (uint32_t)data);
                    fwrite(h, 1, 44, f);
                    for (int i = 0; i < frames; i++) {
                        int v = (int)(sin((double)i * 0.05) * 7000000.0);
                        for (int c = 0; c < 2; c++) { unsigned char b[3] = { (unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16) }; fwrite(b, 1, 3, f); }
                    }
                    fclose(f);
                }
                CHECK(f != NULL, "wf12 bank: 48k break written");
                f = fopen(p2, "wb");   /* 44.1 kHz 16-bit mono, 2.0 s: a click, then silence */
                if (f) {
                    int frames = 88200, data = frames * 2;
                    unsigned char h[44];
                    memcpy(h, "RIFF", 4); wr32le(h + 4, (uint32_t)(36 + data)); memcpy(h + 8, "WAVEfmt ", 8);
                    wr32le(h + 16, 16); wr16le(h + 20, 1); wr16le(h + 22, 1); wr32le(h + 24, 44100);
                    wr32le(h + 28, 44100 * 2); wr16le(h + 32, 2); wr16le(h + 34, 16);
                    memcpy(h + 36, "data", 4); wr32le(h + 40, (uint32_t)data);
                    fwrite(h, 1, 44, f);
                    for (int i = 0; i < frames; i++) { int16_t v = i < 40 ? 29000 : 0; fwrite(&v, 2, 1, f); }
                    fclose(f);
                }
                CHECK(f != NULL, "wf12 bank: 44.1k break written");
                f = fopen(p3, "wb");   /* an oration: 44.1 kHz 16-bit mono, 1.0 s sine */
                if (f) {
                    int frames = 44100, data = frames * 2;
                    unsigned char h[44];
                    memcpy(h, "RIFF", 4); wr32le(h + 4, (uint32_t)(36 + data)); memcpy(h + 8, "WAVEfmt ", 8);
                    wr32le(h + 16, 16); wr16le(h + 20, 1); wr16le(h + 22, 1); wr32le(h + 24, 44100);
                    wr32le(h + 28, 44100 * 2); wr16le(h + 32, 2); wr16le(h + 34, 16);
                    memcpy(h + 36, "data", 4); wr32le(h + 40, (uint32_t)data);
                    fwrite(h, 1, 44, f);
                    for (int i = 0; i < frames; i++) { int16_t v = (int16_t)(sin((double)i * 0.1) * 20000.0); fwrite(&v, 2, 1, f); }
                    fclose(f);
                }
                CHECK(f != NULL, "wf12 bank: oration written");
            }
            samples_scan(dir);
            CHECK(samples_breaks() == 2, "wf12 bank: 2 breaks scanned (got %d)", samples_breaks());
            CHECK(samples_orations() == 1, "wf12 bank: 1 oration in the oration view (got %d)", samples_orations());
            CHECK(samples_oneshots() == 1, "wf12 bank: the oration still counts as a one-shot, breaks do not (got %d)", samples_oneshots());
            CHECK(samples_beds() == 0, "wf12 bank: breaks are not beds (got %d)", samples_beds());
            {
                int len = 0;
                const int16_t *d = samples_break_data(1, &len);   /* name order: brk44, brk48 */
                CHECK(d != NULL && len > 132000 && len < 132600,
                      "wf12 loader: the 48 kHz/24-bit break was resampled to 44.1 kHz on load (len %d, want ~132300)", len);
                d = samples_break_data(0, &len);
                CHECK(d != NULL && len == 88200, "wf12 loader: the 44.1 kHz break loads at native length (len %d)", len);
                CHECK(!strcmp(samples_break_name(0), "breaks/brk44.wav"), "wf12 bank: breaks are in name order (%s)", samples_break_name(0));
            }

            /* --- s1: the 4-bar stretch contract --- */
            CHECK(warp_break_loop_frames(120) == 352800.0, "wf12 breaks: 4 bars at 120 BPM = 352800 frames (got %.0f)", warp_break_loop_frames(120));
            CHECK(warp_break_loop_frames(160) == 264600.0, "wf12 breaks: 4 bars at 160 BPM = 264600 frames (got %.0f)", warp_break_loop_frames(160));
            CHECK(warp_break_loop_frames(100) == 423360.0, "wf12 breaks: 4 bars at 100 BPM = 423360 frames (got %.0f)", warp_break_loop_frames(100));
            CHECK(warp_break_slice_for_pc(0) == 0 && warp_break_slice_for_pc(3) == 16 && warp_break_slice_for_pc(11) == 58,
                  "wf12 breaks: strikes map pitch classes across the 64 slices");

            /* --- s1 bench: render the click break at two BPMs and
             * measure the stretched loop length from the clicks --- */
            {
                macro_voice_t *v = macro_voice_new();
                CHECK(v != NULL, "wf12 breaks: voice created");
                if (v) {
                    static float out[256], aux[256];
                    macro_voice_engine_raw(v, 27);
                    macro_voice_part_hint(v, 0);
                    trk_file_sel_set(0, 28, 0);
                    for (int trial = 0; trial < 2; trial++) {
                        int bpm = trial == 0 ? 100 : 160;
                        long want = (long)warp_break_loop_frames(bpm);
                        ps_set(P_TEMPO, bpm - 136);
                        macro_voice_params(v, 0.5f, 0.5f, 0.0f, 0.5f);   /* MORPH 0: repitch */
                        macro_voice_note(v, 60.0f, 1.0f);
                        macro_voice_trigger(v, 0);
                        long first = -1, second = -1, frame = 0;
                        float prev_peak = 1.0f;
                        for (long blk = 0; blk < (want + 88200) / 256 + 4 && second < 0; blk++) {
                            stub_transport_advance(256);   /* wf14: the bench's ps_render runs before the mix, as on device */
                            macro_voice_render(v, out, aux, 256);
                            float peak = 0.0f;
                            for (int i = 0; i < 256; i++) { float a = out[i] < 0 ? -out[i] : out[i]; if (a > peak) peak = a; }
                            if (first < 0) { if (peak > 0.3f) first = frame; }
                            else if (frame > want / 2 && prev_peak < 0.05f && peak > 0.12f) second = frame;
                            prev_peak = peak;
                            frame += 256;
                        }
                        CHECK(first >= 0 && first < 512, "wf12 bench: the click sounds at the strike (%d BPM, first %ld)", bpm, first);
                        CHECK(second > 0 && labs(second - want) <= 768,
                              "wf12 bench: stretched loop = 4 bars at %d BPM (measured %ld, want %ld)", bpm, second, want);
                        const char *pd = getenv("WARP_WF12_PROOF_DIR");
                        if (pd) {
                            char wp[700];
                            snprintf(wp, sizeof wp, "%s/breaks-render-%dbpm.wav", pd, bpm);
                            FILE *wf = fopen(wp, "wb");
                            if (wf) {   /* one full stretched loop, from the strike */
                                unsigned char h[44];
                                int frames = (int)want, data = frames * 2;
                                memcpy(h, "RIFF", 4); wr32le(h + 4, (uint32_t)(36 + data)); memcpy(h + 8, "WAVEfmt ", 8);
                                wr32le(h + 16, 16); wr16le(h + 20, 1); wr16le(h + 22, 1); wr32le(h + 24, 44100);
                                wr32le(h + 28, 44100 * 2); wr16le(h + 32, 2); wr16le(h + 34, 16);
                                memcpy(h + 36, "data", 4); wr32le(h + 40, (uint32_t)data);
                                fwrite(h, 1, 44, wf);
                                macro_voice_note(v, 60.0f, 1.0f);
                                macro_voice_trigger(v, 0);
                                for (long fr = 0; fr < want; fr += 256) {
                                    stub_transport_advance(256);   /* wf14: the bench's ps_render runs before the mix, as on device */
                                    macro_voice_render(v, out, aux, 256);
                                    for (int i = 0; i < 256 && fr + i < want; i++) {
                                        int16_t sv = (int16_t)(out[i] * 30000.0f);
                                        fwrite(&sv, 2, 1, wf);
                                    }
                                }
                                fclose(wf);
                            }
                        }
                    }
                    /* MORPH fully right: the granular path sounds too
                     * (on the continuous sine break — the click file
                     * is mostly silence by design) */
                    trk_file_sel_set(0, 28, 1);
                    ps_set(P_TEMPO, 0);
                    macro_voice_params(v, 0.5f, 0.5f, 1.0f, 0.5f);
                    macro_voice_note(v, 60.0f, 1.0f);
                    macro_voice_trigger(v, 0);
                    double e = 0.0;
                    for (int blk = 0; blk < 40; blk++) {
                        stub_transport_advance(256);   /* wf14: the bench's ps_render runs before the mix, as on device */
                        macro_voice_render(v, out, aux, 256);
                        for (int i = 0; i < 256; i++) e += (double)out[i] * out[i];
                    }
                    CHECK(e > 0.001, "wf12 breaks: the granular flavour (MORPH right) renders energy (%.4f)", e);
                    macro_voice_free(v);
                }
            }

            /* --- s4: INSPIRATION plays the orations, pitched + looped --- */
            CHECK(ps_track_nengines(0) == 46 && !strcmp(ps_track_engine_name(0, 44), "INSPIRATION"),
                  "wf12 inspiration: engine 44 is INSPIRATION, appended at the end of the bank");
            {
                macro_voice_t *v = macro_voice_new();
                if (v) {
                    static float out[256], aux[256];
                    macro_voice_engine_raw(v, 43);
                    macro_voice_part_hint(v, 0);
                    macro_voice_params(v, 0.5f, 0.5f, 0.5f, 0.5f);
                    macro_voice_note(v, 60.0f, 1.0f);
                    macro_voice_trigger(v, 0);
                    double e = 0.0;
                    for (int blk = 0; blk < 200; blk++) {   /* > 1 s: past the oration's end — it must loop */
                        macro_voice_render(v, out, aux, 256);
                        if (blk >= 180) for (int i = 0; i < 256; i++) e += (double)out[i] * out[i];
                    }
                    CHECK(e > 0.01, "wf12 inspiration: the oration still sounds past its end (looped) (energy %.3f)", e);
                    macro_voice_free(v);
                }
            }
            ps_set(P_TEMPO, 0);
        }

        /* --- s2: the FX bus --- */
        {
            static int16_t buf[8192];
            for (int i = 0; i < 4096; i++) { buf[2 * i] = (int16_t)(i % 10000); buf[2 * i + 1] = (int16_t)(-(i % 10000)); }
            static int16_t keep[8192];
            memcpy(keep, buf, sizeof buf);
            fx_mix(buf, 4096);
            CHECK(!memcmp(buf, keep, sizeof buf), "wf12 fx: the bus is bit-identical with every FX cell off (the gate discipline)");
            CHECK(fx_stut_frames(2, 136) == 19456, "wf12 fx: a 1/4 stutter at 136 BPM is 19456 frames (got %u)", (unsigned)fx_stut_frames(2, 136));
            CHECK(fx_stut_frames(9, 136) == 12971, "wf12 fx: a 1/4T stutter is 2/3 of straight (got %u)", (unsigned)fx_stut_frames(9, 136));
            /* feed a ramp, latch 1/4, and hear the slice loop */
            for (int blk = 0; blk < 200; blk++) {
                for (int i = 0; i < 256; i++) { int vv = (blk * 256 + i) % 20000; buf[2 * i] = (int16_t)vv; buf[2 * i + 1] = (int16_t)vv; }
                fx_mix(buf, 256);
            }
            fxbus_stutter_set(2);
            CHECK(fxbus_stutter_now() == 2, "wf12 fx: the stutter latches");
            {
                static int16_t cap[90000];
                for (int blk = 0; blk < 160; blk++) {
                    for (int i = 0; i < 256; i++) { buf[2 * i] = 0; buf[2 * i + 1] = 0; }
                    fx_mix(buf, 256);
                    memcpy(cap + (size_t)blk * 512, buf, 512 * sizeof(int16_t));
                }
                uint32_t len = fx_stut_len;
                int periodic = len > 0 && len < 39000;
                if (periodic)
                    for (uint32_t k = 100; k < 39000 - len; k++)
                        if (cap[2 * k] != cap[2 * (k + len)]) { periodic = 0; break; }
                CHECK(periodic, "wf12 fx: the latched stutter loops the captured slice (period %u frames)", (unsigned)len);
                const char *pd = getenv("WARP_WF12_PROOF_DIR");
                if (pd) {
                    char wp[700];
                    snprintf(wp, sizeof wp, "%s/stutter-bench.wav", pd);
                    FILE *wf = fopen(wp, "wb");
                    if (wf) {
                        unsigned char h[44];
                        int frames = 40000, data = frames * 4;
                        memcpy(h, "RIFF", 4); wr32le(h + 4, (uint32_t)(36 + data)); memcpy(h + 8, "WAVEfmt ", 8);
                        wr32le(h + 16, 16); wr16le(h + 20, 1); wr16le(h + 22, 2); wr32le(h + 24, 44100);
                        wr32le(h + 28, 44100 * 4); wr16le(h + 32, 4); wr16le(h + 34, 16);
                        memcpy(h + 36, "data", 4); wr32le(h + 40, (uint32_t)data);
                        fwrite(h, 1, 44, wf);
                        fwrite(cap, 2, (size_t)frames * 2, wf);
                        fclose(wf);
                    }
                }
            }
            fxbus_stutter_set(-1);
            CHECK(fxbus_stutter_now() == -1, "wf12 fx: the stutter releases");
            /* gestures fire once and end */
            fxbus_fire(0);
            CHECK(fxbus_gesture_now() == 0, "wf12 fx: RISER fires");
            {
                double e = 0.0;
                for (int blk = 0; blk < 700 && fxbus_gesture_now() >= 0; blk++) {
                    for (int i = 0; i < 256; i++) { buf[2 * i] = 0; buf[2 * i + 1] = 0; }
                    fx_mix(buf, 256);
                    for (int i = 0; i < 512; i++) e += (double)buf[i] * buf[i];
                }
                CHECK(fxbus_gesture_now() == -1, "wf12 fx: RISER ends after 2 bars (never latches)");
                CHECK(e > 1000.0, "wf12 fx: RISER adds its build over silence (energy %.0f)", e);
            }
            fxbus_fire(3);
            for (int blk = 0; blk < 400 && fxbus_gesture_now() >= 0; blk++) fx_mix(buf, 256);
            CHECK(fxbus_gesture_now() == -1, "wf12 fx: SPINBACK ends and live resumes");
        }

        /* --- s2: the grid itself --- */
        CHECK(fxgrid_cell_count() == 34, "wf12 fx grid: 34 active cells (16 held + 14 stutters + 4 gestures), got %d", fxgrid_cell_count());
        {
            fx_cur_row = 0; fx_cur_col = 0;
            fxgrid_cursor_move(1, 1);
            CHECK(fx_cur_row == 1 && fx_cur_col == 1, "wf12 fx grid: the cursor moves");
            fxgrid_cursor_move(-9, -9);
            CHECK(fx_cur_row == 0 && fx_cur_col == 0, "wf12 fx grid: the cursor clamps at the corner");
            fxgrid_cursor_move(99, 99);
            CHECK(fx_cur_row == 4 && fx_cur_col == 7, "wf12 fx grid: the cursor clamps at the far corner");
            int fx0 = stub_ps_fx_n;
            fxgrid_punch_cell(3, 0);   /* held cell id 0 */
            CHECK(stub_ps_fx_n == fx0 + 1 && stub_ps_fx_id == 0 && stub_ps_fx_on == 1, "wf12 fx grid: punching a held cell calls ps_fx on");
            fxgrid_punch_cell(3, 0);
            CHECK(stub_ps_fx_on == 0, "wf12 fx grid: punching it again releases the held cell");
            fxgrid_punch_cell(0, 2);   /* stutter 1/4 */
            CHECK(fxbus_stutter_now() == 2, "wf12 fx grid: punching a stutter latches it");
            fxgrid_punch_cell(0, 3);   /* stutter 1/8 replaces it */
            CHECK(fxbus_stutter_now() == 3, "wf12 fx grid: a second stutter replaces the first (only one at a time)");
            fxgrid_punch_cell(0, 3);
            CHECK(fxbus_stutter_now() == -1, "wf12 fx grid: punching the active stutter releases it");
            fxgrid_punch_cell(2, 0);   /* RISER */
            CHECK(fxbus_gesture_now() == 0, "wf12 fx grid: punching a gesture fires it");
            fx_gest = -1;   /* the test does not render it out */
            fxgrid_punch_cell(0, 7);   /* a blank */
            CHECK(fxbus_stutter_now() == -1 && fxbus_gesture_now() == -1, "wf12 fx grid: a blank cell is a labelled spare, not a fake effect");
        }

        /* --- s2fix: the grid cursor on DEVICE stick ranges ---
         * WF12 tested fxgrid_stick against the raw evdev value with
         * a ±12000 threshold and the suite fed it desktop-scale
         * values, so it passed on the bench while no R36S stick
         * could ever cross the threshold (Ian, on device: "i can't
         * navigate the grid with the left thumbstick"). These checks
         * drive the REAL ev_abs path with the per-device EVIOCGABS
         * ranges the hardware actually reports — the ADC layout
         * (0..4095, centre ~2047) and a small signed layout
         * (-1800..1800) — and assert movement, deadzone, latching
         * and consumption. Every one of them fails against the
         * WF12 code. */
        {
            int sv_have[4], sv_min[4], sv_max[4], sv_flat[4], sv_page = stub_page;
            int sv_adopt = fw_adopt_flag, sv_dev = ev_cur_dev, sv_echo = stub_echo;
            for (int a = 0; a < 4; a++) {
                sv_have[a] = ev_abs_have[0][a]; sv_min[a] = ev_abs_min[0][a];
                sv_max[a] = ev_abs_max[0][a]; sv_flat[a] = ev_abs_flat[0][a];
            }
            /* the FX page, no overlay up */
            fw_adopt_flag = 1;
            vis_active = 0; hooks_active = 0; calib_active = 0; controls_active = 0;
            genre_active = 0; macro_active = 0; dice_active = 0; tess_active = 0;
            idle_active = 0; scope_active = 0;
            stub_page = 15;   /* ECHO */
            stub_echo = 0;    /* the live layer's grid stays out of this: the wf12 cursor is the only consumer on this page */
            stub_line_seq = 0;
            live_mode = LIVE_MACRO;
            ev_cur_dev = 0;
            fx_cur_row = 0; fx_cur_col = 0;
            memset(stick_state, 0, sizeof stick_state);

            /* device A: ADC sticks, 0..4095 centre ~2047, flat 0 */
            for (int a = 0; a < 4; a++) {
                ev_abs_have[0][a] = 1; ev_abs_min[0][a] = 0;
                ev_abs_max[0][a] = 4095; ev_abs_flat[0][a] = 0;
            }
            memset(enc_acc, 0, sizeof enc_acc);
            ev_abs(ABS_X, 2047);
            CHECK(fx_cur_col == 0, "wf12fix fx stick: ADC centre (2047) is rest");
            ev_abs(ABS_X, 2700);   /* 32% of travel: past the 0.3 deadzone */
            CHECK(fx_cur_col == 1 && fx_cur_row == 0, "wf12fix fx stick: ADC 2700 (32%%) moves the cursor one cell right");
            CHECK(enc_acc[E_SELECT] == 0 && enc_acc[E_PRESET] == 0, "wf12fix fx stick: a consumed deflection never reaches page navigation");
            ev_abs(ABS_X, 4095);   /* still deflected: the edge latch holds */
            CHECK(fx_cur_col == 1, "wf12fix fx stick: holding the deflection does not repeat the step");
            ev_abs(ABS_X, 2047);
            ev_abs(ABS_X, 4095);
            CHECK(fx_cur_col == 2, "wf12fix fx stick: a fresh flick steps again");
            ev_abs(ABS_X, 2047);
            ev_abs(ABS_X, 2600);   /* 27% of travel: inside the deadzone */
            CHECK(fx_cur_col == 2, "wf12fix fx stick: ADC 2600 (27%%) is inside the deadzone");
            ev_abs(ABS_X, 2047);
            ev_abs(ABS_X, 0);      /* full deflection the other way */
            CHECK(fx_cur_col == 1, "wf12fix fx stick: ADC 0 steps back left");
            ev_abs(ABS_X, 2047);
            ev_abs(ABS_Y, 4095);   /* down */
            CHECK(fx_cur_row == 1 && fx_cur_col == 1, "wf12fix fx stick: ADC Y full deflection moves the cursor down");
            ev_abs(ABS_Y, 2047);
            ev_abs(ABS_Y, 0);      /* up */
            CHECK(fx_cur_row == 0, "wf12fix fx stick: ADC Y 0 moves the cursor back up");
            ev_abs(ABS_Y, 2047);

            /* device B: a small signed range, -1800..1800 centre 0 —
             * the other layout device logs have shown */
            for (int a = 0; a < 4; a++) {
                ev_abs_have[0][a] = 1; ev_abs_min[0][a] = -1800;
                ev_abs_max[0][a] = 1800; ev_abs_flat[0][a] = 0;
            }
            fx_cur_row = 0; fx_cur_col = 0;
            ev_abs(ABS_X, 0);
            CHECK(fx_cur_col == 0, "wf12fix fx stick: signed centre (0) is rest");
            ev_abs(ABS_X, 400);    /* 22%: inside the deadzone */
            CHECK(fx_cur_col == 0, "wf12fix fx stick: signed 400 (22%%) is inside the deadzone");
            ev_abs(ABS_X, 0);
            ev_abs(ABS_X, 1800);   /* full deflection */
            CHECK(fx_cur_col == 1, "wf12fix fx stick: signed full deflection (1800) moves the cursor");
            ev_abs(ABS_X, 0);
            ev_abs(ABS_X, -1800);
            CHECK(fx_cur_col == 0, "wf12fix fx stick: signed -1800 moves the cursor back");
            ev_abs(ABS_X, 0);

            /* off the FX page the same events are NOT consumed:
             * the cursor stays put and the stick keeps its ordinary
             * job (page navigation, as the v38 checks assert). */
            stub_page = 5;   /* a mid-cycle firmware page (GLOBAL would take the turn into VIS, MAIN would wrap) */
            memset(enc_acc, 0, sizeof enc_acc);
            memset(stick_state, 0, sizeof stick_state);
            ev_abs(ABS_X, 4095);
            CHECK(fx_cur_col == 0 && fx_cur_row == 0, "wf12fix fx stick: off the FX page the cursor does not move");
            CHECK(enc_acc[E_SELECT] == 1, "wf12fix fx stick: off the FX page the deflection falls through to page navigation");
            ev_abs(ABS_X, 0);
            memset(stick_state, 0, sizeof stick_state);

            for (int a = 0; a < 4; a++) {
                ev_abs_have[0][a] = sv_have[a]; ev_abs_min[0][a] = sv_min[a];
                ev_abs_max[0][a] = sv_max[a]; ev_abs_flat[0][a] = sv_flat[a];
            }
            stub_page = sv_page; fw_adopt_flag = sv_adopt; ev_cur_dev = sv_dev; stub_echo = sv_echo;
        }

        /* --- s3: Plaits polish --- */
        {
            int ok = 1, distinct = 1;
            for (int i = 0; i < MACRO_NENGINES; i++) {
                const macro_model_info_t *mi = macro_model_info_for(i);
                if (!mi->plain[0] || !mi->harm[0] || !mi->timb[0] || !mi->morph[0]) ok = 0;
                for (int j = i + 1; j < MACRO_NENGINES; j++)
                    if (!strcmp(macro_model_info_for(j)->plain, mi->plain)) distinct = 0;
            }
            CHECK(ok, "wf12 plaits: every model has a plain name and per-model knob meanings");
            CHECK(distinct, "wf12 plaits: the plain model names are distinct");
            CHECK(macro_quantise_note_root(60, 60) == 60, "wf12 plaits: an in-key note is untouched");
            CHECK(macro_quantise_note_root(62, 60) == 63, "wf12 plaits: D over C root snaps up to the scale (Eb)");
            CHECK(macro_quantise_note_root(61, 60) == 60, "wf12 plaits: C# over C root snaps to the scale");
            CHECK(macro_quantise_note_root(71, 60) == 70, "wf12 plaits: B over C root snaps to the scale (Bb)");
            int allin = 1;
            for (int n = 40; n < 90; n++) {
                int q = macro_quantise_note_root(n, 57), pc = ((q - 57) % 12 + 12) % 12;
                if (!(pc == 0 || pc == 3 || pc == 5 || pc == 7 || pc == 10)) allin = 0;
            }
            CHECK(allin, "wf12 plaits: every quantised note lands in the world scale");
        }

        /* --- s5: the render mode --- */
        CHECK(warp_render640_now() == 0, "wf12 render: boots to NATIVE (session-only discipline)");
        warp_render640_set(1);
        CHECK(warp_render640_now() == 1, "wf12 render: 640x480 mode engages");
        warp_render640_set(0);
        CHECK(warp_render640_now() == 0, "wf12 render: back to native");

        /* --- s6: the scope strip --- */
        CHECK(scope_strip_ok(), "wf12 scope: the bottom label strip cannot overlap, any instrument or theme");

        /* --- s7 + s8: VIS steering and fullscreen controls --- */
        {
            /* RY down releases the meld (s8) */
            idle_active = 1;
            vis_idle_steer(3, -0.8f);   /* up */
            vis_meld_probe_set(0.2f);
            CHECK(vis_meld_env_now() > 0.8f, "wf12 vis: RY up still raises the meld (got %.2f)", (double)vis_meld_env_now());
            vis_idle_steer(3, 0.8f);    /* down */
            vis_meld_probe_set(0.9f);
            CHECK(vis_meld_env_now() < 0.4f, "wf12 s8: RY down releases the meld (got %.2f)", (double)vis_meld_env_now());
            vis_idle_steer(3, 0.0f);
            /* RX sideways lean (s7): identical instances feel no
             * pull, so any movement is the lean itself. */
            for (int p = 0; p < DFR_POINTS; p++) { vd_ix[0][p] = 50; vd_ix[1][p] = 50; vd_iy[0][p] = 60; vd_iy[1][p] = 60; }
            vis_idle_steer(2, 1.0f);
            vis_meld_probe_set(1.0f);
            vis_meld_apply(2, NULL, 0.0f);
            CHECK(vd_ix[0][0] > 65, "wf12 s7: RX leans the meld sideways (x %d, want ~78)", vd_ix[0][0]);
            int lx = vd_ix[0][0];
            vis_idle_steer(2, 0.0f);
            vis_meld_probe_set(1.0f);
            vis_meld_apply(2, NULL, 0.0f);
            CHECK(vd_ix[0][0] == lx, "wf12 s7: RX at centre is exactly zero effect (%d vs %d)", vd_ix[0][0], lx);
            vis_idle_steer(2, -1.0f);
            vis_meld_probe_set(1.0f);
            vis_meld_apply(2, NULL, 0.0f);
            CHECK(vd_ix[0][0] < lx - 20, "wf12 s7: RX left leans the other way (x %d)", vd_ix[0][0]);
            for (int p = 0; p < DFR_POINTS; p++) { vd_ix[0][p] = vd_ix[1][p] = vd_iy[0][p] = vd_iy[1][p] = 0; }
            vis_meld_probe_set(0.0f);
            vis_idle_steer(2, 0.0f);
            idle_active = 0;
        }
    }


    /* ================================================================
     * wf13: BREAKS — the seventh track and its live-chop engine
     * (DSP 44). The bank: two synthetic 4-bar loops at 150 BPM
     * geometry (loop 282240 frames, a 32nd = 2205, an eighth =
     * 4410; source rate 0.5, a slice = 4410 source frames):
     *   a-clicks.wav — slices 0, 8, 16, 24 open with a 1000-frame
     *     DC click (amplitudes 6000, 12000, 18000, 24000), every
     *     other slice silent: onsets and slice identity are
     *     measurable to the sample, with no content in between.
     *   b-tone.wav — the same four slices open with a 4000-frame
     *     440 Hz burst (8000 output frames), the rest silent:
     *     pitch and gates are measurable.
     * ================================================================ */
    {
        (void)!system("rm -rf /tmp/warp-test-wf13");
        (void)!system("python3 -c \""
            "import wave,struct,math,os\n"
            "base='/tmp/warp-test-wf13'\n"
            "os.makedirs(base+'/breaks',exist_ok=True)\n"
            "def w(path,fn):\n"
            "    f=wave.open(path,'wb'); f.setnchannels(1); f.setsampwidth(2); f.setframerate(44100)\n"
            "    f.writeframes(b''.join(struct.pack('<h',fn(i)) for i in range(141120)))\n"
            "    f.close()\n"
            "w(base+'/breaks/a-clicks.wav', lambda i: (6000 + (i//4410)*750) if (i//4410) % 8 == 0 and i % 4410 < 1000 else 0)\n"
            "w(base+'/breaks/b-tone.wav', lambda i: int(10000*math.sin(2*math.pi*440*i/44100)) if (i//4410) % 8 == 0 and i % 4410 < 4000 else 0)\n"
            "\"");
        samples_scan("/tmp/warp-test-wf13");
        CHECK(samples_breaks() == 2, "wf13 bank: 2 breaks scanned (got %d)", samples_breaks());
        CHECK(!strcmp(samples_break_name(0), "breaks/a-clicks.wav"), "wf13 bank: name order (%s)", samples_break_name(0));
        ps_set(P_TEMPO, 14);   /* 150 BPM: loop 282240, 32nd 2205, eighth 4410 */

        static float bkbuf[400000];
        static long bk_f;   /* the append cursor: BK_RENDER continues where the last call stopped */
        /* render helper: n more frames of a voice, appended into bkbuf */
        #define BK_RENDER(v, n) do { float _o[256], _a[256]; long _t = 0; \
            while (_t < (n)) { int _c = (n) - _t > 256 ? 256 : (int)((n) - _t); \
                stub_transport_advance((uint32_t)_c); \
                macro_voice_render((v), _o, _a, (uint32_t)_c); \
                for (int _i = 0; _i < _c; _i++) bkbuf[bk_f + _i] = _o[_i]; bk_f += _c; _t += _c; } } while (0)
        /* first frame >= from where |x| > thr */
        #define BK_ONSET(from, thr) ({ long _r = -1; for (long _i = (from); _i < 399000; _i++) { float _a = bkbuf[_i] < 0 ? -bkbuf[_i] : bkbuf[_i]; if (_a > (thr)) { _r = _i; break; } } _r; })
        #define BK_PEAK(from, to) ({ float _p = 0; for (long _i = (from); _i < (to); _i++) { float _a = bkbuf[_i] < 0 ? -bkbuf[_i] : bkbuf[_i]; if (_a > _p) _p = _a; } _p; })

        /* --- the engine exists in the bank, appended --- */
        CHECK(ps_track_nengines(0) == 46 && !strcmp(ps_track_engine_name(0, 45), "BREAKS"),
              "wf13 engines: engine 46 is BREAKS, appended at the end of the bank");

        /* --- pattern playback: slices in order, on the eighth grid --- */
        {
            macro_voice_t *v = macro_voice_new();
            CHECK(v != NULL, "wf13 breaks: voice created");
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);   /* WARP 0, VARIATION 0, FEEDBACK 0, FILTER off */
                warp_breaks_set_file(v, 0);
                warp_breaks_read_t rd;
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                warp_breaks_read(v, &rd);
                int ident = 1;
                for (int e = 0; e < 32; e++) if (rd.slice_of[e] != e || rd.warp_of[e] != 0) ident = 0;
                CHECK(ident && rd.has_loop && rd.file_idx == 0,
                      "wf13 breaks: VARIATION 0 is the plain pattern (32 slices in order)");
                BK_RENDER(v, 256 * 880);
                long o0 = BK_ONSET(0, 0.045f), o1 = BK_ONSET(2500, 0.045f), o2 = BK_ONSET(73000, 0.045f), o3 = BK_ONSET(144000, 0.045f);
                CHECK(o0 >= 0 && o0 <= 64, "wf13 breaks: the first slice sounds at the phrase head (%ld)", o0);
                CHECK(o1 > 0 && labs(o1 - 70560) <= 64, "wf13 breaks: slice 9 on the eighth grid (%ld, want 70560)", o1);
                CHECK(o2 > 0 && labs(o2 - 141120) <= 64, "wf13 breaks: slice 17 on the eighth grid (%ld, want 141120)", o2);
                CHECK(o3 > 0 && labs(o3 - 211680) <= 64, "wf13 breaks: slice 25 on the eighth grid (%ld, want 211680)", o3);
                float p0 = BK_PEAK(0, 2000), p1 = BK_PEAK(70560, 72560);
                CHECK(p0 > 0.150f && p0 < 0.180f, "wf13 breaks: slice 1 at its own level (%.3f, want ~0.165)", (double)p0);
                CHECK(p1 > 0.310f && p1 < 0.350f, "wf13 breaks: slice 9 is slice 9, not a repeat (%.3f, want ~0.330)", (double)p1);
                macro_voice_free(v);
            }
        }

        /* --- play-through: a hit rings past the next boundary --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 1);   /* the tone loop: 8000-frame bursts */
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(v, 256 * 40);
                float tail = BK_PEAK(6000, 8000);   /* slice 1's hit was at 4410; slice 0 still sounds */
                CHECK(tail > 0.09f, "wf13 breaks: a slice plays THROUGH the next boundary (tail %.3f)", (double)tail);
                macro_voice_free(v);
            }
        }

        /* --- one-shot: fires on the next 32nd, sample-exact --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(v, 2560);                 /* pos32 = 1.16: the next 32nd is frame 4410 */
                warp_breaks_oneshot(v, 8);          /* slice 9: peak ~0.330 */
                BK_RENDER(v, 256 * 24);
                long o = BK_ONSET(2560, 0.2f);
                CHECK(o > 0 && labs(o - 4410) <= 64, "wf13 breaks: the one-shot lands on the next 32nd (%ld, want 4410)", o);
                macro_voice_free(v);
            }
        }

        /* --- REPEAT roll: entry on a pattern hit, repeats on the
         * set rate, release resolving at the next pattern hit --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                warp_breaks_set_roll(v, 2, 0);      /* 1/16, PLAIN */
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(v, 256 * 273);            /* to 69888 */
                warp_breaks_hold(v, 0, 1);          /* REPEAT held: entry at the next 16th (70560, slice 9) */
                BK_RENDER(v, 256 * 63);             /* to 86016 */
                warp_breaks_hold(v, 0, 0);          /* released */
                BK_RENDER(v, 256 * 80);
                long r0 = BK_ONSET(70000, 0.045f), r1 = BK_ONSET(73000, 0.045f),
                     r2 = BK_ONSET(77500, 0.045f), r3 = BK_ONSET(82000, 0.045f);
                CHECK(r0 > 0 && labs(r0 - 70560) <= 64, "wf13 roll: entry on the next 16th (%ld, want 70560)", r0);
                CHECK(labs((r1 - r0) - 4410) <= 16, "wf13 roll: repeats at the set 1/16 (%ld apart)", r1 - r0);
                CHECK(labs((r2 - r1) - 4410) <= 16 && labs((r3 - r2) - 4410) <= 16,
                      "wf13 roll: the rate holds (%ld, %ld)", r2 - r1, r3 - r2);
                float q0 = BK_PEAK(r0, r0 + 1000), q1 = BK_PEAK(r1, r1 + 1000), q2 = BK_PEAK(r2, r2 + 1000);
                CHECK(q0 > 0.30f && q1 > 0.30f && q1 < 0.36f && q2 > 0.30f && q2 < 0.36f,
                      "wf13 roll: every repeat is the entry slice (%.3f %.3f %.3f, want ~0.330)", (double)q0, (double)q1, (double)q2);
                long res = BK_ONSET(86016, 0.045f);   /* after the release the repeats must stop */
                CHECK(res < 0 || res >= 105840, "wf13 roll: release resolves — no repeat sounds on (%ld)", res);
                macro_voice_free(v);
            }
        }

        /* --- BUILD: the interval escalates a beat at a time --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                warp_breaks_hold(v, 1, 1);
                bk_f = 0;          /* BUILD held before the phrase */
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(v, 256 * 200);
                long b0 = BK_ONSET(0, 0.045f), b1 = BK_ONSET(2500, 0.045f), b2 = BK_ONSET(20000, 0.045f),
                     b3 = BK_ONSET(29000, 0.045f), b4 = BK_ONSET(38000, 0.045f), b5 = BK_ONSET(42000, 0.045f);
                CHECK(b0 >= 0 && b0 <= 64, "wf13 build: entry at the phrase head (%ld)", b0);
                CHECK(labs(b1 - 17640) <= 64, "wf13 build: beat 1 at a quarter (%ld, want 17640)", b1);
                CHECK(labs(b2 - 26460) <= 64, "wf13 build: beat 2 at an eighth (%ld, want 26460)", b2);
                CHECK(labs(b3 - 35280) <= 64, "wf13 build: the eighth again, still beat 2 (%ld, want 35280)", b3);
                CHECK(labs(b4 - 39705) <= 64 && labs(b5 - 44100) <= 64,
                      "wf13 build: beat 3 at sixteenths (%ld, %ld, want 39705, 44100)", b4, b5);
                macro_voice_free(v);
            }
        }

        /* --- ECHO: dotted-8th repeats, quieter each time --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                warp_breaks_hold(v, 3, 1);
                bk_f = 0;          /* ECHO */
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(v, 256 * 80);
                long e0 = BK_ONSET(0, 0.045f), e1 = BK_ONSET(2500, 0.045f), e2 = BK_ONSET(9000, 0.03f);
                CHECK(e0 >= 0 && e0 <= 64 && labs(e1 - 6615) <= 64 && labs(e2 - 13230) <= 64,
                      "wf13 echo: repeats on the dotted 8th (%ld, %ld, %ld)", e0, e1, e2);
                float g0 = BK_PEAK(e0, e0 + 1000), g1 = BK_PEAK(e1, e1 + 1000), g2 = BK_PEAK(e2, e2 + 1000);
                CHECK(g1 > g0 * 0.66f && g1 < g0 * 0.84f, "wf13 echo: repeat 1 is -2.5 dB (%.3f of %.3f)", (double)g1, (double)g0);
                CHECK(g2 > g0 * 0.48f && g2 < g0 * 0.65f, "wf13 echo: repeat 2 is -5 dB (%.3f of %.3f)", (double)g2, (double)g0);
                macro_voice_free(v);
            }
        }

        /* --- UP flavour: a whole tone up per repeat --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 1);         /* the tone loop */
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                warp_breaks_set_roll(v, 0, 1);      /* 1/4, UP */
                warp_breaks_hold(v, 0, 1);
                BK_RENDER(v, 256 * 220);
                /* zero crossings in a window -> frequency */
                #define BK_FREQ(from, to) ({ long _zc = 0; for (long _i = (from) + 1; _i < (to); _i++) \
                    if ((bkbuf[_i - 1] < 0) != (bkbuf[_i] < 0)) _zc++; \
                    (double)_zc / 2.0 / ((double)((to) - (from)) / 44100.0); })
                double f0 = BK_FREQ(600, 6600), f1 = BK_FREQ(18240, 24240), f2 = BK_FREQ(35880, 41880);
                CHECK(f0 > 205 && f0 < 235, "wf13 up: the entry hit is the repitched tone (%.0f Hz, want ~220)", f0);
                CHECK(f1 > 232 && f1 < 262, "wf13 up: repeat 1 is a whole tone up (%.0f Hz, want ~247)", f1);
                CHECK(f2 > 261 && f2 < 294, "wf13 up: repeat 2 is two whole tones up (%.0f Hz, want ~277)", f2);
                macro_voice_free(v);
            }
        }

        /* --- SHRINK: quieter and shorter per repeat --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 1);
                warp_breaks_set_roll(v, 0, 3);
                bk_f = 0;      /* 1/4, SHRINK */
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                warp_breaks_hold(v, 0, 1);
                BK_RENDER(v, 256 * 440);
                float s0 = BK_PEAK(0, 3000), s2 = BK_PEAK(35280, 38280);
                CHECK(s2 > s0 * 0.62f && s2 < s0 * 0.83f, "wf13 shrink: repeat 2 is -2.8 dB (%.3f of %.3f)", (double)s2, (double)s0);
                /* repeat 6 starts at 105840; its gate is 4410 of the 8000-frame burst */
                float late = BK_PEAK(105840 + 6000, 105840 + 9000), early = BK_PEAK(6000, 9000);
                CHECK(late < early * 0.02f, "wf13 shrink: repeat 6 is gated shut (late %.3f vs %.3f)", (double)late, (double)early);
                macro_voice_free(v);
            }
        }

        /* --- STRETCH hold: a hit smears across its slot --- */
        {
            macro_voice_t *va = macro_voice_new(), *vb = macro_voice_new();
            if (va && vb) {
                float ea = 0, eb = 0;
                macro_voice_engine_raw(va, 44);
                macro_voice_params(va, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(va, 0);
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(va, 256 * 40);
                for (long i = 2500; i < 8000; i++) ea += bkbuf[i] * bkbuf[i];
                macro_voice_engine_raw(vb, 44);
                macro_voice_params(vb, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(vb, 0);
                warp_breaks_hold(vb, 2, 1);         /* STRETCH */
                bk_f = 0;
                stub_transport_seek(0.0);   /* wf14: the scenario starts at the cycle head */
                BK_RENDER(vb, 256 * 40);
                for (long i = 2500; i < 8000; i++) eb += bkbuf[i] * bkbuf[i];
                CHECK(eb > ea + 0.0005f, "wf13 stretch: the held stretch smears the click (%.4f vs %.4f)", (double)eb, (double)ea);
                macro_voice_free(va);
                macro_voice_free(vb);
            }
        }

        /* --- VARIATION: deterministic under a seed; FREEZE holds it --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 1.0f, 1.0f, 0.0f, 0.5f);   /* WARP 127, VARIATION 127 */
                warp_breaks_set_file(v, 0);
                warp_breaks_seed(v, 12345u);
                warp_breaks_read_t r1, r2, r3;
                warp_breaks_read(v, &r1);
                CHECK(r1.gen_var == 127 && r1.gen_warp == 127, "wf13 var: provenance reads back (var %d, warp %d)", r1.gen_var, r1.gen_warp);
                int diffs = 0;
                for (int e = 0; e < 32; e++) if (r1.slice_of[e] != e) diffs++;
                CHECK(diffs >= 3, "wf13 var: VARIATION 127 rearranges the pattern (%d eighths moved)", diffs);
                warp_breaks_seed(v, 12345u);
                warp_breaks_read(v, &r2);
                CHECK(!memcmp(r1.slice_of, r2.slice_of, 32) && !memcmp(r1.warp_of, r2.warp_of, 32),
                      "wf13 var: the same seed regenerates the same pattern");
                warp_breaks_seed(v, 777u);
                warp_breaks_read(v, &r3);
                CHECK(memcmp(r1.slice_of, r3.slice_of, 32) != 0, "wf13 var: another seed, another pattern");
                warp_breaks_set_freeze(v, 1);
                warp_breaks_seed(v, 999u);          /* a reseed must not move a frozen pattern */
                warp_breaks_read(v, &r2);
                CHECK(!memcmp(r3.slice_of, r2.slice_of, 32), "wf13 freeze: the pattern holds verbatim");
                warp_breaks_set_freeze(v, 0);
                macro_voice_free(v);
            }
        }

        /* --- the track in the mix: silence without a loop, sound with one --- */
        {
            static int16_t pcm[512 * 2];
            breaks_mix(pcm, 512);          /* creates the voice (binds file 0) */
            for (int i = 0; i < 512 * 2; i++) pcm[i] = (int16_t)(i * 7 % 2000 - 1000);
            static int16_t before[512 * 2];
            memcpy(before, pcm, sizeof pcm);
            samples_clear();               /* the empty bank: no loop anywhere */
            breaks_file = -1;
            warp_breaks_set_file(breaks_voice, -1);
            breaks_mix(pcm, 512);
            CHECK(!memcmp(before, pcm, sizeof pcm), "wf13 mix: no loop loaded, the PCM is bit-identical");
            samples_scan("/tmp/warp-test-wf13");
            breaks_file = 0;
            warp_breaks_set_file(breaks_voice, 0);
            ps_breaks_mute(1);
            breaks_mix(pcm, 512);
            CHECK(!memcmp(before, pcm, sizeof pcm), "wf13 mix: muted, the PCM is bit-identical");
            ps_breaks_mute(0);
            CHECK(ps_breaks_level_now() == 100 && ps_breaks_mute_now() == 0,
                  "wf13 mix: the BREAKS strip defaults to the HOOK law (level 100, unmuted)");
            /* wf14: the track picks up at the transport's position
             * -- place it on slice 8's click (step 32), and advance
             * it between calls as the device's ps_render would */
            stub_transport_seek(96.35);
            memset(pcm, 0, sizeof pcm);
            breaks_mix(pcm, 512);
            stub_transport_advance(512);
            breaks_mix(pcm, 512);
            long e = 0;
            for (int i = 0; i < 512 * 2; i++) e += pcm[i] * pcm[i];
            CHECK(e > 100000, "wf13 mix: with a loop bound the track sounds in the mix (%ld)", e);
            CHECK(ps_breaks_meter_now() > 0.0f, "wf13 mix: the meter moves (%.3f)", (double)ps_breaks_meter_now());
        }

        /* --- the page, through the real evdev path --- */
        {
            stub_page = 16;
            idle_active = 0;
            breaks_open();
            CHECK(breaks_active == 1 && page_cycle_index() == 24 && page_cycle_total() == 26,
                  "wf13 page: BREAKS sits at 24/26, between OSCILLOSCOPE and CONTROLS");
            /* the stick, on the device-realistic ADC range (the wf12fix path) */
            for (int a = 0; a < 4; a++) {
                ev_abs_have[0][a] = 1; ev_abs_min[0][a] = 0;
                ev_abs_max[0][a] = 4095; ev_abs_flat[0][a] = 0;
            }
            ev_cur_dev = 0;
            brk_cursor = 5;
            ev_abs(ABS_X, 4095);
            CHECK(brk_cursor == 6, "wf13 page: ADC full deflection steps the cursor (%d)", brk_cursor);
            ev_abs(ABS_X, 2047);
            ev_abs(ABS_X, 0);
            CHECK(brk_cursor == 5, "wf13 page: ADC 0 steps it back (%d)", brk_cursor);
            ev_abs(ABS_X, 2047);
            ev_abs(ABS_Y, 4095);
            CHECK(brk_cursor == 13, "wf13 page: stick down moves a bar (%d)", brk_cursor);
            ev_abs(ABS_Y, 2047);
            /* edge exit: past slice 32 leaves to CONTROLS, past slice 1 back to OSCILLOSCOPE */
            brk_cursor = 31;
            ev_abs(ABS_X, 4095);
            CHECK(breaks_active == 0 && controls_active == 1, "wf13 page: past the last slice leaves to CONTROLS");
            controls_active = 0;
            breaks_open();
            ev_abs(ABS_X, 2047);   /* centre on the page: the stick latch clears */
            brk_cursor = 0;
            ev_abs(ABS_X, 0);
            CHECK(breaks_active == 0 && scope_active == 1, "wf13 page: past the first slice leaves to OSCILLOSCOPE");
            scope_active = 0;
            ev_abs(ABS_X, 2047);
            /* D-pad through ev_key: rate and flavour */
            breaks_open();
            brk_rate = 2; brk_flavour = 0;
            ev_key(BTN_DPAD_UP, 1);
            CHECK(brk_rate == 3, "wf13 page: D-pad up steps the roll rate to 1/32 (%d)", brk_rate);
            ev_key(BTN_DPAD_DOWN, 1);
            CHECK(brk_rate == 2, "wf13 page: D-pad down steps it back (%d)", brk_rate);
            ev_key(BTN_DPAD_LEFT, 1);
            CHECK(brk_flavour == 3, "wf13 page: D-pad left wraps the flavour to SHRINK (%d)", brk_flavour);
            ev_key(BTN_DPAD_RIGHT, 1);
            CHECK(brk_flavour == 0, "wf13 page: D-pad right wraps it back to PLAIN (%d)", brk_flavour);
            /* X hold through ev_key: the engine sees the hold */
            {
                warp_breaks_read_t rd;
                ev_key(BTN_NORTH, 1);
                warp_breaks_read(breaks_voice, &rd);
                CHECK(rd.held_fx == 0, "wf13 page: X holds REPEAT in the engine");
                ev_key(BTN_NORTH, 0);
                warp_breaks_read(breaks_voice, &rd);
                CHECK(rd.held_fx == -1, "wf13 page: releasing X releases the hold");
            }
            /* R1 steps LO-FI, FN toggles FREEZE */
            ev_key(BTN_TR, 1);
            CHECK(brk_lofi == 1, "wf13 page: R1 steps LO-FI (%d)", brk_lofi);
            ev_key(BTN_MODE, 1);
            CHECK(brk_freeze == 1, "wf13 page: FN freezes (%d)", brk_freeze);
            ev_key(BTN_MODE, 1);
            CHECK(brk_freeze == 0, "wf13 page: FN thaws (%d)", brk_freeze);
            brk_lofi = 0;
            warp_breaks_set_lofi(breaks_voice, 0);
            /* the knob strip cells are the page's four knobs */
            {
                const char *nm = NULL; char val[40]; int sel = 0;
                knob_sel = 0;
                CHECK(host_strip_cell(0, &nm, val, sizeof val, &sel) == 1 && nm && !strcmp(nm, "VARIATION") && sel == 1,
                      "wf13 page: strip cell 1 is VARIATION, selected");
                CHECK(host_strip_cell(3, &nm, val, sizeof val, &sel) == 1 && nm && !strcmp(nm, "FILTER"),
                      "wf13 page: strip cell 4 is FILTER");
                breaks_param_adjust(1, 4);
                CHECK(brk_var == 4, "wf13 page: RY turns VARIATION (%d)", brk_var);
                brk_var = 0;
            }
            breaks_close();
            /* RS-X on the page steps the file (the vstep hook) */
            breaks_open();
            breaks_file_step(1);
            CHECK(breaks_file == 1, "wf13 page: RS-X steps the loop file (%d)", breaks_file);
            breaks_file_step(-1);
            CHECK(breaks_file == 0, "wf13 page: and back (%d)", breaks_file);
            breaks_close();
            /* the page renders (nonzero pixels, the strip lit) */
            breaks_open();
            memset(frame640, 0, sizeof frame640);
            render_breaks();
            int nz = 0, green = 0;
            for (int i = 0; i < 640 * 480; i++) {
                if (frame640[i]) nz++;
                if (frame640[i] == BRK_GREEN) green++;
            }
            CHECK(nz > 20000, "wf13 page: the page draws (%d px)", nz);
            CHECK(green > 500, "wf13 page: the playhead cell is lit in the track green (%d px)", green);
            breaks_close();
        }
        ps_set(P_TEMPO, 0);
        #undef BK_RENDER
        #undef BK_ONSET
        #undef BK_PEAK
        #undef BK_FREQ
    }

    /* ================= wf14: the transport lock =================
     * Both loop engines read their cycle position from the
     * transport (the ps_cycle_pos stub above, advanced per chunk
     * BEFORE the render, as ps_render precedes the mix on device).
     * The wf13 bank is still scanned: file 0 = clicks at slices
     * 0/8/16/24 with rising levels, file 1 = tone bursts. At
     * 150 BPM and 44100 Hz: loop 282240, a 32nd 2205 frames. */
    {
        static float w14buf[400000];
        static long w14_f;
        #define W14_RENDER(v, n) do { float _o[256], _a[256]; long _t = 0; \
            while (_t < (n)) { int _c = (n) - _t > 256 ? 256 : (int)((n) - _t); \
                stub_transport_advance((uint32_t)_c); \
                macro_voice_render((v), _o, _a, (uint32_t)_c); \
                for (int _i = 0; _i < _c; _i++) w14buf[w14_f + _i] = _o[_i]; w14_f += _c; _t += _c; } } while (0)
        #define W14_ONSET(from, thr) ({ long _r = -1; for (long _i = (from); _i < w14_f; _i++) { float _a = w14buf[_i] < 0 ? -w14buf[_i] : w14buf[_i]; if (_a > (thr)) { _r = _i; break; } } _r; })
        extern double warp_break_loop_frames(int bpm);
        host_audio_rate_set(44100);
        ps_set(P_TEMPO, 14);   /* 150 BPM */

        /* --- phase entry: unmuting mid-cycle picks the loop up
         * at the transport's step, at the transport's offset --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                stub_transport_seek(156.0);   /* beat 6.5: step 52 of the phrase */
                w14_f = 0;
                W14_RENDER(v, 256);
                warp_breaks_read_t rd;
                warp_breaks_read(v, &rd);
                CHECK(rd.step32 == 52, "wf14 entry: the voice picks up at the transport's step (got %d, want 52)", rd.step32);
                W14_RENDER(v, 27000);
                /* the next click in the file is slice 16's, at step
                 * 64: (64 - 52) 32nds after the render began */
                long o = W14_ONSET(256, 0.2f);
                CHECK(o > 0 && labs(o - 26460) <= 64, "wf14 entry: the dictated grid holds (slice 16 onset %ld, want 26460)", o);
                macro_voice_free(v);
            }
        }

        /* --- tempo follow: a mid-cycle tempo change moves the
         * loop's cycle head to the transport's new wrap --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                stub_transport_seek(0.0);
                w14_f = 0;
                W14_RENDER(v, 200000);            /* at 150 BPM: the transport sits at ~272.1 ticks */
                ps_set(P_TEMPO, 24);              /* 160 BPM, mid-cycle */
                double tpf = 160.0 * 24.0 / (60.0 * 44100.0);
                long expect = -1;
                for (int c = 0; c < 600 && expect < 0; c++) {
                    double before = stub_cycle_ticks;
                    long base = w14_f;
                    W14_RENDER(v, 256);
                    if ((before + 256.0 * tpf) >= 384.0)
                        expect = base + (long)((384.0 - before) / tpf);
                }
                CHECK(expect > 0, "wf14 tempo: the transport wrapped inside the hunt window");
                long o = expect > 512 ? W14_ONSET(expect - 512, 0.1f) : -1;   /* slice 0's click is the quietest (0.165) */
                CHECK(o > 0 && expect > 0 && labs(o - expect) <= 64,
                      "wf14 tempo: the cycle head sounds at the new tempo's wrap (onset %ld, transport wrap %ld; the old tempo's wrap was 282240)", o, expect);
                ps_set(P_TEMPO, 14);
                macro_voice_free(v);
            }
        }

        /* --- file change mid-cycle: the position survives --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                stub_transport_seek(96.0);   /* beat 4: step 32 */
                w14_f = 0;
                W14_RENDER(v, 256 * 4);
                warp_breaks_set_file(v, 1);   /* the tone loop, mid-cycle */
                long mark = w14_f;
                W14_RENDER(v, 256);
                warp_breaks_read_t rd;
                warp_breaks_read(v, &rd);
                CHECK(rd.step32 >= 32 && rd.step32 <= 36,
                      "wf14 file change: the position survives the change (step %d, want ~32, not 0)", rd.step32);
                /* the dictated step is s16 16 -> slice 8, whose
                 * tone burst sounds from the change */
                double e = 0.0;
                for (long i = mark; i < mark + 256; i++) e += (double)w14buf[i] * w14buf[i];
                CHECK(e > 1.0, "wf14 file change: the new file sounds at the dictated slice (energy %.2f)", e);
                macro_voice_free(v);
            }
        }

        /* --- frame-domain honesty: a device that negotiated
         * 48000 plays the same music, in sync --- */
        {
            host_audio_rate_set(48000);
            double lf = warp_break_loop_frames(150);
            CHECK(labs((long)lf - 307200) <= 1, "wf14 rate: the loop is 307200 frames at 150 BPM on a 48000 device (got %.0f)", lf);
            macro_voice_t *v = macro_voice_new();
            if (v) {
                macro_voice_engine_raw(v, 44);
                macro_voice_params(v, 0.0f, 0.0f, 0.0f, 0.5f);
                warp_breaks_set_file(v, 0);
                stub_transport_seek(0.0);
                w14_f = 0;
                W14_RENDER(v, 256 * 320);          /* 81920 frames: a 32nd is 2400 here */
                long o = W14_ONSET(70000, 0.2f);
                CHECK(o > 0 && labs(o - 76800) <= 64, "wf14 rate: slice 8 lands on the 48000 grid (onset %ld, want 76800)", o);
                W14_RENDER(v, 310000 - 81920);
                long o2 = W14_ONSET(300000, 0.1f);   /* slice 0's click again */
                CHECK(o2 > 0 && labs(o2 - 307200) <= 64, "wf14 rate: the cycle wraps at 307200 (onset %ld)", o2);
                macro_voice_free(v);
            }
            host_audio_rate_set(44100);
            CHECK(labs((long)warp_break_loop_frames(150) - 282240) <= 1,
                  "wf14 rate: back at 44100 the loop is 282240 (got %.0f)", warp_break_loop_frames(150));
        }

        /* --- BREAKBEAT: a strike jumps the playhead (kept from
         * wf12); once the jumped playhead has turned one full
         * loop, free play resumes at the transport's position --- */
        {
            macro_voice_t *v = macro_voice_new();
            if (v) {
                static float out[256], aux[256];
                macro_voice_engine_raw(v, 27);
                macro_voice_part_hint(v, 0);
                trk_file_sel_set(0, 28, 0);        /* the wf13 bank's clicks file */
                macro_voice_params(v, 0.5f, 0.5f, 0.0f, 0.5f);   /* MORPH 0: repitch */
                stub_transport_seek(0.0);
                macro_voice_note(v, 61.0f, 1.0f);  /* pc 1: jump to slice 5, a silent stretch */
                macro_voice_trigger(v, 0);
                w14_f = 0;
                /* one full loop of the jump (282240 frames), then
                 * 80000 more: re-locked free play reaches slice 8's
                 * click (output 70560) at 282240 + 70560 = 352800.
                 * Un-re-locked, the playhead would sit 22050 frames
                 * later, in silence -- so the onset proves the lock. */
                for (long c = 0; c < (282240 + 80000) / 256; c++) {
                    stub_transport_advance(256);
                    macro_voice_render(v, out, aux, 256);
                    for (int i = 0; i < 256; i++) w14buf[w14_f + i] = out[i];
                    w14_f += 256;
                }
                long o = W14_ONSET(282240 + 60000, 0.05f);
                CHECK(o > 0 && labs(o - 352800) <= 64,
                      "wf14 breakbeat: after the jump's turn, free play is the transport's (slice 8 onset %ld, want 352800)", o);
                macro_voice_free(v);
            }
        }
        ps_set(P_TEMPO, 0);
        #undef W14_RENDER
        #undef W14_ONSET
    }

    printf(failures ? "%d FAILURES\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
