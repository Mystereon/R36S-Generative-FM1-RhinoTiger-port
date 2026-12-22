/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The firmware's engine: the kick and the rolling FM bass sharing the grid, the percussion over them, and the events.
 *
 * STATUS: a sketch. Eight worlds; the kick, the bass (a sixteenth roll, K-B-B-B), the percussion, the line, the events and
 * the atmos, with the parameters the pages turn (four to a page) and the main page's four macros; the sections (a break,
 * its build, the drop), cued or on their own.
 *
 * Threads: ps_render() runs in the audio interrupt. The UI writes the parameters (single halfwords) and posts the
 * keys to a queue the render drains as a block begins; what the render counts for the screen (ps_ui) only the UI
 * reads. Float only, no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define PS_SR 44100.0f

#define PS_NWORLD 8
const char *ps_world_name(int w);
void ps_init(void);
void ps_world(int w);                  /* from the next bar */
void ps_play(int on);
void ps_restart(void);                 /* from the top now (a MIDI start while playing) */
void ps_ext_bpm(float bpm);            /* a MIDI clock's tempo over the world's (0: none) */
int ps_playing(void);
int ps_bar(void);                      /* bars since PLAY (the screen, the host's checks) */
double ps_cycle_pos(void);             /* wf14: the transport's position in the 4-bar cycle, in ticks, fractional */
void ps_render(float *l, float *r, uint32_t n);   /* stereo, about -1..1 */

/* the parameters (the pages show them four at a time; app.c lays them out). New ones go at the end: a test's
 * "param N" keeps its meaning */
enum { P_ENERGY, P_DETAIL, P_DARK, P_DRIFT,                  /* MAIN: the macros */
       P_TEMPO, P_ROOT, P_FILLS, P_SITOUT,                   /* GROOVE: the world's tempo and root moved; fills; parts sitting out */
       P_KICK_LEVEL, P_KICK_TUNE, P_KICK_DRIVE, P_KICK_PUNCH, /* KICK */
       P_BASS_LEVEL, P_BASS_BITE, P_BASS_LEN, P_BASS_DRIVE,  /* BASS */
       P_PERC_LEVEL, P_HATS, P_HAT_TONE, P_CLAP,             /* PERC */
       P_EV_LEVEL, P_EV_DENSITY, P_EV_RUNS, P_EV_ECHO,       /* EVENTS */
       P_ECHO_LEVEL, P_ECHO_FB, P_ECHO_TONE, P_ECHO_TIME,    /* ECHO */
       P_ATMOS_LEVEL, P_ATMOS_COLOUR, P_ATMOS_AIR, P_ATMOS_WASH,   /* ATMOS */
       P_LINE_LEVEL, P_LINE_DENSITY, P_LINE_LEN, P_LINE_MUTATE,   /* LINE */
       P_BREAKS, P_BREAK_LEN, P_BUILD_LEN, P_GAP,            /* BREAK, BUILD: how often a break comes on its own (0: only
                                                              * cued), its bars, its build's, the bars after a drop */
       P_LINE_RANGE, P_LINE_SLIDE, P_LINE_BITE, P_LINE_DECAY,  /* LINE: how far its notes go, how many slide (its
                                                              * pattern page); its modulation's height, its fall */
       P_PERC_SEND, P_LINE_SEND,                             /* MIX: the percussion's, the line's into the echo (the
                                                              * events' is P_EV_ECHO, the atmos's P_ATMOS_WASH) */
       P_KICK_DECAY, P_BASS_DECAY, P_PERC_OPEN, P_LINE_DRIVE, /* the sounds' pages, where their levels were: the kick's
                                                              * body, how fast the bass's bite closes (its brightness
                                                              * once), the open hat's length, the line driven (0: clean) */
       P_EV_PITCH, P_EV_SPREAD, P_ATMOS_MOTION, P_ATMOS_DEPTH,   /* the events' semitones (-12..12) and how far apart
                                                              * left and right; the atmos's sway, how fast and how deep */
       P_MORPH,                                              /* BREAK's K4: how often the kit changes on its own (a
                                                              * drop's, a long groove's 32-bar block's) */
       P_LB_MODE, P_LB_LEVEL, P_LB_OCT, P_LB_DENSITY,        /* LINE 2: the line's second voice, B, and how it shares
                                                              * the phrase with the first (line.c: OFF, AUTO, FILL,
                                                              * ANSWER half a bar, a bar, 2, 4, CANON); its level, its octave
                                                              * (-1 under A's, 0 A's, 1 over), how many of its notes */
       P_RF_DENSITY, P_RF_MUTATE, P_RF_JUMP, P_RF_HOLD,      /* LINE SEQ on a riff (STYLE): its own Density, Mutate;
                                                              * how it jumps, now and then a note held */
       P_LB_TONE, P_LB_DECAY, P_LB_MOD, P_LB_DRIVE,          /* LINE 2 SOUND: B's from A's (50: as A's): its tone
                                                              * (darker, brighter), its fall and length (shorter,
                                                              * longer), a modulation swinging it (its own: 0 none;
                                                              * low, a wobble on the beat's divisions; high, fast, a
                                                              * buzz), LINE's Drive less or more */
       P_NPARAMS };
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} ps_param_t;
const ps_param_t *ps_param(int p);
void ps_set(int p, int v);
int ps_get(int p);
int ps_bpm(void);                      /* the tempo now (the world's, moved) */
int ps_root(void);                     /* the root now, MIDI note of the bass */
/* AUTO PLAY (app/auto.h): a tempo and a root of its own over the worlds' and the knobs' (0: theirs), and a world and a
 * root taken together as the next drop's bar begins, with two turns of the kit */
