/* ------------------------------------------------------------ HOOKS (v15) --- */
/* Real music in the port — recognisable hooks that play over the
 * generative backing as patterns. The hooks (Aphex Twin's FLIM and
 * HELIOSPHAN, from the PERF1 artist kit) are picked on the HOOKS
 * page and loop while selected.
 *
 * HOW THE HOOK IS VOICED — the engine cannot take arbitrary notes.
 * I read the firmware first: the only note-injection point is
 * ps_key(k, down, value) (app/dsp/psy.h: key 0..26 = F3..G5), and it
 * does NOT play pitched notes — a white key throws a one-shot FM
 * *event sound* (dsp/events.c: each of the 16 white keys has its own
 * fixed timbre, KEY_SOUND; the recipe's note is 53+k, but the sound
 * is a zap/growl/chirp with its own glide and decay), a black key
 * is a rhythm trigger, not a note at all, and nothing sustains.
 * A melody through ps_key would change timbre note to note, lose
 * every black-key pitch (Bb, Eb, ... — FLIM is full of them), and
 * could not hold the long pad chords. The LINE/BASS parts have no
 * note input at all — they are purely generative. MIDI-in folds
 * notes into the same 27 keys, so it is the same dead end. So the
 * hook plays through a small HOST synth (below): a soft sine +
 * second-harmonic voice with an attack/sustain/release envelope,
 * mixed into the rendered PCM after native_render, before
 * gain_apply — so it goes through the master gain and the tape
 * stretcher exactly like the engine's own audio, and the VIS page
 * sees it too. The hook is a dreamy pad/lead over psytrance; the
 * synth is deliberately gentle, not another lead.
 *
 * FULL SPEED (v17) — device testing of v15 showed the half-speed
 * hooks sounded awful while the full-speed ones sounded right. The
 * v15 player played every hook at half-time (one hook quarter = 2
 * engine beats, effective 68 BPM) — that was a bad call, and it is
 * gone: hook ticks now map 1:1 onto the engine's beat grid, so
 * the 8-bar hook spans 8 engine bars. In ticks: the engine has 24
 * ticks per beat, the hook 480 per quarter, so one engine beat is
 * 480 hook-ticks and one engine tick is 20 hook-ticks. Fast motifs
 * (Thunderstruck's 16ths, Chop Suey's chugs) play fast — at their
 * real speed; nothing is slowed down. The scheduler is driven by
 * rendered frames (not wall time), so the hook stays locked to the
 * engine's audible output: it advances hook_tpf() ticks per
 * rendered frame, only while the engine is playing (ps_playing);
 * pausing releases the voices instead of cutting them.
 *
 * LIVE TEMPO (v38, audit F1) — hook_tpf() reads the LIVE global
 * BPM (ps_bpm(), clamped 50..250), exactly as the MACRO track's
 * macro_tpf() always has. The v17..v37 scheduler hardcoded 136 in
 * HOOK_TICKS_PER_FRAME, so at any other global tempo the hook
 * looped at 136 against the backing — the one tempo rule ("all
 * tempos, all hooks, all genres, at the global bpm — only the
 * user adjusts the global bpm") violated by the hook player. A
 * tempo change mid-hook moves only the rate: hook_pos is a tick
 * cursor, so nothing restarts, re-pitches or glitches.
 *
 * THE DATA — hooks/flim_core.h and hooks/heliosphan_core.h, copied
 * verbatim from the PERF1 kit (Developer/artist-seeds/WARP/*), plus
 * 22 Gen X hooks cut for v17 (see hooks/README.md): C arrays of
 * artist_seed_event_t {uint16_t tick, gate; uint8_t note, velocity,
 * role, lane}, PPQ=480, 8 bars = 15360 ticks. Roles: pad=0, bass=1,
 * texture=2, lead=3 (pitched — played) and drums=4 (skipped: the
 * engine already has its own kick/perc, and the hook's drum notes
 * are MIDI drum pitches, not melody). To add another hook later,
 * drop its *_core.h in src/hooks/ and add one row to hook_defs[]
 * below — see hooks/README.md for the format. 25 hooks in total
 * (FLIM + HELIOSPHAN + 22), so the page is a scrollable list.
 *
 * THE PAGE — HOOKS is a host-owned page in the SELECT cycle, one
 * step past VIS (GLOBAL -> VIS -> HOOKS, following the VIS pattern
 * in part_vis.c): SELECT right from VIS opens it, SELECT left goes
 * back to VIS, any firmware page change (R3 to ECHO, ...) closes
 * it. D-pad U/D on the page cycles the hook OFF -> FLIM ->
 * HELIOSPHAN -> ... -> THUNDERSTRUCK -> OFF (D-pad U/D anywhere
 * else still drives the PRESET encoder). With 25 hooks the page is
 * a scrollable list: 8 rows visible, the selected one in red, the
 * window follows the selection, and a "ROWS a-b OF 25" readout plus
 * ^/v markers show where the window sits. The selected hook loops
 * while selected and stops cleanly — all voices released, no
 * hanging notes — when deselected or when the page is left. Script
 * action "hook:NAME" selects it for the qemu proof. A on the page
 * toggles ROTATE (v18): when ROTATE is ON and AUTO PLAY is running,
 * a new random hook is picked at every chapter change (see the
 * rotation section below); the page shows the ROTATE state and
 * whether the current hook was picked by rotation.
 *
 * COST — a few note events per 256-frame block, at most 8 voices
 * (the hooks peak at 3 simultaneous pitched notes), each a table
 * lookup per sample. The drift logs prove it (see README).
 *
 * v18 — ROTATION: when AUTO PLAY is running and the engine moves to
 * a new chapter, the host picks a random hook from the 24 (never the
 * same twice in a row; the order varies between runs) and switches
 * to it; a ROTATE toggle on the HOOKS page (default OFF, A toggles
 * it) controls it, and a manual pick while ROTATE is on plays until
 * the next chapter change. LUSH, DREAMY VOICE: the hook synth is
 * revoiced — three slightly detuned oscillators per note (chorus-like
 * warmth), a near-pure fundamental (the 2nd harmonic is very quiet
 * and fades in), a slow 60 ms attack, a long 600 ms release so notes
 * blur into each other, a subtle 5 Hz vibrato, and a 4-stage all-pass
 * phaser on the hook bus only (slow 0.15 Hz LFO) — no reverb, and no
 * effect on the engine. The mix level is lower too: the hooks sit
 * under the backing (measured: the loudest hook's peak ~9 dB below
 * the engine's peak, where v17 sat ~2 dB below it).
 */
#include "hooks/flim_core.h"
#include "hooks/heliosphan_core.h"
/* v17: the 22 Gen X hooks (hooks-genx/, all passing hooklib check). */
#include "hooks/assassin_core.h"
#include "hooks/supremacy_core.h"
#include "hooks/uprising_core.h"
#include "hooks/supermassive_core.h"
#include "hooks/close_to_me_core.h"
#include "hooks/friday_core.h"
#include "hooks/alone_with_you_core.h"
#include "hooks/everything_you_are_core.h"
#include "hooks/strobe_core.h"
#include "hooks/summer_core.h"
#include "hooks/two_rights_core.h"
#include "hooks/avril_14th_core.h"
#include "hooks/nineteen_seventy_nine_core.h"
#include "hooks/tonight_tonight_core.h"
#include "hooks/chop_suey_core.h"
#include "hooks/toxicity_core.h"
#include "hooks/killing_in_the_name_core.h"
#include "hooks/bulls_on_parade_core.h"
#include "hooks/she_sells_sanctuary_core.h"
#include "hooks/fire_woman_core.h"
#include "hooks/back_in_black_core.h"
#include "hooks/thunderstruck_core.h"
#include "hooks/blue_monday_core.h"   /* v35: hook 25 — cut in hooks-genx (BLUE-MONDAY.md) */

