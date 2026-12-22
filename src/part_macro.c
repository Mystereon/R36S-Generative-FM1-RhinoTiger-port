/* ------------------------------------------- MACRO track + DICE (v24-p1) --- */
/* The MACRO track: a generative 16-step melodic line over the
 * firmware backing, voiced by a macro-oscillator DSP (two
 * Voices, so engine changes crossfade instead of cutting), plus
 * the MACRO and DICE pages and the 3D dice that randomises the
 * track's engine/config. DESIGN.md §4-§7 in the MACRO prep pack.
 *
 * THE DSP HAS LANDED (v29). The vendored macro-oscillator DSP
 * (part_macro.cpp + macro_dsp/) is the track's voice — see
 * MACRO_DSP_NOTES.md for the landing record, the SixOp overlap
 * verdict, the sweet-spot table and the measurements. The
 * from-scratch sine stub that stood in until v28 is deleted.
 *
 * PAGE ORDER (coordinator decision, shared with the genre
 * worker): GLOBAL -> VIS -> HOOKS -> CALIB -> MACRO -> DICE ->
 * GENRE. The chain is by active-flag (hostpage_select_enc in
 * part_hooks.c), never by numeric page index: CALIB stays at 19
 * D-pad rights from a fresh launch, MACRO 20, DICE 21, GENRE 22.
 * GENRE is part 3's page — this part does NOT implement it. The
 * hook is a weak symbol: if part 3 defines genre_select_enc(),
 * a SELECT right from DICE calls it; without part 3 the symbol
 * is NULL and right does nothing. Part 3's genre_select_enc
 * should call dice_open() on a left turn back (declared below,
 * same TU).
 *
 * CLOCK: the sequencer runs on the hook-tick clock (480 ticks
 * per quarter, hook_tpf()'s formula) evaluated at the
 * LIVE tempo (ps_bpm()), so the track stays on the engine's grid
 * at any tempo 50..250; the hooks' player read the same live
 * tempo from v38 (it hardcoded 136 before — audit F1). A bar
 * is 1920 ticks, a 16th step 120 ticks; the crossfade is 2 beats
 * = 960 ticks. All of it advances only while the engine plays
 * (ps_playing) — pausing freezes the sequencer and the fades,
 * and the voices decay instead of cutting.
 *
 * ROOT: the sequencer's root is the firmware's own effective
 * root, ps_root() (world root + GROOVE knob + AUTO PLAY stage
 * override — psy.c:1077), read live per bar, plus 24 semitones
 * (two octaves over the bass). The scale is minor pentatonic
 * {0,3,5,7,10} over two octaves — a subset of the firmware
 * line's Phrygian scale (line.c: PHRYGIAN), so the track can
 * never clash with the line. The world roots themselves live in
 * the firmware's world table (psy.c: W[].root: 29, 28, 30, 31,
 * 28, 29, 30, 31) and are read through ps_root(), never copied
 * here.
 *
 * DENSITY follows the engine's macros (ps_get): Energy (K1) and
 * Detail (K2), read fresh per bar.
 *
 * MIX: macro_mix() runs after hook_mix() and before gain_apply
 * in both main loops (part_main.c), like the hooks. LEVEL 50
 * maps to 0.16 (v29: doubled from the stub's 0.08 after the
 * re-measurement the v24 note below asked for — with the real
 * DSP the median engine sits ~-10.8 dB under the backing at
 * the default; see macro_level()).
 *
 * The track is OFF at boot (a plain headless run is
 * bit-identical to v23). It turns ON the first time the MACRO
 * page opens (fading in over 2 beats), and keeps playing when
 * the user leaves the MACRO/DICE pages — it is a track, not a
 * page effect. TRACK off fades out over 2 beats, never cuts.
 * The idle screensaver parks the overlay on VIS but never stops
 * the track (part_idle.c).
 */
#include "macro_voice.h"

/* --- the subset (DESIGN.md §4; the tables live here, in C, so
 * the C++ DSP backend shares them) --- */
static const int macro_sub_engine[MACRO_NENGINES] = { 0, 4, 8, 9, 13, 14, 19, 5, 20, 3, 12, 1 };
static const char *const macro_sub_name[MACRO_NENGINES] = {
    "VA-VCF", "SIXOP BANK 2", "VIRTUAL ANALOG", "WAVESHAPING",
    "WAVETABLE", "CHORD", "STRING", "WAVE TERRAIN",
    "MODAL", "SIXOP BANK 1", "ADDITIVE", "PHASE DISTORTION",
};
static const char *const macro_sub_short[MACRO_NENGINES] = {
    "VA-VCF", "SIXOP", "VA", "WAVESHAPE",
    "WAVETABLE", "CHORD", "STRING", "TERRAIN",
    "MODAL", "SIXOP 1", "ADDITIVE", "PHASE DIST",
};
/* aux mix per subset index (ENGINES.md §c): 1 = mix out+aux, 0 = out only.
 * v29 additions measured: MODAL's aux is a faint variant (0.11x out) -> 0;
 * SIXOP BANK 1's aux is identical to out -> 0; ADDITIVE's aux is a real
 * second signal (the harmonic split, 1.06x) -> 1; PHASE DISTORTION's too
 * (0.94x) -> 1. */
