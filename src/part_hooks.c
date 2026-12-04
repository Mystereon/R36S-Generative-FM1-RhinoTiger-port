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
 * gone: hook ticks now map 1:1 onto the engine's 136 BPM grid, so
 * the 8-bar hook spans 8 engine bars. In ticks: the engine has 24
 * ticks per beat, the hook 480 per quarter, so one engine beat is
 * 480 hook-ticks and one engine tick is 20 hook-ticks. Fast motifs
 * (Thunderstruck's 16ths, Chop Suey's chugs) play fast — at their
 * real speed; nothing is slowed down. The scheduler is driven by
 * rendered frames (not wall time), so the hook stays locked to the
 * engine's audible output: it advances HOOK_TICKS_PER_FRAME per
 * rendered frame, only while the engine is playing (ps_playing);
 * pausing releases the voices instead of cutting them.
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
 * below — see hooks/README.md for the format. 24 hooks in total
 * (FLIM + HELIOSPHAN + 22), so the page is a scrollable list.
 *
 * THE PAGE — HOOKS is a host-owned page in the SELECT cycle, one
 * step past VIS (GLOBAL -> VIS -> HOOKS, following the VIS pattern
 * in part_vis.c): SELECT right from VIS opens it, SELECT left goes
 * back to VIS, any firmware page change (R3 to ECHO, ...) closes
 * it. D-pad U/D on the page cycles the hook OFF -> FLIM ->
 * HELIOSPHAN -> ... -> THUNDERSTRUCK -> OFF (D-pad U/D anywhere
 * else still drives the PRESET encoder). With 24 hooks the page is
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
 * to it; a ROTATE toggle on the HOOKS page (default ON, A toggles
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
       HOOK_BACK_IN_BLACK, HOOK_THUNDERSTRUCK, HOOK_N };