/* --- the hook table: one row per hook. Adding a hook = one row.
 * Order: the v15 pair first, then by artist (Muse, The Cure,
 * Deadmau5, Mogwai, Aphex Twin, Smashing Pumpkins, System of a
 * Down, Rage Against the Machine, The Cult, AC/DC). The name is
 * what the page shows and what the script "hook:NAME" matches
 * (no commas in a name — the script parser splits on commas). --- */
enum { HOOK_OFF, HOOK_FLIM, HOOK_HELIOSPHAN,
       HOOK_ASSASSIN, HOOK_SUPREMACY, HOOK_UPRISING, HOOK_SUPERMASSIVE,
       HOOK_CLOSE_TO_ME, HOOK_FRIDAY,
       HOOK_ALONE_WITH_YOU, HOOK_EVERYTHING_YOU_ARE, HOOK_STROBE,
       HOOK_SUMMER, HOOK_TWO_RIGHTS, HOOK_AVRIL_14TH,
       HOOK_1979, HOOK_TONIGHT_TONIGHT,
       HOOK_CHOP_SUEY, HOOK_TOXICITY,
       HOOK_KILLING_IN_THE_NAME, HOOK_BULLS_ON_PARADE,
       HOOK_SHE_SELLS_SANCTUARY, HOOK_FIRE_WOMAN,
       HOOK_BACK_IN_BLACK, HOOK_THUNDERSTRUCK, HOOK_BLUE_MONDAY, HOOK_N };
typedef struct {
    const char *name;     /* page + script name */
    const char *artist;   /* page detail line */
    const artist_seed_event_t *ev;
    int n;
    float trim;           /* v24: mix lift — bus multiplier normalising this hook to -7 dB vs the engine (mix_proposal.md §1) */
    int follow_root;      /* v24: key-following — engine root while this hook is selected (minor: tonic; major: relative minor tonic; key_table.md) */
    const char *key;      /* v24: the hook's key as analysed from its array, for the HOOKS status line ("G MIN", "A MAJ") */
} hook_def_t;
#define HOOK_ROW(nm, art, arr, tr, fr, ky) { nm, art, arr, (int)(sizeof arr / sizeof arr[0]), tr, fr, ky }
static const hook_def_t hook_defs[HOOK_N] = {
    { "OFF", "", NULL, 0, 1.0f, 0, "" },
    HOOK_ROW("FLIM", "Aphex Twin", flim_core, 1.88f, 31, "G MIN"),
    HOOK_ROW("HELIOSPHAN", "Aphex Twin", heliosphan_core, 0.79f, 24, "EB MAJ"),
    HOOK_ROW("ASSASSIN", "Muse", assassin_core, 1.55f, 31, "G MIN"),
    HOOK_ROW("SUPREMACY", "Muse", supremacy_core, 1.57f, 33, "A MIN"),
    HOOK_ROW("UPRISING", "Muse", uprising_core, 1.49f, 26, "D MIN"),
    HOOK_ROW("SUPERMASSIVE", "Muse", supermassive_core, 1.41f, 28, "E MIN"),
    HOOK_ROW("CLOSE TO ME", "The Cure", close_to_me_core, 1.78f, 32, "B MAJ"),
    HOOK_ROW("FRIDAY", "The Cure", friday_core, 1.50f, 30, "A MAJ"),
    HOOK_ROW("ALONE WITH YOU", "Deadmau5", alone_with_you_core, 0.85f, 27, "EB MIN"),
    HOOK_ROW("EVERYTHING YOU ARE", "Deadmau5", everything_you_are_core, 1.73f, 28, "G MAJ"),
    HOOK_ROW("STROBE", "Deadmau5", strobe_core, 1.80f, 32, "AB MIN"),
    HOOK_ROW("SUMMER", "Mogwai", summer_core, 1.21f, 30, "A MAJ"),
    HOOK_ROW("TWO RIGHTS", "Mogwai", two_rights_core, 1.35f, 30, "A MAJ"),
    HOOK_ROW("AVRIL 14TH", "Aphex Twin", avril_14th_core, 1.71f, 29, "F MIN"),
    HOOK_ROW("1979", "Smashing Pumpkins", nineteen_seventy_nine_core, 1.29f, 24, "EB MAJ"),
    HOOK_ROW("TONIGHT TONIGHT", "Smashing Pumpkins", tonight_tonight_core, 1.71f, 27, "EB MIN"),
    HOOK_ROW("CHOP SUEY!", "System of a Down", chop_suey_core, 1.25f, 31, "G MIN"),
    HOOK_ROW("TOXICITY", "System of a Down", toxicity_core, 0.95f, 24, "C MIN"),
    HOOK_ROW("KILLING IN THE NAME", "Rage Against the Machine", killing_in_the_name_core, 1.43f, 35, "D MAJ"),
    HOOK_ROW("BULLS ON PARADE", "Rage Against the Machine", bulls_on_parade_core, 1.11f, 29, "F MIN"),
    HOOK_ROW("SHE SELLS SANCTUARY", "The Cult", she_sells_sanctuary_core, 2.39f, 35, "D MAJ"),
    HOOK_ROW("FIRE WOMAN", "The Cult", fire_woman_core, 1.77f, 28, "G MAJ"),
    HOOK_ROW("BACK IN BLACK", "AC/DC", back_in_black_core, 2.09f, 35, "D MAJ"),
    HOOK_ROW("THUNDERSTRUCK", "AC/DC", thunderstruck_core, 1.38f, 32, "B MAJ"),
    /* v35: BLUE MONDAY — trim measured by the mix pass
     * (mix_proposal.md §1): E 0.2077, M 0.2252, H 0.0869 at
     * trim 1.0 -> 1.07 puts the hook at -7 dB vs the engine. */
    HOOK_ROW("BLUE MONDAY", "New Order", blue_monday_core, 1.07f, 26, "D MIN"),
};
static const char *hook_name(int h) { return hook_defs[h].name; }
static const char *hook_artist(int h) { return hook_defs[h].artist; }
/* pitched (non-drum) events in a hook. max2frames: the HOOKS
 * page that displayed this count is gone, but the accessor is
 * hook-table machinery (the suite's table-sanity checks read
 * it), so it stays with the table. */
static int hook_pitched_count(int h)
{
    static int cache[HOOK_N];
    static int cache_ready;
    if (!cache_ready) {
        for (int i = 0; i < HOOK_N; i++) cache[i] = -1;
        cache_ready = 1;
    }
    if (h <= 0 || h >= HOOK_N) return 0;
    if (cache[h] < 0) {
        int n = 0;
        for (int i = 0; i < hook_defs[h].n; i++)
            if (hook_defs[h].ev[i].role != 4) n++;
        cache[h] = n;
    }
    return cache[h];
}

/* --- full speed (v17): one engine beat is 480 hook-ticks.
 * v38 (audit F1): the rate is LIVE — hook_tpf() is the v25
 * brief's hook_tpf(), the pattern macro_tpf() has always used:
 * 480 ticks per beat at the global BPM, clamped to the tempo
 * knob's own 50..250 range. At 136 it is exactly the old
 * HOOK_TICKS_PER_FRAME constant, so a 136 render is unchanged. --- */
