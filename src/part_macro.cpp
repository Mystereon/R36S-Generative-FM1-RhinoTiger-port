// part_macro.cpp — the MACRO track's DSP backend (v24-p1).
//
// A thin C++ wrapper over the vendored macro-oscillator DSP
// (plaits::Voice). It implements the macro_voice.h API behind
// which the track runs, so the host (part_macro.c) never sees
// C++.
//
// build.sh compiles this file when the vendored DSP tree is
// present (macro_dsp/). It landed in v29 — see MACRO_DSP_NOTES.md
// for the landing record (vendor list, the 44.1 kHz retarget,
// the 256-sample block, the float tap, the credit line).
//
// What the wrapper assumes about the vendored tree (all of it
// is a port-owned patch to the vendored files, listed in
// MACRO_DSP_NOTES.md — none of it is upstream behaviour):
//   * dsp.h: kSampleRate/kCorrectedSampleRate retargeted to
//     44100, kMaxBlockSize raised to 256 (one Render per host
//     block — the decay envelope advances once per call, so
//     sub-blocking would over-advance it), fx/diffuser.h's
//     literal 0.3f/48000.0f retargeted.
//   * voice.h/voice.cc: a RenderFloat() method beside Render(),
//     identical except the post-processor writes floats into
//     out/aux instead of int16 frames (the float tap —
//     converting int16 back to float would be pure overhead).
//   * the stmlib subset (stmlib.h, dsp/filter.h, dsp/limiter.h,
//     dsp/units.h, utils/buffer_allocator.h) vendored under
//     macro_dsp/stmlib/; the plaits DSP under macro_dsp/plaits/;
//     resources.cc (the 378 KB wavetable data) built with it.
//   * the shared-RAM high-water mark is String's ~15 KB (the
//     largest engine in the subset); two Voices need two
//     allocator blocks, one per Voice.
//
// Triggering: ONE RenderFloat per host block. The sequencer
// arms a trigger for the block a step boundary falls in
// (macro_voice_trigger). The gate model is HOLD-WITH-GAP
// (v29, measured): a bare one-block pulse leaves the gated
// FM voice (SixOp) silent — its keyboard-style voices need the
// gate HELD between steps (a 1-block pulse measured peak
// 0.0001; ~50% duty measured 0.74). So the wrapper holds
// trigger=1 from each step until the next, forcing exactly
// one low block at each step so the Voice still sees a fresh
// rising edge per step (its decay envelope, LPG and the
// percussive engines all retrigger on that edge). Attacks
// land one block (5.8 ms) after the step boundary — inaudible
// on a 110 ms step. The note is held across blocks
// (modulations.note), so a drone engine sustains between
// steps and a plucked engine decays under its own envelope.
//
// Credit: "Macro-oscillator DSP by Emilie Gillet (MIT licence)"
// — the upstream module name and its maker's company name appear
// nowhere user-facing. The MIT headers stay in the vendored files.

#include "macro_voice.h"

#include <cstdlib>
#include <cstring>
#include <cmath>

// The vendored DSP lives under macro_dsp/ (build.sh adds
// -Imacro_dsp when it exists). The include below only resolves
// once the tree is vendored — this file is not compiled before
// then, so an absent tree is not a build error.
#include "plaits/dsp/voice.h"
#include "plaits/dsp/dsp.h"
#include "plaits/resources.h"   /* max2vstep: fm_patches_table, for the patch names */
#include "part_samples.h"   /* v35: the SAMPLER engine's bank (Stage F) */

extern "C" int ps_bpm(void);
extern "C" int ps_root(void);        /* wf13: the comb tunes to the world's root */
extern "C" int ps_shedding(void);    /* wf13: ECONOMY sheds the per-hit stretch first */
extern "C" double ps_cycle_pos(void);   /* wf14: the transport's position in the 4-bar cycle, in ticks (psy; patches/wf14-transport-lock.patch) */
extern "C" int host_audio_rate(void);   /* wf14: the negotiated audio rate (host.c) — the loop engines' frame domain */

/* ------------------------------------------------ native engines (v35) ---
 * DSP engines 24..34 are Warp-native (they have no counterpart in
 * the vendored bank): the drum kits (DX9 DRUMS, DX7 DRUMS,
 * ACOUSTIC, BREAKBEAT, 909 KIT, 808 KIT), ACID BASS, ORGAN,
 * ANIMAL, SAMPLER and FORMANT — see ENGINES-CENSUS.md for why
 * each exists. They render here, beside the vendored path, from
 * the same patch/modulations the caller already fills in:
 * patch.timbre/harmonics/morph/decay are the four knobs,
 * modulations.note/level are the strike, and the wrapper's
 * hold-with-gap gate drives the sustained voices.
 *
 * Kits map the strike's pitch class across the kit (the bank's
 * variant idiom): classes 0-1 kick, 2-3 snare, 4 clap, 5 rim,
 * 6/7 toms, 8-9 closed hat, 10 open hat, 11 cymbal — so any
 * track's rhythm plays the whole kit, in any register.
 */
#define NAT_DSP_FIRST 24
#define NAT_DSP_LAST 44   /* v39: 35..41 join (the genre-truth audit's missing voices);
                             max2: 42 = DJEMBE; wf12: 43 = INSPIRATION;
                             wf13: 44 = BREAKS (the live-chop break instrument) */
#define NAT_SR 44100.0f

struct NSlot {
  int active, model;      /* 0 sine-drop, 1 noise-bp, 2 noise-hp, 3 fm, 4 modal, 5 bp-ping */
  float age, dur, vel;
  float f0, f1, drop;
  float env, denv, penv, dpenv;
  float phase, phase2;
  float g_body, g_noise;
  float b0, b1, b2, a1, a2, x1, x2, y1, y2;   /* biquad state */
  float m_f[3], m_g[3], m_c[3], m_p[3];       /* modal modes */
  uint32_t nz;
};

struct NativeState {
  NSlot slots[6];
  int slot_rr;
  /* the continuous voices (acid / organ / animal / formant / sampler) */
  float c_phase, c_phase2, c_note, c_env, c_t, c_vel;
  float c_lp, c_bp1, c_bp2;
  float c_ph[9], c_ph2[9];
  uint32_t c_nz;
  int c_variant, gate_was;
  float an_lp;
  /* breakbeat */
  float bb_pos, bb_presence;
  int bb_step;
  /* v39: the wobble's LFO phase (cycles) */
  float wob_ph;
  /* v39: the guitar's Karplus-Strong line */
  float gtr_buf[1024];
  int gtr_len, gtr_idx;
  /* sampler */
  const int16_t *smp_data, *smp_old;
  int smp_len, smp_old_len, smp_idx, smp_fade;
  float smp_pos, smp_old_pos, smp_rate, smp_lp_state;
  int smp_playing, smp_bed;
  /* wf12: the breaks file player (BREAKBEAT with a breaks/ bank) */
  float brk_phase;          /* output frames into the 4-bar loop */
  float brk_gpos[4];        /* granular grains: source positions */
  int brk_gage[4];          /* granular grains: ages (output frames) */
  int brk_gnext;            /* frames until the next grain launches */
  uint32_t brk_nz;          /* grain jitter noise */
  /* wf14: a strike's jump, measured against the transport: the
   * slice it jumped to (output frames) and the frames rendered
   * since. Free play is the transport's position; a jump displaces
   * it until the jumped playhead has turned one full loop. */
  double bb_jump_pos, bb_jump_age;
  int bb_jumped, bb_jump_done;
  /* wf12: INSPIRATION (the orations as a pitched, looped voice) */
  const int16_t *insp_data;
  int insp_len, insp_idx;
  float insp_pos, insp_rate, insp_vel, insp_lp;
  int insp_playing;
  /* wf13: BREAKS (the live-chop break instrument, DSP 44) */
  const int16_t *bk_data;   /* the bound loop (the breaks bank's view) */
  int bk_len, bk_file, bk_init;
  double bk_pos32;          /* phrase position, in 32nd notes (0..128) */
  int bk_step32;            /* the last 32nd boundary fired */
  int8_t bk_slice[64];      /* the pattern: slice per 16th step (-1 rest) */
  uint8_t bk_warp[64];      /* per-step warp: 0 none, 1 stretch, 2 half-speed */
  uint8_t bk_retrig[64];    /* per-step fill retrigger marks */
  uint32_t bk_rng;          /* the pattern generator's own stream */
  int bk_gen_var, bk_gen_warp;   /* provenance: the knobs at generation */
  int bk_freeze;            /* FREEZE: the pattern repeats verbatim */
  int bk_fill_fx, bk_fill_from32, bk_fill_until32;   /* this phrase's fill (-1 none) */
  int bk_roll_fx;           /* the sounding roll: -1 none, 0 REPEAT, 1 BUILD, 2 STRETCH, 3 ECHO */
  int bk_roll_held_fx;      /* the hand's held effect (-1 none) */
  int bk_roll_slice, bk_roll_count, bk_roll_next32, bk_roll_release;
  int bk_roll_start32, bk_roll_rate32, bk_roll_fill;   /* the roll's start, its interval override (0 = the set rate), its source */
  int bk_rate_idx, bk_flavour;   /* the page's ROLL RATE (0..3) and flavour (0..3), set by the host */
  int bk_fill_sweep;        /* this phrase's fill carries the DJ-filter sweep */
  int bk_oneshot;           /* a pending one-shot slice (-1 none) */
  int bk_lofi_step, bk_lofi_ctr;
  float bk_lofi_held;
  float bk_comb[1024];      /* the root-tuned comb's ring */
  int bk_comb_idx;
  float bk_fb_cur;          /* the comb feedback, gliding */
  float bk_svf_low, bk_svf_band, bk_fc_cur;
  struct BkVoice {
    double pos;             /* source position (frames) */
    double rate;            /* source frames per output frame */
    double tpos;            /* stretch: the timeline position */
    double gpos[2];         /* stretch: the grains' read positions */
    float gage[2];          /* stretch: the grains' ages (source frames) */
    float gain, fade;       /* the hit's gain; the fade ramp 0..1 */
    float gate_left;        /* SHRINK's gate: samples of sound left (0 = through) */
    float lp, lp_c;         /* ECHO's darkening one-pole */
    float peak;             /* the steal choice's level estimate */
    int active, mode;       /* mode: 0 plain, 1 stretched */
  } bk_v[2];
};

static inline float nat_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float nat_note_hz(float note) { return 440.0f * powf(2.0f, (note - 69.0f) / 12.0f); }
static inline float nat_noise(uint32_t &s)
{
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  return (float)(s >> 8) * (1.0f / 8388608.0f) - 1.0f;
}
/* RBJ bandpass (constant 0 dB peak gain) into the slot's biquad */
static void nat_bp(NSlot &s, float f, float q)
{
  float w = 6.2831853f * nat_clamp(f, 40.0f, 18000.0f) / NAT_SR;
  float alpha = sinf(w) / (2.0f * q);
  float cw = cosf(w);
  float a0 = 1.0f + alpha;
  s.b0 = alpha / a0; s.b1 = 0.0f; s.b2 = -alpha / a0;
  s.a1 = -2.0f * cw / a0; s.a2 = (1.0f - alpha) / a0;
  s.x1 = s.x2 = s.y1 = s.y2 = 0.0f;
}
static inline float nat_biquad(NSlot &s, float x)
{
  float y = s.b0 * x + s.b1 * s.x1 + s.b2 * s.x2 - s.a1 * s.y1 - s.a2 * s.y2;
  s.x2 = s.x1; s.x1 = x; s.y2 = s.y1; s.y1 = y;
  return y;
}

struct macro_voice {
  plaits::Voice voice;
  plaits::Patch patch;
  plaits::Modulations mod;
  int engine;            // subset index
  int dsp_raw;           // v35: the raw DSP number the voice sounds (-1 until set)
  int part_hint;         // v35: the track part (sampler beds on ATMOS), -1 none
  NativeState nat;       // v35: the native engines' state (dsp >= 24)
  int trig_at;           // pending trigger offset, -1 none
  int gate_on;           // a note has been triggered: hold the gate
  int gate_low;          // forced-low blocks left (the step gap)
  float out_buf[256];    // one host block, float tap
  float aux_buf[256];
};

namespace {

// Two Voices, two allocator blocks (each Voice owns its
// engines' shared RAM: ~15 KB for String, the largest in the
// subset). The allocator needs a backing store per Voice. The
// track owns exactly two Voices for the host's lifetime and
// never frees them, so handing out the stores round-robin is
// safe (a freed Voice's store would stay allocated — do not
// free a Voice and allocate another).
// v30: the pool grows to ten stores — the MACRO track's two plus
// up to six per-track engine voices (part_track.c) and headroom.
// Same rule: voices are never freed, stores are never reused.
struct VoiceStore {
  stmlib::BufferAllocator allocator;
  uint8_t ram[32 * 1024];
};

VoiceStore* voice_store() {
  static VoiceStore stores[10];
  static int next = 0;
  VoiceStore* s = &stores[next % 10];
  next++;
  return s;
}

}  // namespace

/* ------------------------------------------------ native: the kits ---
 * One slot engine, three strike families (analogue, FM, modal).
 * A slot is a single drum hit: an amp envelope, a pitch envelope,
 * a body oscillator and/or noise through a bandpass, all set at
 * strike time from the kit's voicing table and the four knobs.
 * Six slots round-robin — a kit is polyphonic across its pieces.
 */
enum { PC_KICK, PC_SNARE, PC_CLAP, PC_RIM, PC_TOML, PC_TOMH, PC_HATC, PC_HATO, PC_CYM };
static const int nat_pc_piece[12] = {
  PC_KICK, PC_KICK, PC_SNARE, PC_SNARE, PC_CLAP, PC_RIM,
  PC_TOML, PC_TOMH, PC_HATC, PC_HATC, PC_HATO, PC_CYM
};

static NSlot &nat_slot(NativeState &st)
{
  NSlot &s = st.slots[st.slot_rr];
  st.slot_rr = (st.slot_rr + 1) % 6;
  return s;
}
static void nat_slot_init(NSlot &s, int model, float vel, float dur)
{
  s.active = 1; s.model = model; s.age = 0.0f; s.dur = dur; s.vel = vel;
  s.env = 1.0f; s.penv = 1.0f; s.phase = 0.0f; s.phase2 = 0.0f;
  s.x1 = s.x2 = s.y1 = s.y2 = 0.0f;
  s.nz = 0x2545F491u ^ (uint32_t)(vel * 65536.0f) ^ (uint32_t)(dur * 44100.0f);
  if (!s.nz) s.nz = 0x1234567u;
}
/* decay coefficient for an exp envelope reaching ~-60 dB at t seconds */
static inline float nat_dcoef(float t) { return expf(-6.9f / (t * NAT_SR)); }

/* --- the analogue family (808 / 909 / the breakbeat's pieces) --- */
struct AnalogKit {
  float kick_f, kick_drop, kick_t, click;
  float sn_f, sn_t, sn_body_f, sn_body_t;
  float clap_f, toml_f, tomh_f;
  float hat_f, hatc_t, hato_t, cym_t;
  float gain;
};
static const AnalogKit KIT_808 = { 46.0f, 2.6f, 0.85f, 0.25f, 1800.0f, 0.16f, 185.0f, 0.09f,
                                   1050.0f, 130.0f, 165.0f, 6800.0f, 0.055f, 0.45f, 1.4f, 0.62f };
static const AnalogKit KIT_909 = { 52.0f, 3.4f, 0.38f, 0.65f, 2100.0f, 0.13f, 195.0f, 0.07f,
                                   1250.0f, 155.0f, 195.0f, 8400.0f, 0.04f, 0.32f, 1.1f, 0.75f };
static const AnalogKit KIT_BRK = { 50.0f, 3.0f, 0.30f, 0.5f, 1950.0f, 0.11f, 190.0f, 0.06f,
                                   1150.0f, 145.0f, 180.0f, 7800.0f, 0.035f, 0.22f, 0.7f, 1.0f };

