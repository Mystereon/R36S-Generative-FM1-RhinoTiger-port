/* reverb.c — v29: the REVERB send. A real stereo plate for the
 * whole mix: until now the box's "space" was detune, the phaser
 * and the echo's SMEAR — no true reverb at all. This is the
 * classic freeverb network (8 damped comb filters in parallel
 * feeding 4 series all-passes per channel, the right channel's
 * lengths offset for stereo width), tuned as a plate: the
 * tunings are the well-known 44.1 kHz set, which is exactly
 * this box's sample rate, so no scaling is needed.
 *
 * One control: BUILD K4 REVERB, 0..100 (fx.reverb_amt, default
 * 35, session-only — the amount lives with the performance
 * amounts like WARP and GLITCH, not in the saved settings).
 * psy.c feeds the plate the finished dry mix (post punch-in
 * FX) and adds the wet back before the master trim/limiter,
 * so the limiter keeps the final say over peaks. At amount 0
 * the plate is skipped entirely (psy.c) — a true no-op.
 *
 * Stability: every comb's feedback is 0.84 with a one-pole
 * damper in the loop — the tail decays in ~2 s and cannot run
 * away; the all-passes are gain 0.5, unconditionally stable.
 * A 1e-20 DC whisper into the combs keeps the tail out of the
 * denormals as it dies. Cost: ~40 flops a sample a channel —
 * under 1% of the block budget, measured in the v29 proof.
 *
 * Memory: the lines are PLAT_POOL like the echo's (on the host
 * build PLAT_POOL is plain static storage). */

#define VERB_NCOMB 8
#define VERB_NAP 4
#define VERB_SPREAD 23          /* the right channel's extra samples */
#define VERB_COMB_MAX 1617      /* the longest comb (before spread) */
#define VERB_AP_MAX 556         /* the longest all-pass (before spread) */
#define VERB_FB 0.84f           /* the combs' feedback: the tail's length */
#define VERB_DAMP 0.20f         /* the combs' damper: the tail's warmth */
#define VERB_AP_G 0.5f          /* the all-passes' gain */
/* the wet trim: the comb bank sums hot by design, so the wet
 * return is trimmed here. Measured (v29 proof): at 0.55 the
 * wet RMS at amount 100 was ~1.5x the dry — a drowning wash.
 * 0.18 puts the wet ~6 dB under the dry at 100 (a big space,
 * the dry still in front) and ~15 dB under at the default 35. */
#define VERB_WET 0.18f

static const int verb_comb_len[VERB_NCOMB] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
static const int verb_ap_len[VERB_NAP] = {556, 441, 341, 225};

typedef struct {
    float comb[VERB_NCOMB][VERB_COMB_MAX + VERB_SPREAD];
    float ap[VERB_NAP][VERB_AP_MAX + VERB_SPREAD];
    float store[VERB_NCOMB];   /* the combs' damper state */
    int ci[VERB_NCOMB];        /* the combs' positions */
    int ai[VERB_NAP];          /* the all-passes' positions */
} verb_ch_t;

static PLAT_POOL verb_ch_t verb_ch[2];

static void verb_reset(void)
{
    memset(verb_ch, 0, sizeof verb_ch);
}

/* one sample through one channel; ch 1's lengths carry the spread */
static float verb_ch_run(verb_ch_t *v, int ch, float in)
{
    float acc = 0.0f;
    int k;
    for (k = 0; k < VERB_NCOMB; k++) {
        int len = verb_comb_len[k] + (ch ? VERB_SPREAD : 0);
        int i = v->ci[k];
        float out = v->comb[k][i];
        v->store[k] = out * (1.0f - VERB_DAMP) + v->store[k] * VERB_DAMP;
        v->comb[k][i] = in + v->store[k] * VERB_FB;
        if (++i >= len)
            i = 0;
        v->ci[k] = i;
        acc += out;
    }
    for (k = 0; k < VERB_NAP; k++) {
        int len = verb_ap_len[k] + (ch ? VERB_SPREAD : 0);
        int i = v->ai[k];
        float buf = v->ap[k][i];
        float t = acc + buf * VERB_AP_G;
        v->ap[k][i] = t;
        acc = buf - t * VERB_AP_G;
        if (++i >= len)
            i = 0;
        v->ai[k] = i;
    }
    return acc;
}

/* one stereo sample: the dry mix in, the wet return out (the
 * caller scales by the amount's glide and adds it to the dry) */
static void verb_sample(float in_l, float in_r, float *wet_l, float *wet_r)
{
    /* the two sides share the drive (a plate is excited by the
     * whole mix) with the 1e-20 denormal whisper folded in */
    float drive = (in_l + in_r) * 0.5f + 1e-20f;
    *wet_l = verb_ch_run(&verb_ch[0], 0, drive);
    *wet_r = verb_ch_run(&verb_ch[1], 1, drive);
}