void ps_auto_bpm(float bpm);
void ps_auto_root(int note);
void ps_stage(int world, int root);    /* (world < 0: none after all) */
void ps_stage_bar(int world, int root);   /* the same as the next bar begins, a drop or not */
/* and its hands (hands.c): things from a tick to a tick (since PLAY; t1 not in it) beside the player's own: an effect
 * (id: the grid's), parts out (id: 1 << PART_*), half time, a fill (t0 a beat), a gap (t0 a bar's last beat; both a beat long), a throw
 * (id: a white key's sound 0..15, semi over the root's nearest, bite x100), a motif (id: ps_auto_motif's) over and
 * over. A section's change ends them, but PS_AG_BREAK's as a break begins, and PS_AG_DROP's that begin with a drop. */
enum { PS_AG_FX, PS_AG_OUT, PS_AG_HALF, PS_AG_FILL, PS_AG_GAP, PS_AG_THROW, PS_AG_MOTIF, PS_AG_N };
enum { PS_AG_BREAK = 1, PS_AG_DROP = 2 };   /* flag */
typedef struct {
    uint8_t kind, id, flag, bite;
    int8_t semi;
    uint32_t t0, t1;
} ps_ag_t;
void ps_auto_do(const ps_ag_t *g);
void ps_auto_clear(uint32_t kinds);    /* those of some kinds (1 << PS_AG_*) over, now */
void ps_auto_back(int part);           /* a part out of theirs back, now */
#define PS_MOTIF_N 32
typedef struct {
    uint8_t n;
    uint16_t len;                      /* ticks, over and over */
    struct {
        uint16_t pos;                  /* its tick */
        uint8_t snd, bite;
        int8_t semi;
    } e[PS_MOTIF_N];
} ps_motif_t;
ps_motif_t *ps_auto_motif(int *id);    /* one to fill (the last one handed out goes on) */
int ps_world_now(void);                /* the world chosen (the next bar's, if it changes) */
int ps_world_bpm(int w);               /* a world's own */
int ps_world_root(int w);
const char *ps_echo_time_name(int v);  /* P_ECHO_TIME's values */
const char *ps_phase_name(int p, int v);   /* P_BREAKS .. P_GAP's values as the screen says them */

