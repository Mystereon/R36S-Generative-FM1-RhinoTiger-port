/* macro_voice.h — the MACRO track's voice API (v24-p1).
 *
 * One voice = one monophonic macro-oscillator voice. The track runs
 * TWO of them (A/B) so an engine change crossfades instead of
 * cutting. The API is deliberately backend-neutral:
 *
 *   - the DSP backend is part_macro.cpp (a thin C++ wrapper over
 *     the vendored macro-oscillator DSP under macro_dsp/), built
 *     by build.sh whenever the vendored tree is present. It landed
 *     in v29 (the user's go-ahead, 2026-12-08); the from-scratch
 *     sine stub that stood behind this API until v28 is deleted.
 *     See MACRO_DSP_NOTES.md for the landing record.
 *
 * Engine addressing: the caller uses SUBSET indices 0..7
 * (macro_engine_index() maps them to the DSP's engine numbers).
 * The subset is the DESIGN.md §4 starter 8:
 *   0 VA-VCF, 4 SixOp bank 2, 8 Virtual Analog, 9 Waveshaping,
 *   13 Wavetable, 14 Chord, 19 String, 5 Wave Terrain.
 * SixOp bank 2 does NOT duplicate the v22 DX7 voice: the v22
 * voice is six patches from the Richard_DX9 SysEx bank, while
 * bank 2 is 32 factory patches (Hammond, Ice Pad, Cirrus,
 * Vangelis 1, Full Strings, ...) — same synthesis family,
 * disjoint patch content. (Checked from the upstream bank
 * table, read-only; see MACRO_DSP_NOTES.md.)
 *
 * Aux: how the voice's second output is mixed is per-engine
 * (ENGINES.md §c): mix both where aux is a genuine second voice
 * (0, 5, 8, 9), out-only where aux duplicates out (4 SixOp),
 * is already summed into out (14 Chord), is a bitcrushed copy
 * (13 Wavetable) or is raw excitation (19 String).
 * macro_voice_aux_mix() answers that per engine; v24 sums both
 * to mono centre (L+R) — true stereo panning is a later version.
 *
 * Credit: "Macro-oscillator DSP by Emilie Gillet (MIT licence)"
 * — the upstream module name and its maker's company name appear
 * nowhere user-facing. The MIT headers stay in the vendored files.
 */
#ifndef MACRO_VOICE_H_
#define MACRO_VOICE_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- the subset (DESIGN.md §4) --- */
#define MACRO_NENGINES 12   /* v29: 12 selectable engines (the v24 eight first, in order, plus MODAL / SIXOP BANK 1 / ADDITIVE / PHASE DISTORTION — all measured to fit the block budget with the dual-voice crossfade; see RELEASE-v29.md) */
/* subset index -> DSP engine number */
int macro_engine_index(int sub);
/* subset index -> display name (what the MACRO page shows) */
const char *macro_engine_name(int sub);
/* subset index -> display short name (the info block / dice line) */
const char *macro_engine_short(int sub);
/* 1 = mix out+aux, 0 = out only (ENGINES.md §c) */
int macro_voice_aux_mix(int sub);

/* --- per-engine dice ranges (sweet spots, not the full 0..1:
 * a roll never lands on a silent or harsh extreme). Drawn from
 * the engine code's parameter mappings (read-only):
 *   0 VA-VCF: timbre = cutoff (0.2 offsets the sweep), harmonics
 *     = resonance/stage-2 (past ~0.65 the stage-2 gain goes
 *     negative — keep it low).
 *   4 SixOp: harmonics = patch index (any 0..1), timbre =
 *     brightness, morph = envelope control.
 *   8 VA: harmonics = detune 0..24 st (full range is extremely
 *     detuned — keep it low), timbre = PW/sync, morph = shape.
 *   9 Waveshaping: timbre = folder gain (1.0 is extreme fold),
 *     harmonics = shape, morph = PW.
 *   13 Wavetable: timbre/morph/harmonics = X/Y/Z in the wave
 *     cube (any 0..1 is musical).
 *   14 Chord: harmonics = chord type, timbre = inversion,
 *     morph = divide-down/wavetable crossfade.
 *   19 String: harmonics = structure, timbre = brightness,
 *     morph = damping.
 *   5 Wave Terrain: timbre = path radius, morph = path offset,
 *     harmonics = terrain morph.
 * Decay drives the LPG/decay envelope; 0.3..0.7 everywhere. */
typedef struct {
    float timbre_lo, timbre_hi;
    float harm_lo, harm_hi;
    float morph_lo, morph_hi;
    float decay_lo, decay_hi;
} macro_ranges_t;
const macro_ranges_t *macro_engine_ranges(int sub);