static void nat_strike_analog(NativeState &st, const AnalogKit &k, int piece,
                              float vel, float t, float h, float m, float d)
{
  float tone = 0.6f + 0.9f * t;          /* TIMBRE: brightness */
  float snap = 0.5f + 1.3f * h;          /* HARMONICS: snap / drop */
  float tune = 0.9f + 0.2f * m;          /* MORPH: kit tune */
  float dsc = 0.4f + 1.8f * d;           /* DECAY: length scale */
  NSlot &s = nat_slot(st);
  switch (piece) {
  case PC_KICK:
    nat_slot_init(s, 0, vel, k.kick_t * dsc + 0.1f);
    s.f0 = k.kick_f * tune; s.drop = k.kick_drop * snap;
    s.denv = nat_dcoef(k.kick_t * dsc); s.dpenv = nat_dcoef(0.012f);
    s.g_body = 1.0f; s.g_noise = k.click;
    nat_bp(s, 3200.0f * tone, 0.8f);
    break;
  case PC_SNARE:
    nat_slot_init(s, 1, vel, k.sn_t * dsc + 0.1f);
    s.f0 = k.sn_body_f * tune; s.f1 = k.sn_f * tone;
    s.denv = nat_dcoef(k.sn_t * dsc); s.dpenv = nat_dcoef(k.sn_body_t * dsc);
    s.g_body = 0.55f; s.g_noise = 0.85f;
    nat_bp(s, s.f1, 1.1f);
    break;
  case PC_CLAP:
    nat_slot_init(s, 6, vel, 0.34f * dsc + 0.05f);
    s.f0 = 0.0f; s.f1 = k.clap_f * tone;
    s.denv = nat_dcoef(0.30f * dsc); s.dpenv = nat_dcoef(0.02f);   /* the pulse train rides penv */
    s.g_body = 0.0f; s.g_noise = 1.0f;
    nat_bp(s, s.f1, 1.6f);
    break;
  case PC_RIM:
    nat_slot_init(s, 5, vel, 0.06f);
    s.f0 = 1720.0f * tune; s.f1 = 0.0f;
    s.denv = nat_dcoef(0.045f); s.dpenv = nat_dcoef(0.045f);
    s.g_body = 0.7f; s.g_noise = 0.4f;
    nat_bp(s, 1750.0f * tone, 6.0f);
    break;
  case PC_TOML: case PC_TOMH: {
    float f = (piece == PC_TOML ? k.toml_f : k.tomh_f) * tune;
    nat_slot_init(s, 0, vel, 0.32f * dsc + 0.05f);
    s.f0 = f; s.drop = 0.5f * snap;
    s.denv = nat_dcoef(0.30f * dsc); s.dpenv = nat_dcoef(0.02f);
    s.g_body = 0.95f; s.g_noise = 0.08f;
    nat_bp(s, 3000.0f * tone, 0.8f);
    break;
  }
  case PC_HATC: case PC_HATO: {
    float len = (piece == PC_HATC ? k.hatc_t : k.hato_t) * dsc;
    nat_slot_init(s, 2, vel, len + 0.03f);
    s.f0 = k.hat_f * tone; s.f1 = 0.0f;
    s.denv = nat_dcoef(len); s.dpenv = s.denv;
    s.g_body = 0.0f; s.g_noise = 0.8f;
    nat_bp(s, s.f0, 0.7f);   /* the bp stands in for the highpass at slot scale */
    break;
  }
  default:   /* PC_CYM */
    nat_slot_init(s, 2, vel, k.cym_t * dsc);
    s.f0 = (k.hat_f + 900.0f) * tone; s.f1 = 4300.0f * tune;
    s.denv = nat_dcoef(k.cym_t * dsc); s.dpenv = nat_dcoef(0.5f * dsc);
    s.g_body = 0.12f; s.g_noise = 0.85f;
    nat_bp(s, s.f0, 0.7f);
    break;
  }
}

/* --- the FM family (DX7 / DX9 drums): two-operator FM per piece,
 * the DX way of making drums — fast-decay index, inharmonic ratios
 * for the metal, a sine drop for the skins. dx9 = snappier and
 * simpler (shorter, less index, more click); dx7 = richer metal,
 * longer tails. --- */
struct FMKit { float dec_scale, index, click, gain; };
static const FMKit FM_DX7 = { 1.35f, 1.0f, 0.3f, 0.60f };
static const FMKit FM_DX9 = { 0.8f, 0.62f, 0.6f, 0.62f };

static void nat_strike_fm(NativeState &st, const FMKit &k, int piece,
                          float vel, float t, float h, float m, float d)
{
  float tone = 0.7f + 0.7f * t;
  float idx = (0.5f + 1.6f * h) * k.index;   /* HARMONICS: FM index */
  float tune = 0.9f + 0.2f * m;
  float dsc = (0.4f + 1.8f * d) * k.dec_scale;
  NSlot &s = nat_slot(st);
  switch (piece) {
  case PC_KICK:
    nat_slot_init(s, 3, vel, 0.4f * dsc + 0.05f);
    s.f0 = 55.0f * tune; s.f1 = s.f0; s.drop = 2.2f;
    s.denv = nat_dcoef(0.34f * dsc); s.dpenv = nat_dcoef(0.010f);
    s.g_body = idx; s.g_noise = k.click;
    nat_bp(s, 3000.0f * tone, 0.8f);
    break;
  case PC_SNARE:
    nat_slot_init(s, 3, vel, 0.22f * dsc + 0.04f);
    s.f0 = 186.0f * tune; s.f1 = s.f0 * 1.48f; s.drop = 0.0f;
    s.denv = nat_dcoef(0.16f * dsc); s.dpenv = nat_dcoef(0.05f);
    s.g_body = idx * 1.4f; s.g_noise = 0.8f;
    nat_bp(s, 1900.0f * tone, 1.0f);
    break;
  case PC_CLAP:
    nat_slot_init(s, 6, vel, 0.32f * dsc + 0.05f);
    s.f0 = 0.0f; s.f1 = 1180.0f * tone;
    s.denv = nat_dcoef(0.28f * dsc); s.dpenv = nat_dcoef(0.02f);
    s.g_body = 0.0f; s.g_noise = 1.0f;
    nat_bp(s, s.f1, 1.6f);
    break;
  case PC_RIM:
    nat_slot_init(s, 3, vel, 0.07f);
    s.f0 = 840.0f * tune; s.f1 = s.f0 * 1.51f; s.drop = 0.0f;
    s.denv = nat_dcoef(0.05f); s.dpenv = nat_dcoef(0.05f);
    s.g_body = idx * 2.0f; s.g_noise = 0.3f;
    nat_bp(s, 2400.0f * tone, 2.0f);
    break;
  case PC_TOML: case PC_TOMH:
    nat_slot_init(s, 3, vel, 0.34f * dsc + 0.05f);
    s.f0 = (piece == PC_TOML ? 128.0f : 164.0f) * tune; s.f1 = s.f0 * 2.0f; s.drop = 0.7f;
    s.denv = nat_dcoef(0.30f * dsc); s.dpenv = nat_dcoef(0.03f);
    s.g_body = idx * 0.8f; s.g_noise = 0.06f;
    nat_bp(s, 2800.0f * tone, 0.8f);
    break;
  case PC_HATC: case PC_HATO: {
    float len = (piece == PC_HATC ? 0.06f : 0.5f) * dsc;
    nat_slot_init(s, 3, vel, len + 0.03f);
    s.f0 = 6200.0f * tune; s.f1 = s.f0 * 1.34f; s.drop = 0.0f;
    s.denv = nat_dcoef(len); s.dpenv = nat_dcoef(len * 0.7f);
    s.g_body = idx * 2.6f; s.g_noise = 0.25f;
    nat_bp(s, 8000.0f * tone, 0.7f);
    break;
  }
  default:   /* PC_CYM */
    nat_slot_init(s, 3, vel, 1.3f * dsc);
    s.f0 = 5400.0f * tune; s.f1 = s.f0 * 1.41f; s.drop = 0.0f;
    s.denv = nat_dcoef(1.2f * dsc); s.dpenv = nat_dcoef(0.8f * dsc);
    s.g_body = idx * 2.4f; s.g_noise = 0.3f;
    nat_bp(s, 7600.0f * tone, 0.7f);
    break;
  }
}

/* --- the modal family (ACOUSTIC): each piece is three decaying
 * modes plus a breath of excitation noise — shells and skins as
 * resonators, the physical-modelling way. --- */
static void nat_strike_modal(NativeState &st, int piece,
                             float vel, float t, float h, float m, float d)
{
  float tone = 0.75f + 0.55f * t;
  float tune = 0.9f + 0.2f * m;
  float dsc = 0.4f + 1.8f * d;
  /* per piece: mode freqs (Hz at tune 1) + gains + decays (s) */
  static const float MF[9][3] = {
    { 58.0f, 116.0f, 187.0f },     /* kick */
    { 186.0f, 292.0f, 417.0f },    /* snare */
    { 0.0f, 0.0f, 0.0f },          /* clap: noise-led, below */
    { 1560.0f, 2210.0f, 0.0f },    /* rim (stick) */
    { 118.0f, 236.0f, 355.0f },    /* tom lo */
    { 152.0f, 304.0f, 452.0f },    /* tom hi */
    { 8200.0f, 10800.0f, 13900.0f },  /* hat closed */
    { 7900.0f, 10400.0f, 13400.0f },  /* hat open */
    { 340.0f, 523.0f, 791.0f },    /* cymbal (bell modes) */
  };
  static const float MG[9][3] = {
    { 1.0f, 0.5f, 0.22f }, { 0.8f, 0.5f, 0.3f }, { 0.0f, 0.0f, 0.0f },
    { 0.8f, 0.4f, 0.0f }, { 1.0f, 0.45f, 0.2f }, { 1.0f, 0.45f, 0.2f },
    { 0.7f, 0.5f, 0.35f }, { 0.7f, 0.5f, 0.35f }, { 0.6f, 0.45f, 0.3f },
  };
  static const float MD[9][3] = {
    { 0.42f, 0.2f, 0.1f }, { 0.13f, 0.09f, 0.06f }, { 0.0f, 0.0f, 0.0f },
    { 0.05f, 0.03f, 0.0f }, { 0.34f, 0.18f, 0.1f }, { 0.3f, 0.16f, 0.09f },
    { 0.05f, 0.04f, 0.03f }, { 0.4f, 0.3f, 0.22f }, { 1.1f, 0.8f, 0.5f },
  };
  NSlot &s = nat_slot(st);
  if (piece == PC_CLAP) {   /* an acoustic clap is hands: noise only */
    nat_slot_init(s, 6, vel, 0.3f * dsc + 0.05f);
    s.f0 = 0.0f; s.f1 = 1300.0f * tone;
    s.denv = nat_dcoef(0.26f * dsc); s.dpenv = nat_dcoef(0.02f);
    s.g_body = 0.0f; s.g_noise = 1.0f;
    nat_bp(s, s.f1, 1.4f);
    return;
  }
  float dur = MD[piece][0] * dsc + 0.08f;
  nat_slot_init(s, 4, vel, dur);
  for (int i = 0; i < 3; i++) {
    s.m_f[i] = MF[piece][i] * tune * (piece >= PC_HATC ? tone : 1.0f);
    s.m_g[i] = MG[piece][i];
    s.m_c[i] = MD[piece][i] > 0.0f ? nat_dcoef(MD[piece][i] * dsc) : 0.0f;
    s.m_p[i] = 0.0f;
  }
  s.f0 = MF[piece][0] * tune;
  s.denv = nat_dcoef(dur);
  s.g_body = 1.0f;
  s.g_noise = (piece == PC_SNARE) ? 0.75f : (piece >= PC_HATC ? 0.55f : 0.18f);
  nat_bp(s, (piece == PC_SNARE ? 1900.0f : 900.0f) * tone, 1.0f);
  (void)h;
}

/* render the kit slots into out (mono), n frames */
static void nat_kits_render(NativeState &st, float *out, uint32_t n, float gain)
{
  const float dt = 1.0f / NAT_SR;
  for (uint32_t i = 0; i < n; i++) {
    float mix = 0.0f;
    for (int q = 0; q < 6; q++) {
      NSlot &s = st.slots[q];
      if (!s.active) continue;
      s.age += dt;
      if (s.age > s.dur || s.env < 0.0004f) { s.active = 0; continue; }
      float v = 0.0f;
      float nz = nat_noise(s.nz);
      switch (s.model) {
      case 0: {   /* sine drop (kick / tom) */
        float f = s.f0 * (1.0f + s.drop * s.penv);
        s.phase += f / NAT_SR; if (s.phase >= 1.0f) s.phase -= 1.0f;
        v = sinf(6.2831853f * s.phase) * s.g_body * s.env
          + nat_biquad(s, nz) * s.g_noise * s.penv * s.env;
        break;
      }
      case 1:   /* noise through bp (+ optional body sine) — snare */
        v = nat_biquad(s, nz) * s.g_noise * s.env;
        if (s.g_body > 0.0f && s.f0 > 0.0f) {
          s.phase += s.f0 / NAT_SR; if (s.phase >= 1.0f) s.phase -= 1.0f;
          v += sinf(6.2831853f * s.phase) * s.g_body * s.penv;
        }
        break;
      case 6: {   /* clap: the 3-pulse burst train + tail, through bp */
        float ph = s.age;
        float train = expf(-ph * 300.0f);
        if (ph > 0.012f) train += expf(-(ph - 0.012f) * 300.0f);
        if (ph > 0.024f) train += expf(-(ph - 0.024f) * 300.0f);
        if (train > 1.0f) train = 1.0f;
        v = nat_biquad(s, nz) * s.g_noise * s.env * (0.3f + 0.7f * train);
        break;
      }
      case 2:   /* hats / cymbal: bp'd noise + a faint ring */
        v = nat_biquad(s, nz) * s.g_noise * s.env;
        if (s.g_body > 0.0f) {
          s.phase += s.f1 / NAT_SR; if (s.phase >= 1.0f) s.phase -= 1.0f;
          v += sinf(6.2831853f * s.phase) * s.g_body * s.penv;
        }
        break;
      case 3: {   /* FM piece */
        float f = s.f0 * (1.0f + s.drop * s.penv);
        s.phase += f / NAT_SR; if (s.phase >= 1.0f) s.phase -= 1.0f;
        s.phase2 += (s.f1 > 0.0f ? s.f1 : f) / NAT_SR; if (s.phase2 >= 1.0f) s.phase2 -= 1.0f;
        v = sinf(6.2831853f * s.phase + s.g_body * s.penv * sinf(6.2831853f * s.phase2)) * s.env;
        v += nat_biquad(s, nz) * s.g_noise * s.penv * s.env;
        break;
      }
      case 4: {   /* modal piece */
        float mv = 0.0f;
        for (int mi = 0; mi < 3; mi++) {
          if (s.m_g[mi] <= 0.0f) continue;
          s.m_p[mi] += s.m_f[mi] / NAT_SR; if (s.m_p[mi] >= 1.0f) s.m_p[mi] -= 1.0f;
          mv += sinf(6.2831853f * s.m_p[mi]) * s.m_g[mi];
          s.m_g[mi] *= s.m_c[mi];
        }
        v = mv * s.g_body * s.env + nat_biquad(s, nz) * s.g_noise * s.penv * s.env;
        break;
      }
      case 7: {   /* v39: COWBELL — two square partials (the 808's
                   * ~540/800 Hz pair, ratio 1.483) through the bp */
        s.phase += s.f0 / NAT_SR; if (s.phase >= 1.0f) s.phase -= 1.0f;
        s.phase2 += s.f1 / NAT_SR; if (s.phase2 >= 1.0f) s.phase2 -= 1.0f;
        float sq = (s.phase < 0.5f ? 1.0f : -1.0f) + 0.7f * (s.phase2 < 0.5f ? 1.0f : -1.0f);
        v = nat_biquad(s, sq * 0.55f + nz * s.g_noise) * s.env;
        break;
      }
      default:   /* 5: bp ping (rim) */
        v = nat_biquad(s, nz) * s.g_noise * s.env;
        s.phase += s.f0 / NAT_SR; if (s.phase >= 1.0f) s.phase -= 1.0f;
        v += (s.phase < 0.5f ? 1.0f : -1.0f) * s.g_body * s.env * 0.4f;
        break;
      }
      mix += v * s.vel;
      s.env *= s.denv;
      s.penv *= s.dpenv;
    }
    out[i] = mix * gain;
  }
}

/* --- v39: COWBELL (the phonk lead) — a pitched metallic strike:
 * the 808 recipe (two square partials ~540/800 Hz through a
 * band-pass), pitched to the strike's note so a riff can play it. */
static void nat_strike_cowbell(NativeState &st, float note, float vel,
                               float t, float h, float m, float d)
{
  float f = nat_note_hz(note);
  f = nat_clamp(f * 1.227f, 160.0f, 1500.0f);   /* the pair sits on ~540 Hz at A3 */
  float dsc = 0.4f + 1.8f * d;
  NSlot &s = nat_slot(st);
  nat_slot_init(s, 7, vel, 0.30f * dsc + 0.05f);
  s.f0 = f; s.f1 = f * 1.483f;
  s.denv = nat_dcoef(0.20f * dsc); s.dpenv = s.denv;
  s.g_body = 1.0f; s.g_noise = 0.12f + 0.2f * h;
  nat_bp(s, f * (1.6f + 1.2f * t), 1.1f);
  (void)m;
}

