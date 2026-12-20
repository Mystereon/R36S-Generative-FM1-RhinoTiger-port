/* --- DX7 voices (v22, part 3): the six alive voices from the
 * Richard_DX9 SysEx bank, parsed from the 32-voice bulk dump
 * (header F0 43 00 09 20 00, checksum verified). The .syx file
 * itself is personal material and is NOT in the repo; only the
 * parsed parameters below are stored, as the hook arrays are.
 * Format: packed VMEM (128 bytes/voice, Dexed unpackProgram).
 *   op: R1-4/L1-4 = the DX7 4-rate/4-level envelope; out =
 *   operator output level 0-99; coarse = frequency ratio
 *   (0 = 0.5, else the integer ratio), fine = 0-99 cents sharp
 *   of the coarse ratio; det = detune -7..+7; ams = AM
 *   sensitivity 0-3. Ops are stored op1..op6 (the SysEx stores
 *   op6 first). All six use ratio mode (no fixed-frequency
 *   operators); pitch EG is flat (rates 99, levels 50) in all
 *   six, so there is no pitch envelope to implement. The
 *   algorithms are the DX7 panel numbers (SysEx byte + 1). */
typedef struct {
    int8_t r[4], l[4];  /* EG rates / levels, 0-99 */
    int8_t out;         /* operator output level, 0-99 */
    int8_t coarse;      /* 0-31 (0 = ratio 0.5) */
    int8_t fine;        /* 0-99 cents sharp of the ratio */
    int8_t det;         /* detune, -7..+7 (0 = in tune) */
    int8_t ams;         /* AM sensitivity, 0-3 */
} dx7_op_def_t;
typedef struct {
    const char *name;   /* SysEx voice name */
    int algo;           /* DX7 panel algorithm, 1-32 */
    int fb;             /* feedback, 0-7 */
    int transp;         /* transpose, semitones (0 or -12 here) */
    int lfo_spd, lfo_dly, lfo_pmd, lfo_amd, lfo_wave, lfo_pms;
    dx7_op_def_t op[6]; /* op[0] = op1 .. op[5] = op6 */
} dx7_voice_def_t;
static const dx7_voice_def_t dx7_voices[6] = {
    /* DX9.10: panel alg 5, fb 0, transp -12, LFO spd 33 dly 0 pmd 0 amd 99 wave 1 pms 0 */
    { "DX9.10", 5, 0, -12, 33, 0, 0, 99, 1, 0, {
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op1 */
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op2 */
        { {99,0,99,99}, {99,0,99,0}, 99, 0, 99, 0, 3 }, /* op3 */
        { {80,10,99,71}, {96,0,99,0}, 99, 0, 98, 0, 0 }, /* op4 */
        { {80,10,99,70}, {96,0,99,0}, 57, 2, 0, 0, 0 }, /* op5 */
        { {90,35,0,80}, {96,65,99,0}, 99, 31, 99, 0, 3 }, /* op6 */
    } },
    /* DX9.18: panel alg 5, fb 7, transp -12, LFO spd 0 dly 99 pmd 0 amd 99 wave 0 pms 0 */
    { "DX9.18", 5, 7, -12, 0, 99, 0, 99, 0, 0, {
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op1 */
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op2 */
        { {79,23,0,55}, {99,99,99,0}, 99, 1, 99, 0, 3 }, /* op3 */
        { {55,12,22,50}, {99,99,99,0}, 71, 1, 99, 0, 0 }, /* op4 */
        { {73,24,25,55}, {99,86,86,0}, 36, 31, 99, 0, 0 }, /* op5 */
        { {54,4,22,50}, {99,62,99,0}, 99, 0, 0, 0, 3 }, /* op6 */
    } },
    /* DX9.2: panel alg 22, fb 6, transp -12, LFO spd 0 dly 0 pmd 0 amd 0 wave 3 pms 0 */
    { "DX9.2", 22, 6, -12, 0, 0, 0, 0, 3, 0, {
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op1 */
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op2 */
        { {26,41,19,24}, {99,0,99,0}, 99, 3, 7, 0, 0 }, /* op3 */
        { {99,44,19,27}, {99,42,0,0}, 99, 0, 21, 0, 0 }, /* op4 */
        { {75,47,45,28}, {99,57,46,0}, 99, 2, 41, -4, 3 }, /* op5 */
        { {99,50,19,20}, {99,0,99,0}, 78, 1, 39, -1, 3 }, /* op6 */
    } },
    /* DX9.8: panel alg 5, fb 3, transp +0, LFO spd 29 dly 0 pmd 0 amd 0 wave 0 pms 0 */
    { "DX9.8", 5, 3, 0, 29, 0, 0, 0, 0, 0, {
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op1 */
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op2 */
        { {95,33,71,28}, {99,0,32,0}, 95, 1, 17, 7, 0 }, /* op3 */
        { {98,12,71,28}, {98,0,32,0}, 72, 3, 17, 3, 0 }, /* op4 */
        { {95,33,71,18}, {99,0,32,40}, 95, 1, 14, -5, 0 }, /* op5 */
        { {98,12,71,28}, {98,0,32,0}, 70, 3, 42, 7, 0 }, /* op6 */
    } },
    /* DX9.9: panel alg 5, fb 3, transp -12, LFO spd 29 dly 0 pmd 0 amd 0 wave 0 pms 0 */
    { "DX9.9", 5, 3, -12, 29, 0, 0, 0, 0, 0, {
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op1 */
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op2 */
        { {95,33,71,46}, {99,0,32,0}, 95, 2, 17, 7, 0 }, /* op3 */
        { {98,12,71,28}, {98,0,32,0}, 98, 3, 23, 3, 0 }, /* op4 */
        { {95,33,71,50}, {99,0,32,40}, 99, 2, 14, -5, 0 }, /* op5 */
        { {98,12,71,28}, {98,0,32,0}, 86, 1, 42, 7, 0 }, /* op6 */
    } },
    /* DX9.14: panel alg 14, fb 7, transp -12, LFO spd 99 dly 0 pmd 98 amd 90 wave 2 pms 7 */
    { "DX9.14", 14, 7, -12, 99, 0, 98, 90, 2, 7, {
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op1 */
        { {0,0,0,0}, {0,0,0,0}, 0, 0, 0, 0, 0 }, /* op2 */
        { {39,55,41,99}, {99,44,41,99}, 99, 0, 8, 0, 2 }, /* op3 */
        { {42,55,41,99}, {99,44,35,99}, 91, 0, 12, 0, 0 }, /* op4 */
        { {14,67,96,98}, {99,0,0,50}, 97, 1, 2, 1, 3 }, /* op5 */
        { {26,45,38,41}, {99,0,0,42}, 85, 6, 32, 1, 0 }, /* op6 */
    } },
};