/* the sections: the groove (MAIN), a break (the kick and the bass out, the atmos up), its build (BUILD's bars: a roll
 * and a rising noise), then the drop: everything back on a bar's first beat, a crash, and the bass a shade other than
 * before. A cue acts as the next bar begins: PS_CUE_BREAK (from the groove), PS_CUE_BUILD (from the groove or a break:
 * the build, then the drop), PS_CUE_DROP (the drop now). On their own, now and then (Drift and BREAKS), a break comes
 * as a 32-bar block begins, GAP bars after the last drop at least; it lasts BREAK bars (or the world's), its build
 * BUILD. */
enum { SEC_MAIN, SEC_BREAK, SEC_BUILD };
enum { PS_CUE_BREAK = 1, PS_CUE_DROP, PS_CUE_BUILD };
/* a build's kind (K1 on the BUILD page; AUTO: each build one of them, by the world's leaning, not the last
 * one again): ROLL (the kick and the bass out, a clap rolling quarters, eighths, sixteenths), KICK (the kick rolling
 * so, rising an octave; the bass out), FILTER (the kick on, the perc in from its second quarter, the bass from its
 * half; the rest and the bass thinned from under, the hats harder), TRIPLET (a clap rolling quarters, eighth and
 * sixteenth triplets, rising), STUTTER (the groove on, repeated: a quarter of it, an eighth, a sixteenth, a 32nd),
 * POLY (the kick on dotted eighths against the bar, closing to dotted sixteenths, then sixteenths; the clap on 2 and
 * 4), SINK (the other way: a clap rolling sixteenths, eighths, quarters, falling, the rest closing from above, the
 * riser falling), FAKE (a ROLL, then a drop for a beat, cut short: a bar of the clap's sixteenths, then the drop),
 * HALF (the groove in half time: the kick on 1 and 3, the clap on 3), ACID (the kick out, the bass alone on every
 * sixteenth, an octave up every third, its bite opening and screaming, the hats on the offbeats), STAIRS (the groove
 * on, the bass, the line, the atmos a minor third higher each quarter of it), GATE (the groove on, all of it cut:
 * quarters, eighths, sixteenths, 32nds, the first half of each heard). Each its riser. Taken as the build begins. */
enum { PS_BUILD_AUTO, PS_BUILD_ROLL, PS_BUILD_KICK, PS_BUILD_FILTER, PS_BUILD_TRIP, PS_BUILD_STUTTER, PS_BUILD_POLY,
       PS_BUILD_SINK, PS_BUILD_FAKE, PS_BUILD_HALF, PS_BUILD_ACID, PS_BUILD_STAIRS, PS_BUILD_GATE, PS_NBUILD };
void ps_build_kind(int k);
/* a build's ending (K2 on the BUILD page; AUTO: each build one of them, not the last one again), its
 * last bar (FAKE: before its false drop): BREATH (its last beat silent), RUSH (none: the roll twice as fast through its
 * last beat), VOID (its last bar silent but the riser, its last beat all silent; a 2-bar build: its last two beats),
 * TAPE (the music slowing to a stop over its last two beats), REVERSE (its last beat the one before, backwards), ECHO
 * (its third beat thrown into the echo, its last silent but the echo), PICKUP (its last beat silent but its last
 * sixteenth: the kick and the bass). Taken as the build begins. */
enum { PS_END_AUTO, PS_END_BREATH, PS_END_RUSH, PS_END_VOID, PS_END_TAPE, PS_END_REVERSE, PS_END_ECHO, PS_END_PICKUP,
       PS_NEND };
void ps_build_end(int k);
int ps_build_end_now(void);            /* the one chosen (AUTO or another) */
const char *ps_end_name(int k);
/* the bass's shape (ALGORITHM on GROOVE): AUTO (the world's: K-B-B-B, now and then a gallop, an offbeat, a bar of
 * triplets), or one held: K-B-B-B, GALLOP, OFFBEAT (from the next bar, no triplets) */
enum { PS_SHAPE_AUTO, PS_SHAPE_ROLL, PS_SHAPE_GALLOP, PS_SHAPE_OFF, PS_NSHAPE };
void ps_bass_shape(int k);
int ps_bass_shape_now(void);
const char *ps_bass_shape_name(int k);
/* the echo's kind (ALGORITHM on ECHO): PING-PONG (left, right, in turn), STRAIGHT (both at once, in the middle), TAPE
 * (wavering, darker, a little driven), SMEAR (each repeat blurred more, towards a reverb). Changed by degrees. */