/* --- max2: DJEMBE — a rope-tuned goblet hand drum, modelled,
 * not sampled: a circular membrane's inharmonic modes (the
 * Bessel-zero ratios 1.00 / 1.59 / 2.14 / 2.30) plus the hand's
 * noise transient, two slots per hit (body + modes/transient).
 * The three canonical strokes, chosen from the strike's note
 * and velocity — low steps speak BASS, mid steps TONE, accents
 * SLAP:
 *   BASS — the open centre hit: the fundamental (65-90 Hz on a
 *     real drum; the strike note tunes it, clamped to the
 *     drum's range) with a fast pitch-drop envelope (the pitch
 *     falls as the membrane settles) and the longest ring; the
 *     upper modes shimmer briefly above it.
 *   TONE — the edge hit: the modes speak with a clear pitch,
 *     mid register, shorter and drier than BASS.
 *   SLAP — the muted edge hit: the hand damps the fundamental,
 *     so what speaks is a high dry ping plus a short
 *     band-passed noise crack — the shortest stroke.
 * Selection rule (fixed, documented in the RELEASE): velocity
 * >= 0.85 is an accent -> SLAP; otherwise note < 50 -> BASS,
 * 50..71 -> TONE, >= 72 -> SLAP. MORPH is the hand position:
 * at >= 0.75 the playing moves to the edge (TONE becomes
 * SLAP); at <= 0.25 toward the centre (a quiet SLAP becomes
 * TONE). The knobs follow the other native kits: TIMBRE =
 * skin brightness (the transient band), HARMONICS = rope
 * tension (the tuning), DECAY = the ring scale. */
enum { DJ_BASS, DJ_TONE, DJ_SLAP };
static int nat_djembe_stroke(float note, float vel, float m)
{
  int base = note < 50.0f ? DJ_BASS : note < 72.0f ? DJ_TONE : DJ_SLAP;
  if (vel >= 0.85f) return DJ_SLAP;                    /* the accent */
  if (m >= 0.75f && base == DJ_TONE) return DJ_SLAP;   /* to the edge */
  if (m <= 0.25f && base == DJ_SLAP) return DJ_TONE;   /* to the centre */
  return base;
}
static void nat_strike_djembe(NativeState &st, float note, float vel,
                              float t, float h, float m, float d)
{
  float dsc = 0.4f + 1.8f * d;
  float tension = 0.88f + 0.35f * h;          /* rope tension */
  float bright = 0.7f + 0.7f * t;             /* skin brightness */
  int stroke = nat_djembe_stroke(note, vel, m);
  if (stroke == DJ_BASS) {
    float f0 = nat_clamp(nat_note_hz(note), 58.0f, 98.0f) * tension;
    NSlot &s = nat_slot(st);
    nat_slot_init(s, 0, vel, 0.55f * dsc + 0.05f);
    s.f0 = f0; s.drop = 0.55f;                /* the settling pitch fall */
    s.denv = nat_dcoef(0.50f * dsc);
    s.dpenv = nat_dcoef(0.045f);
    s.g_body = 1.0f; s.g_noise = 0.22f;       /* the palm's soft thump */
    nat_bp(s, 700.0f * bright, 0.8f);
    NSlot &q = nat_slot(st);                  /* the membrane's upper modes */
    nat_slot_init(q, 4, vel, 0.16f * dsc + 0.03f);
    static const float MR[3] = { 1.59f, 2.14f, 2.30f };
    static const float MG[3] = { 0.45f, 0.28f, 0.18f };
    static const float MD[3] = { 0.14f, 0.09f, 0.06f };
    for (int i = 0; i < 3; i++) {
      q.m_f[i] = f0 * MR[i]; q.m_g[i] = MG[i];
      q.m_c[i] = nat_dcoef(MD[i] * dsc); q.m_p[i] = 0.0f;
    }
    q.f0 = f0 * 1.59f;
    q.denv = nat_dcoef(0.16f * dsc);
    q.g_body = 0.5f; q.g_noise = 0.0f;
    nat_bp(q, 900.0f * bright, 0.8f);
  } else if (stroke == DJ_TONE) {
    float f0 = nat_clamp(nat_note_hz(note), 140.0f, 280.0f) * tension;
    NSlot &s = nat_slot(st);                  /* the modes, clearly pitched */
    nat_slot_init(s, 4, vel, 0.26f * dsc + 0.04f);
    static const float MR[3] = { 1.00f, 1.59f, 2.14f };
    static const float MG[3] = { 1.00f, 0.50f, 0.30f };
    static const float MD[3] = { 0.22f, 0.13f, 0.08f };
    for (int i = 0; i < 3; i++) {
      s.m_f[i] = f0 * MR[i]; s.m_g[i] = MG[i];
      s.m_c[i] = nat_dcoef(MD[i] * dsc); s.m_p[i] = 0.0f;
    }
    s.f0 = f0;
    s.denv = nat_dcoef(0.24f * dsc);
    s.g_body = 1.0f; s.g_noise = 0.20f;       /* the fingertips' attack */
    nat_bp(s, 2400.0f * bright, 1.0f);
    NSlot &q = nat_slot(st);                  /* the pitch body under it */
    nat_slot_init(q, 0, vel, 0.18f * dsc + 0.03f);
    q.f0 = f0; q.drop = 0.18f;
    q.denv = nat_dcoef(0.16f * dsc);
    q.dpenv = nat_dcoef(0.030f);
    q.g_body = 0.55f; q.g_noise = 0.0f;
    nat_bp(q, 1200.0f * bright, 0.8f);
  } else {   /* DJ_SLAP */
    float f0 = nat_clamp(nat_note_hz(note), 150.0f, 300.0f) * tension;
    NSlot &s = nat_slot(st);                  /* the crack + the damped ping */
    nat_slot_init(s, 1, vel, 0.07f * dsc + 0.02f);
    s.f0 = 330.0f * tension;                  /* the ping */
    s.f1 = 1700.0f * bright;                  /* the crack's band */
    s.denv = nat_dcoef(0.050f * dsc);
    s.dpenv = nat_dcoef(0.028f);              /* the ping dies with the muting hand */
    s.g_body = 0.50f; s.g_noise = 1.0f;
    nat_bp(s, s.f1, 1.2f);
    NSlot &q = nat_slot(st);                  /* the muted membrane's short ring */
    nat_slot_init(q, 4, vel, 0.05f * dsc + 0.02f);
    static const float MR[3] = { 2.14f, 2.30f, 2.65f };
    static const float MG[3] = { 0.20f, 0.15f, 0.10f };
    static const float MD[3] = { 0.040f, 0.035f, 0.030f };
    for (int i = 0; i < 3; i++) {
      q.m_f[i] = f0 * MR[i]; q.m_g[i] = MG[i];
      q.m_c[i] = nat_dcoef(MD[i] * dsc); q.m_p[i] = 0.0f;
    }
    q.f0 = f0 * 2.14f;
    q.denv = nat_dcoef(0.05f * dsc);
    q.g_body = 0.4f; q.g_noise = 0.0f;
    nat_bp(q, 1500.0f * bright, 0.8f);
  }
}

/* --- v39: RIDE KIT (the jazz kit) — the kit pieces re-voiced:
 * the cymbal slot is a RIDE (three long metallic modes + a noise
 * wash: a ping that can carry a pattern), the hats and snare are
 * BRUSHES (soft noise swishes), the rest is the acoustic kit. */
static void nat_strike_ridekit(NativeState &st, int piece, float vel,
                               float t, float h, float m, float d)
{
  float dsc = 0.4f + 1.8f * d;
  float tune = 0.9f + 0.2f * m;
  NSlot &s = nat_slot(st);
  switch (piece) {
  case PC_CYM: {   /* the ride itself */
    nat_slot_init(s, 4, vel, 1.6f * dsc + 0.1f);
    static const float RF[3] = { 324.0f, 447.0f, 591.0f };
    static const float RG[3] = { 1.0f, 0.62f, 0.40f };
    static const float RD[3] = { 1.5f, 1.05f, 0.7f };
    for (int i = 0; i < 3; i++) {
      s.m_f[i] = RF[i] * tune; s.m_g[i] = RG[i];
      s.m_c[i] = nat_dcoef(RD[i] * dsc); s.m_p[i] = 0.0f;
    }
    s.f0 = RF[0] * tune;
    s.denv = nat_dcoef(1.6f * dsc);
    s.g_body = 0.85f; s.g_noise = 0.30f;
    nat_bp(s, 6300.0f * (0.7f + 0.6f * t), 0.7f);
    break;
  }
  case PC_HATC: case PC_HATO: {   /* brushes on the snare head's neighbour: a swish */
    float len = (piece == PC_HATC ? 0.16f : 0.42f) * dsc;
    nat_slot_init(s, 2, vel, len + 0.03f);
    s.f0 = 5200.0f * (0.7f + 0.6f * t); s.f1 = 0.0f;
    s.denv = nat_dcoef(len); s.dpenv = s.denv;
    s.g_body = 0.0f; s.g_noise = 0.5f;
    nat_bp(s, s.f0, 0.7f);
    break;
  }
  case PC_SNARE:   /* a brushed snare: noise-led, soft body */
    nat_slot_init(s, 1, vel, 0.22f * dsc + 0.05f);
    s.f0 = 186.0f * tune; s.f1 = 1900.0f * (0.7f + 0.6f * t);
    s.denv = nat_dcoef(0.18f * dsc); s.dpenv = nat_dcoef(0.09f * dsc);
    s.g_body = 0.35f; s.g_noise = 0.7f;
    nat_bp(s, s.f1, 1.0f);
    break;
  default:
    nat_strike_modal(st, piece, vel, t, h, m, d);
    break;
  }
}

/* ------------------------------------------------ native: continuous ---
 * The melodic native voices. They share the continuous state: a
 * glided note, a strike envelope, and the wrapper's gate (held
 * between steps, one low block per step — releases are slower
 * than the gap, so the gate reads as legato).
 */

/* ACID BASS (canonical 303): one oscillator through a resonant
 * lowpass whose cutoff rides the strike envelope; accents (hard
 * strikes) bite harder and die faster; the note glides. */
static void nat_acid_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  float tim = v->patch.timbre, har = v->patch.harmonics;
  float mor = v->patch.morph, dec = v->patch.decay;
  if (strike) {
    st.c_env = v->mod.level > 0.8f ? 1.35f : 1.0f;
    st.c_t = 0.0f;
    st.c_vel = v->mod.level;
  }
  float target = v->mod.note;
  float denv = nat_dcoef(0.15f + 0.85f * dec * (st.c_env > 1.1f ? 0.55f : 1.0f));
  float cutoff_base = 180.0f * powf(2.0f, tim * 4.5f);
  float q = 0.7f + har * 9.0f;
  float cf = nat_clamp(cutoff_base * (0.3f + 1.9f * st.c_env), 60.0f, 12000.0f);
  float w = 6.2831853f * cf / NAT_SR, alpha = sinf(w) / (2.0f * q), cw = cosf(w);
  float a0 = 1.0f + alpha;
  float b0 = ((1.0f - cw) * 0.5f) / a0, b1 = (1.0f - cw) / a0, b2 = b0;
  float a1 = -2.0f * cw / a0, a2 = (1.0f - alpha) / a0;
  /* the biquad history rides c_ph[0..3] (x1, x2, y1, y2) */
  for (uint32_t i = 0; i < n; i++) {
    st.c_note += (target - st.c_note) * 0.045f;   /* the glide */
    float f = nat_note_hz(st.c_note);
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float saw = 2.0f * st.c_phase - 1.0f;
    float sq = st.c_phase < 0.5f ? 1.0f : -1.0f;
    float osc = saw * (1.0f - mor) + sq * mor;
    float y = b0 * osc + b1 * st.c_ph[0] + b2 * st.c_ph[1] - a1 * st.c_ph[2] - a2 * st.c_ph[3];
    st.c_ph[1] = st.c_ph[0]; st.c_ph[0] = osc;
    st.c_ph[3] = st.c_ph[2]; st.c_ph[2] = y;
    float g = gate ? (0.25f + 0.75f * st.c_env) : st.c_env * 0.6f;
    out[i] = y * g * 0.75f * (0.4f + 0.6f * st.c_vel);
    st.c_env *= denv;
    st.c_t += 1.0f / NAT_SR;
  }
}

/* ORGAN (canonical drawbar): nine footage partials, registration
 * by MORPH (flute -> full -> bright + percussion), a key click on
 * the strike, sustain while the gate holds, a ~60 ms release. */
static void nat_organ_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  static const float FOOT[9] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.33f, 6.0f, 8.0f };
  static const float REG[3][9] = {
    { 1.0f, 0.0f, 0.9f, 0.0f, 0.6f, 0.0f, 0.0f, 0.0f, 0.3f },
    { 0.62f, 0.62f, 0.62f, 0.62f, 0.62f, 0.62f, 0.62f, 0.62f, 0.62f },
    { 0.9f, 0.7f, 0.9f, 0.8f, 0.6f, 0.8f, 0.7f, 0.9f, 0.9f },
  };
  float mor = v->patch.morph;
  float rp = mor * 2.0f;
  int r0 = rp >= 1.0f ? 1 : 0;
  float rf = rp - (float)r0;
  int r1 = r0 + 1 > 2 ? 2 : r0 + 1;
  float gains[9];
  for (int i = 0; i < 9; i++) gains[i] = REG[r0][i] * (1.0f - rf) + REG[r1][i] * rf;
  float f0 = nat_note_hz(v->mod.note);
  float lp_c = expf(-6.2831853f * (2500.0f + 7500.0f * v->patch.timbre) / NAT_SR);
  float perc = (mor > 0.66f) ? (mor - 0.66f) * 3.0f : 0.0f;
  if (strike) st.c_t = 0.0f;
  for (uint32_t i = 0; i < n; i++) {
    float target = gate ? 1.0f : 0.0f;
    float rate = gate ? 0.06f : 0.012f;
    st.c_env += (target - st.c_env) * rate;
    float s = 0.0f;
    for (int p = 0; p < 9; p++) {
      st.c_ph[p] += f0 * FOOT[p] / NAT_SR;
      if (st.c_ph[p] >= 1.0f) st.c_ph[p] -= 1.0f;
      s += sinf(6.2831853f * st.c_ph[p]) * gains[p];
    }
    if (perc > 0.0f && st.c_t < 0.25f) {
      st.c_phase2 += f0 * 4.0f / NAT_SR; if (st.c_phase2 >= 1.0f) st.c_phase2 -= 1.0f;
      s += sinf(6.2831853f * st.c_phase2) * perc * expf(-st.c_t * 18.0f) * 0.7f;
    }
    st.c_t += 1.0f / NAT_SR;
    float click = (strike && st.c_t < 0.004f) ? nat_noise(st.c_nz) * 0.12f * v->patch.harmonics : 0.0f;
    st.c_lp += (1.0f - lp_c) * ((s * 0.30f + click) - st.c_lp);
    out[i] = st.c_lp * st.c_env * (0.35f + 0.65f * v->mod.level);
  }
}

/* FORMANT (the vocal family, completed): a glottal pulse through
 * three resonant formants; MORPH sweeps the vowel A-E-I-O-U,
 * TIMBRE shifts the voice's size, HARMONICS adds breath. */