/* --- the algorithms (v22): the three the adopted voices use, as the
 * msfa/Dexed bus flags (fm_core.cc, FmCore::algorithms) — columns
 * op6, op5, op4, op3, op2, op1. The flags say, per operator, which
 * bus it writes to (bus 1 / bus 2 / audio out), whether it adds
 * instead of replacing, which bus it takes modulation from, and
 * whether it is the feedback input/output. The render below is the
 * same bus model: ops run op6 first, the buses accumulate, the
 * carriers add to the audio out. Only these three algorithms are
 * implemented (the six voices use panel 5, 14 and 22); a voice
 * naming any other algorithm falls back to 5. --- */
#define DX7_OUT_BUS1 0x01
#define DX7_OUT_BUS2 0x02
#define DX7_OUT_ADD  0x04
#define DX7_IN_BUS1  0x10
#define DX7_IN_BUS2  0x20
#define DX7_FB_IN    0x40
#define DX7_FB_OUT   0x80
static const struct { int algo; uint8_t flags[6]; } dx7_algos[] = {
    /* 5: three pairs op6->op5, op4->op3, op2->op1; fb on op6. */
    { 5,  { 0xc1, 0x14, 0x01, 0x14, 0x01, 0x14 } },
    /* 14: (op6+op5)->op4->op3, op2->op1; fb on op6. */
    { 14, { 0xc1, 0x05, 0x11, 0x14, 0x01, 0x14 } },
    /* 22: op6->{op5,op4,op3}, op2->op1; fb on op6. */
    { 22, { 0xc1, 0x14, 0x14, 0x14, 0x01, 0x14 } },
};
static const uint8_t *dx7_algo_flags(int algo)
{
    for (int i = 0; i < (int)(sizeof dx7_algos / sizeof dx7_algos[0]); i++)
        if (dx7_algos[i].algo == algo) return dx7_algos[i].flags;
    return dx7_algos[0].flags;   /* unknown algorithm: fall back to 5 */
}