#define HOOK_PPQ 480u
#define HOOK_LOOP_TICKS 15360u      /* 8 bars * 4 quarters * 480 */
#define HOOK_BAR_TICKS 1920u        /* one bar of the hook */
static float hook_tpf(void)   /* hook ticks per rendered frame, at the live tempo */
{
    int bpm = ps_bpm();
    if (bpm < 50) bpm = 50;
    if (bpm > 250) bpm = 250;
    return 480.0f * (float)bpm / (44100.0f * 60.0f);
}
#define HOOK_VOICE_LEVEL 0.07f     /* per-voice peak (velocity 80) — v18: lowered from 0.18 (v17) so the hooks sit under the backing; measured on the native build, 30 s: the loudest hook (FLIM) peaks 0.519 at 0.18, i.e. -2 dB vs the engine's 0.654 peak — the hooks dominated. At 0.07 with the revoiced 3-oscillator voice the FLIM peak is ~0.23, ~-9 dB below the engine's peak, and THUNDERSTRUCK ~-12 dB (see the v18 proof). */
#define HOOK_MAXVOICE 8
/* v22: the hook VOICE selector — 0 = the lush default, 1..6 = the
 * six DX7 voices in part_dx7.c (DX9.10, DX9.18, DX9.2, DX9.8, DX9.9,
 * DX9.14). Tentative here (used by hook_voice_start below); the
 * names and the setter live after the phaser, and hooks_voice_enc
 * lives by hooks_cycle_enc. */
static int hook_dx7_voice;

/* --- the synth (v18, revoiced: lush, dreamy). One voice is THREE
 * slightly detuned oscillators (a chorus-like warmth) — a centre
 * sine at full level plus two layers a few cents apart at 0.35 each
 * — with a near-pure fundamental: the 2nd harmonic is very quiet
 * (0.08) and fades in with the envelope instead of sounding at
 * full level from the onset, so the attack stays flute-pure. A
 * slow 60 ms attack (notes bloom, no stab), a long 600 ms release
 * (notes blur into each other), and a subtle 5 Hz vibrato (±5 cents)
 * shared across the voice. The summed voices then run through a
 * 4-stage all-pass phaser on the HOOK BUS ONLY (below) — the engine
 * never sees it. No reverb: the dreaminess comes from the detune +
 * phaser + long release. --- */
#define HOOK_SIN_N 1024
static float hook_sin[HOOK_SIN_N];
static int hook_sin_ready;
static void hook_sin_init(void)
{
    if (hook_sin_ready) return;
    for (int i = 0; i < HOOK_SIN_N; i++)
        hook_sin[i] = sinf(2.0f * (float)M_PI * (float)i / (float)HOOK_SIN_N);
    hook_sin_ready = 1;
}
static float hook_sine(float phase)   /* phase 0..1, linear interp */
{
    float p = phase * (float)HOOK_SIN_N;
    int i = (int)p;
    float f = p - (float)i;
    float a = hook_sin[i & (HOOK_SIN_N - 1)];
    float b = hook_sin[(i + 1) & (HOOK_SIN_N - 1)];
    return a + (b - a) * f;
}
enum { HOOK_V_FREE, HOOK_V_ON, HOOK_V_REL };
typedef struct {
    int state;          /* FREE / ON / REL */
    int note;           /* MIDI note */
    uint32_t off_tick;  /* hook tick the gate ends (loop-relative) */
    float phase, step;  /* centre oscillator */
    float ph2, step2;   /* detuned layer +7 cents */
    float ph3, step3;   /* detuned layer -7 cents */
    float vib_phase;    /* shared 5 Hz vibrato phase (0..1) */
    float env;          /* current envelope 0..1 */
    float peak;         /* velocity-scaled peak level */
    float pan;          /* -1..1 */
} hook_voice_t;
static hook_voice_t hook_voices[HOOK_MAXVOICE];
#define HOOK_ATK_SAMPS 2646u   /* 60 ms attack — notes bloom, no stab */
#define HOOK_REL_SAMPS 26460u  /* 600 ms release — notes blur into each other */
#define HOOK_HARM2 0.15f       /* v24: 2nd harmonic level (was 0.08) — body on a small speaker */
#define HOOK_DETUNE 0.35f      /* detuned layers, each 0.35 of the centre */
#define HOOK_VIB_RATE 5.0f     /* vibrato, Hz */
#define HOOK_VIB_DEPTH 0.003f  /* vibrato depth, fraction of the step (~5 cents) */
static int hook_voices_active(void)
{
    int n = 0;
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state != HOOK_V_FREE) n++;
    return n;
}
static int hook_note_on(int note)   /* sounding (in its gate), not releasing */
{
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state == HOOK_V_ON && hook_voices[i].note == note) return 1;
    return 0;
}
static void hook_voice_start(int note, int vel, uint32_t off_tick)
{
    hook_sin_init();
    /* v22: a DX7 voice is selected — the note goes to the FM pool
     * (part_dx7.c) and the lush voice never starts. The DX7 voice
     * bypasses the phaser (it is the raw patch); the lush voice
     * still goes through it. */
    if (hook_dx7_voice > 0) { dx7_note_on(hook_dx7_voice - 1, note, vel, off_tick); return; }
    int slot = -1;
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state == HOOK_V_FREE) { slot = i; break; }
    if (slot < 0) {   /* steal the oldest releasing voice, else the quietest */
        for (int i = 0; i < HOOK_MAXVOICE; i++)
            if (hook_voices[i].state == HOOK_V_REL) { slot = i; break; }
        if (slot < 0) {
            float q = 2.0f;
            for (int i = 0; i < HOOK_MAXVOICE; i++)
                if (hook_voices[i].env < q) { q = hook_voices[i].env; slot = i; }
        }
    }
    hook_voice_t *v = &hook_voices[slot];
    v->state = HOOK_V_ON;
    v->note = note;
    v->off_tick = off_tick;
    v->phase = 0.0f;
    v->ph2 = 0.0f;
    v->ph3 = 0.0f;
    v->vib_phase = 0.0f;
    v->step = 440.0f * powf(2.0f, ((float)note - 69.0f) / 12.0f) / 44100.0f;
    /* v18: the detuned layers sit ±7 cents from the centre — a ratio
     * of 2^(7/1200) ≈ 1.00405 — close enough to chorus, far enough
     * to beat slowly against it. */
    v->step2 = v->step * 1.00405f;
    v->step3 = v->step / 1.00405f;
    v->env = 0.0f;
    v->peak = HOOK_VOICE_LEVEL * (float)(vel < 1 ? 1 : vel > 127 ? 127 : vel) / 80.0f;
    v->pan = (float)(((note * 7) % 5) - 2) * 0.12f;
}
static void hook_voice_release(int note)
{
    /* v22: release from BOTH pools — the note may have been started
     * under either voice, and switching voices releases everything
     * anyway, so releasing both is always safe. */
    dx7_note_off(note);
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state == HOOK_V_ON && hook_voices[i].note == note)
            hook_voices[i].state = HOOK_V_REL;
}
static void hook_all_release(void)
{
    /* v22: the DX7 pool goes with the lush one — a hook change,
     * a pause, or a voice change silences both. */
    dx7_all_off();
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state == HOOK_V_ON) hook_voices[i].state = HOOK_V_REL;
}

/* --- the phaser (v18): a 4-stage all-pass chain on the HOOK BUS
 * ONLY, swept by a slow 0.15 Hz LFO. Each stage is a first-order
 * all-pass y[n] = -a*x[n] + x[n-1] + a*y[n-1] (magnitude 1 for
 * |a| < 1); the LFO moves a between 0.25 and 0.75, so the notches
 * drift slowly through the spectrum. Feedback 0.25 deepens the
 * notches without ringing; wet/dry 50/50 keeps the voice present
 * while the swirl moves around it. A few multiplies per sample per
 * channel — the drift logs prove it stays cheap. The state is
 * cleared by hook_phaser_reset(), called from hook_select() whenever
 * the hook changes or stops, so no phaser tail leaks into the next
 * hook or into generative-only playback. The ENGINE never passes
 * through it: hook_mix only ever feeds it the summed hook voices,
 * and the engine-only render is bit-identical to v17 (v18 proof). --- */