static const int macro_sub_auxmix[MACRO_NENGINES] = { 1, 0, 1, 1, 0, 0, 0, 1, 0, 0, 1, 1 };
/* per-engine dice ranges (sweet spots — macro_voice.h documents why). */
static const macro_ranges_t macro_sub_ranges[MACRO_NENGINES] = {
    { 0.20f, 0.80f, 0.15f, 0.60f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 0 VA-VCF */
    { 0.20f, 0.80f, 0.05f, 0.95f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 4 SixOp bank 2 */
    { 0.20f, 0.80f, 0.05f, 0.60f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 8 Virtual Analog */
    { 0.15f, 0.75f, 0.20f, 0.80f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 9 Waveshaping */
    { 0.15f, 0.85f, 0.15f, 0.85f, 0.15f, 0.85f, 0.30f, 0.70f },  /* 13 Wavetable */
    { 0.10f, 0.90f, 0.10f, 0.90f, 0.10f, 0.90f, 0.30f, 0.70f },  /* 14 Chord */
    { 0.20f, 0.80f, 0.20f, 0.80f, 0.58f, 0.88f, 0.30f, 0.70f },  /* 19 String — v35: MORPH (damping) floor raised 0.20 -> 0.58 per the MACRO audit (see RELEASE-v35.md): the old zone's low-MORPH draws measured RMS 0.03-0.06 / centroid 520-720 Hz against a pack at 0.11-0.64 / 1500-3900 Hz — the note damped away inside the step. At MORPH 59-87 the engine measures 0.08-0.24, in the pack. */
    { 0.15f, 0.85f, 0.15f, 0.85f, 0.15f, 0.85f, 0.30f, 0.70f },  /* 5 Wave Terrain */
    { 0.20f, 0.80f, 0.20f, 0.80f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 20 Modal (v29) */
    { 0.20f, 0.80f, 0.05f, 0.95f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 3 SixOp bank 1 (v29) */
    { 0.15f, 0.85f, 0.15f, 0.85f, 0.15f, 0.85f, 0.30f, 0.70f },  /* 12 Additive (v29) */
    { 0.20f, 0.80f, 0.15f, 0.60f, 0.20f, 0.80f, 0.30f, 0.70f },  /* 1 Phase Distortion (v29) */
};
int macro_engine_index(int sub)
{
    if (sub < 0) sub = 0;
    if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
    return macro_sub_engine[sub];
}
const char *macro_engine_name(int sub)
{
    if (sub < 0) sub = 0;
    if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
    return macro_sub_name[sub];
}
const char *macro_engine_short(int sub)
{
    if (sub < 0) sub = 0;
    if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
    return macro_sub_short[sub];
}
int macro_voice_aux_mix(int sub)
{
    if (sub < 0) sub = 0;
    if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
    return macro_sub_auxmix[sub];
}
const macro_ranges_t *macro_engine_ranges(int sub)
{
    if (sub < 0) sub = 0;
    if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
    return &macro_sub_ranges[sub];
}

/* --- the track's RNG (xorshift32, like the hook rotation's):
 * seeded from wall time + pid on first use, reseeded by the
 * dice face and the chapter on every re-roll. --- */
static uint32_t macro_rng;
static void macro_rng_seed(uint32_t salt)
{
    if (!macro_rng)
        macro_rng = (uint32_t)(time(NULL) ^ (uint32_t)(getpid() << 16) ^ 0x9E3779B9u);
    macro_rng ^= salt * 2654435761u;
    if (!macro_rng) macro_rng = 0x1234567u;
}
static uint32_t macro_rand(void)
{
    uint32_t x = macro_rng;
    if (!x) { macro_rng_seed(0); x = macro_rng; }
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    macro_rng = x;
    return x;
}
/* v28: a FULL reseed of the track RNG from a single value (the
 * scripted roll:N path): the state after the reseed depends only
 * on the value, so a second identical-face run reproduces the
 * roll. The multiplier differs from macro_rng_seed's salt, so the
 * settle's salt (face * 2654435761) still leaves the state
 * face-dependent. (macro_rng_seed only SALTS the running stream —
 * the live path keeps that, so the same face at different times
 * still draws different engines.) */
static void macro_rng_reseed(uint32_t s)
{
    macro_rng = 0x9E3779B9u ^ (s * 2246822519u);
    if (!macro_rng) macro_rng = 0x1234567u;
}
static float macro_rand01(void)
{
    return (float)(macro_rand() >> 8) * (1.0f / 16777216.0f);
}

/* --- the voice backend (v29): the real macro-oscillator DSP,
 * vendored under macro_dsp/ and wrapped by part_macro.cpp behind
 * macro_voice.h. The from-scratch sine stub that stood here until
 * v28 was deleted when the DSP landed (the go-ahead was given
 * in plain words on 2026-12-08)
 * — build.sh now always builds the real backend, unit tests
 * included. Credit: "Macro-oscillator DSP by Emilie Gillet
 * (MIT licence)". --- */

/* --- forward declarations (defined below, used above) --- */
static void macro_gen_pattern(void);
static void macro_dice_apply(int face);
/* v28: the DICE full re-roll — genre_select lives in part_genre.c
 * (later in this TU); au_dice_reseed in the patched auto.h (the
 * au_genre_apply precedent in part_genre.c). */
static void genre_select(int sel);
static void genre_select_draw(int sel);   /* v38 (F7): the dice path's select — the one that may draw engines */
int genre_current(void);      /* v36: part_genre.c — the selected genre (0 = OFF) */
int genre_locked_now(void);   /* v36: part_genre.c — GENRE-LOCK binding right now */
void au_dice_reseed(uint32_t s);

/* --- the track -------------------------------------------------- */
/* Parameters (the MACRO page, L2/R2 cycle order): TRACK, ENGINE,
 * RANGE, TIMBRE, HARMONICS, MORPH, DECAY, LEVEL, APPLY. Values
 * 0..100; the voice takes 0..1. LEVEL 50 -> 0.16 (see the file
 * header). v35: OCTAVE (-1/0/+1, stored as itself) transposed
 * the whole line — the hook-followed root included, since the
 * shift lands where the note is sounded. v39: the slot is
 * renamed RANGE and widened to ±8 (17 positions, octaves as
 * before — RANGE +1 is the old OCTAVE +1), on Ian's instruction.
 * Session-only, like every MACRO parameter; the dice/chapter
 * draws never touch it. APPLY is not a value at all: it is the page's global
 * action — adjusting it pushes the page's ENGINE out to all
 * six tracks' K5 bank selection in one go (the performer's
 * own engine change, so it persists and crossfades exactly
 * like a K5 turn; genre and dice still never touch it). */
enum { MACRO_P_TRACK, MACRO_P_ENGINE, MACRO_P_RANGE, MACRO_P_TIMBRE, MACRO_P_HARM,
       MACRO_P_MORPH, MACRO_P_DECAY, MACRO_P_LEVEL, MACRO_P_APPLY, MACRO_P_N };
static const char *const macro_p_names[MACRO_P_N] = {
    "TRACK", "ENGINE", "RANGE", "TIMBRE", "HARMONICS", "MORPH", "DECAY", "LEVEL", "APPLY",
};
static int macro_p[MACRO_P_N] = { 0, 0, 0, 50, 50, 50, 50, 50, 0 };
static int macro_p_sel;              /* selected parameter, 0..8 */
static int macro_apply_bar = -100;   /* v35: the bar APPLY last fired on (the SENT flash) */
static int macro_opened_once;        /* the page has opened once (TRACK auto-on) */

#define MACRO_XF_TICKS 960.0f        /* 2 beats, in hook ticks */
#define MACRO_BAR_TICKS 1920.0f      /* one bar */
#define MACRO_STEP_TICKS 120.0f      /* one 16th step */
#define MACRO_NSTEPS 16
#define MACRO_PENT_N 5
static const int macro_pent[MACRO_PENT_N] = { 0, 3, 5, 7, 10 };   /* minor pentatonic */

static macro_voice_t *macro_v[2];
static int macro_v_live[2];          /* slot is sounding (retired = 0, not rendered) */
static int macro_v_active;           /* slot holding the current voice (gain 1 when idle) */
static int macro_v_engine[2];        /* engine (subset index) loaded on each slot — the aux rule is per-voice, not per-param: during a crossfade the two slots run different engines */
/* crossfade: slot macro_xf_out has gain cos(theta), the other
 * sin(theta); theta runs theta0 -> PI/2 over macro_xf_len ticks
 * (2 beats, except a DICE full re-roll: 4 bars, v28). */
static int macro_xf_active;
static float macro_xf_pos;           /* ticks into the fade */
static float macro_xf_len;           /* ticks the fade runs (v28: 960 = 2 beats, 7680 = 4 bars) */
static float macro_xf_theta;         /* current angle */
static float macro_xf_theta0;        /* angle at fade start */
static int macro_xf_out;             /* slot whose gain is cos(theta) */
/* TRACK bus fade (on/off): the whole track scales by macro_bus,
 * 0..1, animated over 2 beats. Separate from the voice
 * crossfade so a TRACK change composes with a fade in progress. */
static float macro_bus;              /* current bus gain */
static int macro_bus_active;
static float macro_bus_pos;          /* ticks into the bus fade */
static float macro_bus_from;         /* gain at fade start */
static int macro_bus_to;             /* 0 = fading out, 1 = fading in */

/* v28: the DICE full re-roll's 4-bar mix-in (dice_full_reroll,
 * below): LINE and EVENTS are held out at the settle and come
 * back by wall time — EVENTS after 2 bars, LINE after the full 4
 * — released by dice_tick. */
static int dice_fade_active;         /* a full-roll 4-bar mix-in is running */
static int dice_fade_out_line;       /* LINE is out for this roll (the roll set it) */
static int dice_fade_out_events;     /* EVENTS is out for this roll (the roll set it) */
static uint32_t dice_fade_start_ms;  /* settle time (now_ms) */
static uint32_t dice_fade_bar_ms;    /* one bar in ms at the roll's tempo */

/* sequencer state (hook-tick clock, live tempo). */
static float macro_tick_pos;         /* ticks into the bar, 0..1920 */
static float macro_next_step;        /* tick of the next step boundary (0 = the bar start) */
static int macro_step;               /* the step whose note plays next, 0..15 */
static int macro_pat_deg[MACRO_NSTEPS];
static int macro_pat_gate[MACRO_NSTEPS];
static int macro_pat_vel[MACRO_NSTEPS];
static float macro_density;          /* sounding probability this bar */
static int macro_cur_note = 64;      /* current MIDI note (for the page + fresh voices) */
static int macro_cur_root = 30;      /* the root that note was drawn from (ps_root() moves — AUTO PLAY sets it for a drop's bar — so the page shows the note's root, not the root now) */
static int macro_cur_vel = 80;
/* v35: the note as actually sounded — macro_cur_note shifted by
 * the RANGE parameter (v39: renamed from OCTAVE, span ±8). At
 * RANGE 0 this is macro_cur_note itself, so the default render
 * is untouched. */
/* wf12 s3: the Plaits voice sings IN KEY. Every note the voice
 * is generated passes through the quantiser and is quantised to the world's
 * current scale and root: the minor pentatonic on the generated
 * root (ps_root_gen) — a subset of the line's Phrygian scale, so
 * a quantised note can never clash with the band. The pattern is
 * pentatonic by construction today, so the quantiser is the
 * enforcement point (identity on today's notes, a snap to the
 * nearest scale degree for anything off-scale). It applies on
 * EVERY model — the model rotation is unchanged — and RANGE
 * stays a pure octave transposer downstream of it (an octave
 * shift preserves pitch class, so a quantised note is in scale
 * at every RANGE stop). */
static int macro_quantise_note_root(int note, int root)
{
    static const int8_t pent[12] = { 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0 };   /* 0 3 5 7 10 */
    int pc = ((note - root) % 12 + 12) % 12;
    if (pent[pc]) return note;
    for (int d = 1; d <= 6; d++) {
        if (pent[(pc + 12 - d) % 12]) return note - d;   /* ties snap down */
        if (pent[(pc + d) % 12]) return note + d;
    }
    return note;
}
static int macro_quantise_note(int note) { return macro_quantise_note_root(note, ps_root_gen()); }
static int macro_note_sounded(void) { return macro_cur_note + 12 * macro_p[MACRO_P_RANGE]; }

/* wf12 s3: the models in plain language, and what HARMONICS /
 * TIMBRE / MORPH do in each — translated from the DSP's own
 * documentation (plaits-prep/ENGINES.md, the port's read of the
 * vendored engines; the phase-distortion MORPH is its pulse
 * width, read from the engine source). Indexed by SUBSET index,
 * like macro_sub_name. Short forms, for the page's MODEL panel. */
typedef struct { const char *plain, *harm, *timb, *morph; } macro_model_info_t;
static const macro_model_info_t macro_model_info[MACRO_NENGINES] = {
    { "VIRTUAL ANALOG + FILTER", "RESONANCE", "FILTER CUTOFF", "SHAPE + SUB" },        /* 0 VA-VCF */
    { "6-OP FM - PADS + ORGANS", "PATCH (32)", "BRIGHTNESS", "ENVELOPE" },             /* 4 SixOp bank 2 */
    { "VIRTUAL ANALOG", "DETUNE", "PW + SYNC", "WAVE SHAPE" },                         /* 8 Virtual Analog */
    { "WAVESHAPING + FOLDER", "WAVE SHAPE", "FOLDER GAIN", "PULSE WIDTH" },            /* 9 Waveshaping */
    { "WAVETABLE CUBE", "CUBE Z", "CUBE X", "CUBE Y" },                                /* 13 Wavetable */
    { "CHORD VOICE", "CHORD TYPE", "INVERSION", "DIVIDE/WAVE MIX" },                   /* 14 Chord */
    { "PLUCKED STRING", "STRUCTURE", "BRIGHTNESS", "DAMPING" },                        /* 19 String */
    { "WAVE TERRAIN", "TERRAIN MORPH", "PATH RADIUS", "PATH OFFSET" },                 /* 5 Wave Terrain */
    { "MODAL RESONATOR", "STIFFNESS", "BRIGHTNESS", "DAMPING" },                       /* 20 Modal */
    { "6-OP FM - BASS + LEADS", "PATCH (32)", "BRIGHTNESS", "ENVELOPE" },              /* 3 SixOp bank 1 */
    { "ADDITIVE SPECTRUM", "SPECTRAL BUMPS", "CENTROID", "SPECTRAL SLOPE" },           /* 12 Additive */
    { "PHASE DISTORTION", "MOD RATIO", "DISTORTION", "PULSE WIDTH" },                  /* 1 Phase Distortion */
};
const macro_model_info_t *macro_model_info_for(int sub)
{
    if (sub < 0) sub = 0;
    if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
    return &macro_model_info[sub];
}
static int macro_bar;                /* bars played (for the page) */

/* the last dice roll (the DICE page shows it). */
static int macro_last_face;          /* 0 = no roll yet */
static int macro_last_sub;           /* engine the last roll picked */
static int macro_rolling;            /* a roll is in flight (not yet settled) */

/* --- forward declarations for the GENRE hook (part 3) --- */
static void dice_open(void);
extern int genre_select_enc(int d) __attribute__((weak));

/* v35: the sample bank's sting request (part_samples.c, same TU). */
extern void samples_request_sting(void);

static float macro_tpf(void)   /* hook ticks per rendered frame, at the live tempo */
{
    int bpm = ps_bpm();
    if (bpm < 50) bpm = 50;
    if (bpm > 250) bpm = 250;
    return 480.0f * (float)bpm / (44100.0f * 60.0f);
}
static float macro_level(void)   /* the track mix level, 0..0.32 (50 -> 0.16) */
{
    /* v29: the scale doubled from the stub's 0.16. Re-measured
     * with the real DSP (headless, LEVEL 50, per-engine renders
     * against the backing): at the stub's scale the median
     * engine sat -16.8 dB under the backing — too shy for a
     * lead line. At 0.32 the median sits ~-10.8 dB under, the
     * loud engines (VA, WAVE TERRAIN, PHASE DISTORTION) ~-4.8,
     * the quiet ones (STRING, by decay not by peak) ~-23 RMS
     * with healthy peaks. LEVEL's default stays 50. */
    return 0.32f * (float)macro_p[MACRO_P_LEVEL] / 100.0f;
}
static int macro_track_on(void) { return macro_p[MACRO_P_TRACK] != 0; }
static void macro_ensure_voices(void)
{
    if (!macro_v[0]) macro_v[0] = macro_voice_new();
    if (!macro_v[1]) macro_v[1] = macro_voice_new();
}
static void macro_apply_params_to_voice(macro_voice_t *v)
{
    if (!v) return;
    macro_voice_params(v,
                       (float)macro_p[MACRO_P_TIMBRE] / 100.0f,
                       (float)macro_p[MACRO_P_HARM] / 100.0f,
                       (float)macro_p[MACRO_P_MORPH] / 100.0f,
                       (float)macro_p[MACRO_P_DECAY] / 100.0f);
}
/* the current crossfade gains (before the bus and LEVEL). */
static float macro_slot_gain(int slot)
{
    if (!macro_v_live[slot]) return 0.0f;
    if (!macro_xf_active) return slot == macro_v_active ? 1.0f : 0.0f;
    return slot == macro_xf_out ? cosf(macro_xf_theta) : sinf(macro_xf_theta);
}
/* Start a crossfade to a new engine (subset index), over len
 * ticks. The new engine loads on the QUIETER slot; if that is the
 * slot currently fading out, the roles swap and theta is re-based
 * (theta' = PI/2 - theta) so neither gain jumps. If it is the
 * slot fading in, the fade simply continues from its current
 * position with the new engine on it. Either way the fade
 * completes within len ticks of the change. len is 2 beats for a
 * chapter re-roll; a DICE full re-roll takes 4 bars (v28). */
static void macro_start_engine_change_len(int sub, float len)
{
    macro_ensure_voices();
    if (!macro_v[0] || !macro_v[1]) return;
    float g0 = macro_slot_gain(0), g1 = macro_slot_gain(1);
    int load = (g0 <= g1) ? 0 : 1;
    int other = 1 - load;
    macro_voice_engine(macro_v[load], sub);
    macro_v_engine[load] = sub;
    macro_apply_params_to_voice(macro_v[load]);
    macro_voice_note(macro_v[load], (float)macro_note_sounded(), (float)macro_cur_vel / 100.0f);
    if (load == macro_xf_out) {
        /* the outgoing slot is reloaded: swap roles, re-base theta. */
        macro_xf_theta0 = (float)M_PI_2 - macro_xf_theta;
        macro_xf_out = other;
    } else {
        /* keep theta: the fade continues from its current position. */
        macro_xf_theta0 = macro_xf_theta;
    }
    macro_xf_theta = macro_xf_theta0;
    macro_xf_pos = 0.0f;
    macro_xf_len = len > 0.0f ? len : MACRO_XF_TICKS;
    macro_xf_active = 1;
    macro_v_live[load] = 1;
    macro_v_live[other] = 1;
    macro_v_active = load;   /* the new voice owns the track when the fade ends */
    logmsg("macro: ENGINE %s (crossfade %.0f beats)\n", macro_engine_name(sub), (double)(macro_xf_len / 480.0f));
    live_dirty = 1;
}
static void macro_start_engine_change(int sub) { macro_start_engine_change_len(sub, MACRO_XF_TICKS); }
/* TRACK on/off: a bus fade over 2 beats (never a cut). Turning
 * on with no live voice loads the current engine first. */
static void macro_track_set(int on)
{
    macro_p[MACRO_P_TRACK] = on ? 1 : 0;
    macro_bus_from = macro_bus;
    macro_bus_to = on ? 1 : 0;
    macro_bus_pos = 0.0f;
    macro_bus_active = 1;
    if (on) {
        macro_ensure_voices();
        macro_gen_pattern();   /* fresh pattern for the (re)start */
        if (!macro_v_live[0] && !macro_v_live[1] && macro_v[0]) {
            macro_voice_engine(macro_v[0], macro_p[MACRO_P_ENGINE]);
            macro_v_engine[0] = macro_p[MACRO_P_ENGINE];
            macro_apply_params_to_voice(macro_v[0]);
            macro_voice_note(macro_v[0], (float)macro_note_sounded(), (float)macro_cur_vel / 100.0f);
            macro_v_live[0] = 1;
            macro_v_active = 0;
            macro_xf_out = 0;
            macro_xf_theta = 0.0f;
            macro_xf_active = 0;
        }
        logmsg("macro: TRACK ON (fade in 2 beats)\n");
    } else {
        logmsg("macro: TRACK OFF (fade out 2 beats)\n");
    }
    live_dirty = 1;
}
/* --- the pattern: one bar, regenerated at each bar start from
 * the running RNG (so it evolves bar to bar) with the density
 * read fresh from the engine's Energy/Detail macros. --- */
static void macro_gen_pattern(void)
{
    int energy = ps_get(P_ENERGY);   /* 0..100 */
    int detail = ps_get(P_DETAIL);
    float d = 0.45f + 0.30f * (float)(energy - 50) / 50.0f
                  + 0.25f * (float)(detail - 50) / 50.0f;
    if (d < 0.15f) d = 0.15f;
    if (d > 0.90f) d = 0.90f;
    macro_density = d;
    int deg = 4;   /* middle of the 2-octave pentatonic walk */
    for (int i = 0; i < MACRO_NSTEPS; i++) {
        deg += (int)(macro_rand() % 5u) - 2;
        if (deg < 0) deg = 0;
        if (deg > 9) deg = 9;
        macro_pat_deg[i] = deg;
        macro_pat_gate[i] = (i == 0) ? 1 : (macro_rand01() < d ? 1 : 0);
        macro_pat_vel[i] = (i % 4 == 0) ? 100 : 70 + (int)(macro_rand() % 21u);
    }
}
static int macro_pat_note(int step)   /* MIDI note for a step (root + 24, pentatonic) */
{
    int root = ps_root_gen() + 24;   /* max2frames: the generated root — a dice-rolled state sounds two octaves down here too */
    int deg = macro_pat_deg[step];
    return macro_quantise_note(root + (deg / MACRO_PENT_N) * 12 + macro_pent[deg % MACRO_PENT_N]);   /* wf12 s3: in key, on every model */
}
/* --- the dice draw: face N seeds the RNG; the engine is drawn
 * uniform from the subset and the config from the engine's
 * sweet-spot ranges. len is the crossfade length (2 beats for a
 * chapter re-roll; a DICE full re-roll takes 4 bars, v28). --- */
static void macro_dice_apply_len(int face, float len)
{
    macro_rng_seed((uint32_t)face);
    int sub = (int)(macro_rand() % (uint32_t)MACRO_NENGINES);
    const macro_ranges_t *r = macro_engine_ranges(sub);
    macro_p[MACRO_P_ENGINE] = sub;
    macro_p[MACRO_P_TIMBRE] = (int)(100.0f * (r->timbre_lo + macro_rand01() * (r->timbre_hi - r->timbre_lo)) + 0.5f);
    macro_p[MACRO_P_HARM] = (int)(100.0f * (r->harm_lo + macro_rand01() * (r->harm_hi - r->harm_lo)) + 0.5f);
    macro_p[MACRO_P_MORPH] = (int)(100.0f * (r->morph_lo + macro_rand01() * (r->morph_hi - r->morph_lo)) + 0.5f);
    macro_p[MACRO_P_DECAY] = (int)(100.0f * (r->decay_lo + macro_rand01() * (r->decay_hi - r->decay_lo)) + 0.5f);
    macro_last_face = face;
    macro_last_sub = sub;
    macro_rolling = 0;
    logmsg("macro: DICE face %d -> ENGINE %s TIMBRE %d HARM %d MORPH %d DECAY %d\n",
           face, macro_engine_name(sub),
           macro_p[MACRO_P_TIMBRE], macro_p[MACRO_P_HARM],
           macro_p[MACRO_P_MORPH], macro_p[MACRO_P_DECAY]);
    if (macro_track_on())
        macro_start_engine_change_len(sub, len);
    else
        macro_apply_params_to_voice(macro_v[macro_v_active]);
    live_dirty = 1;
}
static void macro_dice_apply(int face) { macro_dice_apply_len(face, MACRO_XF_TICKS); }

/* v28: the DICE full re-roll — A on DICE re-rolls EVERYTHING, not
 * just the MACRO engine/config. Called when the tumbling cube
 * settles (dice_tick), with the face that was rolled:
 *   1. the MACRO engine/config, drawn from the face's RNG stream
 *      (macro_dice_apply_len), crossfading over FOUR BARS
 *      (4 * MACRO_BAR_TICKS) instead of 2 beats;
 *   2. the genre, via genre_select_draw — v36: with GENRE-LOCK on and
 *      a genre selected, the roll stays inside the locked genre;
 *      with the lock off, a random genre (1..60, drawn from the
 *      same stream, so an identical-face run reproduces the roll).
 *      The genre brings the new world, root, macros, line style
 *      and part types, its rhythm grammar, AND (v36) a fresh
 *      palette draw of every track's ENGINE — the dice now
 *      re-rolls voices as well as rhythms, inside the genre's
 *      constraints; the v30 dice/engine isolation rule is dead.
 *      v38 (audit F7): the draw rides THIS path only — a hand pick
 *      on the GENRE page (plain genre_select) preserves the
 *      performer's engines; the dice is a regeneration, a pick
 *      is not. The genre never touches the tempo (the v25 global
 *      BPM rule), and neither does the roll;
 *   3. a fresh seed (drawn from the same stream) via
 *      au_dice_reseed — the next plan and the hand's motif draw
 *      from it;
 *   4. the psy tracks mix in by degrees over the same 4 bars:
 *      LINE and EVENTS are held out (ps_out) at the settle and
 *      come back — EVENTS after 2 bars, LINE after the full 4
 *      (the hd_intro shape: the new material arrives in stages,
 *      the groove never stops);
 *   5. (max2frames) the roll's register: ps_roll_oct(-24) — the
 *      material the roll generates sounds two octaves below the
 *      same state reached by hand, for as long as the rolled
 *      state stands. A hand genre pick clears it (genre_select);
 *      the next full roll sets it again. Chapter re-rolls (the
 *      MACRO engine/config only) neither set nor clear it.
 * A selected hook keeps playing through the roll (nothing here
 * touches the hook state); key-following re-asserts for the new
 * root through hook_follow_poll, as on a chapter change. */
static int dice_arm_mask = 0x3F;   /* max2: all six armed (the store block below persists it) */
static void dice_sides_save(void);   /* max2: defined with the store, below */
/* max2: the per-track ARM toggles' parameter ownership — the
 * P_ parameters that belong to each part (psy.h's enum groups
 * them; LINE owns its second voice's and the riff's too). A
 * re-roll's genre apply resets and rewrites these; an unarmed
 * track's are snapshotted before the roll and restored after,
 * with its engine and its part type, so the track keeps
 * playing untouched while the armed tracks regenerate. The
 * shared world (world, root, macros, grammar, echo) is not a
 * track and still moves — the roll is a new world; the toggles
 * choose whose SOUND is re-cast in it. The MACRO track's own
 * engine/config re-roll is the dice's other half and is not
 * one of the six toggles. */
static const int8_t dice_arm_pars[] = {
    /* KICK */ P_KICK_LEVEL, P_KICK_TUNE, P_KICK_DRIVE, P_KICK_PUNCH, P_KICK_DECAY,
    /* BASS */ P_BASS_LEVEL, P_BASS_BITE, P_BASS_LEN, P_BASS_DRIVE, P_BASS_DECAY,
    /* PERC */ P_PERC_LEVEL, P_HATS, P_HAT_TONE, P_CLAP, P_PERC_OPEN, P_PERC_SEND,
    /* LINE */ P_LINE_LEVEL, P_LINE_DENSITY, P_LINE_LEN, P_LINE_MUTATE,
               P_LINE_RANGE, P_LINE_SLIDE, P_LINE_BITE, P_LINE_DECAY,
               P_LINE_SEND, P_LINE_DRIVE,
               P_LB_MODE, P_LB_LEVEL, P_LB_OCT, P_LB_DENSITY,
               P_LB_TONE, P_LB_DECAY, P_LB_MOD, P_LB_DRIVE,
               P_RF_DENSITY, P_RF_MUTATE, P_RF_JUMP, P_RF_HOLD,
    /* EVENTS */ P_EV_LEVEL, P_EV_DENSITY, P_EV_RUNS, P_EV_ECHO, P_EV_PITCH, P_EV_SPREAD,
    /* ATMOS */ P_ATMOS_LEVEL, P_ATMOS_COLOUR, P_ATMOS_AIR, P_ATMOS_WASH, P_ATMOS_MOTION, P_ATMOS_DEPTH,
};
static const uint8_t dice_arm_par_off[NPART + 1] = { 0, 5, 10, 16, 38, 44, 50 };
static int dice_arm_sel;   /* the DICE page's selected track row */
static const int dice_arm_rows[6] = { PART_KICK, PART_BASS, PART_PERC,
                                      PART_EVENTS, PART_ATMOS, PART_LINE };
static const char *const dice_arm_names[6] = { "KICK", "BASS", "PERC",
                                               "EVENTS", "ATMOS", "LINE" };
static int dice_arm_enc(int d)
{
    if (!dice_active) return 0;
    dice_arm_sel = (dice_arm_sel + (d > 0 ? 1 : -1) + 6) % 6;
    live_dirty = 1;
    return 1;
}
static void dice_arm_toggle(void)
{
    if (!dice_active) return;
    int part = dice_arm_rows[dice_arm_sel];
    dice_arm_mask ^= (1 << part);
    dice_sides_save();   /* the record carries sides + mask together */
    logmsg("dice: %s %s (arm mask 0x%02x)\n", dice_arm_names[dice_arm_sel],
           (dice_arm_mask & (1 << part)) ? "ARMED" : "HELD", dice_arm_mask & 0x3F);
    live_dirty = 1;
}
static void dice_full_reroll(int face)
{
    int g, seed, bpm;
    /* max2: snapshot the unarmed tracks (engine, type, their
     * parameters) before the roll re-casts the world */
    int armed = dice_arm_mask & 0x3F;
    int snap_eng[NPART], snap_type[NPART], snap_par[50];
    for (int p = 0; p < NPART; p++) {
        if (armed & (1 << p)) continue;
        snap_eng[p] = ps_track_engine_now(p);
        snap_type[p] = ps_type_now(p);
        for (int i = dice_arm_par_off[p]; i < dice_arm_par_off[p + 1]; i++)
            snap_par[i] = ps_get(dice_arm_pars[i]);
    }
    macro_dice_apply_len(face, 4.0f * MACRO_BAR_TICKS);
    g = genre_locked_now() ? genre_current() : 1 + (int)(macro_rand() % 60u);   /* v36: the lock binds the roll to its genre */
    seed = (int)macro_rand();
    genre_select_draw(g);   /* v38 (F7): the dice draws engines; a hand pick does not */
    /* max2: restore the unarmed tracks untouched */
    for (int p = 0; p < NPART; p++) {
        if (armed & (1 << p)) continue;
        ps_track_engine(p, snap_eng[p]);
        ps_type(p, snap_type[p]);
        for (int i = dice_arm_par_off[p]; i < dice_arm_par_off[p + 1]; i++)
            ps_set(dice_arm_pars[i], snap_par[i]);
    }
    if (armed != 0x3F)
        logmsg("dice: arm mask 0x%02x — held tracks restored untouched\n", armed);
    samples_request_sting();   /* v35: the dice settled on a fresh world — the sting may fire (spec: once in a while, never on schedule; it only sounds if an EVENTS sampler takes it) */
    /* max2frames: the roll's register — everything this roll
     * generates sounds two octaves below the same state reached
     * by hand. Set AFTER genre_select_draw (whose genre_select
     * clears it, as any hand pick does), so the rolled state
     * carries it until the next roll (which sets it again) or a
     * hand genre pick (which clears it). The hooks are not
     * touched: ps_root() carries no offset, and a playing hook
     * keeps its key. */
    ps_roll_oct(-24);
    au_dice_reseed((uint32_t)seed);
    /* the 4-bar mix-in: the new world takes at the next bar
     * (ps_world stages it); LINE and EVENTS sit out until the
     * new material is in — EVENTS returns after 2 bars, LINE
     * after the full 4 (dice_tick releases them). max2: a held
     * LINE or EVENTS does not sit out — it never left. */
    bpm = ps_bpm();
    dice_fade_bar_ms = (uint32_t)(240000u / (uint32_t)(bpm > 0 ? bpm : 136));
    dice_fade_start_ms = now_ms;
    if (armed & (1 << PART_LINE)) { ps_out(PART_LINE, 1); dice_fade_out_line = 1; }
    if (armed & (1 << PART_EVENTS)) { ps_out(PART_EVENTS, 1); dice_fade_out_events = 1; }
    dice_fade_active = 1;
    logmsg("dice: FULL ROLL face %d -> genre %d (4-bar mix-in, seed %d, register -2 octaves)\n", face, g, seed);
    live_dirty = 1;
}
/* --- chapter re-roll: a new AUTO PLAY chapter re-rolls the
 * engine/config with the same 2-beat crossfade, so the track
 * evolves with the chapters. Only while the track is on; the
 * chapter is remembered while it is off, so no stale re-roll
 * fires when it comes back on. --- */
static int macro_last_chapter = -1;
static void macro_chapter_poll(void)
{
    int au_on = 0, chap = -1;
    r36s_expect("autoplay", &au_on);
    if (!au_on) { macro_last_chapter = -1; return; }
    r36s_expect("chapter", &chap);
    if (chap < 0) return;
    if (macro_last_chapter < 0) { macro_last_chapter = chap; return; }
    if (chap != macro_last_chapter) {
        macro_last_chapter = chap;
        if (macro_track_on()) {
            /* a chapter re-roll is a dice draw without the dice:
             * the chapter seeds it, the face is the chapter mod 6. */
            int face = (chap % 6) + 1;
            logmsg("macro: chapter %d — re-roll (face %d)\n", chap, face);
            macro_dice_apply(face);
        }
    }
}
/* --- one block of track audio, mixed into pcm (interleaved
 * stereo s16). Called after hook_mix(), before gain_apply, in
 * both main loops. A no-op when the track is silent and nothing
 * is fading — so a plain run is bit-identical to v23. --- */
static float macro_tmp_out[2][APP_BLOCK];
static float macro_tmp_aux[2][APP_BLOCK];
/* v33: the MACRO bus meter (see r36s.h). macro_mix() calls
 * ps_macro_meter() once per block with the bus's peak contribution
 * (post-LEVEL, pre-clamp), or 0 when the bus is silent — the HOOK
 * meter's contract exactly (psy.c's ps_hook_meter). The value is
 * held, not decayed, here; the VIS cast smooths it. Read-only tap:
 * the mix itself is untouched, so the audio stays bit-identical. */
static float macro_meter_hold;
void ps_macro_meter(float peak) { macro_meter_hold = peak < 0.0f ? 0.0f : peak > 1.0f ? 1.0f : peak; }
float ps_macro_meter_now(void) { return macro_meter_hold; }
static void macro_mix(int16_t *pcm, uint32_t frames)
{
    if (macro_bus <= 0.0f && !macro_bus_active && !macro_xf_active) { ps_macro_meter(0.0f); return; }
    if (!ps_playing()) {
        /* paused: no new notes, no advance — but render the live
         * voices so their envelopes decay instead of cutting. */
        float lvl = macro_level();
        float mpk = 0.0f;
        for (int slot = 0; slot < 2; slot++) {
            if (!macro_v_live[slot]) continue;
            float g = macro_slot_gain(slot) * macro_bus * lvl;
            if (g <= 0.0f) continue;
            macro_voice_trigger(macro_v[slot], -1);
            macro_voice_render(macro_v[slot], macro_tmp_out[slot], macro_tmp_aux[slot], frames);
            int mix_aux = macro_voice_aux_mix(macro_v_engine[slot]);
            for (uint32_t s = 0; s < frames; s++) {
                float sig = macro_tmp_out[slot][s] + (mix_aux ? macro_tmp_aux[slot][s] : 0.0f);
                float c = sig * g; if (c < 0.0f) c = -c; if (c > mpk) mpk = c;
                int32_t sl = (int32_t)pcm[2 * s] + (int32_t)(sig * g * 32767.0f);
                int32_t sr = (int32_t)pcm[2 * s + 1] + (int32_t)(sig * g * 32767.0f);
                if (sl > 32767) sl = 32767; else if (sl < -32768) sl = -32768;
                if (sr > 32767) sr = 32767; else if (sr < -32768) sr = -32768;
                pcm[2 * s] = (int16_t)sl;
                pcm[2 * s + 1] = (int16_t)sr;
            }
        }
        ps_macro_meter(mpk);
        return;
    }
    float tpf = macro_tpf();
    float span = (float)frames * tpf;
    float pos_end = macro_tick_pos + span;
    /* a step boundary in this block? At most one: a step is 120
     * ticks and a block spans ~6 ticks at 136 BPM (~12 at 250).
     * The note for the current step fires at its boundary, then
     * the step advances (step 0 fires at the bar start, tick 0). */
    int trig_at = -1;
    if (macro_next_step < pos_end) {
        trig_at = (int)((macro_next_step - macro_tick_pos) / tpf + 0.5f);
        if (trig_at < 0) trig_at = 0;
        if (trig_at >= (int)frames) trig_at = (int)frames - 1;
        if (macro_pat_gate[macro_step]) {
            macro_cur_note = macro_pat_note(macro_step);
            macro_cur_root = ps_root_gen();   /* the root this note was drawn from (see macro_cur_root); max2frames: the generated root, roll offset included */
            macro_cur_vel = macro_pat_vel[macro_step];
            for (int slot = 0; slot < 2; slot++)
                if (macro_v_live[slot])
                    macro_voice_note(macro_v[slot], (float)macro_note_sounded(),
                                     (float)macro_cur_vel / 100.0f);
        } else {
            trig_at = -1;   /* a rest step: no trigger this block */
        }
        macro_step++;
        if (macro_step >= MACRO_NSTEPS) {
            macro_step = 0;
            macro_bar++;
            macro_gen_pattern();
        }
        macro_next_step += MACRO_STEP_TICKS;
    }
    /* advance the clock (bar-relative, so the float never loses
     * sub-tick precision over a long run). */
    macro_tick_pos = pos_end;
    if (macro_tick_pos >= MACRO_BAR_TICKS) {
        macro_tick_pos -= MACRO_BAR_TICKS;
        macro_next_step -= MACRO_BAR_TICKS;
    }
    /* advance the fades (musical time: hook ticks). */
    if (macro_xf_active) {
        macro_xf_pos += span;
        float u = macro_xf_pos / (macro_xf_len > 0.0f ? macro_xf_len : MACRO_XF_TICKS);
        if (u >= 1.0f) {
            macro_xf_theta = (float)M_PI_2;
            macro_xf_active = 0;
            /* the outgoing slot is retired at exactly 0 — never
             * left rendering (a SixOp drone would never silence
             * itself otherwise). */
            macro_v_live[macro_xf_out] = 0;
            macro_xf_out = macro_v_active;
            macro_xf_theta = 0.0f;
        } else {
            macro_xf_theta = macro_xf_theta0 + ((float)M_PI_2 - macro_xf_theta0) * u;
        }
    }
    if (macro_bus_active) {
        macro_bus_pos += span;
        float u = macro_bus_pos / MACRO_XF_TICKS;
        if (u >= 1.0f) {
            macro_bus = (float)macro_bus_to;
            macro_bus_active = 0;
            if (macro_bus_to == 0) {
                macro_v_live[0] = 0;
                macro_v_live[1] = 0;
            }
        } else if (macro_bus_to == 1) {
            macro_bus = macro_bus_from + (1.0f - macro_bus_from) * sinf((float)M_PI_2 * u);
        } else {
            macro_bus = macro_bus_from * cosf((float)M_PI_2 * u);
        }
    }
    /* render the live voices and mix them (crossfade gains, then
     * the bus, then LEVEL — LEVEL never disturbs a fade). */
    float lvl = macro_level();
    float mpk = 0.0f;
    for (int slot = 0; slot < 2; slot++) {
        if (!macro_v_live[slot]) continue;
        float g = macro_slot_gain(slot) * macro_bus * lvl;
        if (g <= 0.0f) continue;
        macro_voice_trigger(macro_v[slot], trig_at);
        macro_voice_render(macro_v[slot], macro_tmp_out[slot], macro_tmp_aux[slot], frames);
        int mix_aux = macro_voice_aux_mix(macro_v_engine[slot]);
        for (uint32_t s = 0; s < frames; s++) {
            float sig = macro_tmp_out[slot][s] + (mix_aux ? macro_tmp_aux[slot][s] : 0.0f);
            float c = sig * g; if (c < 0.0f) c = -c; if (c > mpk) mpk = c;
            int32_t sl = (int32_t)pcm[2 * s] + (int32_t)(sig * g * 32767.0f);
            int32_t sr = (int32_t)pcm[2 * s + 1] + (int32_t)(sig * g * 32767.0f);
            if (sl > 32767) sl = 32767; else if (sl < -32768) sl = -32768;
            if (sr > 32767) sr = 32767; else if (sr < -32768) sr = -32768;
            pcm[2 * s] = (int16_t)sl;
            pcm[2 * s + 1] = (int16_t)sr;
        }
    }
    ps_macro_meter(mpk);
}

/* ================================================================
 * v29e: DICE SIDES — how many faces the die has: 4, 6, 8, 12 or
 * 20 (tetrahedron, the cube as always, octahedron,
 * dodecahedron, icosahedron). The landed face still seeds the
 * one re-roll stream (macro_dice_apply_len / dice_full_reroll
 * are face-agnostic), so N faces = N distinct seeds/fates:
 * fewer sides, coarser worlds that repeat sooner; more sides,
 * finer. Default 6 — the cube, its behaviour bit-identical to
 * v29d. The setting persists in warp.store4 (OBJ_DICE, added by
 * patches/dice-sides.patch in the idle-timeout patch's pattern);
 * a v29d install has no store4, so it boots at 6 — migration is
 * the absence of a file. The control lives in the DICE page's
 * lower strip, K1 slot: L2/R2 select the knob as always and the
 * right stick turns it (dice_sides_adjust has first refusal on
 * the stick there, the macro_param_adjust pattern).
 * ================================================================ */
#define DICE_SIDES_N 5
static const int dice_sides_tab[DICE_SIDES_N] = { 4, 6, 8, 12, 20 };
static int dice_sides_idx = 1;   /* 6 — the cube */
static int dice_sides_now(void) { return dice_sides_tab[dice_sides_idx]; }
/* max2: the DICE ARM mask — which tracks a full re-roll may
 * touch (bit per part, PART_KICK..PART_ATMOS). All six armed is
 * the v39 behaviour. It rides in warp.store4 beside the SIDES
 * index, in bytes the v29e record left reserved: the mask byte,
 * then a magic byte (0xA5) marking that the mask is real. A v39
 * store has zeros there — no magic — and loads as all-armed,
 * exactly v39's behaviour; v39 reading a max2 store sees the
 * same 4-byte record and the same idx (its unpack never looked
 * at the reserved bytes), so the file stays compatible both
 * ways. (dice_arm_mask itself is defined above, with the
 * re-roll it governs.) */
#define DICE_STORE_MAGIC 0xA5
typedef struct { uint8_t idx, mask, magic, reserved; } dice_sides_store_t;
/* max2tess: the record's reserved byte carries the TESSERACT
 * page's form selection (part_tess.c: form index + 1, so 0 —
 * every pre-max2tess record — reads as "unset"). The shadow
 * below is the byte's live value: dice_sides_boot loads it,
 * dice_sides_store_pack writes it back unchanged, and
 * part_tess.c updates it (and re-saves through dice_sides_save)
 * when the form changes, so neither writer erases the other. */
static uint8_t dice_store_reserved_shadow = 0;
static int dice_sides_store_pack(uint8_t idx, dice_sides_store_t *st)
{
    if (!st || idx >= DICE_SIDES_N) return -1;
    st->idx = idx;
    st->mask = (uint8_t)(dice_arm_mask & 0x3F);
    st->magic = DICE_STORE_MAGIC;
    st->reserved = dice_store_reserved_shadow;
    return 0;
}
static int dice_sides_store_unpack(const dice_sides_store_t *st, size_t n, int *idx)
{
    if (!st || n != sizeof(dice_sides_store_t) || st->idx >= DICE_SIDES_N) return -1;
    if (idx) *idx = st->idx;
    return 0;
}
/* the mask a stored record carries: the stored mask when the
 * magic says max2 wrote it, else all-armed (a v39 record) */
static int dice_store_mask(const dice_sides_store_t *st)
{
    return st->magic == DICE_STORE_MAGIC ? (st->mask & 0x3F) : 0x3F;
}
static void dice_sides_save(void)
{
    dice_sides_store_t st;
    if (dice_sides_store_pack((uint8_t)dice_sides_idx, &st) != 0) return;
    if (plat_store_save(OBJ_DICE, &st, sizeof st) == 0)
        logmsg("dice: saved sides %d, arm mask 0x%02x\n",
               dice_sides_now(), dice_arm_mask & 0x3F);
}
static void dice_sides_boot(void)
{
    dice_sides_store_t st;
    int n = plat_store_load(OBJ_DICE, &st, sizeof st);
    if (n != (int)sizeof st) return;
    int idx = 1;
    if (dice_sides_store_unpack(&st, (size_t)n, &idx) != 0) return;
    dice_sides_idx = idx;
    dice_arm_mask = dice_store_mask(&st);
    dice_store_reserved_shadow = st.reserved;   /* max2tess: the TESSERACT form byte rides along */
    logmsg("dice: restored sides %d, arm mask 0x%02x\n",
           dice_sides_now(), dice_arm_mask & 0x3F);
}
static void dice_sides_set_idx(int i)
{
    if (i < 0) i = 0;
    if (i >= DICE_SIDES_N) i = DICE_SIDES_N - 1;
    if (i == dice_sides_idx) return;
    dice_sides_idx = i;
    dice_sides_save();
    logmsg("dice: SIDES %d\n", dice_sides_now());
    live_dirty = 1;
}
/* The stick's first refusal on the DICE page, K1 selected only:
 * step SIDES (wrapping, like the other cyclic knobs). */
static int dice_sides_adjust(int d)
{
    if (!dice_active || knob_sel != 0) return 0;
    int i = dice_sides_idx + (d > 0 ? 1 : -1);
    if (i < 0) i += DICE_SIDES_N;
    if (i >= DICE_SIDES_N) i -= DICE_SIDES_N;
    dice_sides_set_idx(i);
    return 1;
}
/* The script's "sides:N" (the headless proof, kind 39): set
 * SIDES by its value (4/6/8/12/20); anything else is ignored. */
static void dice_sides_script(int v)
{
    for (int i = 0; i < DICE_SIDES_N; i++)
        if (dice_sides_tab[i] == v) { dice_sides_set_idx(i); return; }
    logmsg("dice: script sides %d ignored (not 4/6/8/12/20)\n", v);
}
/* v29e: the DICE and MACRO pages' cells in the unified lower
 * strip (knob_strip_draw, part_vis.c). Returns 1 when the cell
 * is this file's: on DICE, K1 is SIDES (the stick sets it —
 * dice_sides_adjust); on MACRO, the four cells are a window
 * onto the seven parameters, the selected one in view and
 * marked selected, because the MACRO page's stick flow IS its
 * param flow. Everywhere else the strip shows the underlying
 * page's (GLOBAL's) real knobs. */
static int host_strip_cell(int k, const char **nm, char *val, int valn, int *sel)
{
    if (breaks_active) {   /* wf13: the BREAKS page's four knobs */
        static const char *const BN[4] = { "VARIATION", "WARP", "FEEDBACK", "FILTER" };
        *nm = BN[k & 3];
        if (k == 0) snprintf(val, (size_t)valn, "%d", breaks_eff_variation());
        else if (k == 1) snprintf(val, (size_t)valn, "%d", brk_warp);
        else if (k == 2) snprintf(val, (size_t)valn, "%d", brk_fb);
        else if (brk_filter == 0) snprintf(val, (size_t)valn, "OFF");
        else snprintf(val, (size_t)valn, "%s %d", brk_filter < 0 ? "LP" : "HP",
                      brk_filter < 0 ? -brk_filter : brk_filter);
        *sel = (knob_sel == k);
        return 1;
    }
    if (dice_active && k == 0) {
        *nm = "SIDES";
        snprintf(val, (size_t)valn, "%d", dice_sides_now());
        *sel = (knob_sel == 0);
        return 1;
    }
    /* DSv1: the THEME knob is retired — on GLOBAL (and on every
     * host page, which overlays GLOBAL) the K2 strip cell reads
     * as the one look instead of a theme name. The knob still
     * turns the stored index; every index now maps to the same
     * palette (part_theme.c), so the cell tells the truth. */
    if (!macro_active && !dice_active && k == 1 &&
        r36s_page_now() == r36s_page_count() - 1) {
        *nm = "LOOK";
        snprintf(val, (size_t)valn, "ONE");
        *sel = (knob_sel == 1);
        return 1;
    }
    if (macro_active) {
        static char nbuf[16];
        int ws = macro_p_sel - 1;
        if (ws < 0) ws = 0;
        if (ws > MACRO_P_N - 4) ws = MACRO_P_N - 4;
        int p = ws + k;
        snprintf(nbuf, sizeof nbuf, "%s", macro_p_names[p]);
        *nm = nbuf;
        if (p == MACRO_P_TRACK) snprintf(val, (size_t)valn, "%s", macro_track_on() ? "ON" : "OFF");
        else if (p == MACRO_P_ENGINE) snprintf(val, (size_t)valn, "%s", macro_engine_short(macro_p[p]));
        else if (p == MACRO_P_RANGE) { if (macro_p[p] == 0) snprintf(val, (size_t)valn, "0"); else snprintf(val, (size_t)valn, "%+d", macro_p[p]); }
        else if (p == MACRO_P_APPLY) snprintf(val, (size_t)valn, "%s", (macro_bar - macro_apply_bar) < 4 ? "SENT" : "SEND");
        else snprintf(val, (size_t)valn, "%d", macro_p[p]);
        *sel = (p == macro_p_sel);
        return 1;
    }
    return 0;
}

/* --- the dice (DESIGN.md §6; renderer from the MACRO prep pack's dice/) --- */
/* A solid 3D dice for the DICE page: a cube with pips 1-6, tumbling
 * slowly when idle (beat-driven, like VECTCUBE), and on A tumbling
 * fast and chaotically, decelerating, then settling with one face
 * up and level. The face seeds the engine/config draw (the sound
 * change lands when the dice settles, with the crossfade).
 *
 * Reused from the port, no new renderer invented: the 8 vertices
 * + 12 edges and the rotation order + projection of VECTCUBE
 * (part_vis.c), the plasma stamp (vis_pball_stamp), vis_line /
 * vis_disc / vis_polyfill, frame640, and the part hues
 * (r36s_vis_part_col). Pips are plain white discs (vis_disc),
 * not plasma balls — a pip must be countable at a glance.
 * Plasma stays on the edges (VECTCUBE's look).
 *
 * Orientation is a 3x3 matrix, not Euler angles — the matrix form
 * is what lets a roll ease onto a chosen face. States: IDLE
 * (slow tumble) -> ROLL (fast chaotic tumble, then decelerate)
 * -> SETTLE (ease onto the target face, 25 frames) -> HOLD
 * (still, showing the result). A-press -> settled ~2.7 s
 * (56 frames roll + 25 settle at 30 fps).
 *
 * The settle aims the face's normal 35 deg toward the viewer,
 * yawed 0.5 rad — the settled face reads as a proper
 * parallelogram, not an edge-on sliver. Expected settle
 * alignment is therefore 0.918, not 1.0 (see
 * dice_settle_align_expected). The settle is exact by
 * construction (the final frame snaps R = T); the unit test
 * checks all six faces land, 48/48 in the prep harness.
 *
 * Two deliberate differences from the prep harness (see its
 * README's "harness-only differences"): the face comes from the
 * host RNG (macro_roll_dice), not the harness seed, and the
 * state machine advances on a 30 fps tick (dice_tick, called
 * from the page polls) instead of inside the render — so a roll
 * started from the MACRO page still settles and applies its
 * sound change even though the dice is not on screen. */
#define DICE_EDGES 1   /* plasma wireframe, VECTCUBE-style */
#define DICE_FACES 2   /* solid face fills */
#define DICE_PIPS  4   /* white pip discs on the faces */
#define DICE_FULL  (DICE_EDGES | DICE_FACES | DICE_PIPS)

static const float dice_v[8][3] = {
    { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 },
    { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 },
};
static const int dice_e[12][2] = {
    { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
    { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
    { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
};
/* faces: value, outward normal n, pip axes u/v (u x v = n), pip
 * offsets in face-local units. Opposite faces sum to 7, as on a
 * real die: 1(+Z)/6(-Z), 2(+Y)/5(-Y), 3(+X)/4(-X). */
struct dice_face {
    int value;
    float n[3], u[3], v[3];
    int npips;
    float pip[6][2];
};
static const struct dice_face dice_face_tab[6] = {
    { 1, { 0, 0, 1 }, { 1, 0, 0 }, { 0, 1, 0 }, 1,
      { { 0, 0 } } },
    { 2, { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 }, 2,
      { { -0.45f, -0.45f }, { 0.45f, 0.45f } } },
    { 3, { 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }, 3,
      { { -0.45f, -0.45f }, { 0, 0 }, { 0.45f, 0.45f } } },
    { 4, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, 4,
      { { -0.45f, -0.45f }, { 0.45f, -0.45f },
        { -0.45f, 0.45f }, { 0.45f, 0.45f } } },
    { 5, { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, 5,
      { { -0.45f, -0.45f }, { 0.45f, -0.45f }, { 0, 0 },
        { -0.45f, 0.45f }, { 0.45f, 0.45f } } },
    { 6, { 0, 0, -1 }, { -1, 0, 0 }, { 0, 1, 0 }, 6,
      { { -0.45f, -0.45f }, { 0.45f, -0.45f },
        { -0.45f, 0 }, { 0.45f, 0 },
        { -0.45f, 0.45f }, { 0.45f, 0.45f } } },
};
typedef float dice_mat3[3][3];
static void dice_mat_identity(dice_mat3 m)
{
    memset(m, 0, sizeof(dice_mat3));
    m[0][0] = m[1][1] = m[2][2] = 1.0f;
}
static void dice_mat_mul(dice_mat3 out, const dice_mat3 a, const dice_mat3 b)
{
    dice_mat3 t;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    memcpy(out, t, sizeof(dice_mat3));
}
/* dR = Rz(daz) * Rx(dax) * Ry(day): the same rotation order
 * VECTCUBE applies per vertex (rotY, then rotX, then rotZ). */
static void dice_mat_from_euler(dice_mat3 m, float dax, float day, float daz)
{
    float cx = cosf(dax), sx = sinf(dax);
    float cy = cosf(day), sy = sinf(day);
    float cz = cosf(daz), sz = sinf(daz);
    m[0][0] = cz * cy + sz * sx * sy;
    m[0][1] = -sz * cx;
    m[0][2] = -cz * sy + sz * sx * cy;
    m[1][0] = sz * cy - cz * sx * sy;
    m[1][1] = cz * cx;
    m[1][2] = -sz * sy - cz * sx * cy;
    m[2][0] = cx * sy;
    m[2][1] = sx;
    m[2][2] = cx * cy;
}
static void dice_mat_apply(const dice_mat3 m, const float *p, float *o)
{
    for (int i = 0; i < 3; i++)
        o[i] = m[i][0] * p[0] + m[i][1] * p[1] + m[i][2] * p[2];
}
/* Gram-Schmidt on the rows, row 2 rebuilt as row 0 x row 1, so
 * the result is a proper rotation (det +1) even after many
 * incremental multiplies or a lerp toward the settle target. */
static void dice_mat_ortho(dice_mat3 m)
{
    float n = sqrtf(m[0][0] * m[0][0] + m[0][1] * m[0][1] + m[0][2] * m[0][2]);
    if (n < 1e-6f) n = 1.0f;
    m[0][0] /= n; m[0][1] /= n; m[0][2] /= n;
    float d = m[1][0] * m[0][0] + m[1][1] * m[0][1] + m[1][2] * m[0][2];
    m[1][0] -= d * m[0][0]; m[1][1] -= d * m[0][1]; m[1][2] -= d * m[0][2];
    n = sqrtf(m[1][0] * m[1][0] + m[1][1] * m[1][1] + m[1][2] * m[1][2]);
    if (n < 1e-6f) n = 1.0f;
    m[1][0] /= n; m[1][1] /= n; m[1][2] /= n;
    m[2][0] = m[0][1] * m[1][2] - m[0][2] * m[1][1];
    m[2][1] = m[0][2] * m[1][0] - m[0][0] * m[1][2];
    m[2][2] = m[0][0] * m[1][1] - m[0][1] * m[1][0];
}
/* deterministic RNG for the tumble velocities only (the face
 * itself comes from the host RNG in macro_roll_dice) — so the
 * tumble is reproducible between runs, as in the prep harness. */
static uint32_t dice_rng = 0xD1CE1234u;
static uint32_t dice_rand(void)
{
    dice_rng ^= dice_rng << 13;
    dice_rng ^= dice_rng >> 17;
    dice_rng ^= dice_rng << 5;
    return dice_rng;
}
static float dice_rand01(void)
{
    return (float)(dice_rand() >> 8) * (1.0f / 16777216.0f);
}
typedef enum { DICE_IDLE, DICE_ROLL, DICE_SETTLE, DICE_HOLD } dice_state_t;
static dice_state_t dice_state = DICE_IDLE;
static dice_mat3 dice_R = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
static float dice_w[3];
static int dice_roll_t;
static int dice_settle_t;
static int dice_target = 1;
static dice_mat3 dice_T;
static float dice_energy;
static float dice_breath = 1.0f;
static int dice_just_settled;   /* entered HOLD since the last read (the page applies the roll) */
static uint32_t dice_next_tick_ms;

#define DICE_ROLL_FAST 30      /* frames of full-speed tumble */
#define DICE_ROLL_DECAY 0.93f  /* velocity decay per frame after that */
#define DICE_ROLL_MINW 0.05f   /* |w| below this -> start settling */
#define DICE_SETTLE_FRAMES 25 /* ease frames onto the target */
#define DICE_SETTLE_YAW 0.5f   /* yaw about the vertical, settled 3/4 view */
#define DICE_SETTLE_ELEV 0.61f /* ~35 deg: how far the top face tips toward the viewer */

static void dice_up_dir(float *o)
{
    o[0] = 0.0f;
    o[1] = -sinf(DICE_SETTLE_ELEV);
    o[2] = -cosf(DICE_SETTLE_ELEV);
}
/* v29e: the settle target from a face NORMAL, generalised from
 * the cube's dice_target_mat (below) — the construction only
 * ever used the normal (an arbitrary perpendicular completes
 * the basis), so any polyhedron's face settles the same way:
 * its normal ends up tipped 35 deg toward the viewer, yawed
 * 0.5 rad. For the cube this runs the identical float ops on
 * the identical normals — the cube's settle is unchanged. */
/* The settle target, generalised: aim the face normal n0 along
 * the direction mn (ma is mn turned 90 deg about X, mb completes
 * the basis), then optionally yaw the whole pose about Y.
 * yaw=1, mn=up-dir is the cube's classic 3/4 view. */
static void dice_target_mat_build(dice_mat3 T, const float *n0, const float *mn, int yaw)
{
    float n[3], a[3], b[3];
    memcpy(n, n0, sizeof n);
    if (fabsf(n[2]) > 0.5f) { a[0] = 1.0f; a[1] = 0.0f; a[2] = 0.0f; }
    else { a[0] = 0.0f; a[1] = 0.0f; a[2] = 1.0f; }
    /* v29e: make a truly perpendicular to n and unit (Gram-
     * Schmidt). The cube's axis normals already are, so the
     * cube's target is unchanged to the last bit; a general
     * polyhedron normal is not, and without this the basis is
     * skewed and the settled face lands off its mark. */
    {
        float an = a[0] * n[0] + a[1] * n[1] + a[2] * n[2];
        a[0] -= an * n[0]; a[1] -= an * n[1]; a[2] -= an * n[2];
        float la = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        if (la < 1e-6f) la = 1.0f;
        a[0] /= la; a[1] /= la; a[2] /= la;
    }
    b[0] = n[1] * a[2] - n[2] * a[1];
    b[1] = n[2] * a[0] - n[0] * a[2];
    b[2] = n[0] * a[1] - n[1] * a[0];
    float ma[3];
    ma[0] = 0.0f; ma[1] = -mn[2]; ma[2] = mn[1];
    float mb[3];
    mb[0] = mn[1] * ma[2] - mn[2] * ma[1];
    mb[1] = mn[2] * ma[0] - mn[0] * ma[2];
    mb[2] = mn[0] * ma[1] - mn[1] * ma[0];
    dice_mat3 Rf;
    for (int i = 0; i < 3; i++) {
        float e[3] = { 0.0f, 0.0f, 0.0f };
        e[i] = 1.0f;
        float cn = e[0] * n[0] + e[1] * n[1] + e[2] * n[2];
        float ca = e[0] * a[0] + e[1] * a[1] + e[2] * a[2];
        float cb = e[0] * b[0] + e[1] * b[1] + e[2] * b[2];
        for (int r = 0; r < 3; r++)
            Rf[r][i] = cn * mn[r] + ca * ma[r] + cb * mb[r];
    }
    if (yaw) {
        float cy = cosf(DICE_SETTLE_YAW), sy = sinf(DICE_SETTLE_YAW);
        dice_mat3 Ry = { { cy, 0.0f, -sy }, { 0.0f, 1.0f, 0.0f }, { sy, 0.0f, cy } };
        dice_mat_mul(T, Ry, Rf);
    } else {
        memcpy(T, Rf, sizeof(dice_mat3));
    }
}
static void dice_target_mat_n(dice_mat3 T, const float *n0)
{
    float mn[3];
    dice_up_dir(mn);
    dice_target_mat_build(T, n0, mn, 1);
}
/* v29e: the polyhedra settle flatter, and without the yaw: the
 * face normal aims halfway between the up direction and the
 * view axis, so the landed face is unambiguously BOTH the
 * most-up and the most-front face. (On an icosahedron the
 * neighbouring normals are only ~42 deg away; in the cube's
 * yawed pose a neighbour can out-tip the landed face, and the
 * number you read would not be the number that seeded the
 * world.) The expected alignment of the landed face against
 * the up direction is then mn.up = 0.954. */
static void dice_poly_settle_dir(float *mn)
{
    float up[3];
    dice_up_dir(up);
    mn[0] = 0.0f; mn[1] = up[1]; mn[2] = up[2] - 1.0f;   /* up + (0,0,-1) */
    float l = sqrtf(mn[0] * mn[0] + mn[1] * mn[1] + mn[2] * mn[2]);
    if (l < 1e-6f) l = 1.0f;
    mn[0] /= l; mn[1] /= l; mn[2] /= l;
}
static void dice_target_mat_poly(dice_mat3 T, const float *n0)
{
    float mn[3];
    dice_poly_settle_dir(mn);
    dice_target_mat_build(T, n0, mn, 0);
}
static float dice_settle_align_expected_poly(void)
{
    float mn[3], up[3];
    dice_poly_settle_dir(mn);
    dice_up_dir(up);
    return mn[0] * up[0] + mn[1] * up[1] + mn[2] * up[2];
}
static void dice_target_mat(dice_mat3 T, int v)
{
    dice_target_mat_n(T, dice_face_tab[v - 1].n);
}
/* Which face is on top now (most aligned with the settle-up
 * direction), and how well aligned it is (1.0 = exactly up). */
static int dice_top_face(float *align_out)
{
    float up[3];
    dice_up_dir(up);
    int best = 1;
    float bestd = -2.0f;
    for (int i = 0; i < 6; i++) {
        float rn[3];
        dice_mat_apply(dice_R, dice_face_tab[i].n, rn);
        float d = rn[0] * up[0] + rn[1] * up[1] + rn[2] * up[2];
        if (d > bestd) { bestd = d; best = dice_face_tab[i].value; }
    }
    if (align_out) *align_out = bestd;
    return best;
}
/* Expected alignment of the settled face: the yaw tips the
 * normal away from straight-up by design, so it is
 * sin^2 E + cos^2 E cos(yaw) = 0.918 for E=0.61, yaw=0.5. */
static float dice_settle_align_expected(void)
{
    float s = sinf(DICE_SETTLE_ELEV), c = cosf(DICE_SETTLE_ELEV);
    return s * s + c * c * cosf(DICE_SETTLE_YAW);
}
/* (No dice_reset: the port keeps one dice alive for the host's
 * lifetime — the prep harness's reset is not needed here.) */
/* ================================================================
 * v29e: the other polyhedra (SIDES 4 / 8 / 12 / 20). Tables
 * generated offline (regular solids scaled to the cube's
 * circumradius sqrt(3), so the die keeps its on-screen size;
 * face normals = the normalised face centroids, values 1..N in
 * table order; Euler V-E+F = 2 verified for each at generation
 * time). The cube (6) is NOT in this system — it keeps its own
 * tables and renderer above, untouched.
 * ================================================================ */
struct dice_pface {
    int value;
    float n[3];   /* outward unit normal */
    float c[3];   /* face centre (the number label sits here) */
    int nv;       /* vertices in the face (3 or 5) */
    int v[5];     /* vertex indices, cyclically ordered (-1 pad) */
};
/* TETRA: V=4 F=4 E=6 euler=2 */
static const float dice_v_tetra[4][3] = {
    { 1.0000f, 1.0000f, 1.0000f },
    { 1.0000f, -1.0000f, -1.0000f },
    { -1.0000f, 1.0000f, -1.0000f },
    { -1.0000f, -1.0000f, 1.0000f },
};
static const struct dice_pface dice_f_tetra[4] = {
    { 1, { 0.5774f, 0.5774f, -0.5774f }, { 0.3333f, 0.3333f, -0.3333f }, 3, { 0, 1, 2, -1, -1 } },
    { 2, { 0.5774f, -0.5774f, 0.5774f }, { 0.3333f, -0.3333f, 0.3333f }, 3, { 1, 0, 3, -1, -1 } },
    { 3, { -0.5774f, 0.5774f, 0.5774f }, { -0.3333f, 0.3333f, 0.3333f }, 3, { 0, 2, 3, -1, -1 } },
    { 4, { -0.5774f, -0.5774f, -0.5774f }, { -0.3333f, -0.3333f, -0.3333f }, 3, { 1, 3, 2, -1, -1 } },
};
static const int dice_e_tetra[6][2] = {
    { 0, 1 },
    { 0, 2 },
    { 0, 3 },
    { 1, 2 },
    { 1, 3 },
    { 2, 3 },
};

/* OCTA: V=6 F=8 E=12 euler=2 */
static const float dice_v_octa[6][3] = {
    { 1.7321f, 0.0000f, 0.0000f },
    { -1.7321f, 0.0000f, 0.0000f },
    { 0.0000f, 1.7321f, 0.0000f },
    { 0.0000f, -1.7321f, 0.0000f },
    { 0.0000f, 0.0000f, 1.7321f },
    { 0.0000f, 0.0000f, -1.7321f },
};
static const struct dice_pface dice_f_octa[8] = {
    { 1, { 0.5774f, 0.5774f, 0.5774f }, { 0.5774f, 0.5774f, 0.5774f }, 3, { 0, 2, 4, -1, -1 } },
    { 2, { 0.5774f, 0.5774f, -0.5774f }, { 0.5774f, 0.5774f, -0.5774f }, 3, { 0, 5, 2, -1, -1 } },
    { 3, { 0.5774f, -0.5774f, 0.5774f }, { 0.5774f, -0.5774f, 0.5774f }, 3, { 0, 4, 3, -1, -1 } },
    { 4, { 0.5774f, -0.5774f, -0.5774f }, { 0.5774f, -0.5774f, -0.5774f }, 3, { 0, 3, 5, -1, -1 } },
    { 5, { -0.5774f, 0.5774f, 0.5774f }, { -0.5774f, 0.5774f, 0.5774f }, 3, { 4, 2, 1, -1, -1 } },
    { 6, { -0.5774f, 0.5774f, -0.5774f }, { -0.5774f, 0.5774f, -0.5774f }, 3, { 2, 5, 1, -1, -1 } },
    { 7, { -0.5774f, -0.5774f, 0.5774f }, { -0.5774f, -0.5774f, 0.5774f }, 3, { 3, 4, 1, -1, -1 } },
    { 8, { -0.5774f, -0.5774f, -0.5774f }, { -0.5774f, -0.5774f, -0.5774f }, 3, { 5, 3, 1, -1, -1 } },
};
static const int dice_e_octa[12][2] = {
    { 0, 2 },
    { 0, 3 },
    { 0, 4 },
    { 0, 5 },
    { 1, 2 },
    { 1, 3 },
    { 1, 4 },
    { 1, 5 },
    { 2, 4 },
    { 2, 5 },
    { 3, 4 },
    { 3, 5 },
};

/* DODECA: V=20 F=12 E=30 euler=2 */
static const float dice_v_dodeca[20][3] = {
    { 1.0000f, 1.0000f, 1.0000f },
    { 1.0000f, 1.0000f, -1.0000f },
    { 1.0000f, -1.0000f, 1.0000f },
    { 1.0000f, -1.0000f, -1.0000f },
    { -1.0000f, 1.0000f, 1.0000f },
    { -1.0000f, 1.0000f, -1.0000f },
    { -1.0000f, -1.0000f, 1.0000f },
    { -1.0000f, -1.0000f, -1.0000f },
    { 0.0000f, 0.6180f, 1.6180f },
    { 0.0000f, 0.6180f, -1.6180f },
    { 0.0000f, -0.6180f, 1.6180f },
    { 0.0000f, -0.6180f, -1.6180f },
    { 0.6180f, 1.6180f, 0.0000f },
    { 0.6180f, -1.6180f, 0.0000f },
    { -0.6180f, 1.6180f, 0.0000f },
    { -0.6180f, -1.6180f, 0.0000f },
    { 1.6180f, 0.0000f, 0.6180f },
    { 1.6180f, 0.0000f, -0.6180f },
    { -1.6180f, 0.0000f, 0.6180f },
    { -1.6180f, 0.0000f, -0.6180f },
};
static const struct dice_pface dice_f_dodeca[12] = {
    { 1, { 0.8507f, 0.5257f, 0.0000f }, { 1.1708f, 0.7236f, 0.0000f }, 5, { 16, 17, 1, 12, 0 } },
    { 2, { 0.5257f, 0.0000f, 0.8507f }, { 0.7236f, 0.0000f, 1.1708f }, 5, { 2, 16, 0, 8, 10 } },
    { 3, { 0.0000f, 0.8507f, 0.5257f }, { 0.0000f, 1.1708f, 0.7236f }, 5, { 0, 12, 14, 4, 8 } },
    { 4, { 0.5257f, 0.0000f, -0.8507f }, { 0.7236f, 0.0000f, -1.1708f }, 5, { 1, 17, 3, 11, 9 } },
    { 5, { 0.0000f, 0.8507f, -0.5257f }, { 0.0000f, 1.1708f, -0.7236f }, 5, { 12, 1, 9, 5, 14 } },
    { 6, { 0.8507f, -0.5257f, 0.0000f }, { 1.1708f, -0.7236f, 0.0000f }, 5, { 17, 16, 2, 13, 3 } },
    { 7, { 0.0000f, -0.8507f, 0.5257f }, { 0.0000f, -1.1708f, 0.7236f }, 5, { 13, 2, 10, 6, 15 } },
    { 8, { 0.0000f, -0.8507f, -0.5257f }, { 0.0000f, -1.1708f, -0.7236f }, 5, { 3, 13, 15, 7, 11 } },
    { 9, { -0.8507f, 0.5257f, 0.0000f }, { -1.1708f, 0.7236f, 0.0000f }, 5, { 4, 14, 5, 19, 18 } },
    { 10, { -0.5257f, 0.0000f, 0.8507f }, { -0.7236f, 0.0000f, 1.1708f }, 5, { 10, 8, 4, 18, 6 } },
    { 11, { -0.5257f, 0.0000f, -0.8507f }, { -0.7236f, 0.0000f, -1.1708f }, 5, { 9, 11, 7, 19, 5 } },
    { 12, { -0.8507f, -0.5257f, 0.0000f }, { -1.1708f, -0.7236f, 0.0000f }, 5, { 7, 15, 6, 18, 19 } },
};
static const int dice_e_dodeca[30][2] = {
    { 0, 8 },
    { 0, 12 },
    { 0, 16 },
    { 1, 9 },
    { 1, 12 },
    { 1, 17 },
    { 2, 10 },
    { 2, 13 },
    { 2, 16 },
    { 3, 11 },
    { 3, 13 },
    { 3, 17 },
    { 4, 8 },
    { 4, 14 },
    { 4, 18 },
    { 5, 9 },
    { 5, 14 },
    { 5, 19 },
    { 6, 10 },
    { 6, 15 },
    { 6, 18 },
    { 7, 11 },
    { 7, 15 },
    { 7, 19 },
    { 8, 10 },
    { 9, 11 },
    { 12, 14 },
    { 13, 15 },
    { 16, 17 },
    { 18, 19 },
};

/* ICOSA: V=12 F=20 E=30 euler=2 */
static const float dice_v_icosa[12][3] = {
    { 0.0000f, 0.9106f, 1.4734f },
    { 0.0000f, 0.9106f, -1.4734f },
    { 0.0000f, -0.9106f, 1.4734f },
    { 0.0000f, -0.9106f, -1.4734f },
    { 0.9106f, 1.4734f, 0.0000f },
    { 0.9106f, -1.4734f, 0.0000f },
    { -0.9106f, 1.4734f, 0.0000f },
    { -0.9106f, -1.4734f, 0.0000f },
    { 1.4734f, 0.0000f, 0.9106f },
    { 1.4734f, 0.0000f, -0.9106f },
    { -1.4734f, 0.0000f, 0.9106f },
    { -1.4734f, 0.0000f, -0.9106f },
};
static const struct dice_pface dice_f_icosa[20] = {
    { 1, { 0.3568f, 0.0000f, 0.9342f }, { 0.4911f, 0.0000f, 1.2858f }, 3, { 8, 0, 2, -1, -1 } },
    { 2, { -0.3568f, 0.0000f, 0.9342f }, { -0.4911f, 0.0000f, 1.2858f }, 3, { 2, 0, 10, -1, -1 } },
    { 3, { 0.0000f, 0.9342f, 0.3568f }, { 0.0000f, 1.2858f, 0.4911f }, 3, { 4, 6, 0, -1, -1 } },
    { 4, { 0.5774f, 0.5774f, 0.5774f }, { 0.7947f, 0.7947f, 0.7947f }, 3, { 8, 4, 0, -1, -1 } },
    { 5, { -0.5774f, 0.5774f, 0.5774f }, { -0.7947f, 0.7947f, 0.7947f }, 3, { 0, 6, 10, -1, -1 } },
    { 6, { 0.3568f, 0.0000f, -0.9342f }, { 0.4911f, 0.0000f, -1.2858f }, 3, { 9, 3, 1, -1, -1 } },
    { 7, { -0.3568f, 0.0000f, -0.9342f }, { -0.4911f, 0.0000f, -1.2858f }, 3, { 1, 3, 11, -1, -1 } },
    { 8, { 0.0000f, 0.9342f, -0.3568f }, { 0.0000f, 1.2858f, -0.4911f }, 3, { 4, 1, 6, -1, -1 } },
    { 9, { 0.5774f, 0.5774f, -0.5774f }, { 0.7947f, 0.7947f, -0.7947f }, 3, { 4, 9, 1, -1, -1 } },
    { 10, { -0.5774f, 0.5774f, -0.5774f }, { -0.7947f, 0.7947f, -0.7947f }, 3, { 1, 11, 6, -1, -1 } },
    { 11, { 0.0000f, -0.9342f, 0.3568f }, { 0.0000f, -1.2858f, 0.4911f }, 3, { 5, 2, 7, -1, -1 } },
    { 12, { 0.5774f, -0.5774f, 0.5774f }, { 0.7947f, -0.7947f, 0.7947f }, 3, { 5, 8, 2, -1, -1 } },
    { 13, { -0.5774f, -0.5774f, 0.5774f }, { -0.7947f, -0.7947f, 0.7947f }, 3, { 2, 10, 7, -1, -1 } },
    { 14, { 0.0000f, -0.9342f, -0.3568f }, { 0.0000f, -1.2858f, -0.4911f }, 3, { 5, 7, 3, -1, -1 } },
    { 15, { 0.5774f, -0.5774f, -0.5774f }, { 0.7947f, -0.7947f, -0.7947f }, 3, { 9, 5, 3, -1, -1 } },
    { 16, { -0.5774f, -0.5774f, -0.5774f }, { -0.7947f, -0.7947f, -0.7947f }, 3, { 3, 7, 11, -1, -1 } },
    { 17, { 0.9342f, 0.3568f, 0.0000f }, { 1.2858f, 0.4911f, 0.0000f }, 3, { 4, 8, 9, -1, -1 } },
    { 18, { 0.9342f, -0.3568f, 0.0000f }, { 1.2858f, -0.4911f, 0.0000f }, 3, { 9, 8, 5, -1, -1 } },
    { 19, { -0.9342f, 0.3568f, 0.0000f }, { -1.2858f, 0.4911f, 0.0000f }, 3, { 6, 11, 10, -1, -1 } },
    { 20, { -0.9342f, -0.3568f, 0.0000f }, { -1.2858f, -0.4911f, 0.0000f }, 3, { 10, 11, 7, -1, -1 } },
};
static const int dice_e_icosa[30][2] = {
    { 0, 2 },
    { 0, 4 },
    { 0, 6 },
    { 0, 8 },
    { 0, 10 },
    { 1, 3 },
    { 1, 4 },
    { 1, 6 },
    { 1, 9 },
    { 1, 11 },
    { 2, 5 },
    { 2, 7 },
    { 2, 8 },
    { 2, 10 },
    { 3, 5 },
    { 3, 7 },
    { 3, 9 },
    { 3, 11 },
    { 4, 6 },
    { 4, 8 },
    { 4, 9 },
    { 5, 7 },
    { 5, 8 },
    { 5, 9 },
    { 6, 10 },
    { 6, 11 },
    { 7, 10 },
    { 7, 11 },
    { 8, 9 },
    { 10, 11 },
};


struct dice_poly {
    int nv; const float (*v)[3];
    const struct dice_pface *faces;   /* dice_sides_now() of them */
    int ne; const int (*e)[2];
};
static const struct dice_poly dice_poly_tetra  = { 4,  dice_v_tetra,  dice_f_tetra,  6,  dice_e_tetra };
static const struct dice_poly dice_poly_octa   = { 6,  dice_v_octa,   dice_f_octa,   12, dice_e_octa };
static const struct dice_poly dice_poly_dodeca = { 20, dice_v_dodeca, dice_f_dodeca, 30, dice_e_dodeca };
static const struct dice_poly dice_poly_icosa  = { 12, dice_v_icosa,  dice_f_icosa,  30, dice_e_icosa };
/* The current solid, or NULL for 6 (the cube path). */
static const struct dice_poly *dice_poly_cur(void)
{
    switch (dice_sides_now()) {
    case 4:  return &dice_poly_tetra;
    case 8:  return &dice_poly_octa;
    case 12: return &dice_poly_dodeca;
    case 20: return &dice_poly_icosa;
    default: return NULL;
    }
}
static void dice_target_mat_cur(dice_mat3 T, int v)
{
    const struct dice_poly *P = dice_poly_cur();
    if (P) dice_target_mat_poly(T, P->faces[v - 1].n);
    else dice_target_mat(T, v);
}
/* dice_top_face for whichever solid is current. */
static int dice_top_face_cur(float *align_out)
{
    const struct dice_poly *P = dice_poly_cur();
    if (!P) return dice_top_face(align_out);
    float up[3];
    dice_up_dir(up);
    int best = 1;
    float bestd = -2.0f;
    int n = dice_sides_now();
    for (int i = 0; i < n; i++) {
        float rn[3];
        dice_mat_apply(dice_R, P->faces[i].n, rn);
        float d = rn[0] * up[0] + rn[1] * up[1] + rn[2] * up[2];
        if (d > bestd) { bestd = d; best = P->faces[i].value; }
    }
    if (align_out) *align_out = bestd;
    return best;
}

/* A press: roll to face v (1..SIDES). Restarts the tumble from any
 * state, so pressing A again mid-roll re-rolls. */
static void dice_roll(int v)
{
    int n = dice_sides_now();
    if (v < 1 || v > n) v = 1 + (int)(dice_rand() % (unsigned)n);
    dice_target = v;
    for (int i = 0; i < 3; i++) {
        float mag = 0.25f + 0.25f * dice_rand01();   /* 0.25..0.50 rad/frame */
        dice_w[i] = (dice_rand() & 1u) ? mag : -mag;
    }
    dice_roll_t = 0;
    dice_energy = 1.0f;
    dice_state = DICE_ROLL;
}
/* Advance the state machine one frame (called by dice_tick at
 * 30 fps — NOT by the render, so a roll from the MACRO page
 * still settles). */
static void dice_step(float env)
{
    dice_mat3 dR;
    switch (dice_state) {
    case DICE_IDLE:
        /* VECTCUBE's rates: the rotation speeds up on the beat
         * and the cube breathes. */
        dice_mat_from_euler(dR, 0.011f + env * 0.020f, 0.017f + env * 0.020f, 0.006f);
        dice_mat_mul(dice_R, dR, dice_R);
        dice_mat_ortho(dice_R);
        dice_breath = 1.0f + env * 0.12f;
        break;
    case DICE_ROLL: {
        dice_roll_t++;
        if (dice_roll_t > DICE_ROLL_FAST) {
            for (int i = 0; i < 3; i++) dice_w[i] *= DICE_ROLL_DECAY;
        }
        float mx = 0.0f;
        for (int i = 0; i < 3; i++)
            if (fabsf(dice_w[i]) > mx) mx = fabsf(dice_w[i]);
        dice_energy = mx / 0.50f;
        if (dice_energy > 1.0f) dice_energy = 1.0f;
        dice_mat_from_euler(dR, dice_w[0], dice_w[1], dice_w[2]);
        dice_mat_mul(dice_R, dR, dice_R);
        dice_mat_ortho(dice_R);
        dice_breath = 1.0f + 0.10f * dice_energy;
        if (mx < DICE_ROLL_MINW) {
            dice_target_mat_cur(dice_T, dice_target);
            dice_settle_t = 0;
            dice_state = DICE_SETTLE;
        }
        break;
    }
    case DICE_SETTLE: {
        dice_settle_t++;
        const float k = 0.15f;
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                dice_R[i][j] += (dice_T[i][j] - dice_R[i][j]) * k;
        dice_mat_ortho(dice_R);
        dice_breath = 1.0f;
        dice_energy = 0.0f;
        if (dice_settle_t >= DICE_SETTLE_FRAMES) {
            memcpy(dice_R, dice_T, sizeof(dice_mat3));
            dice_state = DICE_HOLD;
            dice_just_settled = 1;   /* the page applies the roll now */
        }
        break;
    }
    case DICE_HOLD:
        dice_breath = 1.0f;
        dice_energy = 0.0f;
        break;
    }
}
/* 30 fps tick: advance the dice state machine (and apply a
 * settle the moment it lands — the sound change lands with the
 * visual settle, on either page). Called from the page polls. */
static void dice_tick(void)
{
    /* v28: a full-roll 4-bar mix-in releases its parts by wall
     * time — EVENTS after 2 bars, LINE after the full 4 — even
     * after the dice has settled (dice_poll runs in both main
     * loops, on any page). */
    if (dice_fade_active) {
        uint32_t el = now_ms - dice_fade_start_ms;
        if (dice_fade_out_events && el >= 2u * dice_fade_bar_ms) {
            ps_out(PART_EVENTS, 0);
            dice_fade_out_events = 0;
            logmsg("dice: EVENTS back in (2 bars into the roll)\n");
            live_dirty = 1;
        }
        if (dice_fade_out_line && el >= 4u * dice_fade_bar_ms) {
            ps_out(PART_LINE, 0);
            dice_fade_out_line = 0;
            dice_fade_active = 0;
            logmsg("dice: LINE back in - the roll is fully mixed (4 bars)\n");
            live_dirty = 1;
        }
    }
    if ((int32_t)(now_ms - dice_next_tick_ms) < 0) return;
    dice_next_tick_ms = now_ms + 33;
    float env = 0.0f;
    vis_beat_update(r36s_beat_tick(), &env);
    if (!ps_playing()) env = 0.0f;
    dice_step(env);
    if (dice_just_settled) {
        dice_just_settled = 0;
        macro_rolling = 0;
        dice_full_reroll(dice_target);
    }
}
/* --- projection: VECTCUBE's, centre (320,240) — the DICE page
 * is a full page — focal raised 380 -> 440 so the settled
 * face's pips are legible (pip radius ~15 px, spacing ~50 px;
 * the front face is ~275 px wide).
 * v29e: centre raised to (320,212) and focal eased to 424 — the
 * unified knob strip owns the bottom band now, and the result
 * line moved up under the die; the die sits a touch higher and
 * a touch smaller so nothing reaches into the strip. --- */
#define DICE_CX 235   /* max2frames: centred in the DIE frame (4,58,462,290) — was 320, the old full-page centre */
#define DICE_CY 203   /* max2frames: the DIE frame's centre — was 212 */
#define DICE_FOCAL 320.0f   /* max2frames: eased from 424 so the whole die fits its frame (4,58,462,290) at every tumble angle — the brief's rule: content that does not fit shrinks inside its frame, it is not clipped by it */
#define DICE_CAM 4.2f
static void dice_project(const float *p, float sc, int *sx, int *sy)
{
    *sx = DICE_CX + (int)(p[0] * sc);
    *sy = DICE_CY + (int)(p[1] * sc);
}
/* Draw one frame (no state advance — dice_tick owns that). */
static void dice_render(float env, int flags)
{
    float pv[8][3];
    for (int i = 0; i < 8; i++)
        dice_mat_apply(dice_R, dice_v[i], pv[i]);
    float fc[6][3];
    for (int i = 0; i < 6; i++)
        dice_mat_apply(dice_R, dice_face_tab[i].n, fc[i]);
    int order[6] = { 0, 1, 2, 3, 4, 5 };
    for (int i = 1; i < 6; i++) {
        int t = order[i], j = i - 1;
        while (j >= 0 && fc[order[j]][2] < fc[t][2]) { order[j + 1] = order[j]; j--; }
        order[j + 1] = t;
    }
    if (flags & (DICE_FACES | DICE_PIPS)) {
        for (int oi = 0; oi < 6; oi++) {
            int fi = order[oi];
            const struct dice_face *f = &dice_face_tab[fi];
            float zc = fc[fi][2];
            float sc = DICE_FOCAL / (DICE_CAM + zc) * dice_breath;
            int front = (zc < 0.0f);
            if (flags & DICE_FACES) {
                int v = 140 + (int)(70.0f * (1.0f - (zc + 1.0f) * 0.5f));
                uint16_t col = r36s_vis_part_col((f->value - 1) % 6, v);
                int px[4], py[4];
                for (int c = 0; c < 4; c++) {
                    float s1 = (c == 0 || c == 3) ? -1.0f : 1.0f;
                    float s2 = (c < 2) ? -1.0f : 1.0f;
                    float p[3];
                    for (int k = 0; k < 3; k++)
                        p[k] = f->n[k] + s1 * f->u[k] + s2 * f->v[k];
                    float rp[3];
                    dice_mat_apply(dice_R, p, rp);
                    dice_project(rp, DICE_FOCAL / (DICE_CAM + rp[2]) * dice_breath, &px[c], &py[c]);
                }
                vis_polyfill(px, py, 4, col);
            }
            if ((flags & DICE_PIPS) && front) {
                int pr = (int)(0.14f * sc);
                if (pr < 2) pr = 2;
                for (int pi = 0; pi < f->npips; pi++) {
                    float p[3];
                    for (int k = 0; k < 3; k++)
                        p[k] = f->n[k] + f->pip[pi][0] * f->u[k]
                                     + f->pip[pi][1] * f->v[k];
                    float rp[3];
                    dice_mat_apply(dice_R, p, rp);
                    int sx, sy;
                    dice_project(rp, DICE_FOCAL / (DICE_CAM + rp[2]) * dice_breath, &sx, &sy);
                    vis_disc(sx, sy, pr, C_TEXT);
                }
            }
        }
    }
    if (flags & DICE_EDGES) {
        int gain = 170 + (int)(env * 85.0f);
        for (int e = 0; e < 12; e++) {
            uint16_t col = r36s_vis_part_col(e % 6, 255);
            for (int s = 0; s <= 12; s++) {
                float t = (float)s / 12.0f;
                float x = pv[dice_e[e][0]][0] + (pv[dice_e[e][1]][0] - pv[dice_e[e][0]][0]) * t;
                float y = pv[dice_e[e][0]][1] + (pv[dice_e[e][1]][1] - pv[dice_e[e][0]][1]) * t;
                float z = pv[dice_e[e][0]][2] + (pv[dice_e[e][1]][2] - pv[dice_e[e][0]][2]) * t;
                float sc = DICE_FOCAL / (DICE_CAM + z) * dice_breath;
                int sxp = DICE_CX + (int)(x * sc);
                int syp = DICE_CY + (int)(y * sc);
                int size = (z < 0.0f) ? 2 : 0;
                vis_pball_stamp(sxp, syp, col, gain, size);
            }
        }
    }
}
/* v29e: the general polyhedron render (SIDES 4/8/12/20) — the
 * cube's painter/projection/edge language, generalised: faces
 * filled back-to-front in the face-value part hue, edges
 * plasma-stamped VECTCUBE-style, and the front face's NUMBER at
 * its centroid once the tumble is slow enough to read (SETTLE /
 * HOLD / IDLE) — a tetrahedron has no pips worth counting, so
 * the number is the face label; at HOLD the front face is the
 * landed face (the settle geometry tips it most toward the
 * viewer), and the page's ROLL line says the number too. */
static void dice_render_poly(float env)
{
    const struct dice_poly *P = dice_poly_cur();
    int nf = dice_sides_now();
    float pv[20][3];
    for (int i = 0; i < P->nv; i++)
        dice_mat_apply(dice_R, P->v[i], pv[i]);
    float fc[20][3];
    for (int i = 0; i < nf; i++)
        dice_mat_apply(dice_R, P->faces[i].n, fc[i]);
    int order[20];
    for (int i = 0; i < nf; i++) order[i] = i;
    for (int i = 1; i < nf; i++) {
        int t = order[i], j = i - 1;
        while (j >= 0 && fc[order[j]][2] < fc[t][2]) { order[j + 1] = order[j]; j--; }
        order[j + 1] = t;
    }
    for (int oi = 0; oi < nf; oi++) {
        const struct dice_pface *f = &P->faces[order[oi]];
        float zc = fc[order[oi]][2];
        int v = 140 + (int)(70.0f * (1.0f - (zc + 1.0f) * 0.5f));
        uint16_t col = r36s_vis_part_col((f->value - 1) % 6, v);
        int px[5], py[5];
        for (int c = 0; c < f->nv; c++) {
            const float *rp = pv[f->v[c]];
            dice_project(rp, DICE_FOCAL / (DICE_CAM + rp[2]) * dice_breath, &px[c], &py[c]);
        }
        vis_polyfill(px, py, f->nv, col);
    }
    {
        int gain = 170 + (int)(env * 85.0f);
        for (int e = 0; e < P->ne; e++) {
            uint16_t col = r36s_vis_part_col(e % 6, 255);
            for (int s = 0; s <= 10; s++) {
                float t = (float)s / 10.0f;
                float x = pv[P->e[e][0]][0] + (pv[P->e[e][1]][0] - pv[P->e[e][0]][0]) * t;
                float y = pv[P->e[e][0]][1] + (pv[P->e[e][1]][1] - pv[P->e[e][0]][1]) * t;
                float z = pv[P->e[e][0]][2] + (pv[P->e[e][1]][2] - pv[P->e[e][0]][2]) * t;
                float sc = DICE_FOCAL / (DICE_CAM + z) * dice_breath;
                int sxp = DICE_CX + (int)(x * sc);
                int syp = DICE_CY + (int)(y * sc);
                int size = (z < 0.0f) ? 2 : 0;
                vis_pball_stamp(sxp, syp, col, gain, size);
            }
        }
    }
    if (dice_state != DICE_ROLL) {
        int front = 0;
        for (int i = 1; i < nf; i++)
            if (fc[i][2] < fc[front][2]) front = i;
        const struct dice_pface *f = &P->faces[front];
        float rc[3];
        dice_mat_apply(dice_R, f->c, rc);
        int sx, sy;
        dice_project(rc, DICE_FOCAL / (DICE_CAM + rc[2]) * dice_breath, &sx, &sy);
        char nb[8];
        snprintf(nb, sizeof nb, "%d", f->value);
        ftext(sx - ftext_w(nb, 2) / 2, sy - 8, 2, C_TEXT, nb);
    }
}
/* A on MACRO or DICE: roll the dice. The face comes from the
 * host RNG; the sound change lands when the dice settles
 * (dice_tick -> macro_dice_apply). Re-rolling mid-tumble
 * restarts it. */
static void macro_roll_dice(void)
{
    macro_rng_seed(0);
    int face = 1 + (int)(macro_rand() % (unsigned)dice_sides_now());
    macro_rolling = 1;
    dice_roll(face);
    logmsg("macro: DICE roll (d%d) -> face %d (tumbling, settles in ~2.7 s)\n", dice_sides_now(), face);
    live_dirty = 1;
}
/* v28: roll to a SPECIFIC face (the script's roll:N, for the proof:
 * a fixed face draws a fixed genre/seed from the face's RNG
 * stream, so a second identical-face run reproduces the roll).
 * The face is clamped to 1..SIDES; the tumble and settle are the
 * same as a random roll. */
static void macro_roll_face(int face)
{
    if (face < 1) face = 1;
    if (face > dice_sides_now()) face = dice_sides_now();
    macro_rng_reseed((uint32_t)face);
    macro_rolling = 1;
    dice_roll(face);
    logmsg("macro: DICE roll -> face %d (tumbling, settles in ~2.7 s)\n", face);
    live_dirty = 1;
}

/* --- the pages -------------------------------------------------- */
/* Navigation (the SELECT cycle, GLOBAL -> VIS -> HOOKS -> CALIB
 * -> MACRO -> DICE -> GENRE -> CONTROLS): SELECT right from CALIB
 * opens MACRO, right from MACRO opens DICE, right from DICE goes
 * to GENRE (part 3); SELECT left goes back one step; v29d: GENRE
 * right opens CONTROLS and the cycle wraps (CONTROLS -> MAIN,
 * MAIN -> CONTROLS); any firmware page change closes the open
 * host page (the polls, after every app_frame). The track keeps
 * playing when a page closes — it is a track, not a page
 * effect. */
static int macro_active = 0;   /* also tentatively declared before render_frame() */
static int dice_active = 0;
static int macro_enter_page;
static int dice_enter_page;
static void macro_open(void)
{
    macro_active = 1;
    macro_enter_page = r36s_page_now();
    live_dirty = 1;
    if (!macro_opened_once) {
        /* the track is ON by default when the MACRO page is
         * first opened (it fades in over 2 beats). */
        macro_opened_once = 1;
        macro_p[MACRO_P_TRACK] = 1;
        macro_track_set(1);
        logmsg("macro: MACRO page on (SELECT right past CALIB) — TRACK on by default\n");
    } else {
        logmsg("macro: MACRO page on (SELECT right past CALIB)\n");
    }
}
static void macro_close(void)
{
    macro_active = 0;
    live_dirty = 1;
    logmsg("macro: MACRO page off\n");
}
static void macro_poll(void)
{
    dice_tick();   /* the dice tumbles on its own clock, on either page */
    if (!macro_active) return;
    if (r36s_page_now() != macro_enter_page) {
        macro_close();
        logmsg("macro: MACRO page off (firmware page changed to %s)\n", r36s_page_name());
    }
}
static int macro_select_enc(int d)
{
    if (d < 0) {
        macro_close();
        calib_open();
        logmsg("macro: MACRO page off (back to CALIB)\n");
        return 1;
    }
    if (d > 0) {
        macro_close();
        dice_open();
        return 1;
    }
    return 1;
}
static void dice_open(void)
{
    dice_active = 1;
    dice_enter_page = r36s_page_now();
    live_dirty = 1;
    logmsg("macro: DICE page on (SELECT right past MACRO)\n");
}
static void dice_close(void)
{
    dice_active = 0;
    live_dirty = 1;
    logmsg("macro: DICE page off\n");
}
static void dice_poll(void)
{
    dice_tick();   /* the dice tumbles on its own clock, on either page */
    if (!dice_active) return;
    if (r36s_page_now() != dice_enter_page) {
        dice_close();
        logmsg("macro: DICE page off (firmware page changed to %s)\n", r36s_page_name());
    }
}
static int dice_select_enc(int d)
{
    if (d < 0) {
        dice_close();
        macro_open();
        logmsg("macro: DICE page off (back to MACRO)\n");
        return 1;
    }
    if (d > 0) {
        /* GENRE is part 3's page: if it exists, a right turn
         * opens it (and DICE closes); without part 3 the weak
         * symbol is NULL and right does nothing — DICE stays
         * the end of the cycle. */
        if (genre_select_enc && genre_select_enc(d)) {
            dice_close();
            logmsg("macro: DICE page off (on to GENRE)\n");
        }
        return 1;
    }
    return 1;
}
/* L2/R2 on the MACRO page cycles the parameter (wraps); the
 * selected parameter's name is drawn in red, as the firmware
 * macros do. Returns 1 when consumed (MACRO page only — on
 * DICE, L2/R2 still select the firmware knob). */
static int macro_param_cycle(int d)
{
    if (!macro_active) return 0;
    macro_p_sel = (macro_p_sel + d + MACRO_P_N) % MACRO_P_N;
    logmsg("macro: param %s\n", macro_p_names[macro_p_sel]);
    live_dirty = 1;
    return 1;
}
/* D-pad U/D (step 1, fine) and right stick Y (step 4, coarse)
 * adjust the selected parameter on the MACRO page. ENGINE and
 * TRACK step discretely (a change crossfades / bus-fades);
 * the rest are continuous 0..100. Returns 1 when consumed. */
/* cycle the MACRO track's engine through the selectable set (with
 * wrap), applying it exactly as the MACRO page's ENGINE control
 * does: a crossfaded change while the track plays, an immediate
 * retune while it is off. Shared state — the MACRO page control
 * and the GLOBAL-page flippers (global_engine_enc, below) both
 * drive this one function, so the two selectors never drift. */
static void macro_engine_cycle(int d)
{
    int sub = (macro_p[MACRO_P_ENGINE] + (d > 0 ? 1 : -1) + MACRO_NENGINES) % MACRO_NENGINES;
    macro_p[MACRO_P_ENGINE] = sub;
    if (macro_track_on())
        macro_start_engine_change(sub);
    else {
        macro_ensure_voices();
        if (macro_v[macro_v_active]) macro_voice_engine(macro_v[macro_v_active], sub);
        macro_v_engine[macro_v_active] = sub;
    }
    logmsg("macro: ENGINE %s\n", macro_engine_name(sub));
    live_dirty = 1;
}
static int macro_param_adjust(int d, int step)
{
    if (!macro_active) return 0;
    int p = macro_p_sel;
    if (p == MACRO_P_TRACK) {
        if (d != 0) macro_track_set(!macro_track_on());
        return 1;
    }
    if (p == MACRO_P_ENGINE) {
        macro_engine_cycle(d);
        return 1;
    }
    if (p == MACRO_P_RANGE) {
        /* v35: a transpose, not a 0..100 value — one step per
         * call (no wrap: the ends are real stops). The live
         * voices are re-noted at once; the pattern itself is
         * untouched, so the shift is the sounded note only
         * (macro_note_sounded). v39: the span is ±8 (it was
         * ±1 as OCTAVE) — 17 positions, session-only as ever,
         * and 0 is exactly the v38 behaviour. */
        int v = macro_p[p] + (d > 0 ? 1 : -1);
        if (v < -8) v = -8;
        if (v > 8) v = 8;
        if (v != macro_p[p]) {
            macro_p[p] = v;
            for (int slot = 0; slot < 2; slot++)
                if (macro_v_live[slot])
                    macro_voice_note(macro_v[slot], (float)macro_note_sounded(),
                                     (float)macro_cur_vel / 100.0f);
            logmsg("macro: RANGE %+d\n", v);
        }
        live_dirty = 1;
        return 1;
    }
    if (p == MACRO_P_APPLY) {
        /* v35: the page's global action — push the page's ENGINE
         * to every track's bank selection through the same
         * setter a K5 turn uses (ps_track_engine), so it
         * crossfades over two beats and persists exactly like a
         * K5 choice. Any direction fires it; there is no value.
         * Genre picks and dice rolls still never write track
         * engines — this is the performer's hand only. */
        int bank = macro_engine_index(macro_p[MACRO_P_ENGINE]);
        for (int part = 0; part < 6; part++)
            ps_track_engine(part, bank);
        for (int part = 0; part < 6; part++)
            app_engine_changed(part);   /* bigtext-save: a hand engine step, like a K5 choice — SAVE lights */
        macro_apply_bar = macro_bar;
        logmsg("macro: APPLY %s to all six tracks\n", macro_engine_name(macro_p[MACRO_P_ENGINE]));
        live_dirty = 1;
        return 1;
    }
    int v = macro_p[p] + (d > 0 ? step : -step);
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    macro_p[p] = v;
    /* timbre/harmonics/morph/decay retune the live voices in
     * place (no crossfade — only an engine change fades); LEVEL
     * applies at the mix, so it never disturbs a fade either. */
    for (int slot = 0; slot < 2; slot++)
        if (macro_v_live[slot]) macro_apply_params_to_voice(macro_v[slot]);
    live_dirty = 1;
    return 1;
}
/* the track's state in the shared info block (render_live, the
 * right column), so it is visible from any firmware page: the
 * engine name + on/off, like the play indicator and hook name. */
static void macro_status_draw(int x, int y, int sc)
{
    char buf[32];
    if (macro_track_on())
        snprintf(buf, sizeof buf, "MACRO %s ON", macro_engine_short(macro_p[MACRO_P_ENGINE]));
    else
        snprintf(buf, sizeof buf, "MACRO OFF");
    ftext(x, y, sc, macro_track_on() ? C_LATCH : C_DIMT, buf);
}
/* --- v29d: the flippers on GLOBAL. The ALGO encoder has no
 * algorithm on the GLOBAL page (the firmware answers "no algo"),
 * so there L1/R1 cycle the MACRO track's engine instead — the
 * same shared state and wrap as the MACRO page's ENGINE control
 * (macro_engine_cycle). On HOOKS the flippers keep their
 * hook-voice job (hooks_voice_enc runs first in the dispatch);
 * everywhere else the ALGO job is unchanged. --- */
static int global_engine_enc(int d)
{
    if (vis_active || hooks_active || calib_active || macro_active || dice_active || genre_active || controls_active)
        return 0;
    if (r36s_page_now() != r36s_page_count() - 1) return 0;   /* GLOBAL is the last firmware page */
    macro_engine_cycle(d);
    logmsg("macro: GLOBAL flippers — engine %s\n", macro_engine_name(macro_p[MACRO_P_ENGINE]));
    return 1;
}
/* the GLOBAL page's label for the flipper wiring, drawn in the
 * live panel under the page-position line while GLOBAL is up
 * (called from render_frame, like the other status lines): no
 * more dead buttons, and no guessing what they do. */
static void macro_engine_label_draw(int x, int y, int sc)
{
    if (r36s_page_now() != r36s_page_count() - 1) return;   /* GLOBAL only */
    ftext(x, y, sc, C_DIMT, "L1/R1 ENGINE ");
    ftext(x + ftext_w("L1/R1 ENGINE ", sc), y, sc, C_TEXT, macro_engine_name(macro_p[MACRO_P_ENGINE]));
}
/* note name for the page (MIDI 0..127). */
static void macro_note_name(int note, char *buf, size_t n)
{
    static const char *const NM[12] = { "C", "C#", "D", "D#", "E", "F",
                                        "F#", "G", "G#", "A", "A#", "B" };
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    snprintf(buf, n, "%s%d", NM[note % 12], note / 12 - 1);
}
/* --- the MACRO page: title, the engine name (large), the
 * current note, and the seven parameters with value bars. --- */
static void render_macro(void)
{
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));   /* v32: the theme's stage plate */
    /* max2frames: the HEADER FRAME (4,4,464,54). */
    frm_push_clip(4, 4, 464, 54);
    ftext(8, 6, 2, C_TEXT, "MACRO");
    {
        const char *w = ps_world_name(ps_world_now());
        int x = 8 + ftext_w("MACRO", 2) + 8;
        ftext(x, 6, 2, C_DIMT, page_pos_text());   /* v29d: the page-cycle position */
        x += ftext_w(page_pos_text(), 2) + 8;
        for (int i = 0; w[i]; i++, x += 8)
            ftext(x, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
    }
    el_beat_readout(468, 6);   /* max2frames: the shared BEAT element */
    ftext(8, 44, 2, C_DIMT, "GENERATIVE MELODIC LINE - TWO-VOICE CROSSFADE");   /* v35: size 2 (was 1); max2tess: shortened to end left of the mini-viz strip */
    frm_pop();
    /* max2frames: the PARAMS FRAME (4,58,462,296) — ENGINE, NOTE
     * and the nine parameter rows, clipped at the preview's edge.
     * The row pitch tightens 28 -> 27 (rows start 120) so the
     * last row's bar (340..352) ends inside the frame. */
    frm_push_clip_box(4, 58, 462, 296);
    /* the engine, large, and the current note/step. */
    ftext(8, 64, 2, C_TEXT, "ENGINE");
    ftext(8 + ftext_w("ENGINE ", 2), 64, 2, 0xF800u, macro_engine_name(macro_p[MACRO_P_ENGINE]));
    {
        char nn[8], nb[64];
        macro_note_name(macro_note_sounded(), nn, sizeof nn);   /* v35: the sounded note (RANGE applied) */
        snprintf(nb, sizeof nb, "NOTE %s  STEP %d/16  BAR %d  ROOT %d", nn,
                 macro_step + 1, macro_bar + 1, macro_cur_root);
        ftext(8, 90, 2, macro_track_on() ? C_TEXT : C_DIMT, nb);
    }
    /* the parameters: name + value bar + value, the selected one in red.
     * v35: nine rows now (RANGE + APPLY joined) — the pitch
     * squeezes 36 -> 28 so the last row still clears the info
     * block at 370. max2frames: 27, from 120 (see the frame). */
    for (int i = 0; i < MACRO_P_N; i++) {
        int y = 120 + i * 27;
        int sel = (i == macro_p_sel);
        ftext(8, y, 2, sel ? 0xF800u : C_TEXT, macro_p_names[i]);
        if (i == MACRO_P_TRACK) {
            ftext(160, y, 2, macro_track_on() ? C_LATCH : 0xF800u,
                  macro_track_on() ? "ON" : "OFF");
        } else if (i == MACRO_P_ENGINE) {
            ftext(160, y, 2, C_TEXT, macro_engine_name(macro_p[i]));
        } else if (i == MACRO_P_RANGE) {
            char rb[8];
            if (macro_p[i] == 0) snprintf(rb, sizeof rb, "0");
            else snprintf(rb, sizeof rb, "%+d", macro_p[i]);
            ftext(160, y, 2, C_TEXT, rb);
        } else if (i == MACRO_P_APPLY) {
            /* the global action: what it will send, or the flash
             * that it just did (four bars). */
            if ((macro_bar - macro_apply_bar) < 4)
                ftext(160, y, 2, C_LATCH, "SENT - ALL TRACKS");
            else {
                char ab[40];
                snprintf(ab, sizeof ab, "SEND %s", macro_engine_name(macro_p[MACRO_P_ENGINE]));
                ftext(160, y, 2, C_TEXT, ab);
            }
        } else {
            /* value bar, 200 px wide, + the number. */
            frect(160, y + 4, 200, 12, 0x18C3u);
            frect(160, y + 4, 200 * macro_p[i] / 100, 12, sel ? 0xF800u : C_LATCH);
            char vb[8];
            snprintf(vb, sizeof vb, "%d", macro_p[i]);
            ftext(368, y, 2, C_TEXT, vb);
        }
    }
    frm_pop();
    /* wf12 s3: the MODEL panel (the DICE page's ARM-frame seat,
     * 472,156 — the mini-viz owns 21..147 above it): the active
     * model in plain language and what the three knobs do in it. */
    frm_push_clip_box(472, 156, 160, 196);
    frect(472, 156, 160, 196, r36s_vis_part_col(1, 14));
    {
        const macro_model_info_t *mi = macro_model_info_for(macro_p[MACRO_P_ENGINE]);
        int y = 164;
        ftext(480, y, 2, C_DIMT, "MODEL"); y += 18;
        /* plain name, wrapped at 15 chars */
        {
            char w1[20] = "", w2[20] = "";
            const char *sp = strchr(mi->plain, ' ');
            if (sp && (sp - mi->plain) <= 15) {
                snprintf(w1, sizeof w1, "%.*s", (int)(sp - mi->plain), mi->plain);
                snprintf(w2, sizeof w2, "%s", sp + 1);
            } else snprintf(w1, sizeof w1, "%s", mi->plain);
            ftext(480, y, 2, C_TEXT, w1); y += 14;
            if (w2[0]) { ftext(480, y, 2, C_TEXT, w2); y += 14; }
        }
        y += 6;
        ftext(480, y, 2, C_DIMT, "HARMONICS"); y += 14;
        ftext(480, y, 2, C_TEXT, mi->harm); y += 20;
        ftext(480, y, 2, C_DIMT, "TIMBRE"); y += 14;
        ftext(480, y, 2, C_TEXT, mi->timb); y += 20;
        ftext(480, y, 2, C_DIMT, "MORPH"); y += 14;
        ftext(480, y, 2, C_TEXT, mi->morph); y += 20;
        ftext(480, y, 2, C_DIMT, "NOTES IN KEY"); y += 14;
        ftext(480, y, 2, C_TEXT, "WORLD SCALE");
    }
    frm_pop();
    /* max2frames: the INFO FRAME (4,354,632,28) — full width,
     * below the preview's bottom edge. */
    frm_push_clip(4, 354, 632, 28);
    /* info block: BPM, then AUTO PLAY / the hook / the level on
     * one size-1 line. v29e: the block moved up (386/408/428 ->
     * 358/378) and compressed — the unified knob strip owns the
     * bottom band, and the strip's MACRO cells show the params
     * themselves (host_strip_cell), so nothing is lost. */
    {
        char buf[32];
        int au_on = 0;
        r36s_expect("autoplay", &au_on);
        snprintf(buf, sizeof buf, "%d BPM", ps_bpm());
        ftext(8, 358, 2, C_TEXT, buf);
        {
            char bb[20];
            int px = 8 + ftext_w(buf, 2) + 16;
            battery_text(bb, sizeof bb);
            if (bb[0]) { ftext(px, 358, 2, C_TEXT, bb); px += ftext_w(bb, 2) + 16; }
            play_ind_draw(px, 358, 2);
        }
        /* v35: the status line doubles and moves up a touch
         * (378 -> 370) to keep air under the size-2 BPM line. */
        ftext(8, 370, 2, au_on ? C_LATCH : 0xF800u, au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF");
        /* v26: the selected hook, right of the AUTO PLAY state. */
        hook_status_draw(8 + ftext_w(au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF", 2) + 16, 370, 2, 0);
        {
            char lb[32];
            snprintf(lb, sizeof lb, "LEVEL %.2f", macro_level());
            ftext(640 - 8 - ftext_w(lb, 2), 370, 2, C_TEXT, lb);
        }
        frm_pop();
        frm_push_clip(4, 442, 632, 20);   /* max2frames: the HINT FRAME */
        ftext(8, 448, 2, C_DIMT, "L2/R2 PARAM R-STICK ADJUST A ROLL D-PAD L/R PAGE R3 ECHO");   /* v35: size 2 (was 1) */
        frm_pop();
        el_knob_strip();   /* v29e: the frame (the param window here) */
    }
}
/* --- the DICE page: the 3D dice large in the centre, the last
 * roll underneath (face, engine, config), and the current
 * engine + track state. --- */
static void render_dice(void)
{
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));   /* v32: the theme's stage plate */
    /* max2frames: the HEADER FRAME (4,4,464,54). */
    frm_push_clip(4, 4, 464, 54);
    ftext(8, 6, 2, C_TEXT, "DICE");
    {
        const char *w = ps_world_name(ps_world_now());
        int x = 8 + ftext_w("DICE", 2) + 8;
        ftext(x, 6, 2, C_DIMT, page_pos_text());   /* v29d: the page-cycle position */
        x += ftext_w(page_pos_text(), 2) + 8;
        for (int i = 0; w[i]; i++, x += 8)
            ftext(x, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
    }
    el_beat_readout(468, 6);   /* max2frames: the shared BEAT element */
    ftext(8, 44, 2, C_DIMT, "ROLL THE DICE - THE FACE PICKS THE ENGINE");   /* v35: size 2 (was 1); max2tess: shortened to end left of the mini-viz strip */
    frm_pop();
    /* max2frames: the DIE FRAME (4,58,462,290) — the die is
     * centred in it (DICE_CX/CY) and clipped by it. */
    frm_push_clip_box(4, 58, 462, 290);
    {
        float env = 0.0f;
        vis_beat_update(r36s_beat_tick(), &env);
        if (!ps_playing()) env = 0.0f;
        if (dice_poly_cur()) dice_render_poly(env);   /* v29e: SIDES 4/8/12/20 */
        else dice_render(env, DICE_FULL);             /* 6: the cube, as always */
    }
    frm_pop();
    /* max2frames: the STATE FRAME (4,348,464,34). */
    frm_push_clip(4, 348, 464, 34);
    /* the last roll underneath, and the current engine + track state.
     * v29e: the two lines moved up (388/412 -> 352/376) — the
     * unified knob strip owns the bottom band; the die moved up
     * and shrank a touch to match (DICE_CY / DICE_FOCAL). */
    if (macro_rolling) {
        ftext(8, 352, 2, C_TEXT, "ROLLING...");
    } else if (macro_last_face > 0) {
        char rb[96];
        /* max2frames (Amendment 1): the roll's -2 octave
         * register is part of the rolled state, so the page
         * SAYS so while it holds. */
        if (ps_roll_oct_now())
            snprintf(rb, sizeof rb, "ROLL %d - ENGINE %s - REGISTER -2 OCT", macro_last_face,
                     macro_engine_name(macro_last_sub));
        else
            snprintf(rb, sizeof rb, "ROLL %d — ENGINE %s", macro_last_face,
                     macro_engine_name(macro_last_sub));
        ftext(8, 352, 2, C_TEXT, rb);
        char cb[96];
        snprintf(cb, sizeof cb, "TIMBRE %d HARM %d MORPH %d DECAY %d — TRACK %s",
                 macro_p[MACRO_P_TIMBRE], macro_p[MACRO_P_HARM],
                 macro_p[MACRO_P_MORPH], macro_p[MACRO_P_DECAY],
                 macro_track_on() ? "ON" : "OFF");
        ftext(8, 368, 2, C_DIMT, cb);   /* v35: size 2 at 368 (was size 1 at 376) */
    } else {
        char sb[64];
        snprintf(sb, sizeof sb, "ENGINE %s — TRACK %s", macro_engine_name(macro_p[MACRO_P_ENGINE]),
                 macro_track_on() ? "ON" : "OFF");
        ftext(8, 352, 2, C_TEXT, sb);
        ftext(8, 368, 2, C_DIMT, "NO ROLL YET — PRESS A");   /* v35: size 2 at 368 (was size 1 at 376) */
    }
    frm_pop();
    /* max2: the ARM column — which tracks a roll may touch.
     * D-pad U/D picks the track, X arms or holds it; the set
     * persists in warp.store4 with the SIDES (see the store).
     * The column sits low on the right: the framework's
     * mini-viz window owns the top-right of the page.
     * max2frames: the ARM FRAME (472,140,168,218) — it starts
     * below the preview frame and the column is reseated
     * inside it (header 148, rows from 182). */
    frm_push_clip_box(472, 140, 168, 218);
    ftext(486, 148, 2, C_DIMT, "RE-ROLL");
    for (int i = 0; i < 6; i++) {
        int part = dice_arm_rows[i];
        int on = (dice_arm_mask >> part) & 1;
        int y = 182 + i * 26;
        uint16_t nc = (i == dice_arm_sel) ? ch_sel : C_TEXT;
        ftext(486, y, 2, nc, dice_arm_names[i]);
        ftext(486 + 82, y, 2, on ? C_TEXT : C_DIMT, on ? "ARMED" : "HOLD");
        if (i == dice_arm_sel) frect(478, y + 2, 3, 12, ch_sel);
    }
    frm_pop();
    frm_push_clip(4, 442, 632, 20);   /* max2frames: the HINT FRAME */
    ftext(8, 448, 2, C_DIMT, "A ROLL U/D PICK X ARM D-PAD L/R PAGE");   /* v35: size 2 (was 1); max2: the ARM keys */
    frm_pop();
    el_knob_strip();   /* v29e: the frame (K1 = SIDES here) */
}
/* --- script helpers (script_apply kinds 21..25, in the
 * assembler reps): open the pages, roll, set the track and the
 * engine by subset index (the name -> index lookup happens at
 * parse time, like "hook:"/"voice:"). --- */
static void macro_script_engine_idx(int sub)
{
    if (sub < 0 || sub >= MACRO_NENGINES) return;
    macro_p[MACRO_P_ENGINE] = sub;
    if (macro_track_on())
        macro_start_engine_change(sub);
    logmsg("macro: script engine %s\n", macro_engine_name(sub));
}