enum { PS_ECHO_PING, PS_ECHO_STRAIGHT, PS_ECHO_TAPE, PS_ECHO_SMEAR, PS_NECHO };
void ps_echo_kind(int k);
int ps_echo_kind_now(void);
const char *ps_echo_kind_name(int k);
int ps_build_kind_now(void);           /* the one chosen (AUTO or another) */
const char *ps_build_name(int k);
void ps_cue(int how);
int ps_section(void);
void ps_shed(int on);                  /* lighter (the render near its time): the atmos one note, the events half their
                                        * voices, no FLANGE */
int ps_shedding(void);
/* the second core's calls (plat_cpu2_run, plat_cpu2_wait, plat_cpu2_on), once it runs (app_init): the atmos renders
 * there a block ahead, the events a block behind (5.8 ms: the keys' throws too), and the lighter render keeps B
 * (LINE 2, without its DRIVE's layer) while it runs. Not given (0, the tools): all on the one */
void ps_cores(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void), int (*on)(void));

/* the bass's colour (its type: PS_NTYPE at most), chosen now (most drops choose another on their own) */
#define PS_NCOLOUR PS_NTYPE
void ps_colour(int c);
int ps_colour_now(void);
/* each part's type (ALGORITHM on its page, or on MIX its track's): a few sounds of it (ps_ntypes, up to PS_NTYPE), 0
 * the world's own. A type takes from a part's next note. The bass's are its colours. */
#define PS_NTYPE 6
void ps_type(int part, int t);
int ps_type_now(int part);
int ps_ntypes(int part);
const char *ps_type_name(int part, int t);
void ps_line_new(void);                /* the line's phrase drawn anew as the next bar begins */
/* the line's second voice, B (LINE 2): its type (ALGORITHM on LINE 2: SAME, A's, then the line's types; PS_NLBTYPE of
 * them), and its MODE's names */