static void nat_formant_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  static const float VOW[5][3] = {
    { 730.0f, 1090.0f, 2440.0f }, { 530.0f, 1840.0f, 2480.0f },
    { 270.0f, 2290.0f, 3010.0f }, { 570.0f, 840.0f, 2410.0f },
    { 440.0f, 1020.0f, 2240.0f },
  };
  static const float VQ[3] = { 9.0f, 11.0f, 13.0f };
  static const float VG[3] = { 1.0f, 0.55f, 0.28f };
  float vp = v->patch.morph * 4.0f;
  int vi = vp >= 4.0f ? 3 : (int)vp;
  float vf = vp - (float)vi;
  float size = 0.85f + 0.35f * (1.0f - v->patch.timbre);
  float fqs[3];
  for (int i = 0; i < 3; i++) fqs[i] = (VOW[vi][i] * (1.0f - vf) + VOW[vi + 1][i] * vf) * size;
  if (strike) { st.c_env = 1.0f; st.c_t = 0.0f; }
  float denv = nat_dcoef(0.5f + 2.2f * v->patch.decay);
  float f0 = nat_note_hz(v->mod.note);
  float kk[3], rr[3];
  for (int i = 0; i < 3; i++) {
    rr[i] = expf(-3.14159f * (fqs[i] / VQ[i]) / NAT_SR);
    kk[i] = 2.0f * rr[i] * cosf(6.2831853f * fqs[i] / NAT_SR);
  }
  float y1[3] = { st.c_ph[0], st.c_ph[2], st.c_ph[4] };
  float y2[3] = { st.c_ph[1], st.c_ph[3], st.c_ph[5] };
  for (uint32_t i = 0; i < n; i++) {
    st.c_phase += f0 / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float pulse = st.c_phase < 0.12f ? 1.0f - st.c_phase / 0.12f : 0.0f;
    float src = pulse * 1.6f - 0.35f + nat_noise(st.c_nz) * v->patch.harmonics * 0.22f;
    float s = 0.0f;
    for (int fi = 0; fi < 3; fi++) {
      float y = src * VG[fi] * (1.0f - rr[fi]) + kk[fi] * y1[fi] - rr[fi] * rr[fi] * y2[fi];
      y2[fi] = y1[fi]; y1[fi] = y;
      s += y;
    }
    float g = gate ? (0.35f + 0.65f * st.c_env) : st.c_env * 0.5f;
    out[i] = s * g * 0.40f * (0.4f + 0.6f * v->mod.level);
    st.c_env *= denv;
    st.c_t += 1.0f / NAT_SR;
  }
  st.c_ph[0] = y1[0]; st.c_ph[1] = y2[0];
  st.c_ph[2] = y1[1]; st.c_ph[3] = y2[1];
  st.c_ph[4] = y1[2]; st.c_ph[5] = y2[2];
}

/* WOBBLE (v39, the dubstep voice — built ADDITIVE on Ian's
 * instruction, not as an LFO on a filter): a stack of nine
 * harmonics over a sub, whose upper partials are swept in and
 * out by a tempo-synced LFO — the spectral movement IS the
 * wobble. MORPH picks the LFO's division of the beat (the rates
 * dubstep automates: quarter, dotted, 8th, triplet, 16th),
 * HARMONICS is the sweep's depth, TIMBRE the stack's brightness,
 * DECAY the release. The same voice at gentler depths is
 * neurofunk's morphing mid-bass. */
static void nat_wobble_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  float tim = v->patch.timbre, har = v->patch.harmonics;
  float mor = v->patch.morph, dec = v->patch.decay;
  if (strike) { st.c_env = 1.0f; st.c_t = 0.0f; st.c_vel = v->mod.level; }
  static const float DIV[6] = { 0.25f, 0.375f, 0.5f, 0.6667f, 1.0f, 2.0f };   /* LFO cycles per beat */
  int bpm = ps_bpm(); if (bpm < 50) bpm = 50; if (bpm > 250) bpm = 250;
  float rate = (float)bpm / 60.0f * DIV[(int)(mor * 5.99f)];
  float f0 = nat_note_hz(v->mod.note);
  float denv = nat_dcoef(0.25f + 1.6f * dec);
  float roll = 1.9f - 1.3f * tim;   /* the partial gains' rolloff exponent */
  for (uint32_t i = 0; i < n; i++) {
    st.wob_ph += rate / NAT_SR;
    if (st.wob_ph >= 1.0f) st.wob_ph -= 1.0f;
    float lfo = 0.5f + 0.5f * sinf(6.2831853f * st.wob_ph);
    float cut = 1.0f + lfo * (1.0f + 8.0f * har);   /* the sweep's reach, in partials */
    st.c_phase += f0 * 0.5f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float s = sinf(6.2831853f * st.c_phase) * 0.55f;   /* the sub */
    for (int k = 1; k <= 9; k++) {
      st.c_ph[k - 1] += f0 * (float)k / NAT_SR;
      if (st.c_ph[k - 1] >= 1.0f) st.c_ph[k - 1] -= 1.0f;
      float open = cut - (float)(k - 1);
      if (open <= 0.0f) continue;
      if (open > 1.0f) open = 1.0f;
      s += sinf(6.2831853f * st.c_ph[k - 1]) * open / powf((float)k, roll);
    }
    float g = gate ? (0.30f + 0.70f * st.c_env) : st.c_env * 0.6f;
    out[i] = s * g * 0.42f * (0.4f + 0.6f * st.c_vel);
    st.c_env *= denv;
    st.c_t += 1.0f / NAT_SR;
  }
}

/* REESE (v39, the drum & bass bass): three saws detuned against
 * each other so the stack beats slowly, over a sine sub an
 * octave under the note (the classic pairing: the movement up
 * top, the weight below). Through one low pole (TIMBRE).
 * HARMONICS widens the detune (the movement's speed), MORPH
 * leans saw-vs-sub, DECAY the release. */
static void nat_reese_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  float tim = v->patch.timbre, har = v->patch.harmonics;
  float mor = v->patch.morph, dec = v->patch.decay;
  if (strike) { st.c_env = 1.0f; st.c_t = 0.0f; st.c_vel = v->mod.level; }
  float f0 = nat_note_hz(v->mod.note);
  float det = 1.0f + (0.0025f + 0.014f * har);   /* the outer saws' ratio */
  float denv = nat_dcoef(0.3f + 1.9f * dec);
  float lp_c = expf(-6.2831853f * (500.0f + 5500.0f * tim) / NAT_SR);
  for (uint32_t i = 0; i < n; i++) {
    float saw = 0.0f;
    const float rt[3] = { 1.0f / det, 1.0f, det };
    for (int k = 0; k < 3; k++) {
      st.c_ph[k] += f0 * rt[k] / NAT_SR;
      if (st.c_ph[k] >= 1.0f) st.c_ph[k] -= 1.0f;
      saw += 2.0f * st.c_ph[k] - 1.0f;
    }
    st.c_phase += f0 * 0.5f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float sub = sinf(6.2831853f * st.c_phase);
    float mix = saw * (0.34f - 0.14f * mor) + sub * (0.45f + 0.55f * mor);
    st.c_lp += (1.0f - lp_c) * (mix - st.c_lp);
    float g = gate ? (0.30f + 0.70f * st.c_env) : st.c_env * 0.6f;
    out[i] = st.c_lp * g * 0.8f * (0.4f + 0.6f * st.c_vel);
    st.c_env *= denv;
    st.c_t += 1.0f / NAT_SR;
  }
}

/* EP (v39, the modelled electric piano): four partials struck
 * together — the tine (a fast-decaying inharmonic pair) over the
 * tone bar (the fundamental and its octave, decaying slowly).
 * While the gate holds, the bar partials sustain at a floor (a
 * Rhodes under a held key); released, everything falls with
 * DECAY. HARMONICS is the hammer's hardness (its tick + the
 * tine's share), TIMBRE the pickup's brightness. */
static void nat_ep_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  static const float PR[4] = { 1.0f, 2.0f, 3.98f, 7.91f };
  static const float PG[4] = { 1.0f, 0.48f, 0.34f, 0.13f };
  float dec = v->patch.decay, har = v->patch.harmonics;
  if (strike) {
    st.c_t = 0.0f;
    st.c_vel = v->mod.level;
    for (int k = 0; k < 4; k++) st.c_ph2[k] = PG[k] * (k >= 2 ? 0.4f + 1.3f * har : 1.0f);
  }
  float f0 = nat_note_hz(v->mod.note);
  float d0 = nat_dcoef(1.1f + 2.6f * dec), d1 = nat_dcoef(0.8f + 1.9f * dec);
  float d2 = nat_dcoef(0.22f + 0.45f * dec), d3 = nat_dcoef(0.07f);
  const float dc[4] = { d0, d1, d2, d3 };
  float lp_c = expf(-6.2831853f * (2200.0f + 6800.0f * v->patch.timbre) / NAT_SR);
  for (uint32_t i = 0; i < n; i++) {
    float s = 0.0f;
    for (int k = 0; k < 4; k++) {
      st.c_ph[k] += f0 * PR[k] / NAT_SR;
      if (st.c_ph[k] >= 1.0f) st.c_ph[k] -= 1.0f;
      s += sinf(6.2831853f * st.c_ph[k]) * st.c_ph2[k];
      st.c_ph2[k] *= dc[k];
      if (gate && k < 2) {   /* the bar sustains under a held key */
        float fl = k == 0 ? 0.30f : 0.13f;
        if (st.c_ph2[k] < fl) st.c_ph2[k] = fl;
      }
    }
    if (strike && st.c_t < 0.004f)
      s += nat_noise(st.c_nz) * har * 0.20f;   /* the hammer tick */
    st.c_lp += (1.0f - lp_c) * (s - st.c_lp);
    out[i] = st.c_lp * 0.55f * (0.4f + 0.6f * st.c_vel);
    st.c_t += 1.0f / NAT_SR;
  }
}

/* GUITAR (v39): a Karplus-Strong string with a driven, gated
 * output — the three behaviours the audit names from one
 * machine: DECAY is the string's ring (short + MORPH low = the
 * palm-muted chug), HARMONICS the drive, TIMBRE the loop's
 * damping (dark thud to bright jangle), MORPH the gate's length
 * (staccato chops to open strums). */
static void nat_guitar_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  float tim = v->patch.timbre, har = v->patch.harmonics;
  float mor = v->patch.morph, dec = v->patch.decay;
  if (strike) {
    float f0 = nat_note_hz(v->mod.note);
    int len = (int)(NAT_SR / (f0 < 40.0f ? 40.0f : f0) + 0.5f);
    if (len < 16) len = 16;
    if (len > 1024) len = 1024;
    st.gtr_len = len;
    st.gtr_idx = 0;
    st.c_env = 1.0f;
    st.c_t = 0.0f;
    st.c_vel = v->mod.level;
    for (int k = 0; k < len; k++)
      st.gtr_buf[k] = nat_noise(st.c_nz) * (0.5f + 0.5f * v->mod.level);
  }
  if (!st.gtr_len) { for (uint32_t i = 0; i < n; i++) out[i] = 0.0f; return; }
  float rho = 0.988f + 0.0115f * dec;              /* the loop's loss (ring length) */
  float s_mix = 0.35f + 0.65f * tim;               /* the KS blend: low = dark thud, high = bright */
  float drive = 1.0f + 3.0f * har;
  float tau = 0.06f + 1.9f * mor * mor;             /* the gate's length, s */
  float genv = nat_dcoef(tau);
  for (uint32_t i = 0; i < n; i++) {
    int idx = st.gtr_idx;
    int nxt = idx + 1 >= st.gtr_len ? 0 : idx + 1;
    float y = st.gtr_buf[idx];
    st.gtr_buf[idx] = rho * ((1.0f - s_mix) * y + s_mix * 0.5f * (y + st.gtr_buf[nxt]));
    st.gtr_idx = nxt;
    float d = y * drive;
    float soft = d / (1.0f + (d < 0.0f ? -d : d));   /* the drive's soft clip */
    float g = gate ? 1.0f : st.c_env;
    out[i] = soft * g * 0.85f * (0.4f + 0.6f * st.c_vel);
    if (!gate) st.c_env *= genv;
    st.c_t += 1.0f / NAT_SR;
  }
}

/* HOOVER (v39, the rave stab): three saws stacked on a pitch
 * envelope that sweeps UP into the note over the first ~200 ms
 * (the Alpha Juno gesture), the stack's detune breathing with
 * HARMONICS, a square sub under it, one low pole over the lot
 * (TIMBRE). DECAY is the stab's fall. */
static void nat_hoover_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  float tim = v->patch.timbre, har = v->patch.harmonics;
  float dec = v->patch.decay;
  if (strike) { st.c_env = 1.0f; st.c_t = 0.0f; st.c_vel = v->mod.level; }
  float f0 = nat_note_hz(v->mod.note);
  float denv = nat_dcoef(0.2f + 1.4f * dec);
  float lp_c = expf(-6.2831853f * (900.0f + 8100.0f * tim) / NAT_SR);
  for (uint32_t i = 0; i < n; i++) {
    float pm = 0.5f + 0.5f * (1.0f - expf(-st.c_t * 10.0f));   /* the sweep up */
    float det = 1.0f + (0.002f + 0.010f * har) * (0.7f + 0.3f * sinf(6.2831853f * 0.7f * st.c_t));
    const float rt[3] = { 1.0f / det, 1.0f, det };
    float s = 0.0f;
    for (int k = 0; k < 3; k++) {
      st.c_ph[k] += f0 * pm * rt[k] / NAT_SR;
      if (st.c_ph[k] >= 1.0f) st.c_ph[k] -= 1.0f;
      s += 2.0f * st.c_ph[k] - 1.0f;
    }
    st.c_phase += f0 * pm * 0.5f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    s += (st.c_phase < 0.5f ? 0.8f : -0.8f);
    st.c_lp += (1.0f - lp_c) * (s * 0.30f - st.c_lp);
    float g = gate ? (0.30f + 0.70f * st.c_env) : st.c_env * 0.6f;
    out[i] = st.c_lp * g * 0.9f * (0.4f + 0.6f * st.c_vel);
    st.c_env *= denv;
    st.c_t += 1.0f / NAT_SR;
  }
}

/* ANIMAL: twelve synthesised calls, one per pitch class — owl,
 * cat, bird, whale, frog, dog, cow, bee, cricket, wolf, gull,
 * cuckoo. MORPH browses the family (it shifts the variant),
 * TIMBRE scales the pitch, DECAY stretches the call. No samples. */