typedef struct {
    const char *name;     /* page + script name */
    const char *artist;   /* page detail line */
    const artist_seed_event_t *ev;
    int n;
} hook_def_t;
#define HOOK_ROW(nm, art, arr) { nm, art, arr, (int)(sizeof arr / sizeof arr[0]) }
static const hook_def_t hook_defs[HOOK_N] = {
    { "OFF", "", NULL, 0 },
    HOOK_ROW("FLIM", "Aphex Twin", flim_core),
    HOOK_ROW("HELIOSPHAN", "Aphex Twin", heliosphan_core),
    HOOK_ROW("ASSASSIN", "Muse", assassin_core),
    HOOK_ROW("SUPREMACY", "Muse", supremacy_core),
    HOOK_ROW("UPRISING", "Muse", uprising_core),
    HOOK_ROW("SUPERMASSIVE", "Muse", supermassive_core),
    HOOK_ROW("CLOSE TO ME", "The Cure", close_to_me_core),
    HOOK_ROW("FRIDAY", "The Cure", friday_core),
    HOOK_ROW("ALONE WITH YOU", "Deadmau5", alone_with_you_core),
    HOOK_ROW("EVERYTHING YOU ARE", "Deadmau5", everything_you_are_core),
    HOOK_ROW("STROBE", "Deadmau5", strobe_core),
    HOOK_ROW("SUMMER", "Mogwai", summer_core),
    HOOK_ROW("TWO RIGHTS", "Mogwai", two_rights_core),
    HOOK_ROW("AVRIL 14TH", "Aphex Twin", avril_14th_core),
    HOOK_ROW("1979", "Smashing Pumpkins", nineteen_seventy_nine_core),
    HOOK_ROW("TONIGHT TONIGHT", "Smashing Pumpkins", tonight_tonight_core),
    HOOK_ROW("CHOP SUEY!", "System of a Down", chop_suey_core),
    HOOK_ROW("TOXICITY", "System of a Down", toxicity_core),
    HOOK_ROW("KILLING IN THE NAME", "Rage Against the Machine", killing_in_the_name_core),
    HOOK_ROW("BULLS ON PARADE", "Rage Against the Machine", bulls_on_parade_core),
    HOOK_ROW("SHE SELLS SANCTUARY", "The Cult", she_sells_sanctuary_core),
    HOOK_ROW("FIRE WOMAN", "The Cult", fire_woman_core),
    HOOK_ROW("BACK IN BLACK", "AC/DC", back_in_black_core),
    HOOK_ROW("THUNDERSTRUCK", "AC/DC", thunderstruck_core),
};
static const char *hook_name(int h) { return hook_defs[h].name; }
static const char *hook_artist(int h) { return hook_defs[h].artist; }
/* pitched (non-drum) events in a hook — what the page shows. */
static int hook_pitched_count(int h)
{
    /* v17: 25 rows — the old `{ -1, -1, -1 }` initializer only
     * covered the first three and left the rest at 0 (which reads
     * as "already computed, zero pitched"). Initialise lazily. */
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

/* --- full speed (v17): one engine beat (136 BPM) is 480 hook-ticks. --- */
#define HOOK_PPQ 480u
#define HOOK_LOOP_TICKS 15360u      /* 8 bars * 4 quarters * 480 */
#define HOOK_BAR_TICKS 1920u        /* one bar of the hook */
#define HOOK_TICKS_PER_FRAME (480.0f * 136.0f / (44100.0f * 60.0f))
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
#define HOOK_HARM2 0.08f       /* 2nd harmonic level (was 0.40) — flute-pure */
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
    *out_l = in_l * 0.5f + xl * 0.5f;
    *out_r = in_r * 0.5f + xr * 0.5f;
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
    hook_all_release();
    hook_phaser_reset();
    logmsg("hook: VOICE %s\n", hook_dx7_names[v]);
    live_dirty = 1;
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
#define HOOKS_ROWS_VISIBLE 8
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
static void hook_select(int sel)
{
    if (sel < 0 || sel >= HOOK_N) return;
    if (sel == hook_sel) return;
    hook_sel = sel;
    hooks_scroll_to_sel();
    hook_all_release();   /* the old hook's notes end cleanly, never hang */
    hook_phaser_reset();  /* v18: no phaser tail into the next hook */
    hook_reset_pos();
    if (sel == HOOK_OFF)
        logmsg("hook: OFF (all notes off)\n");
    else
        logmsg("hook: selected %s (looping, full speed, 8 bars = 8 engine bars)\n", hook_name(sel));
}
/* --- rotation (v18): when AUTO PLAY is running and the engine moves
 * to a new chapter, the host picks a random hook from the 24 and
 * switches to it. The pool is the 24 hooks (OFF is never picked —
 * every chapter gets a hook); the same hook is never picked twice
 * in a row; the order varies between runs (the RNG is seeded from
 * wall time + pid + the chapter count — the AUTO PLAY seed is not
 * exposed to the host, and time+pid already varies every run). A
 * ROTATE toggle on the HOOKS page (default ON, A toggles it)
 * controls it: when ROTATE is OFF, manual selection works exactly
 * as in v17; when AUTO PLAY is off, rotation does nothing. A manual
 * pick while ROTATE is on plays until the next chapter change (it
 * does not turn ROTATE off). Rotation only acts while the HOOKS page
 * is open — the hook only sounds on the HOOKS page, and a pick made
 * while the user is on another page would start a hook behind their
 * back. The chapter is the engine's AUTO PLAY chapter (au.cur, via
 * r36s_expect "chapter"); hooks_rotate_poll() is called next to
 * hooks_poll() in both main loops, and hook_select() switches the
 * hook cleanly (old voices released, phaser reset) at the boundary. */
static int hooks_rotate = 1;            /* ROTATE toggle, default ON */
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
    if (!hooks_active) { hooks_last_chapter = -1; return; }   /* page closed: re-arm */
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
        if (!hook_voices_active() && !dx7_active()) return;
    } else if (hook_sel == HOOK_OFF && !hook_voices_active() && !dx7_active()) {
        return;
    }
    /* events in this block's span, with sample offsets. Note-ons come
     * from the cursor (the arrays are in tick order); note-offs from
     * the sounding voices' gate ends. At most a handful per block. */
    typedef struct { int at; int note; int vel; uint32_t off; int on; } lev_t;
    lev_t evs[16];
    int nev = 0;
    float span = (float)frames * HOOK_TICKS_PER_FRAME;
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
            int at = (int)(((float)e->tick - hook_pos) / HOOK_TICKS_PER_FRAME + 0.5f);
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
            int at = (int)(((float)v->off_tick - hook_pos) / HOOK_TICKS_PER_FRAME + 0.5f);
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
         * no DX7 voice is sounding this adds nothing. */
        float dl = 0.0f, dr = 0.0f;
        dx7_render(&dl, &dr);
        int32_t sl = (int32_t)pcm[2 * s] + (int32_t)((pl + dl) * 32767.0f);
        int32_t sr = (int32_t)pcm[2 * s + 1] + (int32_t)((pr + dr) * 32767.0f);
        if (sl > 32767) sl = 32767; else if (sl < -32768) sl = -32768;
        if (sr > 32767) sr = 32767; else if (sr < -32768) sr = -32768;
        pcm[2 * s] = (int16_t)sl;
        pcm[2 * s + 1] = (int16_t)sr;
    }
    while (ei < nev) {   /* events at the block's last sample, applied late */
        if (evs[ei].on) hook_voice_start(evs[ei].note, evs[ei].vel, evs[ei].off);
        else hook_voice_release(evs[ei].note);
        ei++;
    }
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
 * -> HOOKS -> CALIB, v19). SELECT right from VIS opens HOOKS,
 * right from HOOKS opens CALIB, SELECT left goes back one step,
 * right at the end does nothing, and any firmware page change
 * closes the open host page (hooks_poll / calib_poll, after every
 * app_frame). Leaving HOOKS stops the hook (hook_select(OFF)) —
 * the hook plays only while the HOOKS page is open. --- */