#define HOOK_PH_STAGES 4
#define HOOK_PH_LFO_HZ 0.15f
#define HOOK_PH_FB 0.25f
static float hook_ph_x[HOOK_PH_STAGES][2];   /* per-stage input delay, L/R */
static float hook_ph_y[HOOK_PH_STAGES][2];   /* per-stage output delay, L/R */
static float hook_ph_last[2];                /* previous wet output (feedback) */
static float hook_ph_lfo;                    /* LFO phase 0..1 */
static void hook_phaser_reset(void)
{
    for (int s = 0; s < HOOK_PH_STAGES; s++) {
        hook_ph_x[s][0] = hook_ph_x[s][1] = 0.0f;
        hook_ph_y[s][0] = hook_ph_y[s][1] = 0.0f;
    }
    hook_ph_last[0] = hook_ph_last[1] = 0.0f;
    hook_ph_lfo = 0.0f;
}
static void hook_phaser_process(float in_l, float in_r, float *out_l, float *out_r)
{
    float a = 0.5f + 0.25f * hook_sine(hook_ph_lfo);   /* 0.25..0.75 */
    hook_ph_lfo += HOOK_PH_LFO_HZ / 44100.0f;
    if (hook_ph_lfo >= 1.0f) hook_ph_lfo -= 1.0f;
    float xl = in_l + HOOK_PH_FB * hook_ph_last[0];
    float xr = in_r + HOOK_PH_FB * hook_ph_last[1];
    for (int s = 0; s < HOOK_PH_STAGES; s++) {
        float yl = -a * xl + hook_ph_x[s][0] + a * hook_ph_y[s][0];
        float yr = -a * xr + hook_ph_x[s][1] + a * hook_ph_y[s][1];
        hook_ph_x[s][0] = xl; hook_ph_x[s][1] = xr;
        hook_ph_y[s][0] = yl; hook_ph_y[s][1] = yr;
        xl = yl; xr = yr;
    }
    hook_ph_last[0] = xl; hook_ph_last[1] = xr;
    /* v24: wet/dry 25/75 (was 50/50) — the drifting notches stop
     * eating the fundamental, so the hook stops sounding distant. */
    *out_l = in_l * 0.75f + xl * 0.25f;
    *out_r = in_r * 0.75f + xr * 0.25f;
}

/* --- the VOICE selector (v22): which voice the hooks play with.
 * 0 = LUSH (the v18 default, 3 detuned sines + phaser); 1..6 = the
 * six DX7 voices from part_dx7.c, in table order DX9.10, DX9.18,
 * DX9.2, DX9.8, DX9.9, DX9.14. The DX7 voices bypass the phaser
 * (they are the raw patches). Changing it releases all sounding
 * voices (both pools) and resets the phaser, so no note hangs
 * across the change. L1/R1 on the HOOKS page cycle it (see
 * hooks_voice_enc, by hooks_cycle_enc); the script "voice:NAME"
 * sets it for the headless proof. --- */
#define HOOK_DX7_NVOICES 7   /* 0 = LUSH + the 6 DX7 voices */
static const char *hook_dx7_names[HOOK_DX7_NVOICES] = {
    "LUSH", "DX9.10", "DX9.18", "DX9.2", "DX9.8", "DX9.9", "DX9.14",
};
static void hook_dx7_set(int v)
{
    if (v < 0) v = 0;
    if (v >= HOOK_DX7_NVOICES) v = HOOK_DX7_NVOICES - 1;
    if (v == hook_dx7_voice) return;
    hook_dx7_voice = v;
    ps_hook_voice(v);   /* v26: mirror to the firmware, so the MIX HOOK track's K3 shows the voice picked here */
    hook_all_release();
    hook_phaser_reset();
    logmsg("hook: VOICE %s\n", hook_dx7_names[v]);
    live_dirty = 1;
}

/* v26: the firmware's ps_hook_voice_name — the MIX HOOK track's K3
 * readout shows the voice name, and the names live here (the
 * firmware calls it like the plat_* functions). */
const char *ps_hook_voice_name(int v)
{
    if (v < 0) v = 0;
    if (v >= HOOK_DX7_NVOICES) v = HOOK_DX7_NVOICES - 1;
    return hook_dx7_names[v];
}

/* v26: the MIX HOOK track's VOICE knob (K3) turns the firmware's
 * voice index; the host applies it here, once a frame, next to
 * hooks_poll() in both main loops. The HOOKS page L1/R1 selector and
 * this knob share one voice: hook_dx7_set() mirrors its change back
 * to the firmware, so the two never disagree. */
static void hooks_voice_poll(void)
{
    int v = ps_hook_voice_now();
    if (v != hook_dx7_voice)
        hook_dx7_set(v);
}

/* --- the scheduler: position in hook-ticks, driven by rendered frames. --- */
static int hook_sel;                /* the selected hook (HOOK_OFF = none) */
static float hook_pos;              /* hook-ticks into the loop (0..15360) */
static int hook_cursor;             /* next event to fire in the array */
static int hook_loop;               /* loops completed */
static int hook_bar;                /* hook bar 1..8, for the log */
static void hook_reset_pos(void)
{
    hook_pos = 0.0f;
    hook_cursor = 0;
    hook_loop = 0;
    hook_bar = 1;
}
/* --- the list: 8 rows visible, the window follows the selection. --- */
#define HOOKS_ROWS_VISIBLE 7   /* v29e: 7, not 8 — the unified knob strip owns the bottom band; the whole info block below moved up one row */
static int hooks_scroll;   /* top visible row (0..HOOK_N-8) */
static void hooks_scroll_to_sel(void)
{
    int max_scroll = HOOK_N - HOOKS_ROWS_VISIBLE;
    if (max_scroll < 0) max_scroll = 0;
    if (hook_sel < hooks_scroll) hooks_scroll = hook_sel;
    if (hook_sel >= hooks_scroll + HOOKS_ROWS_VISIBLE)
        hooks_scroll = hook_sel - HOOKS_ROWS_VISIBLE + 1;
    if (hooks_scroll < 0) hooks_scroll = 0;
    if (hooks_scroll > max_scroll) hooks_scroll = max_scroll;
}
/* --- key-following (v24): when a hook is selected the engine's
 * root follows the hook's key (minor: tonic; major: relative minor
 * tonic — the engine is Phrygian-only, so a major hook's backing is
 * Phrygian on the relative minor; musically sound, not a true
 * major-key backing). The follow is an auto_root override via
 * ps_auto_root() — it never touches AUTO PLAY's stage slot. On
 * deselect the saved root is restored. hook_follow_poll() (below,
 * called next to hooks_poll()/hooks_rotate_poll() in both main
 * loops) re-asserts the follow after every chapter change, within
 * one frame. A user ROOT-knob turn is respected for 32 bars (the
 * firmware's own AU_HOLD): hook_follow_root_hold() is called from
 * panel_enc() whenever a knob named "ROOT" is turned, and while
 * ps_bar() < hook_follow_hold_bar the poll only watches — it still
 * tracks the release root, so deselecting during the hold restores
 * the user's root. Two deliberate deviations from the prep pack's
 * literal pseudocode: (1) the poll is NOT gated on hooks_active —
 * the follow's scope is "a hook is selected" (hook_mix sounds
 * whenever one is, and hooks_poll already ends the selection on a
 * page change), so the follow also holds for a script-selected hook;
 * (2) the poll tracks the release root whenever the root moves,
 * including during the hold — otherwise the design's own promise
 * ("the release root saved during the hold is the user's root")
 * would not hold. Selecting a hook clears a stale hold: a knob turn
 * made before the selection must not suppress the follow the user
 * has just asked for. --- */