static float nat_animal_sample(NativeState &st, int var, float t, float dur_sc, int gate, macro_voice_t *v)
{
  float ps = 0.8f + 0.45f * v->patch.timbre;   /* pitch scale */
  float ph = st.c_phase, ph2 = st.c_phase2;
  float out = 0.0f;
  float tt = t * dur_sc;
  switch (var) {
  case 0: {   /* OWL: two soft hoots */
    float f = 355.0f * ps * (1.0f + 0.03f * sinf(6.2831853f * 5.0f * tt));
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float e = 0.0f;
    if (tt < 0.4f) e = sinf(3.14159f * tt / 0.4f);
    else if (tt > 0.55f && tt < 1.05f) e = sinf(3.14159f * (tt - 0.55f) / 0.5f);
    out = sinf(6.2831853f * st.c_phase) * e;
    break;
  }
  case 1: {   /* CAT: the meow — a formant glide */
    float g = tt < 0.35f ? tt / 0.35f : 1.0f - (tt - 0.35f) / 0.75f;
    if (g < 0.0f) g = 0.0f;
    float f = (480.0f + 430.0f * g) * ps * (1.0f + (tt > 0.25f ? 0.02f * sinf(6.2831853f * 5.5f * tt) : 0.0f));
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float saw = 2.0f * st.c_phase - 1.0f;
    float bp_f = (850.0f + 600.0f * g) * ps;
    float lp_c = expf(-6.2831853f * bp_f / NAT_SR);
    st.an_lp += (1.0f - lp_c) * (saw - st.an_lp);
    float e = tt < 1.1f ? sinf(3.14159f * (tt / 1.1f < 1.0f ? tt / 1.1f : 1.0f)) : 0.0f;
    out = (saw - st.an_lp * 0.6f) * e * 0.8f;
    break;
  }
  case 2: {   /* BIRD: warbling chirps */
    float chirp = (tt < 0.18f) || (tt > 0.26f && tt < 0.44f) || (tt > 0.52f && tt < 0.75f) ? 1.0f : 0.0f;
    float f = (4300.0f + 1700.0f * sinf(6.2831853f * 13.0f * tt)) * ps;
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    out = sinf(6.2831853f * st.c_phase) * chirp * (tt < 0.8f ? 1.0f : 0.0f);
    break;
  }
  case 3: {   /* WHALE: the slow song glide */
    float g = tt < 1.1f ? tt / 1.1f : 1.0f - (tt - 1.1f) / 1.3f;
    if (g < 0.0f) g = 0.0f; if (g > 1.0f) g = 1.0f;
    float f = (240.0f + 660.0f * g * g) * ps;
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    st.c_phase2 += f * 2.0f / NAT_SR; if (st.c_phase2 >= 1.0f) st.c_phase2 -= 1.0f;
    float e = sinf(3.14159f * (tt / 2.4f < 1.0f ? tt / 2.4f : 1.0f));
    out = (sinf(6.2831853f * st.c_phase) + 0.3f * sinf(6.2831853f * st.c_phase2)) * e * 0.8f;
    break;
  }
  case 4: {   /* FROG: three chopped croaks */
    float burst = (tt < 0.1f) || (tt > 0.19f && tt < 0.29f) || (tt > 0.38f && tt < 0.5f) ? 1.0f : 0.0f;
    st.c_phase += 88.0f * ps / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float am = (fmodf(tt * 28.0f, 1.0f) < 0.6f) ? 1.0f : 0.2f;
    out = (st.c_phase < 0.5f ? 1.0f : -1.0f) * burst * am * 0.6f;
    break;
  }
  case 5: {   /* DOG: two barks */
    float bark = (tt < 0.13f) || (tt > 0.24f && tt < 0.37f) ? 1.0f : 0.0f;
    float lt = tt < 0.2f ? tt : tt - 0.24f;
    float f = (320.0f - 700.0f * lt) * ps; if (f < 90.0f) f = 90.0f;
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    out = (sinf(6.2831853f * st.c_phase) * 0.8f + nat_noise(st.c_nz) * 0.35f) * bark * expf(-lt * 9.0f);
    break;
  }
  case 6: {   /* COW: the moo */
    float e = tt < 0.18f ? tt / 0.18f : (tt > 1.15f ? (1.45f - tt) / 0.3f : 1.0f);
    if (e < 0.0f) e = 0.0f;
    float f = 163.0f * ps * (1.0f + (tt > 0.5f ? 0.015f * sinf(6.2831853f * 4.5f * tt) : 0.0f));
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float saw = 2.0f * st.c_phase - 1.0f;
    float lp_c = expf(-6.2831853f * 720.0f * ps / NAT_SR);
    st.an_lp += (1.0f - lp_c) * (saw - st.an_lp);
    out = st.an_lp * e * 0.9f;
    break;
  }
  case 7: {   /* BEE: buzzes while the gate holds */
    st.c_phase += 185.0f * ps * (1.0f + 0.05f * sinf(6.2831853f * 0.7f * tt)) / NAT_SR;
    if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float saw = 2.0f * st.c_phase - 1.0f;
    float am = 0.7f + 0.3f * sinf(6.2831853f * 11.0f * tt);
    float e = gate ? (tt < 0.1f ? tt / 0.1f : 1.0f) : expf(-(tt) * 6.0f);
    out = saw * am * e * 0.45f;
    break;
  }
  case 8: {   /* CRICKET: pulse-train song */
    float pulse = fmodf(tt * 21.0f, 1.0f) < 0.45f ? 1.0f : 0.0f;
    st.c_phase += 4300.0f * ps / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float e = tt < 0.9f ? sinf(3.14159f * tt / 0.9f * 0.5f + 0.2f) : 0.0f;
    out = sinf(6.2831853f * st.c_phase) * pulse * e * 0.5f;
    break;
  }
  case 9: {   /* WOLF: the howl */
    float g = tt < 0.9f ? tt / 0.9f : (tt > 1.9f ? 1.0f - (tt - 1.9f) / 0.6f : 1.0f);
    if (g < 0.0f) g = 0.0f;
    float f = (540.0f + 390.0f * g) * ps * (1.0f + 0.012f * sinf(6.2831853f * 5.0f * tt) * (tt > 0.6f ? 1.0f : 0.3f));
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    st.c_phase2 += f * 2.0f / NAT_SR; if (st.c_phase2 >= 1.0f) st.c_phase2 -= 1.0f;
    float e = tt < 2.5f ? sinf(3.14159f * (tt / 2.5f < 1.0f ? tt / 2.5f : 1.0f)) : 0.0f;
    out = (sinf(6.2831853f * st.c_phase) + 0.2f * sinf(6.2831853f * st.c_phase2)) * e * 0.85f;
    break;
  }
  case 10: {   /* GULL: two descending cries */
    float lt = tt < 0.34f ? tt : (tt > 0.48f ? tt - 0.48f : 99.0f);
    float on = lt < 0.3f ? 1.0f : 0.0f;
    float f = (1500.0f - 1900.0f * lt) * ps; if (f < 700.0f) f = 700.0f;
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    float saw = 2.0f * st.c_phase - 1.0f;
    float lp_c = expf(-6.2831853f * 1600.0f / NAT_SR);
    st.an_lp += (1.0f - lp_c) * (saw - st.an_lp);
    out = st.an_lp * on * expf(-lt * 2.0f) * 0.8f;
    break;
  }
  default: {   /* CUCKOO: two tones, minor third down */
    float f = tt < 0.24f ? 840.0f * ps : 655.0f * ps;
    float on = (tt < 0.24f) || (tt > 0.34f && tt < 0.72f) ? 1.0f : 0.0f;
    st.c_phase += f / NAT_SR; if (st.c_phase >= 1.0f) st.c_phase -= 1.0f;
    out = sinf(6.2831853f * st.c_phase) * on * 0.8f;
    break;
  }
  }
  (void)ph; (void)ph2;
  return out;
}

static void nat_animal_render(macro_voice_t *v, float *out, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  if (strike) {
    int pc = ((int)(v->mod.note + 0.5f) % 12 + 12) % 12;
    int shift = (int)(v->patch.morph * 3.99f);
    st.c_variant = (pc + shift) % 12;
    st.c_t = 0.0f;
    st.c_vel = v->mod.level;
  }
  float dur_sc = 1.0f / (0.6f + 0.9f * v->patch.decay);
  float breath = v->patch.harmonics;
  for (uint32_t i = 0; i < n; i++) {
    float s = nat_animal_sample(st, st.c_variant, st.c_t, dur_sc, gate, v);
    if (breath > 0.05f)
      s += nat_noise(st.c_nz) * breath * 0.05f * (s != 0.0f ? 1.0f : 0.0f);
    out[i] = s * 0.62f * (0.4f + 0.6f * st.c_vel);
    st.c_t += 1.0f / NAT_SR;
    if (st.c_t > 4.0f) st.c_t = 4.0f;
  }
}

/* SAMPLER (Stage F): plays the SD bank (part_samples.h). On
 * ATMOS it is a bed — the nasa/loops material loops, MORPH picks
 * the bed. Everywhere else it is one-shots — orations, picked by
 * pitch class; on EVENTS a pending sting (a fresh world, WARP at
 * 100) takes the next strike. An empty bank is silent: a sampler
 * with no card samples has nothing to say. */
static void nat_sampler_render(macro_voice_t *v, float *out, uint32_t n, int strike)
{
  NativeState &st = v->nat;
  int bed_mode = (v->part_hint == 5);   /* PART_ATMOS */
  float lp_c = expf(-6.2831853f * (1500.0f + 10500.0f * v->patch.timbre) / NAT_SR);
  if (bed_mode) {
    int nb = samples_beds();
    if (nb <= 0) { for (uint32_t i = 0; i < n; i++) out[i] = 0.0f; return; }
    int want = (int)(v->patch.morph * (float)nb);
    if (want >= nb) want = nb - 1;
    if (!st.smp_data || st.smp_idx != want || !st.smp_bed) {
      int len = 0;
      const int16_t *d = samples_bed_data(want, &len);
      st.smp_old = st.smp_data; st.smp_old_len = st.smp_len; st.smp_old_pos = st.smp_pos;
      st.smp_data = d; st.smp_len = len; st.smp_idx = want; st.smp_bed = 1;
      st.smp_pos = 0.0f; st.smp_fade = 512;
    }
    for (uint32_t i = 0; i < n; i++) {
      float s = 0.0f;
      if (st.smp_data && st.smp_len > 0) {
        int idx = (int)st.smp_pos;
        float fr = st.smp_pos - (float)idx;
        int i0 = idx % st.smp_len, i1 = (idx + 1) % st.smp_len;
        s = (st.smp_data[i0] * (1.0f - fr) + st.smp_data[i1] * fr) * (1.0f / 32768.0f);
        st.smp_pos += 1.0f;
        if (st.smp_pos >= (float)st.smp_len) st.smp_pos -= (float)st.smp_len;
      }
      if (st.smp_fade > 0 && st.smp_old && st.smp_old_len > 0) {
        int idx = (int)st.smp_old_pos;
        float o = st.smp_old[idx % st.smp_old_len] * (1.0f / 32768.0f);
        float g = 1.0f - (float)st.smp_fade / 512.0f;
        s = s * g + o * (1.0f - g);
        st.smp_old_pos += 1.0f;
        if (st.smp_old_pos >= (float)st.smp_old_len) st.smp_old_pos = 0.0f;
        st.smp_fade--;
      }
      st.smp_lp_state += (1.0f - lp_c) * (s - st.smp_lp_state);
      out[i] = st.smp_lp_state * 0.85f;
    }
    return;
  }
  /* one-shots */
  if (strike) {
    const int16_t *d = NULL;
    int len = 0;
    if (v->part_hint == 4 && samples_take_sting())   /* PART_EVENTS takes the sting */
      d = samples_sting_data(&len);
    if (!d) {
      int nshots = samples_oneshots();
      if (nshots > 0) {
        int pc = ((int)(v->mod.note + 0.5f) % 12 + 12) % 12;
        d = samples_oneshot_data(pc % nshots, &len);
      }
    }
    if (d && len > 0) {
      st.smp_data = d; st.smp_len = len; st.smp_pos = 0.0f; st.smp_playing = 1;
      float r = powf(2.0f, (v->mod.note - 60.0f) / 12.0f);
      st.smp_rate = r < 0.5f ? 0.5f : r > 2.0f ? 2.0f : r;
      st.c_vel = v->mod.level;
    }
  }
  float fade_n = 0.25f + 0.75f * v->patch.decay;   /* DECAY: the tail the performer allows */
  for (uint32_t i = 0; i < n; i++) {
    float s = 0.0f;
    if (st.smp_playing && st.smp_data) {
      int idx = (int)st.smp_pos;
      if (idx >= st.smp_len) { st.smp_playing = 0; }
      else {
        float fr = st.smp_pos - (float)idx;
        int i1 = idx + 1 < st.smp_len ? idx + 1 : idx;
        s = (st.smp_data[idx] * (1.0f - fr) + st.smp_data[i1] * fr) * (1.0f / 32768.0f);
        float prog = st.smp_pos / (float)st.smp_len;
        if (prog > fade_n) s *= 1.0f - (prog - fade_n) / (1.0f - fade_n + 0.001f);
        st.smp_pos += st.smp_rate;
      }
    }
    st.smp_lp_state += (1.0f - lp_c) * (s - st.smp_lp_state);
    out[i] = st.smp_lp_state * 0.9f * (0.4f + 0.6f * st.c_vel);
  }
}

/* ------------------------------------------------ wf12: user breaks ---
 * The breaks/ folder (part_samples.c, category 3). A file is
 * trusted to be exactly FOUR bars — 16 beats (Ian's correction,
 * 2026-12-19: his loops are 4-bar loops; the shipped starter,
 * 4bar_break.wav, is one) — and is time-stretched live so those
 * 4 bars occupy exactly 4 bars at the global BPM, following BPM
 * changes block by block. MORPH is the stretch flavour: fully
 * left = repitch (the source plays at len/loop rate, pitch rides
 * with tempo); fully right = pitch-preserving granular (grains
 * of 2048 source frames, Hann-windowed, launched every 512
 * output frames from the loop position, playing at rate 1.0);
 * between, a continuous crossfade of the two. The 4 bars are
 * sliced into 64 sixteenth slices; a strike jumps the playhead
 * to the pitch class's slice (pc * 64 / 12, the synth path's
 * mapping scaled to 64) and refreshes presence exactly as the
 * synth path does — the stretched loop keeps turning underneath
 * at low presence. Folder empty: the synth path below, untouched.
 * The selection (which file) is the voice stepper's, read through
 * part_track.c's trk_file_sel (the MORPH knob keeps its flavour
 * job, so the file index cannot ride a knob axis). */
extern "C" int trk_file_sel(int part, int eng);
extern "C" double warp_break_loop_frames(int bpm)
{
  if (bpm < 50) bpm = 50;
  if (bpm > 250) bpm = 250;
  return 16.0 * 60.0 / (double)bpm * (double)host_audio_rate();   /* 4 bars = 16 beats, in the negotiated rate's frames (wf14) */
}
extern "C" int warp_break_slice_for_pc(int pc)
{
  pc = ((pc % 12) + 12) % 12;
  return pc * 64 / 12;   /* 0..58 of the 64 slices */
}
static float brk_interp(const int16_t *d, int len, float pos)
{
  int i0 = (int)pos;
  float fr = pos - (float)i0;
  i0 %= len; if (i0 < 0) i0 += len;
  int i1 = i0 + 1 < len ? i0 + 1 : 0;
  return (d[i0] * (1.0f - fr) + d[i1] * fr) * (1.0f / 32768.0f);
}
static void nat_breakbeat_file_render(macro_voice_t *v, float *out, uint32_t n, int strike, const int16_t *d, int len)
{
  NativeState &st = v->nat;
  int bpm = ps_bpm(); if (bpm < 50) bpm = 50; if (bpm > 250) bpm = 250;
  double loop = warp_break_loop_frames(bpm);          /* output frames per 4 bars */
  double rate = (double)len / loop;                   /* source frames per output frame (repitch) */
  float mor = v->patch.morph;
  /* wf14: free play's home is the transport. ps_cycle_pos() is
   * the cycle's position at this block's end (ps_render has just
   * advanced across the block), so the block starts n frames
   * earlier; the position is read, never accumulated. A strike
   * still jumps the playhead to its slice (the wf12 design,
   * kept): the jump is measured in frames rendered since the
   * strike -- the same frame domain as the transport, so it
   * cannot drift -- and once the jumped playhead has turned one
   * full loop, free play resumes at the transport's position. */
  double phase = ps_cycle_pos() / (4.0 * 96.0) * loop - (double)n;   /* 384 ticks a cycle (4 bars x TPBAR 96); the block's start */
  if (strike) {
    int pc = ((int)(v->mod.note + 0.5f) % 12 + 12) % 12;
    st.bb_jump_pos = warp_break_slice_for_pc(pc) * loop / 64.0;
    st.bb_jump_age = 0.0;
    st.bb_jumped = 1; st.bb_jump_done = 0;
    st.brk_phase = (float)st.bb_jump_pos;
    st.bb_presence = 1.0f;
    for (int g = 0; g < 4; g++) st.brk_gage[g] = 1 << 30;   /* old grains die with the jump */
    st.brk_gnext = 0;
    st.c_vel = v->mod.level;
  }
  float gain = 0.22f + 0.78f * st.bb_presence;
  const int GRAIN = 2048, HOP = 512;
  for (uint32_t i = 0; i < n; i++) {
    if (st.bb_jump_done) { st.bb_jumped = 0; st.bb_jump_done = 0; }   /* the jump's turn completed last sample: re-locked */
    double pos;
    if (st.bb_jumped) {
      double jp = st.bb_jump_pos + st.bb_jump_age + (double)i;
      pos = jp;
      if (jp - st.bb_jump_pos >= loop) st.bb_jump_done = 1;   /* re-locks from the next sample */
    } else {
      pos = phase + (double)i;
      if (pos < 0.0) pos += loop; else if (pos >= loop) pos -= loop;
    }
    double src = pos * rate;         /* the loop position in source frames */
    float rep = brk_interp(d, len, (float)fmod(src, (double)len));
    float gran = 0.0f;
    if (mor > 0.001f) {
      if (st.brk_gnext <= 0) {                        /* launch a grain at the loop position */
        int slot = 0;
        for (int g = 0; g < 4; g++) if (st.brk_gage[g] >= st.brk_gage[slot]) slot = g;
        st.brk_gage[slot] = 0;
        st.brk_gpos[slot] = (float)fmod(src, (double)len);
        st.brk_gnext = HOP;
      }
      st.brk_gnext--;
      float wsum = 0.0f;
      for (int g = 0; g < 4; g++) {
        if (st.brk_gage[g] >= GRAIN) continue;
        float ph = (float)st.brk_gage[g] / (float)GRAIN;
        float w = 0.5f - 0.5f * cosf(6.2831853f * ph);   /* Hann */
        gran += brk_interp(d, len, st.brk_gpos[g] + (float)st.brk_gage[g]) * w;
        wsum += w;
        st.brk_gage[g]++;
      }
      if (wsum > 0.01f) gran /= wsum * 0.75f;         /* ~unity for the steady overlap */
    }
    float s = (rep * (1.0f - mor) + gran * mor) * gain * 0.9f * (0.4f + 0.6f * st.c_vel);
    out[i] = s;
    st.brk_phase = (float)pos;   /* wf14: kept current for continuity; the position itself is the transport's */
  }
  if (st.bb_jumped) st.bb_jump_age += (double)n;
  st.bb_presence *= expf(-((float)n / NAT_SR) / (2.0f * (60.0f / (float)bpm / 4.0f) * 16.0f));
}