static int hooks_active = 0;   /* also tentatively declared before render_frame() */
static int hooks_enter_page;
static int hostpage_select_enc(int d)
{
    if (calib_active) {
        if (d < 0) {
            calib_close();
            hooks_active = 1;
            hooks_enter_page = r36s_page_now();
            live_dirty = 1;
            logmsg("hooks: CALIB page off (back to HOOKS)\n");
        }
        return 1;   /* at the end of the cycle: right does nothing */
    }
    if (hooks_active) {
        if (d < 0) {
            hooks_active = 0;
            vis_active = 1;
            hook_select(HOOK_OFF);
            live_dirty = 1;
            logmsg("hooks: HOOKS page off (back to VIS)\n");
        } else if (d > 0) {
            hooks_active = 0;
            calib_open();
            live_dirty = 1;
        }
        return 1;
    }
    if (vis_active) {
        if (d > 0) {
            int held = 0;
            r36s_expect("held", &held);
            if (held) return 0;
            vis_active = 0;
            hooks_active = 1;
            hooks_enter_page = r36s_page_now();
            live_dirty = 1;
            logmsg("hooks: HOOKS page on (SELECT right past VIS)\n");
            return 1;
        }
        return vis_select_enc(d);   /* left from VIS: VIS closes itself */
    }
    return vis_select_enc(d);
}
static void hooks_poll(void)
{
    if (!hooks_active) return;
    if (r36s_page_now() != hooks_enter_page) {
        hooks_active = 0;
        hook_select(HOOK_OFF);
        live_dirty = 1;
        logmsg("hooks: HOOKS page off (firmware page changed to %s)\n", r36s_page_name());
    }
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
/* --- the page itself: a scrollable list of the 24 hooks (OFF at the
 * top), the selected one in red, the loop status, and the shared
 * chrome (world, BPM, AUTO PLAY, selected knob in red — v13's
 * knob-select works here too: the left stick drives the selected
 * knob on HOOKS whatever the GRID/MACRO mode is, like VIS). --- */
static void render_hooks(void)
{
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    ftext(8, 6, 2, C_TEXT, "HOOKS");
    {
        const char *w = ps_world_name(ps_world_now());
        int x = 8 + ftext_w("HOOKS", 2) + 16;
        for (int i = 0; w[i]; i++, x += 8)
            ftext(x, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
    }
    {
        char beat[24];
        snprintf(beat, sizeof beat, "BEAT %u", (unsigned)(r36s_beat_tick() / 24u));
        ftext(640 - 8 - ftext_w(beat, 2), 6, 2, C_DIMT, beat);
    }
    ftext(8, 44, 1, C_DIMT, "REAL MUSIC OVER THE GENERATIVE BACKING — FULL SPEED, LOOPS WHILE SELECTED");
    /* the window readout, top right of the subtitle line. */
    {
        char rows[32];
        int lo = hooks_scroll + 1;
        int hi = hooks_scroll + HOOKS_ROWS_VISIBLE;
        if (hi > HOOK_N) hi = HOOK_N;
        snprintf(rows, sizeof rows, "ROWS %d-%d OF %d", lo, hi, HOOK_N);
        ftext(640 - 8 - ftext_w(rows, 1), 44, 1, C_DIMT, rows);
    }
    /* the visible rows: 8 rows, 34 px each, from y 60. Name (size 2)
     * on the first line, artist + detail (size 1) below it. */
    for (int i = 0; i < HOOKS_ROWS_VISIBLE; i++) {
        int h = hooks_scroll + i;
        if (h >= HOOK_N) break;
        int y = 60 + i * 34;
        int sel = (h == hook_sel);
        if (sel) ftext(8, y, 2, 0xF800u, ">");
        ftext(32, y, 2, sel ? 0xF800u : C_DIMT, hook_name(h));
        if (h > 0) {
            char det[64];
            snprintf(det, sizeof det, "%s — %d pitched notes, 8 bars, full speed",
                     hook_artist(h), hook_pitched_count(h));
            ftext(32, y + 20, 1, C_DIMT, det);
        } else {
            ftext(32, y + 20, 1, C_DIMT, "generative only");
        }
    }
    /* scroll markers at the right edge: ^ when more above, v when
     * more below (the ROWS readout above says the same thing). */
    if (hooks_scroll > 0)
        ftext(624, 60, 2, C_DIMT, "^");
    if (hooks_scroll + HOOKS_ROWS_VISIBLE < HOOK_N)
        ftext(624, 60 + (HOOKS_ROWS_VISIBLE - 1) * 34, 2, C_DIMT, "v");
    /* status: what is playing now, and with which voice (v22). */
    {
        char st[112];
        if (hook_sel == HOOK_OFF)
            snprintf(st, sizeof st, "OFF — generative only — VOICE %s", hook_dx7_names[hook_dx7_voice]);
        else
            snprintf(st, sizeof st, "%s — %s, looping, loop %d bar %d — VOICE %s",
                     hook_name(hook_sel), hook_artist(hook_sel), hook_loop + 1, hook_bar,
                     hook_dx7_names[hook_dx7_voice]);
        ftext(8, 336, 2, C_TEXT, st);
    }
    /* v18: ROTATE state — the toggle (A) and whether the current hook
     * was picked by rotation, so the user can always see what is
     * playing and why. */
    {
        char rb[64];
        snprintf(rb, sizeof rb, "ROTATE %s%s", hooks_rotate ? "ON" : "OFF",
                 (hooks_rotate && hooks_rotate_auto) ? " — this hook picked by rotation" : "");
        ftext(8, 352, 2, hooks_rotate ? C_LATCH : C_DIMT, rb);
    }
    /* info block: BPM, AUTO PLAY, selected knob (red, as v13). */
    {
        char buf[32];
        int au_on = 0;
        r36s_expect("autoplay", &au_on);
        snprintf(buf, sizeof buf, "%d BPM", ps_bpm());
        ftext(8, 372, 2, C_TEXT, buf);
        /* v18: battery, right of the BPM (nothing when there is no
         * battery node — qemu, or a powered device). */
        /* v20: play/pause state indicator, right of the battery. */
        {
            char bb[20];
            int px = 8 + ftext_w(buf, 2) + 16;
            battery_text(bb, sizeof bb);
            if (bb[0]) { ftext(px, 372, 2, C_TEXT, bb); px += ftext_w(bb, 2) + 16; }
            play_ind_draw(px, 372, 2);
        }
        ftext(8, 392, 2, au_on ? C_LATCH : 0xF800u, au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF");
        {
            const char *kname = r36s_knob_name(knob_sel);
            char kb[16];
            snprintf(kb, sizeof kb, "KNOB K%d ", knob_sel + 1);
            ftext(8, 412, 2, C_DIMT, kb);
            if (kname && kname[0])
                ftext(8 + ftext_w(kb, 2), 412, 2, 0xF800u, kname);
        }
        ftext(8, 448, 1, C_DIMT, "D-PAD U/D SELECT HOOK   A ROTATE   L1/R1 VOICE   D-PAD L/R PAGE   R3 ECHO");
    }
}