static int hook_follow_root;          /* follow root for the selected hook, 0 = none */
static int hook_follow_release_root;  /* root to restore on deselect */
static int hook_follow_hold_bar;      /* bar until which a user ROOT turn is respected */
static float hook_trim_live = 1.0f;   /* v24: the selected hook's trim (kept across its release tail) */
static int hook_clamp_hits;           /* v24: int16 clamp engagements since the last hook select (should stay 0) */
static int hook_clamp_logged;         /* the first clamp hit is logged once per selection */
static void hook_follow_poll(void)
{
    if (hook_sel == HOOK_OFF || !hook_follow_root) return;
    int now = ps_root();
    if (now == hook_follow_root) return;
    /* the root moved — a chapter change, or the user's ROOT knob.
     * Save what moved it first, so the release always restores the
     * current root, not the stale one from select time. */
    hook_follow_release_root = now;
    if (ps_bar() < hook_follow_hold_bar) return;   /* the user's root stands for 32 bars */
    ps_auto_root(hook_follow_root);
    {
        int chap = -1;
        r36s_expect("chapter", &chap);
        logmsg("hook: FOLLOW re-assert root %d (was %d) bar %d chapter %d\n",
               hook_follow_root, hook_follow_release_root, ps_bar(), chap);
    }
}
/* v24: called from panel_enc() (assemble_host.py rep) whenever a
 * K1..K4 turn arrives: if the turned knob is named "ROOT" (the
 * GROOVE page's K2) and a follow is active, the user's root stands
 * for 32 bars. */
static void hook_follow_root_hold(int k)
{
    const char *name = r36s_knob_name(k);
    if (!hook_follow_root) return;
    if (name && !strcmp(name, "ROOT")) {
        hook_follow_hold_bar = ps_bar() + 32;
        logmsg("hook: FOLLOW hold: ROOT knob turned, user root stands until bar %d\n",
               hook_follow_hold_bar);
    }
}
static void hook_select(int sel)
{
    if (sel < 0 || sel >= HOOK_N) return;
    if (sel == hook_sel) return;
    if (sel == HOOK_OFF && hook_follow_root) {
        /* v24: release the follow — the engine goes back to exactly
         * what it was playing in (the current chapter's root, the
         * world's root, or the user's ROOT-knob value). */
        ps_auto_root(hook_follow_release_root);
        logmsg("hook: FOLLOW off, root back to %d\n", hook_follow_release_root);
        hook_follow_root = 0;
        hook_follow_hold_bar = 0;
    }
    hook_sel = sel;
    hooks_scroll_to_sel();
    hook_all_release();   /* the old hook's notes end cleanly, never hang */
    hook_phaser_reset();  /* v18: no phaser tail into the next hook */
    hook_reset_pos();
    if (sel == HOOK_OFF)
        logmsg("hook: OFF (all notes off)\n");
    else {
        /* v24: apply the follow — save the sounding root first, then
         * move the engine to the hook's follow root (next audio
         * block). A hold left over from a knob turn before this
         * selection is cleared: the follow just asked for wins. */
        hook_follow_hold_bar = 0;
        hook_follow_release_root = ps_root();
        hook_follow_root = hook_defs[sel].follow_root;
        hook_trim_live = hook_defs[sel].trim;
        hook_clamp_hits = 0;
        hook_clamp_logged = 0;
        ps_auto_root(hook_follow_root);
        logmsg("hook: FOLLOW %s key %s root %d (was %d)\n",
               hook_name(sel), hook_defs[sel].key, hook_follow_root, hook_follow_release_root);
        logmsg("hook: selected %s (looping, full speed, 8 bars = 8 engine bars)\n", hook_name(sel));
    }
}
/* --- rotation (v18): when AUTO PLAY is running and the engine moves
 * to a new chapter, the host picks a random hook from the 24 and
 * switches to it. The pool is the 25 hooks (OFF is never picked —
 * every chapter gets a hook); the same hook is never picked twice
 * in a row; the order varies between runs (the RNG is seeded from
 * wall time + pid + the chapter count — the AUTO PLAY seed is not
 * exposed to the host, and time+pid already varies every run). A
 * ROTATE toggle on the HOOKS page (default OFF, A toggles it)
 * controls it: when ROTATE is OFF, manual selection works exactly
 * as in v17; when AUTO PLAY is off, rotation does nothing. A manual
 * pick while ROTATE is on plays until the next chapter change (it
 * does not turn ROTATE off). Rotation acts on any page (v26): the
 * hook is a track now, not a page effect — it keeps sounding
 * wherever the user is, and through the 60 s idle screensaver, so a
 * pick made on another page is heard, not hidden. The chapter is the
 * engine's AUTO PLAY chapter (au.cur, via r36s_expect "chapter");
 * hooks_rotate_poll() is called next to hooks_poll() in both main
 * loops, and hook_select() switches the hook cleanly (old voices
 * released, phaser reset) at the boundary. */
static int hooks_rotate = 0;            /* ROTATE toggle, default OFF (v25: no hook starts by itself) */
static int hooks_rotate_auto = 0;       /* the current hook was picked by rotation */
static int hooks_last_chapter = -1;     /* au.cur at the last poll (-1 = unset) */
static uint32_t hooks_rng;              /* xorshift32 state (0 = unseeded) */
static void hooks_rng_seed(int chap)
{
    if (hooks_rng) return;
    hooks_rng = (uint32_t)(time(NULL) ^ (uint32_t)(getpid() << 16) ^ (uint32_t)(chap * 2654435761u) ^ 0x9E3779B9u);
    if (!hooks_rng) hooks_rng = 0x1234567u;
}
static uint32_t hooks_rng_next(void)
{
    uint32_t x = hooks_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    hooks_rng = x;
    return x;
}
static int hooks_rotate_pick(void)   /* a random hook 1..HOOK_N-1, never the current one */
{
    if (HOOK_N <= 2) return hook_sel;   /* degenerate: nothing to pick */
    int pick;
    do {
        pick = 1 + (int)(hooks_rng_next() % (uint32_t)(HOOK_N - 1));
    } while (pick == hook_sel);
    return pick;
}
static void hooks_rotate_poll(void)
{
    if (!hooks_rotate) return;
    int au_on = 0, chap = -1;
    r36s_expect("autoplay", &au_on);
    if (!au_on) { hooks_last_chapter = -1; return; }
    r36s_expect("chapter", &chap);
    if (chap < 0) return;
    hooks_rng_seed(chap);
    if (hooks_last_chapter < 0) {
        /* first sight of a chapter (page just opened, or AUTO PLAY
         * just came on): remember it, and if nothing is selected
         * yet, pick a hook for this chapter so the first chapter
         * has one too. A manual pick already playing is left alone. */
        hooks_last_chapter = chap;
        if (hook_sel == HOOK_OFF) {
            int pick = hooks_rotate_pick();
            hooks_rotate_auto = 1;
            hook_select(pick);
            logmsg("hook: ROTATE picked %s for chapter %d\n", hook_name(pick), chap);
        }
        return;
    }
    if (chap != hooks_last_chapter) {
        hooks_last_chapter = chap;
        int pick = hooks_rotate_pick();
        hooks_rotate_auto = 1;
        hook_select(pick);
        logmsg("hook: ROTATE picked %s for chapter %d\n", hook_name(pick), chap);
    }
}
static void hooks_rotate_set(int on)
{
    hooks_rotate = on ? 1 : 0;
    if (!hooks_rotate) hooks_rotate_auto = 0;
    logmsg("hook: ROTATE %s\n", hooks_rotate ? "ON" : "OFF");
    live_dirty = 1;
}
static void hooks_rotate_toggle(void)
{
    hooks_rotate_set(!hooks_rotate);
}
/* one block of hook audio, mixed into pcm (interleaved stereo s16).
 * Called after native_render, before gain_apply, in both main loops
 * — so the hook goes through the master gain and the tape stretcher
 * exactly like the engine's audio. A no-op when nothing is selected
 * and no voice is sounding. */