/* INSPIRATION (wf12, DSP 43): Ian's orations as their own engine.
 * Simple by design (the brief's silence filled plainly, noted in
 * RELEASE-wf12.md): the selected oration (voice stepper, name
 * order) plays PITCHED at the strike's note (rate 2^((note-60)/12),
 * clamped 0.5..2) and LOOPS under the track until the next strike
 * re-picks/restarts it. TIMBRE is the low-pass colour, as on the
 * SAMPLER; DECAY trims the tail of each loop pass. An empty
 * orations folder is silent. SAMPLER/ATMOS behaviour is untouched
 * — this reads the same bank entries through the oration view. */
static void nat_inspiration_render(macro_voice_t *v, float *out, uint32_t n, int strike)
{
  NativeState &st = v->nat;
  int nor = samples_orations();
  float lp_c = expf(-6.2831853f * (1500.0f + 10500.0f * v->patch.timbre) / NAT_SR);
  if (nor <= 0) { for (uint32_t i = 0; i < n; i++) out[i] = 0.0f; return; }
  int want = trk_file_sel(v->part_hint, 44);
  if (want < 0) want = 0;
  if (want >= nor) want = nor - 1;
  if (strike) {
    int len = 0;
    const int16_t *d = samples_oration_data(want, &len);
    if (d && len > 0) {
      st.insp_data = d; st.insp_len = len; st.insp_idx = want;
      st.insp_pos = 0.0f; st.insp_playing = 1;
      float r = powf(2.0f, (v->mod.note - 60.0f) / 12.0f);
      st.insp_rate = r < 0.5f ? 0.5f : r > 2.0f ? 2.0f : r;
      st.insp_vel = v->mod.level;
    }
  } else if (st.insp_data && st.insp_idx != want) {
    int len = 0;                                     /* a step with no strike: follow it */
    const int16_t *d = samples_oration_data(want, &len);
    if (d && len > 0) { st.insp_data = d; st.insp_len = len; st.insp_idx = want; st.insp_pos = 0.0f; st.insp_playing = 1; }
  }
  for (uint32_t i = 0; i < n; i++) {
    float s = 0.0f;
    if (st.insp_playing && st.insp_data && st.insp_len > 0) {
      s = brk_interp(st.insp_data, st.insp_len, st.insp_pos);
      st.insp_pos += st.insp_rate;
      if (st.insp_pos >= (float)st.insp_len) st.insp_pos -= (float)st.insp_len;   /* looped */
    }
    st.insp_lp += (1.0f - lp_c) * (s - st.insp_lp);
    out[i] = st.insp_lp * 0.9f * (0.4f + 0.6f * st.insp_vel);
  }
}

/* BREAKBEAT: a synthesised break (the analogue kit, dry voicing)
 * on a loop at the live tempo, sliced and resequenced by the
 * track's strikes: a strike jumps the playhead to the pitch
 * class's slice of the current bar and refreshes the break's
 * presence — strikes keep it loud, silence lets it sink to a
 * quiet chug. HARMONICS the swing.
 *
 * v39: the loops are the actual breaks, transcribed.
 * PAT_AMEN is the Amen break (The Winstons, "Amen, Brother",
 * 1969; Gregory C. Coleman) in its canonical 4-bar form — bars
 * 1–2 the core groove, bar 3 the variation (the beat-4 snare
 * displaced to the & of 4), bar 4 the signature figure (empty
 * step 1, the early ghost, the kick pair on &/a of 1, the crash
 * step folded into its coincident kick — one piece per step is
 * this engine's format). Four published transcriptions agree on
 * every step (Elephant Drums' full tab; Beatmaker.au's step
 * grid; DrumMate's lesson; SuperTime Ultra's grid after Rowan
 * Oliver's TUBS score and Ainsworth's measured-onset study,
 * GMTH 2025, doi:10.31751/1224); the ride's 8ths ride the hat
 * piece, the ghosts are -2. Original tempo ~136 BPM.
 * PAT_THINK is the Think break (Lyn Collins, "Think (About
 * It)", 1972; John "Jabo" Starks): the famous one-bar cell of
 * the 1:21 "Yeah! Woo!" break, looped twice — one kick, the two
 * backbeats, three ghosts (steps 8, 12, 15 — Aphelion's
 * velocity-measured pattern data and Revolution808's
 * three-ghost count, over Hein's two-ghost reading, which puts
 * the middle ghost on step 11 instead: a one-bit variant,
 * documented in the v39 research note), and Starks' tambourine
 * on every 16th as the top layer (the hat piece). ~112 BPM.
 * SELECTION RULE (MORPH, the arrangement knob): below 0.4 the
 * Amen at full rate; 0.4 to 0.75 the Think cell; from 0.75 the
 * Amen at half-time. The rule is fixed and documented here and
 * in the RELEASE — a performer can rely on it. */
static void nat_breakbeat_render(macro_voice_t *v, float *out, uint32_t n, int strike)
{
  NativeState &st = v->nat;
  /* wf12: with files in breaks/, the files play (see above);
   * empty folder: the synth path below, untouched. */
  if (samples_breaks() > 0) {
    int want = trk_file_sel(v->part_hint, 28);
    int nb = samples_breaks();
    if (want < 0) want = 0;
    if (want >= nb) want = nb - 1;
    int len = 0;
    const int16_t *d = samples_break_data(want, &len);
    if (d && len > 0) { nat_breakbeat_file_render(v, out, n, strike, d, len); return; }
  }
  static const int8_t PAT_AMEN[64] = {
    PC_KICK, -1, PC_KICK, -1, PC_SNARE, -1, PC_HATC, -2, PC_HATC, -2, PC_KICK, PC_KICK, PC_SNARE, -1, PC_HATC, -2,
    PC_KICK, -1, PC_KICK, -1, PC_SNARE, -1, PC_HATC, -2, PC_HATC, -2, PC_KICK, PC_KICK, PC_SNARE, -1, PC_HATC, -2,
    PC_KICK, -1, PC_KICK, -1, PC_SNARE, -1, PC_HATC, -2, PC_HATC, -2, PC_KICK, -1, PC_HATC, -1, PC_SNARE, -1,
    PC_HATC, -2, PC_KICK, PC_KICK, PC_SNARE, -1, PC_HATC, -2, PC_HATC, -2, PC_KICK, -1, PC_HATC, -1, PC_SNARE, -1
  };
  static const int8_t PAT_THINK[32] = {
    PC_KICK, PC_HATC, PC_HATC, PC_HATC, PC_SNARE, PC_HATC, PC_HATC, -2, PC_HATC, PC_HATC, PC_HATC, -2, PC_SNARE, PC_HATC, -2, PC_HATC,
    PC_KICK, PC_HATC, PC_HATC, PC_HATC, PC_SNARE, PC_HATC, PC_HATC, -2, PC_HATC, PC_HATC, PC_HATC, -2, PC_SNARE, PC_HATC, -2, PC_HATC
  };
  int bpm = ps_bpm(); if (bpm < 50) bpm = 50; if (bpm > 250) bpm = 250;
  float mor = v->patch.morph;
  const int8_t *pat = mor < 0.4f ? PAT_AMEN : mor < 0.75f ? PAT_THINK : PAT_AMEN;
  int pat_len = mor < 0.4f ? 64 : mor < 0.75f ? 32 : 64;
  float rate = mor >= 0.75f ? 0.5f : 1.0f;   /* half-time arrangement */
  float step_dur = 60.0f / (float)bpm / 4.0f * (1.0f / rate);
  float swing = v->patch.harmonics * 0.3f;
  if (strike) {
    int pc = ((int)(v->mod.note + 0.5f) % 12 + 12) % 12;
    float bar_base = (float)((int)(st.bb_pos / 16.0f) * 16);
    st.bb_pos = bar_base + (float)pc * 16.0f / 12.0f - 0.001f;
    st.bb_step = (int)st.bb_pos;
    st.bb_presence = 1.0f;
  }
  float gain = 0.22f + 0.78f * st.bb_presence;
  /* advance the playhead across this block, striking steps */
  float adv = (float)n / NAT_SR / step_dur;
  float from = st.bb_pos;
  float to = from + adv;
  for (int sidx = (int)floorf(from) + 1; sidx <= (int)floorf(to); sidx++) {
    int s = ((sidx % pat_len) + pat_len) % pat_len;
    int8_t p = pat[s];
    if (p == -1) continue;
    float vel = p == -2 ? 0.35f : 0.85f;
    int piece = p == -2 ? PC_SNARE : (int)p;
    /* swing: odd steps sound late — the strike is scheduled by
     * the playhead, so swing shifts which block-edge they land
     * on only coarsely; the amount is honoured in the pattern's
     * feel via the ghost velocity instead at block grain. */
    (void)swing;
    nat_strike_analog(st, KIT_BRK, piece, vel, v->patch.timbre, v->patch.harmonics, v->patch.morph, v->patch.decay);
  }
  st.bb_pos = to;
  if (st.bb_pos >= (float)pat_len) st.bb_pos -= (float)pat_len;
  st.bb_presence *= expf(-((float)n / NAT_SR) / (2.0f * step_dur * 16.0f));
  /* render the slots struck so far (and any still ringing) */
  float tmp[256];
  for (uint32_t i = 0; i < n; i++) tmp[i] = 0.0f;
  nat_kits_render(st, tmp, n, KIT_BRK.gain * gain);
  for (uint32_t i = 0; i < n; i++) out[i] = tmp[i];
}

/* BREAKS (wf13, DSP 44): the live-chop break instrument — a
 * clean-room design from the study notes in
 * ~/workspace/amenity-reference/NOTES.md (techniques only; no
 * Amenity code — that project is GPL-3 and this bank is not).
 *
 * The seventh track's engine. It plays the breaks bank's loops
 * (the same Warp/samples/breaks/ folder engine 28 reads) under
 * the standing contract — four bars of 4/4 stretched to exactly
 * four bars at the global BPM, following the tempo live — but
 * where BREAKBEAT plays a transcribed pattern, BREAKS chops the
 * loop itself: 32 eighth-note slices, a slice playing THROUGH to
 * the loop's end (chopping is by retrigger), two voices stealing
 * the quieter with ~1 ms fades, and a per-phrase pattern the
 * VARIATION and WARP knobs regenerate. The scheduler runs on a
 * 128-step 32nd grid inside the render, so every boundary lands
 * on its exact sample — tick-lateness compensation is
 * structural, never block-quantised.
 *
 * The dedicated voice (part_breaks.c) drives it through the
 * warp_breaks_* API below; selected on a normal track it reads
 * the track's knobs instead (HARMONICS = VARIATION, TIMBRE =
 * WARP, MORPH = FEEDBACK, DECAY = FILTER) and a strike restarts
 * its phrase. No loop bound: silence. */
static float bk_rnd(NativeState &st)
{
  uint32_t s = st.bk_rng;
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  st.bk_rng = s;
  return (float)(s >> 8) * (1.0f / 16777216.0f);
}
static void bk_generate(NativeState &st, int var, int warp)
{
  for (int s = 0; s < 64; s++) { st.bk_slice[s] = (int8_t)(s / 2); st.bk_warp[s] = 0; st.bk_retrig[s] = 0; }
  st.bk_gen_var = var; st.bk_gen_warp = warp;
  st.bk_fill_fx = -1; st.bk_fill_from32 = st.bk_fill_until32 = 0; st.bk_fill_sweep = 0;
  float pv = var / 127.0f;
  if (var > 0) {
    float p_fill = 0.65f * pv, p_swap = p_fill / 3.0f;
    float p_flip = 0.5f * pv;
    /* swaps: an eighth sounds another eighth's slice (the first
     * four eighths are exempt — the break states its theme) */
    for (int e = 4; e < 32; e++)
      if (bk_rnd(st) < p_swap) {
        int o = 4 + (int)(bk_rnd(st) * 28.0f); if (o > 31) o = 31;
        st.bk_slice[e * 2] = st.bk_slice[e * 2 + 1] = (int8_t)o;
      }
    /* 16th retrigger fills: a step repeats the slice before it
     * (and is marked: a fill step is a hit, where a plain step
     * is the loop playing through) */
    for (int s = 8; s < 64; s++)
      if (bk_rnd(st) < p_fill) { st.bk_slice[s] = st.bk_slice[s - 1]; st.bk_retrig[s] = 1; }
    /* the beat-3 flip: from the "and" of beat 3, the bar's
     * remainder is the break's first three eighths */
    for (int b = 0; b < 4; b++)
      if (bk_rnd(st) < p_flip) {
        int base = b * 16;
        st.bk_slice[base + 10] = st.bk_slice[base + 11] = 0;
        st.bk_slice[base + 12] = st.bk_slice[base + 13] = 1;
        st.bk_slice[base + 14] = st.bk_slice[base + 15] = 2;
      }
    /* the phrase's fill: a held effect over the last 8/4/2
     * steps, the pool aware of the length it has to work in */
    if (bk_rnd(st) < 0.75f * pv) {
      static const int TAIL16[3] = { 8, 4, 2 };
      int tail16 = TAIL16[(int)(bk_rnd(st) * 3.0f) % 3];
      st.bk_fill_until32 = 128;
      st.bk_fill_from32 = 128 - tail16 * 2;
      if (tail16 >= 4) st.bk_fill_fx = (int)(bk_rnd(st) * 4.0f) % 4;
      else st.bk_fill_fx = bk_rnd(st) < 0.5f ? 0 : 2;
      if (bk_rnd(st) < 0.25f) st.bk_fill_sweep = 1;   /* 1-in-4: the filter sweep */
    }
  }
  if (warp > 0) {
    float p_warp = 0.5f * (warp / 127.0f);
    for (int e = 4; e < 32; e++)
      if (bk_rnd(st) < p_warp) {
        uint8_t w = bk_rnd(st) < (2.0f / 3.0f) ? 1 : 2;   /* 2/3 stretch, 1/3 half-speed */
        st.bk_warp[e * 2] = st.bk_warp[e * 2 + 1] = w;
      }
  }
}
static void bk_init_state(NativeState &st)
{
  st.bk_init = 1;
  st.bk_file = -1;
  st.bk_rng = 0x9E3779B9u;
  st.bk_step32 = -1;
  st.bk_roll_fx = -1; st.bk_roll_held_fx = -1; st.bk_oneshot = -1;
  st.bk_rate_idx = 2;   /* 1/16 */
  bk_generate(st, 0, 0);
}
static void bk_trigger(NativeState &st, int slice, float pitch_mult, float gain_mult,
                       float gate_samples, int stretch, int echo_r, double base_rate,
                       double off = 0.0)
{
  if (!st.bk_data || st.bk_len <= 0 || slice < 0) return;
  if (slice > 31) slice = 31;
  /* steal the quieter voice (an idle one first) */
  int vi;
  if (!st.bk_v[0].active) vi = 0;
  else if (!st.bk_v[1].active) vi = 1;
  else vi = st.bk_v[0].peak <= st.bk_v[1].peak ? 0 : 1;
  NativeState::BkVoice &vc = st.bk_v[vi];
  vc.active = 1;
  vc.mode = stretch ? 1 : 0;
  vc.pos = (double)slice * (double)st.bk_len / 32.0 + off;
  vc.tpos = vc.pos;
  vc.rate = base_rate * (double)pitch_mult;
  vc.gain = gain_mult;
  vc.fade = 0.0f;
  vc.gate_left = gate_samples;
  vc.peak = 0.0f;
  for (int g = 0; g < 2; g++) { vc.gpos[g] = vc.pos; vc.gage[g] = g * 838; }
  if (echo_r >= 0) {
    float fc = 5000.0f * powf(0.45f, (float)echo_r);
    if (fc < 700.0f) fc = 700.0f;
    vc.lp_c = 1.0f - expf(-6.2831853f * fc / NAT_SR);
  } else vc.lp_c = 0.0f;
  vc.lp = 0.0f;
}
/* is this 16th step a HIT — a retrigger — or the loop playing
 * through? The plain pattern is the loop itself: a voice plays
 * it straight, and a step is a hit only where the pattern
 * departs from free play: the phrase head, a swapped/flipped
 * slice (not the natural next slice), a marked fill retrigger,
 * or a warped eighth (its rendering changes, so it restarts). */
static int bk_step_is_hit(const NativeState &st, int s16)
{
  if (s16 == 0) return 1;
  if (st.bk_retrig[s16]) return 1;
  if ((s16 & 1) == 0 && st.bk_warp[s16]) return 1;
  return (s16 & 1) == 0 && st.bk_slice[s16] != s16 / 2;
}
/* resume free play at a step that is not a hit: a voice starts
 * on the step's slice at the step's own offset into it, so the
 * loop picks up exactly where it should be (a roll's exit). */