/* --- the voice: one sounding note. The FM core is the DX7's own
 * shape — six sine operators through the algorithm's bus routing,
 * each with its own 4-rate/4-level envelope — with the following
 * simplifications (stated here and in RELEASE-v22.md):
 *  * Levels are mapped exponentially (0.6 dB per level step) — the
 *    DX7's log-domain levels, approximated; the relative levels
 *    between operators (which set the FM brightness) are exact.
 *  * The EG rates map to exponential time constants (rate 99 =
 *    ~2 ms, rate 0 = ~11 s); the stage targets are the patch's
 *    L1-L4, approached exponentially. The release is additionally
 *    faded over 1.5 s so a voice always ends: DX9.14's op3/op4
 *    have release level L4 = 99, which on a real DX7 would drone
 *    at full level after release; here the fade ends it cleanly.
 *  * Keyboard level/rate scaling (breakpoint, depths, curves) is
 *    NOT implemented — every note sounds at the patch's programmed
 *    output level. (All six patches share breakpoint 15 with
 *    right-depth up to 99, so on a real DX7 the upper notes would
 *    be somewhat quieter; here they are not.)
 *  * The LFO is implemented (waveforms triangle/saw/square/sine;
 *    speed is an exponential 0.05-40 Hz map; delay fades it in;
 *    pitch mod depth = PMD * PMS/7 up to ~1 semitone, amp mod
 *    depth = AMD * AMS/3). Pitch EG is flat in all six voices, so
 *    there is no pitch envelope.
 *  * Fine frequency is 0-99 cents sharp of the coarse ratio; detune
 *    is +/-7 steps at ~1.5 cents each. All six voices use ratio
 *    mode (no fixed-frequency operators).
 *  * Modulation depth: the DX7 adds a modulator's output to the
 *    carrier's phase in the same 14-bit units as the phase, so a
 *    full-level modulator swings the phase by +/-0.5 cycle
 *    (+/-pi radians); that is the scaling used here. Feedback is
 *    the feedback operator's previous output fed back into its
 *    own phase, scaled by fb/7 * 0.5 cycle. --- */
#define DX7_MAXVOICE 8
#define DX7_LEVEL 0.07f        /* per-voice peak (velocity 80) — same as the lush voice */
/* v29: per-voice make-up gains (DX7_LEVEL per voice). The six
 * patches left the factory at very different levels (DX9.10 was
 * ~11 dB under LUSH in the full mix). Two-stage measurement
 * (RELEASE-v29.md has the tables): full-mix headless renders on
 * FLIM at the follow root (31) set the first pass and proved
 * DX9.14 at x1.52 sits exactly on LUSH; a standalone driver
 * playing the real FLIM pattern through this file's renderer
 * then equalised every voice's raw bus RMS to DX9.14's, which
 * is the table below. Applied to the note's peak in
 * dx7_note_on, so velocity behaviour is unchanged, just
 * scaled. Index order = dx7_voices[] order. */