static void hook_mix(int16_t *pcm, uint32_t frames)
{
    hook_sin_init();
    if (!ps_playing()) {
        /* paused (or the logo): no new notes, no advance — but let
         * sounding voices release instead of cutting them dead. */
        hook_all_release();
        if (!hook_voices_active() && !dx7_active()) { ps_hook_meter(0.0f); return; }
    } else if (hook_sel == HOOK_OFF && !hook_voices_active() && !dx7_active()) {
        ps_hook_meter(0.0f);   /* v26: nothing sounding — the HOOK strip's meter falls to silence */
        return;
    }
    /* v26: the MIX HOOK track's level/mute — a host gain on the summed
     * hook bus, after the per-hook trim. 100 = the v25 mix; 0 or muted
     * silences the bus, but the hook keeps looping underneath, so
     * unmuting resumes in place. Read once a block. */
    float hook_gain = ps_hook_mute_now() ? 0.0f : (float)ps_hook_level_now() / 100.0f;
    float hook_peak = 0.0f;   /* the bus as mixed (post-gain), for the HOOK strip's meter */
    /* events in this block's span, with sample offsets. Note-ons come
     * from the cursor (the arrays are in tick order); note-offs from
     * the sounding voices' gate ends. At most a handful per block. */
    typedef struct { int at; int note; int vel; uint32_t off; int on; } lev_t;
    lev_t evs[16];
    int nev = 0;
    float tpf = hook_tpf();   /* v38 (F1): the live global tempo, read once a block */
    float span = (float)frames * tpf;
    float pos_end = hook_pos + span;
    /* v22: release the DX7 voices whose gate ended in this block
     * (block granularity — the 1.5 s release fade makes the few ms
     * of early release inaudible). */
    dx7_poll_off(pos_end);
    if (ps_playing() && hook_sel != HOOK_OFF) {
        const hook_def_t *d = &hook_defs[hook_sel];
        while (hook_cursor < d->n && (float)d->ev[hook_cursor].tick < pos_end) {
            const artist_seed_event_t *e = &d->ev[hook_cursor++];
            if (e->role == 4) continue;   /* drums: the engine has its own */
            int at = (int)(((float)e->tick - hook_pos) / tpf + 0.5f);
            if (at < 0) at = 0;
            if (at >= (int)frames) at = (int)frames - 1;
            if (nev < 16)
                evs[nev++] = (lev_t){ at, e->note, e->velocity, e->tick + e->gate, 1 };
        }
    }
    for (int i = 0; i < HOOK_MAXVOICE; i++) {
        hook_voice_t *v = &hook_voices[i];
        if (v->state != HOOK_V_ON) continue;
        if ((float)v->off_tick < pos_end) {
            int at = (int)(((float)v->off_tick - hook_pos) / tpf + 0.5f);
            if (at < 0) at = 0;
            if (at >= (int)frames) at = (int)frames - 1;
            if (nev < 16)
                evs[nev++] = (lev_t){ at, v->note, 0, 0, 0 };
        }
    }
    /* insertion sort by sample offset (a handful of events). */
    for (int i = 1; i < nev; i++) {
        lev_t t = evs[i];
        int j = i - 1;
        while (j >= 0 && evs[j].at > t.at) { evs[j + 1] = evs[j]; j--; }
        evs[j + 1] = t;
    }
    int ei = 0;
    for (uint32_t s = 0; s < frames; s++) {
        while (ei < nev && evs[ei].at == (int)s) {
            if (evs[ei].on) hook_voice_start(evs[ei].note, evs[ei].vel, evs[ei].off);
            else hook_voice_release(evs[ei].note);
            ei++;
        }
        float l = 0.0f, r = 0.0f;
        for (int i = 0; i < HOOK_MAXVOICE; i++) {
            hook_voice_t *v = &hook_voices[i];
            if (v->state == HOOK_V_FREE) continue;
            if (v->state == HOOK_V_ON) {
                /* v18: attack 60 ms to full, then hold at 1.0 — no
                 * decay to a sustain level (v17's 0.65 sustain is
                 * gone): the note blooms and stays, then releases
                 * long. */
                if (v->env < 1.0f) {
                    v->env += 1.0f / (float)HOOK_ATK_SAMPS;
                    if (v->env > 1.0f) v->env = 1.0f;
                }
            } else {   /* releasing: 600 ms to silence, then free. */
                v->env -= 1.0f / (float)HOOK_REL_SAMPS;
                if (v->env <= 0.0f) { v->env = 0.0f; v->state = HOOK_V_FREE; continue; }
            }
            /* v18: three detuned oscillators (centre + ±7 cents)
             * with a subtle 5 Hz vibrato shared across them, and a
             * 2nd harmonic at 0.08 that fades in with the envelope
             * — so the attack is flute-pure and the harmonic only
             * colours the body. */
            float vib = 1.0f + HOOK_VIB_DEPTH * hook_sine(v->vib_phase);
            v->vib_phase += HOOK_VIB_RATE / 44100.0f;
            if (v->vib_phase >= 1.0f) v->vib_phase -= 1.0f;
            float s1 = hook_sine(v->phase);
            float s2 = hook_sine(v->ph2);
            float s3 = hook_sine(v->ph3);
            float h2 = hook_sine(v->phase * 2.0f);
            v->phase += v->step * vib;
            v->ph2 += v->step2 * vib;
            v->ph3 += v->step3 * vib;
            if (v->phase >= 1.0f) v->phase -= 1.0f;
            if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
            if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
            float sig = (s1 + HOOK_DETUNE * (s2 + s3) + HOOK_HARM2 * v->env * h2) * v->env * v->peak;
            l += sig * (1.0f - (v->pan > 0.0f ? v->pan : 0.0f));
            r += sig * (1.0f - (v->pan < 0.0f ? -v->pan : 0.0f));
        }
        /* v18: the hook bus (summed voices) runs through the phaser
         * before it is mixed with the engine — the engine never
         * sees it. */
        float pl, pr;
        hook_phaser_process(l, r, &pl, &pr);
        /* v22: the DX7 voice renders AFTER the phaser (it bypasses
         * it — the raw patch) and is added to the same PCM. When
         * no DX7 voice is sounding this adds nothing. v24: the
         * summed bus (phaser + DX7) is multiplied by the selected
         * hook's trim (one point, both voices identically), then a
         * piecewise soft clip (threshold 0.9) guards the headroom.
         * v26: the MIX HOOK track's gain rides the bus after the trim. */
        float dl = 0.0f, dr = 0.0f;
        dx7_render(&dl, &dr);
        float ml = (float)pcm[2 * s] / 32768.0f + (pl + dl) * hook_trim_live * hook_gain;
        float mr = (float)pcm[2 * s + 1] / 32768.0f + (pr + dr) * hook_trim_live * hook_gain;
        {
            float pk = fabsf((pl + dl) * hook_trim_live * hook_gain);
            float pk2 = fabsf((pr + dr) * hook_trim_live * hook_gain);
            if (pk2 > pk) pk = pk2;
            if (pk > hook_peak) hook_peak = pk;
        }
        if (ml > 0.9f) ml = 0.9f + (ml - 0.9f) * 0.2f;
        else if (ml < -0.9f) ml = -0.9f + (ml + 0.9f) * 0.2f;
        if (mr > 0.9f) mr = 0.9f + (mr - 0.9f) * 0.2f;
        else if (mr < -0.9f) mr = -0.9f + (mr + 0.9f) * 0.2f;
        int32_t sl = (int32_t)(ml * 32767.0f);
        int32_t sr = (int32_t)(mr * 32767.0f);
        if (sl > 32767) { sl = 32767; hook_clamp_hits++; }
        else if (sl < -32768) { sl = -32768; hook_clamp_hits++; }
        if (sr > 32767) { sr = 32767; hook_clamp_hits++; }
        else if (sr < -32768) { sr = -32768; hook_clamp_hits++; }
        if (hook_clamp_hits && !hook_clamp_logged) {
            hook_clamp_logged = 1;
            logmsg("hook: CLIP clamp engaged on %s (soft-clip ceiling exceeded)\n",
                   hook_sel >= 0 && hook_sel < HOOK_N ? hook_name(hook_sel) : "?");
        }
        pcm[2 * s] = (int16_t)sl;
        pcm[2 * s + 1] = (int16_t)sr;
    }
    while (ei < nev) {   /* events at the block's last sample, applied late */
        if (evs[ei].on) hook_voice_start(evs[ei].note, evs[ei].vel, evs[ei].off);
        else hook_voice_release(evs[ei].note);
        ei++;
    }
    ps_hook_meter(hook_peak);   /* v26: the HOOK strip's meter, this block's peak (draw_mix decays it) */
    if (ps_playing()) {
        hook_pos += span;
        if (hook_pos >= (float)HOOK_LOOP_TICKS) {
            hook_pos -= (float)HOOK_LOOP_TICKS;
            hook_loop++;
            hook_cursor = 0;
            for (int i = 0; i < HOOK_MAXVOICE; i++)   /* gates straddling the wrap */
                if (hook_voices[i].state == HOOK_V_ON && hook_voices[i].off_tick >= HOOK_LOOP_TICKS)
                    hook_voices[i].off_tick -= HOOK_LOOP_TICKS;
            dx7_wrap_off(HOOK_LOOP_TICKS);   /* v22: the FM pool's gates too */
        }
        if (hook_sel != HOOK_OFF) {
            int bar = (int)(hook_pos / (float)HOOK_BAR_TICKS) + 1;
            if (bar != hook_bar) {
                hook_bar = bar;
                logmsg("hook: %s loop %d bar %d\n", hook_name(hook_sel), hook_loop + 1, hook_bar);
            }
        }
    }
}