static void bk_resume(NativeState &st, int s16, double base_rate)
{
  int slice = st.bk_slice[s16];
  if (slice < 0) return;
  bk_trigger(st, slice, 1.0f, 1.0f, 0.0f, 0, -1, base_rate,
             (double)(s16 & 1) * (double)st.bk_len / 64.0);
}
/* fire one pattern hit: warp flags and the stretch holds */
static void bk_fire_hit(NativeState &st, int s16, double base_rate, int cur32)
{
  int slice = st.bk_slice[s16];
  if (slice < 0) return;
  int stretch = 0;
  float pitch = 1.0f;
  if (st.bk_warp[s16] == 1) stretch = 1;
  else if (st.bk_warp[s16] == 2) pitch = 0.5f;
  if (st.bk_roll_held_fx == 2) stretch = 1;                       /* the STRETCH hold */
  if (st.bk_fill_fx == 2 && cur32 >= st.bk_fill_from32) stretch = 1;   /* a stretch fill */
  if (stretch && ps_shedding()) stretch = 0;   /* ECONOMY sheds the per-hit stretch first */
  bk_trigger(st, slice, pitch, 1.0f, 0.0f, stretch, -1, base_rate);
}
/* one repeat of the sounding roll */
static void bk_fire_repeat(NativeState &st, double base_rate, double f32)
{
  int r = st.bk_roll_count;
  float pitch = 1.0f, gain = 1.0f, gate = 0.0f;
  int echo_r = -1;
  if (st.bk_roll_fx == 0) {          /* REPEAT, in its flavour */
    if (st.bk_flavour == 1) { int st2 = 2 * r; if (st2 > 24) st2 = 24; pitch = powf(2.0f, st2 / 12.0f); }
    else if (st.bk_flavour == 2) { int st2 = 2 * r; if (st2 > 24) st2 = 24; pitch = powf(2.0f, -st2 / 12.0f); }
    else if (st.bk_flavour == 3) {
      gain = powf(10.0f, -1.4f * (float)r / 20.0f);
      int iv = st.bk_roll_rate32 > 0 ? st.bk_roll_rate32 : (8 >> st.bk_rate_idx);
      int k = r < 7 ? r : 7;
      gate = (float)(iv * f32) * (float)(8 - k) / 8.0f;
    }
  } else if (st.bk_roll_fx == 3) {   /* ECHO: darker and quieter each time round */
    gain = powf(10.0f, -2.5f * (float)r / 20.0f);
    echo_r = r;
  }
  bk_trigger(st, st.bk_roll_slice, pitch, gain, gate, 0, echo_r, base_rate);
}
static int bk_roll_interval(const NativeState &st, int cur32)
{
  if (st.bk_roll_fx == 3) return 3;                       /* dotted 8th */
  if (st.bk_roll_rate32 > 0) return st.bk_roll_rate32;
  if (st.bk_roll_fx == 1) {                               /* BUILD escalates a beat at a time */
    int beats = (cur32 - st.bk_roll_start32) / 8;
    if (beats < 0) beats = 0; if (beats > 3) beats = 3;
    return 8 >> beats;
  }
  return 8 >> st.bk_rate_idx;                             /* the set ROLL RATE */
}
/* wf14: entry is pickup. A voice that starts (the track unmutes,
 * the file changes, a strike restarts the phrase) sounds the step
 * the transport dictates, from the offset into its eighth the
 * transport dictates -- as if the loop had been playing since
 * beat 1 of the cycle. The step's warp treatment mirrors
 * bk_fire_hit's; a held roll (or the phrase's fill) sounding at
 * the entry step adopts the pickup as its entry hit, exactly as
 * the boundary logic would have entered it there. */
static void bk_pickup(NativeState &st, double pos32, double base_rate)
{
  int cur32 = (int)pos32; if (cur32 < 0) cur32 = 0; if (cur32 > 127) cur32 = 127;
  int s16 = cur32 / 2;
  int slice = st.bk_slice[s16];
  if (slice < 0) return;
  int adopt_fx = -1, adopt_fill = 0;
  if (st.bk_roll_fx < 0) {
    if (st.bk_roll_held_fx >= 0 && st.bk_roll_held_fx != 2 && (cur32 & 1) == 0) { adopt_fx = st.bk_roll_held_fx; adopt_fill = 0; }
    else if (st.bk_fill_fx >= 0 && st.bk_fill_fx != 2 && cur32 >= st.bk_fill_from32) { adopt_fx = st.bk_fill_fx; adopt_fill = 1; }
  }
  int e = cur32 / 4; if (e > 31) e = 31;
  double off = (pos32 - 4.0 * (double)e) / 4.0 * (double)st.bk_len / 32.0;
  int stretch = 0;
  float pitch = 1.0f;
  if (st.bk_warp[s16] == 1) stretch = 1;
  else if (st.bk_warp[s16] == 2) pitch = 0.5f;
  if (st.bk_roll_held_fx == 2) stretch = 1;                       /* the STRETCH hold */
  if (st.bk_fill_fx == 2 && cur32 >= st.bk_fill_from32) stretch = 1;   /* a stretch fill */
  if (stretch && ps_shedding()) stretch = 0;   /* ECONOMY sheds the per-hit stretch first */
  bk_trigger(st, slice, pitch, 1.0f, 0.0f, stretch, adopt_fx == 3 ? 0 : -1, base_rate, off);
  if (adopt_fx >= 0) {
    st.bk_roll_fx = adopt_fx; st.bk_roll_fill = adopt_fill;
    st.bk_roll_slice = slice; st.bk_roll_count = 0;
    st.bk_roll_start32 = cur32; st.bk_roll_release = 0;
    st.bk_roll_rate32 = adopt_fill && adopt_fx == 0 ? ((st.bk_fill_until32 - st.bk_fill_from32) >= 16 ? 4 : 2) : 0;
    st.bk_roll_next32 = cur32 + bk_roll_interval(st, cur32);
  }
}
static void nat_breaks_render(macro_voice_t *v, float *out, uint32_t n, int strike)
{
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  int var = (int)(v->patch.harmonics * 127.0f + 0.5f);
  int warp = (int)(v->patch.timbre * 127.0f + 0.5f);
  if (strike) {   /* a track voice's strike restarts the phrase (wf14: at the transport's position, not at zero) */
    st.bk_step32 = -1; st.bk_roll_fx = -1;
    if (!st.bk_freeze) bk_generate(st, var, warp);
  }
  if (!st.bk_data || st.bk_len <= 0) return;   /* no loop: silence (out is already zero) */
  int bpm = ps_bpm(); if (bpm < 50) bpm = 50; if (bpm > 250) bpm = 250;
  double loop = warp_break_loop_frames(bpm);
  double base_rate = (double)st.bk_len / loop;
  double f32 = loop / 128.0;                 /* frames per 32nd */
  double d32 = 1.0 / f32;
  /* wf14: the phrase position is a reading of the transport,
   * taken every block: ps_cycle_pos() is the cycle's position at
   * this block's end (ps_render has just advanced across it), so
   * the block starts n frames earlier. Within the block it
   * advances by d32 a frame -- the transport's own rate -- and it
   * is never accumulated across blocks, so no clock disagreement
   * can drift it. 3 ticks make a 32nd (PS_TPB 24 a beat). */
  double pos32 = ps_cycle_pos() / 3.0 - (double)n * d32;
  while (pos32 < 0.0) pos32 += 128.0;
  while (pos32 >= 128.0) pos32 -= 128.0;
  if (st.bk_step32 < 0) { bk_pickup(st, pos32, base_rate); st.bk_step32 = (int)pos32; }
  /* the comb's feedback and the filter's coefficient glide a
   * quarter-step per block toward their knobs (the notes' law) */
  float fb_t = v->patch.morph * 0.99f;
  st.bk_fb_cur += (fb_t - st.bk_fb_cur) * 0.25f;
  float fv = v->patch.decay * 2.0f - 1.0f;   /* -1 LP .. 0 off .. +1 HP */
  int sweep = st.bk_fill_sweep && st.bk_fill_fx >= 0 &&
              (int)pos32 >= st.bk_fill_from32 && (int)pos32 < st.bk_fill_until32;
  if (sweep) fv = -1.0f;
  int fmode = 0; float fc_t = 0.0f;
  if (fv < -0.0625f) { fmode = -1; fc_t = 12000.0f * powf(150.0f / 12000.0f, -fv); }
  else if (fv > 0.0625f) { fmode = 1; fc_t = 30.0f * powf(4000.0f / 30.0f, fv); }
  if (fmode != 0) {
    if (st.bk_fc_cur <= 0.0f) st.bk_fc_cur = fc_t;
    st.bk_fc_cur += (fc_t - st.bk_fc_cur) * 0.25f;
  }
  static const int LOFI_DIV[5] = { 1, 2, 3, 5, 7 };
  static const int LOFI_BITS[5] = { 16, 13, 11, 8, 6 };
  int lofi = st.bk_lofi_step < 0 ? 0 : st.bk_lofi_step > 4 ? 4 : st.bk_lofi_step;
  /* the comb's delay: the world's root note's pitch class, C2..B2 */
  int pc = ((ps_root() % 12) + 12) % 12;
  float root_hz = 65.406f * powf(2.0f, pc / 12.0f);
  int comb_d = (int)((float)host_audio_rate() / root_hz + 0.5f);   /* wf14: the negotiated rate's frames */
  if (comb_d > 1023) comb_d = 1023;
  float comb_scale = sqrtf(1.0f - st.bk_fb_cur * st.bk_fb_cur);
  for (uint32_t i = 0; i < n; i++) {
    /* --- the 32nd grid: every boundary on its exact sample --- */
    int cur32 = (int)pos32;
    if (cur32 != st.bk_step32) {
      st.bk_step32 = cur32;
      if (st.bk_oneshot >= 0) { bk_trigger(st, st.bk_oneshot, 1.0f, 1.0f, 0.0f, 0, -1, base_rate); st.bk_oneshot = -1; }
      /* a held REPEAT/BUILD/ECHO takes over at the next 16th,
       * on the slice sounding there (the notes' entry law) */
      if (st.bk_roll_fx < 0 && st.bk_roll_held_fx >= 0 && st.bk_roll_held_fx != 2 && (cur32 & 1) == 0) {
        int slice = st.bk_slice[cur32 / 2];
        if (slice >= 0) {
          st.bk_roll_fx = st.bk_roll_held_fx;
          st.bk_roll_fill = 0;
          st.bk_roll_slice = slice;
          st.bk_roll_count = 0;
          st.bk_roll_start32 = cur32;
          st.bk_roll_rate32 = 0;
          st.bk_roll_release = 0;
          st.bk_roll_next32 = cur32 + bk_roll_interval(st, cur32);
          bk_trigger(st, slice, 1.0f, 1.0f, 0.0f, 0, st.bk_roll_fx == 3 ? 0 : -1, base_rate);
        }
      }
      /* the phrase's fill takes over (REPEAT/BUILD/ECHO as a roll) */
      if (st.bk_roll_fx < 0 && st.bk_fill_fx >= 0 && st.bk_fill_fx != 2 && cur32 >= st.bk_fill_from32) {
        int s16 = cur32 / 2, slice = st.bk_slice[s16];
        if (slice < 0) { for (int s = s16; s >= 0 && slice < 0; s--) slice = st.bk_slice[s]; }
        if (slice >= 0) {
          st.bk_roll_fx = st.bk_fill_fx; st.bk_roll_fill = 1;
          st.bk_roll_slice = slice; st.bk_roll_count = 0;
          st.bk_roll_start32 = cur32; st.bk_roll_release = 0;
          st.bk_roll_rate32 = st.bk_fill_fx == 0 ? ((st.bk_fill_until32 - st.bk_fill_from32) >= 16 ? 4 : 2) : 0;
          st.bk_roll_next32 = cur32 + bk_roll_interval(st, cur32);
          bk_trigger(st, slice, 1.0f, 1.0f, 0.0f, 0, st.bk_roll_fx == 3 ? 0 : -1, base_rate);
        }
      }
      if (st.bk_roll_fx >= 0 && st.bk_roll_fx != 2) {
        /* a fill roll ends at its boundary; the pattern resumes */
        if (st.bk_roll_fill && cur32 >= st.bk_fill_until32) {
          st.bk_roll_fx = -1; st.bk_fill_fx = -1;
          if ((cur32 & 1) == 0) {
            int s16 = cur32 / 2;
            if (bk_step_is_hit(st, s16)) bk_fire_hit(st, s16, base_rate, cur32);
            else bk_resume(st, s16, base_rate);
          }
        } else if (cur32 >= st.bk_roll_next32) {
          if (st.bk_roll_release) {
            /* the hand let go: resolve at the pattern's next
             * hit — or resume free play where the loop should
             * be, so there is never a gap */
            if ((cur32 & 1) == 0) {
              int s16 = cur32 / 2;
              st.bk_roll_fx = -1; st.bk_roll_release = 0;
              if (bk_step_is_hit(st, s16)) bk_fire_hit(st, s16, base_rate, cur32);
              else bk_resume(st, s16, base_rate);
            } else if (++st.bk_roll_release > 6) {
              st.bk_roll_fx = -1; st.bk_roll_release = 0;
              bk_resume(st, (cur32 + 1) / 2 < 64 ? (cur32 + 1) / 2 : 63, base_rate);
            }
            else st.bk_roll_next32 = cur32 + 1;
          } else {
            st.bk_roll_count++;
            bk_fire_repeat(st, base_rate, f32);
            st.bk_roll_next32 = cur32 + bk_roll_interval(st, cur32);
          }
        }
      } else if (st.bk_roll_fx < 0 && (cur32 & 1) == 0 && bk_step_is_hit(st, cur32 / 2)) {
        bk_fire_hit(st, cur32 / 2, base_rate, cur32);
      }
    }
    /* --- the two voices --- */
    float x = 0.0f;
    for (int vi = 0; vi < 2; vi++) {
      NativeState::BkVoice &vc = st.bk_v[vi];
      if (!vc.active) continue;
      float s;
      if (vc.mode == 1) {   /* the two-grain stretch: timeline at 1/4 rate, grains at full rate */
        float acc = 0.0f, wsum = 0.0f;
        for (int g = 0; g < 2; g++) {
          if (vc.gage[g] >= 1676.0f) { vc.gpos[g] = vc.tpos; vc.gage[g] = 0.0f; }
          float ph = vc.gage[g] / 1676.0f;
          float w = 0.5f - 0.5f * cosf(6.2831853f * ph);
          acc += brk_interp(st.bk_data, st.bk_len, (float)fmod(vc.gpos[g], (double)st.bk_len)) * w;
          wsum += w;
          vc.gpos[g] += vc.rate; vc.gage[g] += (float)vc.rate;
        }
        s = wsum > 0.01f ? acc / wsum * 0.794f : 0.0f;   /* the 4x level compensation */
        vc.tpos += vc.rate * 0.25;
        if (vc.tpos >= (double)st.bk_len) vc.active = 0;
      } else {
        s = brk_interp(st.bk_data, st.bk_len, (float)vc.pos);
        vc.pos += vc.rate;
        if (vc.pos >= (double)st.bk_len) vc.active = 0;
      }
      if (vc.lp_c > 0.0f) { vc.lp += vc.lp_c * (s - vc.lp); s = vc.lp; }
      if (vc.gate_left > 0.0f) {   /* SHRINK's gate is running down */
        vc.gate_left -= 1.0f;
        if (vc.gate_left <= 0.0f) vc.gate_left = -0.5f;   /* now closing */
      }
      if (vc.gate_left < 0.0f) {   /* closing: a 24-sample fade, then off */
        vc.fade -= 1.0f / 24.0f;
        if (vc.fade <= 0.0f) { vc.fade = 0.0f; vc.active = 0; }
      } else if (vc.fade < 1.0f) { vc.fade += 1.0f / 48.0f; if (vc.fade > 1.0f) vc.fade = 1.0f; }
      s *= vc.gain * vc.fade;
      vc.peak = vc.peak * 0.999f > (s < 0 ? -s : s) ? vc.peak * 0.999f : (s < 0 ? -s : s);
      x += s;
    }
    /* --- the track chain: lo-fi, comb, DJ filter (level-matched) --- */
    if (lofi > 0) {
      if ((st.bk_lofi_ctr++ % LOFI_DIV[lofi]) == 0) {
        float q = 2.0f / (float)(1 << LOFI_BITS[lofi]);
        st.bk_lofi_held = floorf(x / q + 0.5f) * q;   /* round, then truncate (the notes) */
      }
      x = st.bk_lofi_held;
    }
    {
      float delayed = st.bk_comb[(st.bk_comb_idx - comb_d + 1024) & 1023];
      st.bk_comb[st.bk_comb_idx] = x + delayed * st.bk_fb_cur;   /* the ring carries the unscaled path */
      st.bk_comb_idx = (st.bk_comb_idx + 1) & 1023;
      x = (x + delayed * st.bk_fb_cur) * comb_scale;   /* the output scaled sqrt(1-fb^2): character, not loudness */
    }
    if (fmode != 0) {
      float F = 2.0f * sinf(3.14159265f * st.bk_fc_cur / (2.0f * (float)host_audio_rate()));   /* wf14: the SVF's 2x rate is the negotiated rate's */
      if (F > 0.99f) F = 0.99f;
      for (int os = 0; os < 2; os++) {   /* the SVF runs at 2x rate */
        st.bk_svf_low += F * st.bk_svf_band;
        float high = x - st.bk_svf_low - 1.0f * st.bk_svf_band;
        st.bk_svf_band += F * high;
      }
      x = fmode < 0 ? st.bk_svf_low : (x - st.bk_svf_low - 1.0f * st.bk_svf_band);
    }
    out[i] = x * 0.9f;
    pos32 += d32;
    if (pos32 >= 128.0) {
      pos32 -= 128.0;
      st.bk_step32 = -1;
      if (st.bk_roll_fx >= 0 && st.bk_roll_fill) { st.bk_roll_fx = -1; st.bk_roll_fill = 0; }   /* a fill ends with its phrase */
      else if (st.bk_roll_fx >= 0) st.bk_roll_next32 -= 128, st.bk_roll_start32 -= 128;   /* a held roll plays on */
      if (!st.bk_freeze) bk_generate(st, var, warp);
    }
    st.bk_pos32 = pos32;   /* the readback (the page's playhead) */
  }
}