#define PS_NLBTYPE 7
void ps_line_b_type(int t);
int ps_line_b_type_now(void);
const char *ps_line_b_type_name(int t);
#define PS_NLBMODE 8
const char *ps_lb_mode_name(int v);
#define PS_NLSTYLE 3                   /* the line's style (LINE SEQ's ALGORITHM): AUTO (each phrase one), SPARSE (its
                                        * phrase as it was), RIFF (a short cell over and over, line.c: LINE SEQ's knobs then its own) */
void ps_line_style(int v);
int ps_line_style_now(void);
int ps_line_riff_now(void);            /* the line a riff now (RIFF, or AUTO's this phrase): LINE SEQ's knobs its own */
const char *ps_line_style_name(int v);
/* the kit (ALGORITHM on MAIN): turns forward, another type for one part or a few of those heard, as the next bar
 * begins (the turns of a bar together: more, more parts, up to three); the groove one of them (another shape for four
 * bars, GROOVE's staying); back, the kit before (up to eight). ps_ui.kit_parts: bit
 * PS_KIT_GROOVE the groove */
#define PS_KIT_GROOVE 6
void ps_kit(int turns);
void ps_octave(int o);                 /* the keys' events an octave or two up or down (-1..2) */
void ps_roll_oct(int semis);           /* max2frames: the DICE full re-roll's register offset on the generated voices (0 or -24) */
int ps_roll_oct_now(void);             /* max2frames: the offset in force (0 at boot and after any hand genre pick) */
int ps_root_gen(void);                 /* max2frames: the generated material's root — ps_root() with the roll offset applied */

/* the performance (fx.c): the white keys' grid of sixteen effects, each while held (from the next sixteenth where it
 * takes the music's time), and the parts: muted (a black key tapped, again: back), out while a black key is held, and
 * a fill on the next beat */
#define PS_NFX 16
void ps_fx(int id, int on);
const char *ps_fx_name(int id);
/* v25: the MIX GLITCH knob (fx.c) — a 0..100 random glitch amount:
 * CHOP (a 1/8 buffer slice, FX_R8), REVERSE (FX_REVERSE) and STUTTER
 * (FX_AUTO) fire at random, more often and harder as it rises; 0 is
 * no glitch at all. The knob lives on KICK/BASS's K3 (no send there);
 * ps_glitch is its setter, ps_glitch_now its amount now. */
void ps_glitch(int amt);
int ps_glitch_now(void);
int ps_glitch_count(int t);            /* glitch events fired, by type (0 CHOP, 1 REVERSE, 2 STUTTER) */
/* v28: the GLOBAL K4 WARP knob (fx.c) — the new WARP effect's depth,
 * 0..100, default 50; 0 is a complete no-op. Session-only, never
 * saved. ps_warp_amt is its setter, ps_warp_amt_now its amount now,
 * ps_warp_count the WARP-held glitch chops fired, by type. */
void ps_warp_amt(int amt);
int ps_warp_amt_now(void);
int ps_warp_count(int t);              /* WARP-held chops fired, by type (0 CHOP, 1 REVERSE, 2 STUTTER) */
/* v29: the BUILD K4 REVERB knob (fx.c) — the reverb send's amount,
 * 0..100, default 35; at 0 the plate is not run at all (a true
 * no-op). The knob lives in the BUILD page's spare K4 slot (the performer's
 * pick, spotted mid-performance on v28). Session-only, never
 * saved, like the WARP and GLITCH amounts. ps_reverb_amt is its
 * setter, ps_reverb_amt_now its amount now. */
void ps_reverb_amt(int amt);
int ps_reverb_amt_now(void);
/* v30: per-track ENGINE selection — every backing track (KICK, BASS,
 * PERC, EVENTS, ATMOS, LINE) may swap its own voice (CORE, index 0,
 * the boot default) for a macro-bank voice. v31: the list is ONE
 * unified list on every track — CORE plus all 24 bank engines in
 * bank order (see psy.c's TRK_ENGINES), no role subsets. Session-
 * only, never saved; genre picks, DICE re-rolls and AUTO PLAY
 * chapters never touch it — only the performer does, from the
 * track's own page (K5). A change crossfades over 2 beats
 * (equal-power cosine) between the core voice (delayed one block,
 * so the two stay in step) and the bank voice, which the host
 * renders a block ahead through the glue below — the same
 * one-block-late path the events part has always used. With every
 * track on CORE the render is untouched. */
void ps_track_engine(int part, int idx);
int ps_track_engine_now(int part);     /* the performer's pick (the fade's target) */
int ps_track_snd(int part);            /* the engine the bank voice sounds now */
int ps_track_nengines(int part);
const char *ps_track_engine_name(int part, int idx);
/* v36: the genre rhythm grammar — the layer the v24 genre design
 * always said was missing ("the engine is a fixed 4/4 groove...
 * they need the rhythm-pattern layer + swing"). The host's genre
 * layer sets one grammar per genre; the step functions consult it
 * for WHERE the groove's strikes may fall (16th masks for kick /
 * hats / clap / bass), WHEN (swing, applied to the tick grid
 * itself), HOW MUCH (drum weight: 0 none, 1 light, 2 full;
 * openness: density relief) and AGAINST WHAT (poly: the perc
 * layer's masks cycle in 12 against the bar's 16). bass_off is a
 * per-16th semitone offset on the bass's note (walking lines).
 * on == 0 (or never set) is the engine's native groove EXACTLY —
 * every consultation below is a no-op then, which is what keeps
 * the shipped-default render bit-identical. */
typedef struct {
    uint8_t on;             /* 0: native groove, untouched */
    uint8_t swing;          /* 0..50: odd 16ths delayed by this % of a 16th */
    uint8_t drum_w;         /* 0 none / 1 light / 2 full */
    uint8_t poly;           /* 1: perc masks cycle in 12 against 16 */
    uint8_t open;           /* openness 0..100 (100: most open) */
    uint8_t hat_prob;       /* 0..100: a masked hat's strike probability */
    uint16_t kick_mask, hat_mask, clap_mask, bass_mask;   /* bit i: 16th i of the bar */
    int8_t bass_off[16];    /* semitone offset per 16th (0: the root line) */
    /* v39 (genre-truth audit items 3/7/9/10/13/14 + the Amen):
     * every field below defaults to 0 = the legacy behaviour, so
     * a grammar that does not opt in renders exactly as v38 did. */
    uint8_t mode;           /* the LINE's scale: 0 Phrygian (legacy), 1 Aeolian,
                               2 Dorian, 3 Ionian, 4 Mixolydian, 5 harmonic minor */
    uint8_t swing_mode;     /* 0: 16th swing (legacy); 1: 8th-note triplet swing (jazz time) */
    uint8_t swing_hats;     /* 1: the swing moves the HATS only — kick/snare stay on the grid */
    uint8_t line_poly;      /* LINE polyrhythm cycle (0 off; 12: a 12-cycle against the bar) */
    uint8_t bass_lead;      /* arrangement flag (goth): the line rests half its strikes,
                               the bass never rests for openness */
    int8_t chord[4];        /* chord-root offset (semitones) per bar of a 4-bar loop,
                               followed by the bass and the line (0: tonic all through) */
    uint16_t ghost_mask;    /* ghost snare steps: quiet strikes of the clap voice */
    uint16_t ride_mask;     /* the ride's own pattern (0: the legacy ride rule) */
    uint8_t pat4;           /* 1: kick/hat/clap/ghost masks come from the 4-bar tables */
    uint16_t p4_kick[4], p4_snare[4], p4_hat[4], p4_ghost[4];   /* one mask per bar */
} ps_grammar_t;
void ps_grammar_set(const ps_grammar_t *g);   /* NULL: back to the native groove */
void ps_grammar_get(ps_grammar_t *g);
/* v39 (audio-bug fix, diagnosis §5): the master-path health the
 * host's watcher reads once a block, and the in-place resets it
 * climbs. ps_health reports the LAST rendered block: pre_peak is
 * the finished dry mix's peak before the plate send (the parts
 * alive?), post_peak the post-limiter peak (the master alive?);
 * their split is the watcher's downstream/upstream discriminator.
 * The plate guard counters are cumulative since boot. All of it
 * is measurement only on healthy audio — the guard substitutes
 * 0 for a non-finite sample and the canary resets the plate when
 * its wet peak leaves the sane band; on finite audio neither
 * fires, which is what keeps the default render bit-identical. */
typedef struct {
    float pre_peak, post_peak, wet_peak;
    uint32_t guard_trips;    /* non-finite samples substituted (plate in/out + pre-master) */
    uint32_t plate_resets;   /* canary resets of the plate, in place */
    int playing;
    int gap;                 /* a composed silence is sounding (GAP): never a fault */
} ps_health_t;
void ps_health(ps_health_t *h);
void ps_master_reset(void);   /* ladder step 1: plate + limiter + master filter state */
void ps_engine_reset(void);   /* ladder step 2: step 1 + echo lines + all voices to rest,
                                 the sequencer keeps its place */
void ps_fault_plate_nan(void);   /* proof only: the next plate input sample is a NaN */
int ps_play_toggles(void);    /* play/stop edges ps_render has consumed (diagnostics) */
/* v30: the bank-voice glue, implemented by the host (part_track.c).
 * ps_render calls trk_prep once a block while any track is banked;
 * it renders each banked part's voice for the block into trk_buf
 * (the part's own level/send are applied by ps_render as it blends,
 * trk_send being the voice's mono mean for the echo send). The
 * engine's strike sites call trk_note_in as notes strike; the glue
 * holds the latest strike per part for the next block. */
#define TRK_N 256                      /* one render block (ATM_N) */
extern float trk_buf[6][2][TRK_N];     /* [part][l/r][sample] */
extern float trk_send[6][TRK_N];
void trk_prep(uint32_t n);
void trk_reset_all(void);   /* v39: the watcher's ladder step 2 — every bank voice's state cleared */
void trk_note_in(int part, int note, float vel);
/* v30: GLOBAL K3 PERFORMANCE — 0 FULL (never shed), 1 AUTO (the
 * shed as it has always been; the boot default), 2 ECONOMY (shed
 * held on: the lighter render, one core). Session-only, never
 * saved — the GLOBAL page's saved slots are the settings record's,
 * and a performance mode is a mood, not a setting. The CPU %/peak
 * readout stays on the knob's value beside the setting. */
void ps_perf(int mode);
int ps_perf_now(void);
/* v26: the MIX HOOK track (track 7) — a host track, not a firmware
 * part: it has no level parameter, send or meter of its own, so the
 * host supplies them. Its level is a host gain on the summed hook
 * bus (0..100, 100 = the v25 mix), its mute silences the bus, its
 * voice is the hook voice (0 LUSH + the 6 DX7 voices, the same list
 * the HOOKS page cycles with L1/R1), and its meter is the hook bus's
 * instantaneous peak (the host writes it per block; draw_mix decays
 * it like the other meters). The knob state lives here, as the GLITCH
 * amount does; the host reads it and applies it in hook_mix. The
 * voice name lives in the host (hook_dx7_names) — ps_hook_voice_name
 * is implemented there, like the plat_* functions. */
void ps_hook_level(int v);
int ps_hook_level_now(void);
void ps_hook_mute(int m);
int ps_hook_mute_now(void);
void ps_hook_voice(int v);
int ps_hook_voice_now(void);
const char *ps_hook_voice_name(int v);
void ps_hook_meter(float peak);
float ps_hook_meter_now(void);
/* wf13: the MIX BREAKS track (track 8) — a second host track on
 * the HOOK pattern: the host's live-chop break instrument (engine
 * BREAKS, dsp 44), not a firmware part, so the host supplies its
 * level (0..100, 100 = unity), its mute and its meter exactly as
 * it does for HOOK. The knob state lives here; the host reads it
 * and applies it in breaks_mix. Session-only, never saved. */
void ps_breaks_level(int v);
int ps_breaks_level_now(void);
void ps_breaks_mute(int m);
int ps_breaks_mute_now(void);
void ps_breaks_meter(float peak);
float ps_breaks_meter_now(void);
/* the GLITCH knob's STUTTER slice, ticks, by amount: the stutter
 * build's own slice lengths (24/12/6/3 = 1/4, 1/8, 1/16, 1/32), so
 * the harder the knob the shorter the stutter. 0 means no glitch. */
static inline int glitch_slice_for(int amt)
{
    static const int SL[4] = { 24, 12, 6, 3 };
    if (amt <= 0) return 0;
    if (amt > 100) amt = 100;
    return SL[(amt - 1) / 25];
}
enum { PART_KICK, PART_BASS, PART_PERC, PART_LINE, PART_EVENTS, PART_ATMOS, NPART };
void ps_mute(int part);                /* muted, or back */
void ps_out(int part, int on);         /* out while held */
void ps_fill(void);
void ps_half(int on);                  /* while held (1 .. 0): the kick on 1 and 3, the bass's roll in eighths */
void ps_gap(void);                     /* the last beat to come of a bar (this bar's, or the next's if it has begun)
                                        * silent, all of it */

/* the keys throw events (events.c): key 0..26 (F3..G5), down 1 (value: velocity), 0 up, 2 pressure (value 0..127). A
 * white key is a sound; a black key held, a rhythm for the white keys held with it */
void ps_key(int k, int down, int value);
int ps_stat(int which);                /* 0 events begun, 1 thrown and remembered (up to 8), 2 the latest thrown's type,
                                        * 3 the line's phrases drawn whole; its 32 steps as heard now: 4 on, 5 the
                                        * highest note (over the register), 6 sliding; 7 the parts out
                                        * while a black key is held (1 << PART_*); 8 GAP sounding (1), cued
                                        * (2), HALF held (4); AUTO PLAY's hands: 9 its effects (1 << the grid's), 10 its
                                        * parts out, 11 half time (1), a fill (2), a gap (4) of its now, 12 its throws so
                                        * far, 13 the white keys' sounds it throws just now, 1 << 0..15, 14 its ride of the atmos's level, x100 (its parts out, 10:
                                        * the atmos too while that is under half); the line's second voice (LINE 2):
                                        * 15 its steps on now (of the 32), 16 its way now (AUTO's chosen: 0 OFF, 2
                                        * FILL, 3 ANSWER half a bar, 4 a bar, 5 two, 6 four, 7 CANON), 17 its notes so far, 18 the
                                        * steps both voices sound on now, 19 A's steps on as B's way lets them; 20 the
                                        * line a riff now (LINE SEQ's STYLE), 21 its steps on jumping off the pedal, 22
                                        * its steps on doubled (32nds), 23 its style now (1 SPARSE, 2 RIFF), 24 the riff's
                                        * held notes */
const char *ps_event_name(int type);
int ps_rhythm(void);                   /* the black key held whose rhythm the white keys throw on (-1: none) */
void ps_rec(int on);                   /* REC: tapped (1), a take of the keys from the next bar, four bars at most (again
                                        * while armed: not; while taking: it ends with that bar), then it loops so long;
                                        * held (0), the loop gone */
int ps_take(void);                     /* the throws in the keys' loop (0: none) */
int ps_rec_state(void);                /* 0, 1 armed (the next bar), 2 taking */
int ps_rec_bar(int *of);               /* taking: its bar (1..), of its bars (4, or fewer once REC ends it) */
const char *ps_rhythm_name(int k);

/* for the screen: the bar now, lane by lane, as it will play (the parts are generated: this is the engine's plan for
 * the bar, not a record). out[i] for each step: 0 none, else 1..3 its weight (soft, middle, strong); for the line, 1 +
 * its note over the register + 2 (so a height). Returns the steps: 16 sixteenths, or 24 (the bass in triplets) */
enum { LANE_KICK, LANE_BASS, LANE_PERC, LANE_LINE, LANE_EVENTS, NLANE };
int ps_lane(int lane, uint8_t out[24]);
int ps_line_range(void);               /* the line's highest note over its register (the screen's scale) */

/* for the screen: what struck, counted (the UI sees a count move), and where the music is */
enum { HIT_KICK, HIT_BASS, HIT_PERC, HIT_EVENT, HIT_THROW, HIT_LINE, NHIT };
typedef struct {
    volatile uint32_t hits[NHIT];
    volatile uint32_t tick;            /* ticks since PLAY (24 a beat) */
    volatile int8_t thrown_type;       /* the latest thrown event's type (-1 none) */
    volatile int8_t sitting_out;       /* the part sitting out this phrase: 0 none, 1 hats, 2 open hat, 3 clap, 4 ride */
    volatile int8_t section;           /* SEC_* */
    volatile int8_t cued;              /* a cue waiting for the next bar: 0 none, else PS_CUE_* */
    volatile uint8_t sec_bar;          /* bars into the section (the groove: into its phrase, 0..7) */
    volatile uint8_t sec_len;          /* a build's bars (else 0) */
    volatile int8_t build_kind;        /* the build's kind, the latest's (PS_BUILD_*, 0 none yet) */
    volatile int8_t build_end;         /* its ending, the latest's (PS_END_*, 0 none yet) */
    volatile uint8_t drops;            /* drops so far (wraps) */
    volatile uint8_t muted;            /* the parts muted (1 << PART_*) */
    volatile uint8_t kits;             /* kits taken (wraps; back too) */
    volatile uint8_t kit_parts;        /* the parts the latest changed (1 << PART_*) */
    volatile uint8_t kit_depth;        /* kits to go back to */
    volatile int8_t kit_shape;         /* the kit's shape over GROOVE's now (PS_SHAPE_*; AUTO: none) */
    volatile uint8_t meter[NPART];     /* each part's peak as heard (its level; muted: none), held and falling back
                                        * ~20 dB in 0.3 s; 255 full scale */
} ps_ui_t;
extern ps_ui_t ps_ui;
#define PS_TPB 24u