/* --- navigation: HOOKS sits one SELECT step past VIS (GLOBAL -> VIS
 * -> HOOKS -> CALIB -> MACRO -> DICE -> GENRE -> CONTROLS, the last
 * two v24/v29d). SELECT right from VIS opens HOOKS, right from
 * HOOKS opens CALIB, right from CALIB opens MACRO, right from MACRO
 * opens DICE, right from DICE goes to GENRE (part 3, via
 * dice_select_enc), right from GENRE opens CONTROLS (v29d);
 * SELECT left goes back one step. v29d: the cycle WRAPS — right
 * from CONTROLS jumps back to MAIN and left from MAIN jumps to
 * CONTROLS, so the pages loop round instead of stopping at the
 * ends — and any firmware page change closes the open host page
 * (hooks_poll / calib_poll / macro_poll / dice_poll / genre_poll, after every
 * app_frame). Leaving HOOKS no longer stops the hook (v26): the hook
 * is a track now, like the MACRO track — it keeps playing when its
 * page closes, and stops only on OFF, a deselect, or the HOOK track's
 * K4 mute. Leaving GENRE does not un-apply the genre.
 * genre_open/genre_close are defined in part_genre.c (spliced in
 * after part_hooks.c); genre_active is declared in the assembled
 * host's forward-decl block. --- */
static void genre_open(void);
static void genre_close(void);
/* max2: the TESSERACT page (part_tess.c, below) */
static int tess_active;
static void tess_open(void);
static int tess_select_enc(int d);
/* wf11: the OSCILLOSCOPE page (part_scope.c, below) */
static int scope_active;
static void scope_open(void);
static int scope_select_enc(int d);
static int hooks_active = 0;   /* also tentatively declared before render_frame(); max2frames: never set now — the HOOKS page is gone, the flag remains for the parts that test it (they all read 0, as on any other page) */
/* v29d: set by the MAIN -> CONTROLS wrap; hooks_poll opens CONTROLS
 * once the injected SELECT turns have landed the firmware on
 * GLOBAL (controls_open records the page it opens from, so it must
 * not run before the app_frame that consumes the turns). */
static int wrap_pending_controls;
static int hostpage_select_enc(int d)
{
    if (controls_active) {
        /* v29d: CONTROLS is the last page of the cycle. Left goes
         * back a step (wf11: to OSCILLOSCOPE, the page before it);
         * right WRAPS round to MAIN — the injected turns run the
         * firmware backwards to MAIN in one frame (page_go
         * clamps at MAIN, which is the target). */
        if (d < 0) {
            controls_close();
            breaks_open();
            live_dirty = 1;
        } else if (d > 0) {
            controls_close();
            panel_enc(E_SELECT, -(r36s_page_count() - 1));
            live_dirty = 1;
            logmsg("nav: CONTROLS page off (wraps round to MAIN)\n");
        }
        return 1;
    }
    if (dice_active) return dice_select_enc(d);   /* v24-p1 */
    if (macro_active) return macro_select_enc(d);   /* v24-p1 */
    if (tess_active) return tess_select_enc(d);   /* max2: TESSERACT */
    if (scope_active) return scope_select_enc(d);   /* wf11: OSCILLOSCOPE */
    if (breaks_active) return breaks_select_enc(d);   /* wf13: BREAKS */
    if (genre_active) {
        if (d < 0) {
            genre_close();
            dice_open();
            live_dirty = 1;
        } else if (d > 0) {
            /* v29d: right from GENRE opened CONTROLS; max2: the
             * TESSERACT sits between them now. */
            genre_close();
            tess_open();
            live_dirty = 1;
        }
        return 1;
    }
    if (calib_active) {
        if (d < 0) {
            /* max2frames: left from CALIB goes back to VIS — the
             * HOOKS page that sat between them is gone. */
            calib_close();
            vis_active = 1;
            live_dirty = 1;
            logmsg("hooks: CALIB page off (back to VIS)\n");
        } else if (d > 0) {
            /* v24-p1: right from CALIB opens MACRO (one SELECT
             * past CALIB; CALIB stays at 19 D-pad rights from a
             * fresh launch, MACRO is 20, DICE 21, GENRE 22). */
            calib_close();
            macro_open();
            live_dirty = 1;
        }
        return 1;   /* consumed: CALIB handles both directions now */
    }
    if (vis_active) {
        if (d > 0) {
            int held = 0;
            r36s_expect("held", &held);
            if (held) return 0;
            /* max2frames: right from VIS opens CALIB — the HOOKS
             * page that sat between them is gone. */
            vis_active = 0;
            calib_open();
            live_dirty = 1;
            logmsg("hooks: CALIB page on (SELECT right past VIS)\n");
            return 1;
        }
        return vis_select_enc(d);   /* left from VIS: VIS closes itself */
    }
    /* v29d: left from MAIN wraps round to CONTROLS, the last page
     * of the cycle: inject the turns that carry the firmware to
     * GLOBAL (page_go lands exactly there) and let hooks_poll open
     * CONTROLS once it has landed. During the logo hold the turn
     * belongs to the firmware, as in vis_select_enc. */
    if (d < 0 && r36s_page_now() == 0) {
        int held = 0;
        r36s_expect("held", &held);
        if (!held) {
            panel_enc(E_SELECT, r36s_page_count() - 1);
            wrap_pending_controls = 1;
            live_dirty = 1;
            logmsg("nav: MAIN wraps round to CONTROLS\n");
            return 1;
        }
    }
    return vis_select_enc(d);
}
static void hooks_poll(void)
{
    /* v29d: complete the MAIN -> CONTROLS wrap (see
     * wrap_pending_controls above): the app_frame just run consumed
     * the injected turns, so the firmware is on GLOBAL now. */
    if (wrap_pending_controls) {
        wrap_pending_controls = 0;
        if (r36s_page_now() == r36s_page_count() - 1) controls_open();
    }
    /* max2frames: hooks_poll's old second half watched the
     * HOOKS page's firmware page; the page is gone, and the
     * wrap completion above is the function's whole job now. */
}
/* --- v29d: the page-cycle position. The SELECT cycle is a loop of
 * 24: the 17 firmware pages first (MAIN = 0 .. GLOBAL = 16 — the
 * index IS the firmware page), then the host pages in cycle order:
 * VIS 17, HOOKS 18, CALIB 19, MACRO 20, DICE 21, GENRE 22,
 * CONTROLS 23. The number counts SELECT rights from MAIN — the way
 * the pages are actually reached — and shows as "n/24" next to the
 * page name: in the host pages' title rows (page_pos_text) and, on
 * firmware pages, in the live panel (page_pos_draw, called from
 * render_frame).
 * max2: the loop was 25 — the TESSERACT sits between GENRE and
 * CONTROLS. max2frames: the loop is 24 — the HOOKS page is out
 * (VIS 17, CALIB 18, MACRO 19, DICE 20, GENRE 21, TESSERACT 22,
 * CONTROLS 23), and the indicator reads "n/24". --- */