/* --- wf13: the BREAKS engine's host API (the dedicated voice's
 * controls; declared in macro_voice.h) --- */
extern "C" void warp_breaks_set_file(macro_voice_t *v, int idx)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  if (idx < 0 || idx >= samples_breaks()) { st.bk_data = 0; st.bk_len = 0; st.bk_file = -1; return; }
  int len = 0;
  const int16_t *d = samples_break_data(idx, &len);
  if (!d || len <= 0) { st.bk_data = 0; st.bk_len = 0; st.bk_file = -1; return; }
  st.bk_data = d; st.bk_len = len; st.bk_file = idx;
  st.bk_rng = 0x9E3779B9u ^ (uint32_t)(idx + 1) * 2654435761u;
  if (!st.bk_rng) st.bk_rng = 0x9E3779B9u;
  /* wf14: NO phase reset -- the next render picks the new file up
   * at the position the transport dictates (bk_step32 = -1 asks
   * for the pickup). The old file's voices stop here, so the new
   * file starts clean at its dictated slice. */
  st.bk_step32 = -1; st.bk_roll_fx = -1;
  for (int vi = 0; vi < 2; vi++) st.bk_v[vi].active = 0;
  bk_generate(st, (int)(v->patch.harmonics * 127.0f + 0.5f), (int)(v->patch.timbre * 127.0f + 0.5f));
}
extern "C" void warp_breaks_set_lofi(macro_voice_t *v, int step)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  st.bk_lofi_step = step < 0 ? 0 : step > 4 ? 4 : step;
}
extern "C" void warp_breaks_set_roll(macro_voice_t *v, int rate_idx, int flavour)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  st.bk_rate_idx = rate_idx < 0 ? 0 : rate_idx > 3 ? 3 : rate_idx;
  st.bk_flavour = flavour < 0 ? 0 : flavour > 3 ? 3 : flavour;
}
extern "C" void warp_breaks_set_freeze(macro_voice_t *v, int on)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  st.bk_freeze = on ? 1 : 0;
}
extern "C" void warp_breaks_hold(macro_voice_t *v, int fx, int down)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  if (fx < 0 || fx > 3) return;
  if (down) { st.bk_roll_held_fx = fx; return; }
  if (st.bk_roll_held_fx == fx) st.bk_roll_held_fx = -1;
  if (st.bk_roll_fx == fx && !st.bk_roll_fill) st.bk_roll_release = 1;   /* resolve at the next hit */
}
extern "C" void warp_breaks_oneshot(macro_voice_t *v, int slice)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  st.bk_oneshot = slice < 0 ? 0 : slice > 31 ? 31 : slice;
}
extern "C" void warp_breaks_seed(macro_voice_t *v, uint32_t s)
{
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  st.bk_rng = s ? s : 0x9E3779B9u;
  if (!st.bk_freeze)
    bk_generate(st, (int)(v->patch.harmonics * 127.0f + 0.5f), (int)(v->patch.timbre * 127.0f + 0.5f));
}
extern "C" void warp_breaks_read(macro_voice_t *v, warp_breaks_read_t *r)
{
  if (!r) return;
  memset(r, 0, sizeof *r);
  r->roll_fx = -1; r->file_idx = -1;
  if (!v) return;
  NativeState &st = v->nat;
  if (!st.bk_init) bk_init_state(st);
  r->has_loop = st.bk_data && st.bk_len > 0 ? 1 : 0;
  r->file_idx = st.bk_file;
  r->play_eighth = ((int)st.bk_pos32) / 4 % 32;
  r->step32 = (int)st.bk_pos32;
  for (int e = 0; e < 32; e++) {
    r->slice_of[e] = (uint8_t)(st.bk_slice[e * 2] < 0 ? 0 : st.bk_slice[e * 2]);
    r->warp_of[e] = st.bk_warp[e * 2];
  }
  r->roll_fx = st.bk_roll_fx;
  r->roll_count = st.bk_roll_count;
  r->held_fx = st.bk_roll_held_fx;
  r->gen_var = st.bk_gen_var;
  r->gen_warp = st.bk_gen_warp;
  r->frozen = st.bk_freeze;
  r->lofi_step = st.bk_lofi_step;
}

/* the native dispatcher: strike = a fresh trigger this block,
 * gate = the wrapper's held gate. */
static void nat_render(macro_voice_t *v, float *out, float *aux, uint32_t n, int strike, int gate)
{
  NativeState &st = v->nat;
  int dsp = v->dsp_raw;
  for (uint32_t i = 0; i < n; i++) { out[i] = 0.0f; aux[i] = 0.0f; }
  switch (dsp) {
  case 24: case 25: case 26: case 28: case 29: {   /* the kits */
    if (strike) {
      int pc = ((int)(v->mod.note + 0.5f) % 12 + 12) % 12;
      int piece = nat_pc_piece[pc];
      float vel = v->mod.level;
      float t = v->patch.timbre, h = v->patch.harmonics, m = v->patch.morph, d = v->patch.decay;
      if (dsp == 29) nat_strike_analog(st, KIT_808, piece, vel, t, h, m, d);
      else if (dsp == 28) nat_strike_analog(st, KIT_909, piece, vel, t, h, m, d);
      else if (dsp == 25) nat_strike_fm(st, FM_DX7, piece, vel, t, h, m, d);
      else if (dsp == 24) nat_strike_fm(st, FM_DX9, piece, vel, t, h, m, d);
      else nat_strike_modal(st, piece, vel, t, h, m, d);
    }
    float gain = dsp == 29 ? KIT_808.gain : dsp == 28 ? KIT_909.gain
               : dsp == 25 ? FM_DX7.gain : dsp == 24 ? FM_DX9.gain : 0.75f;
    nat_kits_render(st, out, n, gain);
    break;
  }
  case 27: nat_breakbeat_render(v, out, n, strike); break;
  case 43: nat_inspiration_render(v, out, n, strike); break;   /* wf12: INSPIRATION */
  case 44: nat_breaks_render(v, out, n, strike); break;   /* wf13: BREAKS */
  case 30: nat_acid_render(v, out, n, strike, gate); break;
  case 31: nat_organ_render(v, out, n, strike, gate); break;
  case 32: nat_animal_render(v, out, n, strike, gate); break;
  case 33: nat_sampler_render(v, out, n, strike); break;
  case 34: nat_formant_render(v, out, n, strike, gate); break;
  /* v39: the genre-truth voices */
  case 35: nat_wobble_render(v, out, n, strike, gate); break;
  case 36: nat_reese_render(v, out, n, strike, gate); break;
  case 37:   /* COWBELL: a pitched strike through the kit slots */
    if (strike)
      nat_strike_cowbell(st, v->mod.note, v->mod.level, v->patch.timbre,
                         v->patch.harmonics, v->patch.morph, v->patch.decay);
    nat_kits_render(st, out, n, 0.85f);
    break;
  case 38: nat_ep_render(v, out, n, strike, gate); break;
  case 39: nat_guitar_render(v, out, n, strike, gate); break;
  case 40: nat_hoover_render(v, out, n, strike, gate); break;
  case 42:   /* max2: DJEMBE: the hand drum, three strokes */
    if (strike)
      nat_strike_djembe(st, v->mod.note, v->mod.level, v->patch.timbre,
                        v->patch.harmonics, v->patch.morph, v->patch.decay);
    nat_kits_render(st, out, n, 0.90f);
    break;
  case 41:   /* RIDE KIT: the kit pieces, re-voiced */
    if (strike) {
      int pc = ((int)(v->mod.note + 0.5f) % 12 + 12) % 12;
      nat_strike_ridekit(st, nat_pc_piece[pc], v->mod.level, v->patch.timbre,
                         v->patch.harmonics, v->patch.morph, v->patch.decay);
    }
    nat_kits_render(st, out, n, 0.80f);
    break;
  default: break;
  }
}

extern "C" {

macro_voice_t* macro_voice_new(void) {
  /* WARP v29 port patch: value-initialise with new, NOT calloc — the
   * plaits::Voice member and its 24 engine objects carry vtables that
   * calloc leaves zeroed (first virtual Init call segfaults). */
  macro_voice_t* v = new macro_voice_t();
  if (!v) return NULL;
  VoiceStore* s = voice_store();
  s->allocator.Init(s->ram, sizeof(s->ram));
  v->voice.Init(&s->allocator);
  v->engine = 0;
  v->dsp_raw = 0;      /* v35: subset 0's engine (VA-VCF) */
  v->part_hint = -1;   /* v35: no track hint until part_track.c loads it */
  v->trig_at = -1;
  // Patch defaults (the page's 0..100 values map to 0..1).
  v->patch.note = 0.0f;
  v->patch.harmonics = 0.5f;
  v->patch.timbre = 0.5f;
  v->patch.morph = 0.5f;
  v->patch.frequency_modulation_amount = 0.0f;
  v->patch.timbre_modulation_amount = 0.0f;
  v->patch.morph_modulation_amount = 0.0f;
  v->patch.engine = 0.0f;
  v->patch.decay = 0.5f;
  v->patch.lpg_colour = 0.5f;
  // Modulations: the sequencer always patches trigger and level
  // (DESIGN.md §4) — that engages the LPG per note and gives
  // real articulation; unpatched, the voice would drone at full
  // gain with no per-note shape.
  std::memset(&v->mod, 0, sizeof(v->mod));
  v->mod.trigger_patched = true;
  v->mod.level_patched = true;
  v->mod.frequency_patched = false;
  v->mod.timbre_patched = false;
  v->mod.morph_patched = false;
  return v;
}

void macro_voice_free(macro_voice_t* v) { delete v; }

void macro_voice_reset_state(macro_voice_t* v) {
  if (!v) return;
  // v39: the watcher's engine reset — the native state (slots,
  // continuous voices, the breakbeat playhead, the guitar line)
  // starts clean; the loaded engine and patch are untouched.
  std::memset(&v->nat, 0, sizeof(v->nat));
  v->gate_on = 0;
  v->gate_low = 0;
  v->trig_at = -1;
}

void macro_voice_engine(macro_voice_t* v, int sub) {
  if (!v) return;
  if (sub < 0) sub = 0;
  if (sub >= MACRO_NENGINES) sub = MACRO_NENGINES - 1;
  v->engine = sub;
  // The Voice quantises (patch.engine, modulations.engine) with a
  // HysteresisQuantizer2: patch.engine is the integer BASE index
  // and modulations.engine is a NORMALISED 0..1 CV added on top
  // (scaled by num_engines-1). So the index goes in patch.engine
  // ONLY and the CV stays 0 — setting both to the index (the
  // original prep-phase code) double-applied it and clamped every
  // engine >= 1 to the last registered engine. Caught by the v29
  // per-engine cost benchmark: all engines measured identical.
  // The switch itself (LoadUserData + Reset) happens inside
  // Render on the next block.
  v->patch.engine = (float)macro_engine_index(sub);
  v->mod.engine = 0.0f;
  v->dsp_raw = macro_engine_index(sub);   /* v35: keep the raw number in step */
}

void macro_voice_engine_raw(macro_voice_t* v, int dsp) {
  if (!v) return;
  if (dsp < 0) dsp = 0;
  if (dsp > NAT_DSP_LAST) dsp = NAT_DSP_LAST;   /* v35: the bank runs to 34 (native kits + voices); v39: to 41; wf12: to 43 */
  v->engine = -1;  // not a subset index
  // As macro_voice_engine: the index goes in patch.engine ONLY.
  v->patch.engine = (float)dsp;
  v->mod.engine = 0.0f;
  v->dsp_raw = dsp;
}

void macro_voice_part_hint(macro_voice_t* v, int part) {
  if (!v) return;
  v->part_hint = part;
}

void macro_voice_params(macro_voice_t* v, float timbre, float harmonics,
                        float morph, float decay) {
  if (!v) return;
  v->patch.timbre = timbre;
  v->patch.harmonics = harmonics;
  v->patch.morph = morph;
  v->patch.decay = decay;
}

void macro_voice_note(macro_voice_t* v, float note, float vel) {
  if (!v) return;
  // patch.note stays 0; the note rides on modulations.note,
  // which the Voice smooths (one-block glide at a step change).
  v->mod.note = note;
  v->mod.level = vel;
}

void macro_voice_trigger(macro_voice_t* v, int at) {
  if (!v) return;
  v->trig_at = at;
}

void macro_voice_render(macro_voice_t* v, float* out, float* aux,
                        uint32_t frames) {
  if (!v) {
    for (uint32_t i = 0; i < frames; i++) { out[i] = 0.0f; aux[i] = 0.0f; }
    return;
  }
  if (frames > 256) frames = 256;  // one host block, by construction
  // One RenderFloat per host block (see the file header): the
  // gate is hold-with-gap — a pending step trigger forces one
  // low block (the gap), then the gate holds high until the
  // next step. Before the first trigger the gate stays low.
  int strike = 0;
  if (v->trig_at >= 0) {
    v->gate_on = 1;
    v->gate_low = 1;
    v->trig_at = -1;
    strike = 1;
  }
  if (v->gate_low > 0) {
    v->mod.trigger = 0.0f;
    v->gate_low--;
  } else {
    v->mod.trigger = v->gate_on ? 1.0f : 0.0f;
  }
  /* v35: the native engines (dsp >= 24) render here, from the
   * same strike/gate the vendored path reads. */
  if (v->dsp_raw >= NAT_DSP_FIRST) {
    nat_render(v, out, aux, frames, strike, v->mod.trigger > 0.5f);
    return;
  }
  v->voice.RenderFloat(v->patch, v->mod, v->out_buf, v->aux_buf, frames);
  std::memcpy(out, v->out_buf, frames * sizeof(float));
  std::memcpy(aux, v->aux_buf, frames * sizeof(float));
}

const char* macro_sixop_patch_name(int dsp, int patch, char* buf, int n) {
  // max2vstep: the name is bytes 118..127 of the patch's 128-byte
  // packed form (fm::Patch::Unpack reads name[10] from exactly
  // there); the banks are the same table voice.cc hands the
  // engine as user data. Sanitised for the panel font (letters,
  // digits, space and / - + . : draw; anything else — the banks
  // carry '*', '\'' and the like — becomes a space, runs collapse,
  // ends trim), so "*Hammond 1" reads "Hammond 1" on the page.
  if (!buf || n < 2) return "";
  buf[0] = 0;
  if (dsp < 2 || dsp > 4 || patch < 0 || patch >= 32) return buf;
  const uint8_t* raw = plaits::fm_patches_table[dsp - 2] + patch * 128 + 118;
  int o = 0;
  for (int i = 0; i < 10 && o < n - 1; i++) {
    char c = (char)(raw[i] & 0x7f);
    int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
             (c >= '0' && c <= '9') || c == '/' || c == '-' ||
             c == '+' || c == '.' || c == ':';
    if (!ok) c = ' ';
    if (c == ' ' && (o == 0 || buf[o - 1] == ' ')) continue;
    buf[o++] = c;
  }
  while (o > 0 && buf[o - 1] == ' ') o--;
  buf[o] = 0;
  return buf;
}

}  // extern "C"