static const float dx7_voice_gain[6] = {
    7.22f,   /* DX9.10 */
    2.22f,   /* DX9.18 */
    3.37f,   /* DX9.2 */
    4.52f,   /* DX9.8 */
    4.50f,   /* DX9.9 */
    1.52f,   /* DX9.14: the anchor (full-mix proof: level with LUSH) */
};
#define DX7_REL_FADE_S 1.5f    /* release fade (see the note above) */
#define DX7_SIN_N 1024
static float dx7_sin_tab[DX7_SIN_N];
static int dx7_sin_ready;
static float dx7_level_gain[100];   /* level 0-99 -> linear gain (0.6 dB/step) */
static int dx7_gain_ready;
static void dx7_tables_init(void)
{
    if (!dx7_sin_ready) {
        for (int i = 0; i < DX7_SIN_N; i++)
            dx7_sin_tab[i] = sinf(2.0f * (float)M_PI * (float)i / (float)DX7_SIN_N);
        dx7_sin_ready = 1;
    }
    if (!dx7_gain_ready) {
        for (int i = 0; i < 100; i++)
            dx7_level_gain[i] = powf(10.0f, ((float)i - 99.0f) * 0.03f);
        dx7_gain_ready = 1;
    }
}
static float dx7_sine(float cycles)   /* cycles, any range; linear interp */
{
    float p = cycles * (float)DX7_SIN_N;
    int i = (int)floorf(p);
    float f = p - (float)i;
    int i0 = i & (DX7_SIN_N - 1);
    int i1 = (i + 1) & (DX7_SIN_N - 1);
    float a = dx7_sin_tab[i0], b = dx7_sin_tab[i1];
    return a + (b - a) * f;
}
enum { DX7_V_FREE, DX7_V_ON, DX7_V_REL };
typedef struct {
    int state;
    int note;
    uint32_t off_tick;   /* hook tick the gate ends */
    const dx7_voice_def_t *def;
    float base_freq;     /* note Hz after transpose */
    float op_phase[6];   /* cycles 0..1 */
    float op_step[6];    /* cycles per sample (before LFO pitch mult) */
    float op_out_gain[6];/* output-level gain (fixed per voice) */
    float eg_k[6][4];    /* per-sample EG approach coefficient, per op/stage */
    int eg_stage[6];     /* 0,1,2,3 */
    float eg_level[6];   /* 0..99 */
    float fb_prev;       /* previous output of the feedback op */
    float fb_gain;       /* feedback phase scale, cycles (fb/7 * 0.5) */
    float lfo_phase;     /* 0..1 */
    float lfo_freq;      /* Hz */
    float lfo_time;      /* seconds since note-on */
    float lfo_dly_s;     /* delay (fade-in) seconds */
    float rel_time;      /* seconds since note-off */
    float peak;          /* velocity-scaled peak */
    float pan;           /* -1..1 */
} dx7_note_t;
static dx7_note_t dx7_notes[DX7_MAXVOICE];
static int dx7_active(void)
{
    int n = 0;
    for (int i = 0; i < DX7_MAXVOICE; i++)
        if (dx7_notes[i].state != DX7_V_FREE) n++;
    return n;
}
static float dx7_lfo_value(const dx7_note_t *n)
{
    float ph = n->lfo_phase;
    int w = n->def->lfo_wave;
    float v;
    switch (w) {
    case 1: v = 1.0f - 2.0f * ph; break;              /* saw down */
    case 2: v = 2.0f * ph - 1.0f; break;              /* saw up */
    case 3: v = ph < 0.5f ? 1.0f : -1.0f; break;      /* square */
    case 4: v = dx7_sine(ph); break;                  /* sine */
    case 5: v = 1.0f - 4.0f * fabsf(ph - 0.5f); break; /* sample&hold: triangle */
    default: v = ph < 0.5f ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph); break; /* triangle */
    }
    /* delay: fade the LFO in over lfo_dly_s after note-on. */
    float g = n->lfo_dly_s <= 0.0f ? 1.0f : n->lfo_time / n->lfo_dly_s;
    if (g > 1.0f) g = 1.0f;
    if (g < 0.0f) g = 0.0f;
    return v * g;
}
static void dx7_note_on(int voice_idx, int note, int vel, uint32_t off_tick)
{
    dx7_tables_init();
    if (voice_idx < 0 || voice_idx >= 6) return;
    int slot = -1;
    for (int i = 0; i < DX7_MAXVOICE; i++)
        if (dx7_notes[i].state == DX7_V_FREE) { slot = i; break; }
    if (slot < 0) {
        for (int i = 0; i < DX7_MAXVOICE; i++)
            if (dx7_notes[i].state == DX7_V_REL) { slot = i; break; }
        if (slot < 0) {
            float q = 2.0f;
            for (int i = 0; i < DX7_MAXVOICE; i++) {
                float m = 0.0f;
                for (int o = 0; o < 6; o++) if (dx7_notes[i].eg_level[o] > m) m = dx7_notes[i].eg_level[o];
                if (m < q) { q = m; slot = i; }
            }
        }
    }
    dx7_note_t *n = &dx7_notes[slot];
    const dx7_voice_def_t *def = &dx7_voices[voice_idx];
    n->state = DX7_V_ON;
    n->note = note;
    n->off_tick = off_tick;
    n->def = def;
    n->base_freq = 440.0f * powf(2.0f, ((float)(note + def->transp) - 69.0f) / 12.0f);
    n->fb_prev = 0.0f;
    n->fb_gain = (float)def->fb / 7.0f * 0.5f;
    n->lfo_phase = 0.0f;
    n->lfo_time = 0.0f;
    n->rel_time = 0.0f;
    n->lfo_freq = 0.05f * powf(800.0f, (float)def->lfo_spd / 99.0f);
    n->lfo_dly_s = (float)def->lfo_dly / 99.0f * 4.0f;
    n->peak = DX7_LEVEL * dx7_voice_gain[voice_idx] * (float)(vel < 1 ? 1 : vel > 127 ? 127 : vel) / 80.0f;   /* v29: the per-voice make-up gain (see dx7_voice_gain) */
    n->pan = (float)(((note * 7) % 5) - 2) * 0.12f;
    for (int o = 0; o < 6; o++) {
        const dx7_op_def_t *d = &def->op[o];
        float ratio = d->coarse == 0 ? 0.5f : (float)d->coarse;
        ratio *= powf(2.0f, (float)d->fine / 1200.0f);          /* fine: cents sharp */
        ratio *= powf(2.0f, (float)d->det * 1.5f / 1200.0f);    /* detune: ~1.5 cents/step */
        n->op_step[o] = n->base_freq * ratio / 44100.0f;
        n->op_phase[o] = 0.0f;
        n->op_out_gain[o] = dx7_level_gain[d->out < 0 ? 0 : d->out > 99 ? 99 : d->out];
        n->eg_stage[o] = 0;
        n->eg_level[o] = 0.0f;
        for (int st = 0; st < 4; st++) {
            int rate = d->r[st];
            if (rate >= 99) n->eg_k[o][st] = 1.0f;
            else {
                float tau = 0.002f * powf(2.0f, (99.0f - (float)rate) / 8.0f);
                n->eg_k[o][st] = 1.0f - expf(-1.0f / (tau * 44100.0f));
            }
        }
    }
}
static void dx7_note_off(int note)
{
    for (int i = 0; i < DX7_MAXVOICE; i++) {
        dx7_note_t *n = &dx7_notes[i];
        if (n->state == DX7_V_ON && n->note == note) {
            n->state = DX7_V_REL;
            n->rel_time = 0.0f;
            for (int o = 0; o < 6; o++) n->eg_stage[o] = 3;
        }
    }
}
static void dx7_all_off(void)
{
    for (int i = 0; i < DX7_MAXVOICE; i++) {
        dx7_note_t *n = &dx7_notes[i];
        if (n->state == DX7_V_ON) {
            n->state = DX7_V_REL;
            n->rel_time = 0.0f;
            for (int o = 0; o < 6; o++) n->eg_stage[o] = 3;
        }
    }
}
/* release the DX7 voices whose gate ended before pos_end (hook ticks,
 * float). Called once per block from hook_mix; the release itself is
 * sample-timed by the EG + the 1.5 s fade, so block timing is fine. */
