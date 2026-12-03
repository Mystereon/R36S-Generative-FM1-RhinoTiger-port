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
 * action "hook:NAME" selects it for the qemu proof.
 *
 * COST — a few note events per 256-frame block, at most 8 voices
 * (the hooks peak at 3 simultaneous pitched notes), each a table
 * lookup per sample. The drift logs prove it (see README).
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
#define HOOK_VOICE_LEVEL 0.18f      /* per-voice peak (velocity 80) */
#define HOOK_MAXVOICE 8

/* --- the synth: sine + second harmonic, attack/sustain/release. --- */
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
    float phase, step;  /* oscillator */
    float env;          /* current envelope 0..1 */
    float peak;         /* velocity-scaled peak level */
    float pan;          /* -1..1 */
} hook_voice_t;
static hook_voice_t hook_voices[HOOK_MAXVOICE];
#define HOOK_ATK_SAMPS 353u    /* 8 ms attack */
#define HOOK_REL_SAMPS 5292u   /* 120 ms release */
#define HOOK_SUSTAIN 0.65f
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
    v->step = 440.0f * powf(2.0f, ((float)note - 69.0f) / 12.0f) / 44100.0f;
    v->env = 0.0f;
    v->peak = HOOK_VOICE_LEVEL * (float)(vel < 1 ? 1 : vel > 127 ? 127 : vel) / 80.0f;
    v->pan = (float)(((note * 7) % 5) - 2) * 0.12f;
}
static void hook_voice_release(int note)
{
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state == HOOK_V_ON && hook_voices[i].note == note)
            hook_voices[i].state = HOOK_V_REL;
}
static void hook_all_release(void)
{
    for (int i = 0; i < HOOK_MAXVOICE; i++)
        if (hook_voices[i].state == HOOK_V_ON) hook_voices[i].state = HOOK_V_REL;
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
    hook_reset_pos();
    if (sel == HOOK_OFF)
        logmsg("hook: OFF (all notes off)\n");
    else
        logmsg("hook: selected %s (looping, full speed, 8 bars = 8 engine bars)\n", hook_name(sel));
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
        if (!hook_voices_active()) return;
    } else if (hook_sel == HOOK_OFF && !hook_voices_active()) {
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
                /* attack 8 ms, then decay to the sustain level. */
                if (v->env < 1.0f) {
                    v->env += 1.0f / (float)HOOK_ATK_SAMPS;
                    if (v->env > 1.0f) v->env = 1.0f;
                } else if (v->env > HOOK_SUSTAIN) {
                    v->env -= (1.0f - HOOK_SUSTAIN) / (0.30f * 44100.0f);
                    if (v->env < HOOK_SUSTAIN) v->env = HOOK_SUSTAIN;
                }
            } else {   /* releasing: 120 ms to silence, then free. */
                v->env -= 1.0f / (float)HOOK_REL_SAMPS;
                if (v->env <= 0.0f) { v->env = 0.0f; v->state = HOOK_V_FREE; continue; }
            }
            float s1 = hook_sine(v->phase);
            float s2 = hook_sine(v->phase * 2.0f);
            v->phase += v->step;
            if (v->phase >= 1.0f) v->phase -= 1.0f;
            float sig = (s1 + 0.4f * s2) * v->env * v->peak;
            l += sig * (1.0f - (v->pan > 0.0f ? v->pan : 0.0f));
            r += sig * (1.0f - (v->pan < 0.0f ? -v->pan : 0.0f));
        }
        int32_t sl = (int32_t)pcm[2 * s] + (int32_t)(l * 32767.0f);
        int32_t sr = (int32_t)pcm[2 * s + 1] + (int32_t)(r * 32767.0f);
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
 * -> HOOKS). SELECT right from VIS opens it, SELECT left goes back
 * to VIS, right at the end does nothing, and any firmware page
 * change closes it (hooks_poll, after every app_frame). Leaving the
 * page stops the hook (hook_select(OFF)) — the hook plays only
 * while the HOOKS page is open. --- */
static int hooks_active = 0;   /* also tentatively declared before render_frame() */
static int hooks_enter_page;
static int hostpage_select_enc(int d)
{
    if (hooks_active) {
        if (d < 0) {
            hooks_active = 0;
            vis_active = 1;
            hook_select(HOOK_OFF);
            live_dirty = 1;
            logmsg("hooks: HOOKS page off (back to VIS)\n");
        }
        return 1;   /* at the end of the cycle: right does nothing */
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
    live_dirty = 1;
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
    /* status: what is playing now. */
    {
        char st[96];
        if (hook_sel == HOOK_OFF)
            snprintf(st, sizeof st, "OFF — generative only");
        else
            snprintf(st, sizeof st, "%s — %s, looping, loop %d bar %d",
                     hook_name(hook_sel), hook_artist(hook_sel), hook_loop + 1, hook_bar);
        ftext(8, 336, 2, C_TEXT, st);
    }
    /* info block: BPM, AUTO PLAY, selected knob (red, as v13). */
    {
        char buf[32];
        int au_on = 0;
        r36s_expect("autoplay", &au_on);
        snprintf(buf, sizeof buf, "%d BPM", ps_bpm());
        ftext(8, 372, 2, C_TEXT, buf);
        ftext(8, 392, 2, au_on ? C_LATCH : 0xF800u, au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF");
        {
            const char *kname = r36s_knob_name(knob_sel);
            char kb[16];
            snprintf(kb, sizeof kb, "KNOB K%d ", knob_sel + 1);
            ftext(8, 412, 2, C_DIMT, kb);
            if (kname && kname[0])
                ftext(8 + ftext_w(kb, 2), 412, 2, 0xF800u, kname);
        }
        ftext(8, 448, 1, C_DIMT, "D-PAD U/D SELECT HOOK   D-PAD L/R PAGE   R3 ECHO");
    }
}