static int page_cycle_index(void)
{
    if (controls_active) return 25;
    if (breaks_active) return 24;
    if (scope_active) return 23;
    if (tess_active) return 22;
    if (genre_active) return 21;
    if (dice_active) return 20;
    if (macro_active) return 19;
    if (calib_active) return 18;
    if (vis_active) return 17;
    return r36s_page_now();
}
static int page_cycle_total(void) { return r36s_page_count() + 9; }   /* wf11: +1 for OSCILLOSCOPE (the loop is 25); wf13: +1 for BREAKS (the loop is 26) */
static const char *page_pos_text(void)
{
    static char b[16];
    snprintf(b, sizeof b, "%d/%d", page_cycle_index(), page_cycle_total());
    return b;
}
/* the firmware-page form: "<PAGE NAME> n/24" for the live panel. */
static void page_pos_draw(int x, int y, int sc)
{
    char buf[40];
    snprintf(buf, sizeof buf, "%s %s", r36s_page_name(), page_pos_text());
    ftext(x, y, sc, C_DIMT, buf);
}
/* D-pad U/D on the HOOKS page cycles the hook; anywhere else it
 * still drives the PRESET encoder. Returns 1 when consumed. */
static int hooks_cycle_enc(int d)
{
    if (!hooks_active) return 0;
    hook_select((hook_sel + d + HOOK_N) % HOOK_N);
    hooks_rotate_auto = 0;   /* v18: a manual pick is not a rotation pick */
    live_dirty = 1;
    return 1;
}
/* v22: L1/R1 on the HOOKS page cycle the hook VOICE (LUSH / DX9.*);
 * anywhere else they still drive the ALGO encoder. Returns 1 when
 * consumed. Wraps: past DX9.14 comes LUSH again. */
static int hooks_voice_enc(int d)
{
    if (!hooks_active) return 0;
    int v = hook_dx7_voice + d;
    if (v < 0) v = HOOK_DX7_NVOICES - 1;
    if (v >= HOOK_DX7_NVOICES) v = 0;
    hook_dx7_set(v);
    return 1;
}
/* v35: L1/R1 on the MIX page with the HOOK strip selected cycle
 * the hook VOICE too — the same control the HOOKS page gives
 * them. The HOOK strip is not a firmware part, so the ALGO
 * encoder dead-ended there (the app answers "no algo": Ian hit
 * the dead buttons on the device, 2026-12-09). The host knows
 * the strip is selected through r36s_expect("mix_hook").
 * Returns 1 when consumed. */
static int mix_hook_voice_enc(int d)
{
    int mh = 0;
    if (hooks_active) return 0;   /* the HOOKS page's own handler ran first */
    r36s_expect("mix_hook", &mh);
    if (!mh) return 0;
    int v = hook_dx7_voice + d;
    if (v < 0) v = HOOK_DX7_NVOICES - 1;
    if (v >= HOOK_DX7_NVOICES) v = 0;
    hook_dx7_set(v);
    logmsg("mix: HOOK strip — L1/R1 cycled the hook voice to %s\n", hook_dx7_names[v]);
    return 1;
}
/* v26: the selected hook's name, for the status lines off the HOOKS
 * page — the firmware live panel and the host pages' info blocks.
 * Draws nothing when no hook is selected (silence is the state).
 * maxw caps the text's pixel width (0 = no limit) — the live panel's
 * column is narrow, so a long name truncates there and reads whole
 * on the wider host pages. The "HOOK " prefix and the " MUTED"
 * suffix, when muted, are never cut — only the name shortens. */
static void hook_status_draw(int x, int y, int sc, int maxw)
{
    if (hook_sel == HOOK_OFF) return;
    char nm2[32], buf[48];
    int muted = ps_hook_mute_now();
    snprintf(nm2, sizeof nm2, "%s", hook_name(hook_sel));
    if (maxw > 0) {
        char probe[48];
        while (strlen(nm2) > 1) {
            if (muted) snprintf(probe, sizeof probe, "HOOK %s MUTED", nm2);
            else snprintf(probe, sizeof probe, "HOOK %s", nm2);
            if (ftext_w(probe, sc) <= maxw) break;
            nm2[strlen(nm2) - 1] = 0;
        }
    }
    if (muted)
        snprintf(buf, sizeof buf, "HOOK %s MUTED", nm2);
    else
        snprintf(buf, sizeof buf, "HOOK %s", nm2);
    ftext(x, y, sc, muted ? C_DIMT : C_TEXT, buf);
}

/* --- max2frames: THE HOOKS PAGE IS GONE (Amendment 1, the
 * designer's word 2026-12-14). The page — its list, its ROTATE
 * readout, its render — is removed from the ring entirely
 * (24 pages now, not 25). Everything the page FRONTED stays:
 * the hook synth, the scheduler, key-following, ROTATE itself
 * and the MIX page's HOOK strip (level / voice / mute) are all
 * untouched below and above this note. What the removal means,
 * plainly: hook SELECTION and the ROTATE toggle had their only
 * on-device home on this page, and this build gives them no
 * replacement home — a hook is chosen by the script/headless
 * route or by ROTATE's chapter picks, and its level, voice and
 * mute are still worked from the MIX strip. --- */