/* --- one voice --- */
typedef struct macro_voice macro_voice_t;

/* v35: the track part a voice serves (the SAMPLER plays beds on
 * ATMOS, one-shots elsewhere); -1 = no hint (the MACRO track). */
void macro_voice_part_hint(macro_voice_t *v, int part);

macro_voice_t *macro_voice_new(void);
void macro_voice_free(macro_voice_t *v);
/* load an engine (subset index) on this voice. The voice is
 * silent until its first note; loading does not cut the other
 * voice — the crossfade in part_macro.c owns the gains. */
void macro_voice_engine(macro_voice_t *v, int sub);
/* v30: load an engine by its raw DSP number (the drum and noise
 * voices the subset does not carry: 21 BASS DRUM, 22 SNARE,
 * 23 HI-HAT, 17 NOISE) — the per-track engines' glue uses it for
 * the KICK and PERC tracks. Aux is out-only for these. */
void macro_voice_engine_raw(macro_voice_t *v, int dsp);
/* 0..1 each (the page's 0..100 values / 100). */
void macro_voice_params(macro_voice_t *v, float timbre, float harmonics,
                        float morph, float decay);
/* the note this voice currently plays (MIDI, float). Called when
 * a sequencer step triggers; the voice holds it across blocks. */
void macro_voice_note(macro_voice_t *v, float note, float vel);
/* arm a trigger at sample offset `at` in the NEXT render call
 * (-1 = no trigger this block). The backend turns it into a
 * rising edge for the voice's envelopes. */
void macro_voice_trigger(macro_voice_t *v, int at);
/* render `frames` samples of out + aux (float, roughly -1..1
 * before the track LEVEL). The caller mixes them per
 * macro_voice_aux_mix() and applies the crossfade gains. */
void macro_voice_render(macro_voice_t *v, float *out, float *aux,
                        uint32_t frames);
/* v39: clear the voice's native-engine state and gate (the audio
 * watcher's engine reset). The loaded engine and patch stay; the
 * next strike starts from a clean state. A no-op for the vendored
 * engines' internals (their state is bounded by construction). */
void macro_voice_reset_state(macro_voice_t *v);

/* max2vstep: the SixOp patch name, read out of the bank data
 * itself (the DX7 patch's name[10], plaits/dsp/fm/patch.h — the
 * name was always in the data; nothing exposed it). dsp 2..4 =
 * SIXOP BANK 0..2, patch 0..31. Writes a sanitised name into buf
 * (at most n bytes, always NUL-terminated; characters the panel
 * font cannot draw become spaces, ends trimmed) and returns buf;
 * out of range returns "". */
const char *macro_sixop_patch_name(int dsp, int patch, char *buf, int n);

/* --- wf13: BREAKS (DSP 44), the live-chop break instrument ---
 * The dedicated BREAKS track's voice is driven through these:
 * the host binds a breaks-bank file, sets the page's state and
 * reads the pattern back for the page's slice strip. The engine
 * itself is self-clocked from the global BPM inside its render. */
typedef struct {
    int has_loop;          /* a loop is bound */
    int file_idx;          /* the bound breaks-bank index (-1 none) */
    int play_eighth;       /* the playhead's eighth, 0..31 */
    int step32;            /* the phrase position, in 32nds */
    uint8_t slice_of[32];  /* the slice sounding at each eighth */
    uint8_t warp_of[32];   /* per-eighth warp: 0 none, 1 stretch, 2 half-speed */
    int roll_fx;           /* the sounding roll: -1 none, 0 REPEAT, 1 BUILD, 2 STRETCH, 3 ECHO */
    int roll_count;        /* the roll's repeat index */
    int held_fx;           /* the hand's held effect (-1 none) */
    int gen_var, gen_warp; /* provenance: VARIATION / WARP at generation */
    int frozen;            /* FREEZE is on */
    int lofi_step;         /* the LO-FI step, 0..4 */
} warp_breaks_read_t;
void warp_breaks_set_file(macro_voice_t *v, int idx);
void warp_breaks_set_lofi(macro_voice_t *v, int step);
void warp_breaks_set_roll(macro_voice_t *v, int rate_idx, int flavour);
void warp_breaks_set_freeze(macro_voice_t *v, int on);
void warp_breaks_hold(macro_voice_t *v, int fx, int down);   /* fx: 0 REPEAT, 1 BUILD, 2 STRETCH, 3 ECHO */
void warp_breaks_oneshot(macro_voice_t *v, int slice);
void warp_breaks_seed(macro_voice_t *v, uint32_t s);
void warp_breaks_read(macro_voice_t *v, warp_breaks_read_t *r);

#ifdef __cplusplus
}
#endif

#endif /* MACRO_VOICE_H_ */