static void dx7_poll_off(float pos_end)
{
    for (int i = 0; i < DX7_MAXVOICE; i++) {
        dx7_note_t *n = &dx7_notes[i];
        if (n->state == DX7_V_ON && (float)n->off_tick < pos_end)
            dx7_note_off(n->note);
    }
}
/* when the hook loops, gates straddling the wrap move back by one loop
 * (same as the lush voices in hook_mix). */
static void dx7_wrap_off(uint32_t loop_ticks)
{
    for (int i = 0; i < DX7_MAXVOICE; i++) {
        dx7_note_t *n = &dx7_notes[i];
        if (n->state == DX7_V_ON && n->off_tick >= loop_ticks)
            n->off_tick -= loop_ticks;
    }
}
/* one sample of all active DX7 voices (mono -> pan). Advances every
 * operator's phase and envelope. */
static void dx7_render(float *out_l, float *out_r)
{
    float l = 0.0f, r = 0.0f;
    for (int i = 0; i < DX7_MAXVOICE; i++) {
        dx7_note_t *n = &dx7_notes[i];
        if (n->state == DX7_V_FREE) continue;
        const dx7_voice_def_t *def = n->def;
        /* LFO value and pitch multiplier (linear approx of 2^(c/1200)). */
        float lfo = dx7_lfo_value(n);
        float pitch_cents = lfo * ((float)def->lfo_pmd / 99.0f) * ((float)def->lfo_pms / 7.0f) * 100.0f;
        float pitch_mult = 1.0f + pitch_cents * 0.0005776f;
        n->lfo_phase += n->lfo_freq / 44100.0f;
        if (n->lfo_phase >= 1.0f) n->lfo_phase -= 1.0f;
        n->lfo_time += 1.0f / 44100.0f;
        if (n->state == DX7_V_REL) n->rel_time += 1.0f / 44100.0f;
        /* release fade: 1.5 s to silence after note-off (see header). */
        float fade = 1.0f;
        if (n->state == DX7_V_REL) {
            fade = 1.0f - n->rel_time / DX7_REL_FADE_S;
            if (fade < 0.0f) fade = 0.0f;
        }
        /* advance the envelopes (exponential approach to the stage
         * target; sustain holds at L3; release goes to L4). */
        int all_done = 1;
        for (int o = 0; o < 6; o++) {
            const dx7_op_def_t *d = &def->op[o];
            int st = n->eg_stage[o];
            float target = (float)d->l[st];
            float k = n->eg_k[o][st];
            n->eg_level[o] += (target - n->eg_level[o]) * k;
            if (st < 2) {
                if (fabsf(n->eg_level[o] - target) < 0.5f) n->eg_stage[o] = st + 1;
            } else if (st == 2) {
                if (fabsf(n->eg_level[o] - target) < 0.5f) n->eg_level[o] = target;
            }
            if (n->eg_level[o] > 0.5f) all_done = 0;
        }
        if (n->state == DX7_V_REL && (fade <= 0.0f || all_done)) {
            n->state = DX7_V_FREE;
            continue;
        }
        /* the bus render: ops run op6 first (flags column 0). The
         * modulator outputs on the buses are amplitude-scaled sines
         * (-1..1); a carrier's phase deviation is the bus value
         * times 0.5 cycle (the DX7's 14-bit phase scaling). */
        const uint8_t *flags = dx7_algo_flags(def->algo);
        float bus1 = 0.0f, bus2 = 0.0f, audio = 0.0f;
        float op_out[6];
        for (int col = 0; col < 6; col++) {
            int o = 5 - col;   /* op6, op5, op4, op3, op2, op1 */
            uint8_t fl = flags[col];
            float mod = 0.0f;
            if (fl & DX7_IN_BUS1) mod += bus1;
            if (fl & DX7_IN_BUS2) mod += bus2;
            if (fl & DX7_FB_IN) mod += n->fb_prev * n->fb_gain;
            /* amplitude: output level * EG level (both log-domain)
             * * AM (LFO, only where the op is sensitive). */
            int li = (int)n->eg_level[o];
            if (li < 0) li = 0; else if (li > 99) li = 99;
            float amp = n->op_out_gain[o] * dx7_level_gain[li];
            const dx7_op_def_t *d = &def->op[o];
            if (def->lfo_amd > 0 && d->ams > 0) {
                float depth = ((float)def->lfo_amd / 99.0f) * ((float)d->ams / 3.0f);
                amp *= 1.0f - depth * (0.5f + 0.5f * lfo);
                if (amp < 0.0f) amp = 0.0f;
            }
            float s = dx7_sine(n->op_phase[o] + mod * 0.5f) * amp;
            op_out[o] = s;
            n->op_phase[o] += n->op_step[o] * pitch_mult;
            if (n->op_phase[o] >= 1.0f) n->op_phase[o] -= 1.0f;
            if (fl & DX7_FB_OUT) n->fb_prev = s;
            if (fl & DX7_OUT_BUS1) {
                if (fl & DX7_OUT_ADD) bus1 += s; else bus1 = s;
            } else if (fl & DX7_OUT_BUS2) {
                if (fl & DX7_OUT_ADD) bus2 += s; else bus2 = s;
            } else {
                if (fl & DX7_OUT_ADD) audio += s; else audio = s;
            }
        }
        (void)op_out;
        float sig = audio * n->peak * fade;
        l += sig * (1.0f - (n->pan > 0.0f ? n->pan : 0.0f));
        r += sig * (1.0f - (n->pan < 0.0f ? -n->pan : 0.0f));
    }
    *out_l = l;
    *out_r = r;
}
