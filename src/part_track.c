/* ------------------------------------------------- track engines (v30) ---
 * The per-track engines' host glue: one macro-bank voice per backing
 * track (KICK, BASS, PERC, EVENTS, ATMOS, LINE), rendered a block
 * ahead into the buffers psy.h declares (trk_buf / trk_send).
 *
 * psy.c owns the state and the blend: it captures each part's
 * strikes (trk_note_in, called from the engine's own strike sites),
 * crossfades core<->bank over 2 beats in ps_render, and applies the
 * part's level, mute glide and echo send to the blend — so this file
 * only has to SOUND like the part: the voice takes the part's notes
 * and its page's parameters (the engine changes the voice, never
 * the part's pattern or role). The one-block delay matches the
 * events part's own path (a block late since v10) and the MACRO
 * track's attack latency.
 *
 * Engine map (psy.c holds the performer's indices and the names):
 *   v31 — ONE unified list on every part: index 0 is CORE, and
 *   indices 1..24 are the bank's DSP engines 0..23 in bank order,
 *   loaded by raw DSP number. Aux mixing is per DSP engine (see
 *   trk_auxmix below).
 * Voices are created lazily the first block a track is banked and
 * never freed (the part_macro.cpp store pool is sized for them).
 * With every track on CORE, ps_render never calls trk_prep and
 * this file does nothing at all.
 */
#include "macro_voice.h"
#include "part_samples.h"   /* max2vstep: the SAMPLER's bed names/count */

float trk_buf[6][2][TRK_N];
float trk_send[6][TRK_N];

static macro_voice_t *trk_v[NPART];
static int trk_loaded[NPART];          /* the engine index the voice sounds (0: none) */
static int trk_pend[NPART];            /* a strike waits for the next block */
static float trk_pnote[NPART], trk_pvel[NPART];

/* per-part output trims: the bank voice sits where the core voice
 * sat (measured against the core parts' block peaks; see
 * RELEASE-v30.md). */
static const float trk_trim[NPART] = { 0.85f, 0.60f, 0.65f, 0.60f, 0.60f, 0.45f };   /* KICK BASS PERC LINE EVENTS ATMOS */

void trk_note_in(int part, int note, float vel)
{
    if (part < 0 || part >= NPART)
        return;
    trk_pnote[part] = (float)note;
    trk_pvel[part] = vel < 0.0f ? 0.0f : vel > 1.0f ? 1.0f : vel;
    trk_pend[part] = 1;
}

static float trk_p01(int p) { return (float)ps_get(p) / 100.0f; }
static float trk_clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

/* ------------------------------------------------- voice stepper (max2vstep) ---
 * Ian's order (2026-12-15): on the six track pages, right-stick
 * left/right steps the VOICES WITHIN the track's current engine —
 * right next, left previous, one step per flick (ev_abs's edge
 * latch; a held stick does not machine-gun). The audit behind it
 * (voice-stepper-brief.md) found the discrete selectors hiding in
 * the DSP; this is the wiring.
 *
 * CORE steps the part's TYPE — the identical ps_type state L1/R1
 * steps, one list, two controls. The selector engines hold an
 * INDEPENDENT INDEX per track per engine: while one sounds, the
 * axis feed trk_params sends it is derived from the index
 * (mid-band, so the DSP's own quantizer lands on the selection),
 * and the page knob that used to feed that axis is never moved
 * by the stepper — it keeps its day job (the core voice, every
 * other engine). Hand-turning that knob re-derives the index
 * from the knob position, so knob and stepper can never disagree
 * about what is loaded; the same re-derivation follows the dice,
 * a genre change or AUTO PLAY moving the knob, exactly as the
 * selection followed the knob before this build. Continuous
 * engines have no list to step and say so; kits, BREAKBEAT and
 * DJEMBE choose their piece by pitch class and say so. No new
 * persistent state: the index is session state, like the ENGINE
 * pick itself.
 *
 * The selectors, read out of the DSP (performer index = DSP + 1):
 *   SIXOP BANK 0/1/2 (3/4/5): 32 patches, harmonics is the patch
 *     index (timbre is brightness); the engine quantises
 *     harmonics*1.02 into 32, so patch i's band centre is
 *     (i+0.5)/32.64. Announced by the patch's own name, read
 *     from the bank data (macro_sixop_patch_name).
 *   CHORD (15): 11 chord types, harmonics quantised the same
 *     way (x1.02 into 11); names from the chord table's own
 *     comments (m/M spelled MIN/MAJ — the panel font has one
 *     case, and m7/M7 would read identically).
 *   SPEECH (16): group = harmonics*6 — naive, the naive/SAM
 *     blend, then the LPC word banks the DSP quantises above
 *     group 2. Six groups, announced by number (the DSP carries
 *     no group names).
 *   NOISE (18): harmonics is the filter mode crossfade LP ->
 *     BP -> HP (and the second filter's tuning, +/-24 st — the
 *     feed override moves both together, as the knob always
 *     did). Three modes at 0 / 0.5 / 1.
 *   STRING (20): harmonics is the structure (non-linearity):
 *     negative below 0.24, a dead zone 0.24..0.26, positive
 *     above. Three zones, landed at -1 / 0 / +1.
 *   ANIMAL (33): morph shifts the call rotation by
 *     (int)(morph*3.99) — shift 0..3, announced as the shift.
 *   SAMPLER (34) on ATMOS: morph picks the bed,
 *     (int)(morph*nbeds); beds announced by file name. On every
 *     other track the one-shots are picked by pitch class:
 *     nothing to step.
 */
enum { VS_CORE = 0,   /* the part's TYPE (ps_type) */
       VS_CONT,       /* one continuous voice: the knobs shape it */
       VS_PIECE,      /* pieces/slices by pitch class: nothing to step */
       VS_SIXOP, VS_CHORD, VS_SPEECH, VS_NOISE, VS_STRING,
       VS_ANIMAL, VS_BED,
       VS_BREAK,      /* wf12: the breaks/ files (own index, no knob axis) */
       VS_INSP };     /* wf12: the orations (own index, no knob axis) */

/* per performer engine index, psy.c's TRK_ENGINES order */
static const int8_t vstep_kind[46] = {
    VS_CORE,                                   /* 0 CORE */
    VS_CONT, VS_CONT,                          /* 1 VA-VCF, 2 PHASE DIST */
    VS_SIXOP, VS_SIXOP, VS_SIXOP,              /* 3/4/5 SIXOP BANK 0/1/2 */
    VS_CONT, VS_CONT, VS_CONT, VS_CONT,        /* 6 WAVE TERRAIN, 7 STRING MACHINE, 8 CHIPTUNE, 9 VIRTUAL ANALOG */
    VS_CONT, VS_CONT, VS_CONT, VS_CONT,        /* 10 WAVESHAPING, 11 FM, 12 GRAIN, 13 ADDITIVE */
    VS_CONT, VS_CHORD, VS_SPEECH, VS_CONT,     /* 14 WAVETABLE, 15 CHORD, 16 SPEECH, 17 SWARM */
    VS_NOISE, VS_CONT, VS_STRING, VS_CONT,     /* 18 NOISE, 19 PARTICLE, 20 STRING, 21 MODAL */
    VS_CONT, VS_CONT, VS_CONT,                 /* 22 BASS DRUM, 23 SNARE, 24 HI-HAT */
    VS_PIECE, VS_PIECE, VS_PIECE, VS_BREAK,    /* 25 DX9 DRUMS, 26 DX7 DRUMS, 27 ACOUSTIC, 28 BREAKBEAT (wf12: files when the folder holds any) */
    VS_PIECE, VS_PIECE, VS_CONT, VS_CONT,      /* 29 909 KIT, 30 808 KIT, 31 ACID BASS, 32 ORGAN */
    VS_ANIMAL, VS_BED, VS_CONT, VS_CONT,       /* 33 ANIMAL, 34 SAMPLER, 35 FORMANT, 36 WOBBLE */
    VS_CONT, VS_CONT, VS_CONT, VS_CONT,        /* 37 REESE, 38 COWBELL, 39 EP, 40 GUITAR */
    VS_CONT, VS_PIECE, VS_PIECE, VS_INSP,      /* 41 HOOVER, 42 RIDE KIT, 43 DJEMBE, 44 INSPIRATION (wf12) */
    VS_BREAK                                   /* 45 BREAKS (wf13): the breaks/ files, like BREAKBEAT's */
};

/* wf12: the file-selection engines (BREAKBEAT files, INSPIRATION
 * orations) keep their selection in their OWN index — MORPH on
 * BREAKBEAT is the stretch flavour and the orations have no axis
 * to spare, so the selection cannot ride a knob feed the way the
 * selector engines' does. Session state, like the ENGINE pick. */
static int8_t file_sel[NPART][46];
int trk_file_sel(int part, int eng)
{
    if (part < 0 || part >= NPART || eng < 0 || eng >= 46)
        return 0;
    return file_sel[part][eng];
}
static void trk_file_sel_set(int part, int eng, int idx)
{
    if (part < 0 || part >= NPART || eng < 0 || eng >= 46)
        return;
    file_sel[part][eng] = (int8_t)(idx < 0 ? 0 : idx > 127 ? 127 : idx);
}

/* the page parameter feeding each axis, per part (trk_params'
 * h and m columns; PART_* order KICK BASS PERC LINE EVENTS ATMOS) */
static const int vstep_hpar[NPART] = { P_KICK_PUNCH, P_BASS_DRIVE, P_HATS,
                                       P_LINE_DRIVE, P_EV_DENSITY, P_ATMOS_DEPTH };
static const int vstep_mpar[NPART] = { P_KICK_TUNE, P_BASS_LEN, P_CLAP,
                                       P_LINE_LEN, P_EV_SPREAD, P_ATMOS_MOTION };

static int8_t vstep_idx[NPART][44];    /* the selection; -1 = not yet derived */
static int16_t vstep_par[NPART][44];   /* the feeding knob's value when last derived/stepped */
static int vstep_ready;

static int vstep_axis(int kind)   /* 0 = harmonics feed, 1 = morph feed */
{
    return (kind == VS_ANIMAL || kind == VS_BED) ? 1 : 0;
}

static int vstep_count(int kind, int part)
{
    switch (kind) {
    case VS_SIXOP: return 32;
    case VS_CHORD: return 11;
    case VS_SPEECH: return 6;
    case VS_NOISE: case VS_STRING: return 3;
    case VS_ANIMAL: return 4;
    case VS_BED: return part == PART_ATMOS ? samples_beds() : 0;
    case VS_BREAK: return samples_breaks();
    case VS_INSP: return samples_orations();
    default: return 0;
    }
}

/* the knob's 0..1 feed, exactly as trk_params computes it */
static float vstep_feed01(int part, int axis)
{
    int p = axis ? vstep_mpar[part] : vstep_hpar[part];
    if (p == P_KICK_TUNE)   /* the one -12..12 feed (KICK morph) */
        return trk_clamp01(((float)ps_get(p) + 12.0f) / 24.0f);
    return trk_p01(p);
}

/* which selection a knob position means (the DSP's own quantiser,
 * hysteresis aside — it is a fraction of a band) */
static int vstep_quantise(int kind, int count, float f)
{
    int i;
    switch (kind) {
    case VS_SIXOP:  i = (int)(f * 32.64f); break;   /* quantizer(h*1.02), 32 steps */
    case VS_CHORD:  i = (int)(f * 11.22f); break;   /* quantizer(h*1.02), 11 chords */
    case VS_SPEECH: i = (int)(f * 6.0f); break;     /* group = h*6 */
    case VS_NOISE:  i = f < 0.25f ? 0 : f < 0.75f ? 1 : 2; break;
    case VS_STRING: i = f < 0.24f ? 0 : f <= 0.26f ? 1 : 2; break;  /* the structure zones */
    case VS_ANIMAL: i = (int)(f * 3.99f); break;    /* shift = (int)(morph*3.99) */
    default:        i = (int)(f * (float)count); break;  /* VS_BED: (int)(morph*nbeds) */
    }
    if (i < 0) i = 0;
    if (i >= count) i = count - 1;
    return i;
}

/* the feed that lands selection i mid-band */
static float vstep_landing(int kind, int count, int i)
{
    switch (kind) {
    case VS_SIXOP:  return ((float)i + 0.5f) / 32.64f;
    case VS_CHORD:  return ((float)i + 0.5f) / 11.22f;
    case VS_SPEECH: return ((float)i + 0.5f) / 6.0f;
    case VS_NOISE:  return i == 0 ? 0.0f : i == 1 ? 0.5f : 1.0f;    /* LP / BP / HP */
    case VS_STRING: return i == 0 ? 0.0f : i == 1 ? 0.25f : 1.0f;   /* non-linearity -1 / 0 / +1 */
    case VS_ANIMAL: return ((float)i + 0.5f) / 3.99f;
    default:        return count > 0 ? ((float)i + 0.5f) / (float)count : 0.5f;
    }
}

/* the current selection for a selector engine: derived from the
 * knob on first sight, and re-derived whenever the knob has moved
 * since (a hand turn, the dice, a genre, AUTO PLAY) — the knob
 * wins; the stepper's own steps never move the knob, so they
 * stand. -1 when there is nothing to select. */
static int vstep_current(int part, int eng)
{
    int kind = vstep_kind[eng];
    int count = vstep_count(kind, part);
    int axis = vstep_axis(kind);
    int par;
    if (!vstep_ready) {
        memset(vstep_idx, -1, sizeof vstep_idx);
        vstep_ready = 1;
    }
    if (count <= 0)
        return -1;
    par = ps_get(axis ? vstep_mpar[part] : vstep_hpar[part]);
    if (vstep_idx[part][eng] < 0 || vstep_par[part][eng] != par) {
        vstep_idx[part][eng] = (int8_t)vstep_quantise(kind, count,
                                                      vstep_feed01(part, axis));
        vstep_par[part][eng] = (int16_t)par;
    }
    if (vstep_idx[part][eng] >= count)   /* the bed bank shrank under it */
        vstep_idx[part][eng] = (int8_t)(count - 1);
    return vstep_idx[part][eng];
}

/* bigtext-save: the settings record's voice picks read and restore
 * through these — the same state the stepper itself keeps, so a
 * restored pick is indistinguishable from a stepped one. */
int plat_voice_now(int part)
{
    int eng;
    if (part < 0 || part >= NPART)
        return 0;
    eng = ps_track_engine_now(part);
    if (eng == 0)
        return ps_type_now(part);        /* CORE: the type is the voice */
    if (eng < 0 || eng >= 46)
        return 0;
    if (vstep_kind[eng] == VS_BREAK || vstep_kind[eng] == VS_INSP)
        return trk_file_sel(part, eng);
    return vstep_count(vstep_kind[eng], part) > 0 ? vstep_current(part, eng) : 0;
}

void plat_voice_set(int part, int eng, int voice)
{
    int kind, count, axis;
    if (part < 0 || part >= NPART || voice < 0)
        return;
    if (eng == 0) {                      /* CORE: the type, through its own setter (a command, as a hand step posts) */
        ps_type(part, voice);
        return;
    }
    if (eng < 0 || eng >= 46)
        return;
    kind = vstep_kind[eng];
    if (kind == VS_BREAK || kind == VS_INSP) {   /* wf12: the file index itself */
        trk_file_sel_set(part, eng, voice);
        return;
    }
    count = vstep_count(kind, part);
    if (count <= 0 && kind != VS_BED)
        return;                          /* no selection to restore */
    if (!vstep_ready) {
        memset(vstep_idx, -1, sizeof vstep_idx);
        vstep_ready = 1;
    }
    if (count > 0 && voice >= count)
        voice = count - 1;
    /* a SAMPLER bed pick can arrive before the bank is scanned (the
     * settings apply runs first): keep it — vstep_current clamps it
     * to the bank once the bank is known. */
    vstep_idx[part][eng] = (int8_t)(voice > 127 ? 127 : voice);
    axis = vstep_axis(kind);
    vstep_par[part][eng] = (int16_t)ps_get(axis ? vstep_mpar[part] : vstep_hpar[part]);
}

static const char *const vstep_part_name[NPART] = {
    "KICK", "BASS", "PERC", "LINE", "EVENTS", "ATMOS"
};
/* the chord table's own names (chords/chord_bank.cc), MIN/MAJ
 * spelled out for the one-case panel font */
static const char *const vstep_chord_name[11] = {
    "OCT", "5", "SUS4", "MIN", "MIN7", "MIN9", "MIN11",
    "69", "MAJ9", "MAJ7", "MAJ"
};

/* a bed's file name for the say line: basename, no extension,
 * panel-font characters only */
static void vstep_bed_label(int i, char *buf, int n)
{
    const char *s = samples_bed_name(i);
    const char *base = strrchr(s, '/');
    int o = 0;
    if (base) s = base + 1;
    for (; *s && *s != '.' && o < n - 1; s++) {
        char c = *s;
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                 (c >= '0' && c <= '9') || c == '/' || c == '-' ||
                 c == '+' || c == ':';   /* '.' ends the name, above */
        if (!ok) c = ' ';
        if (c == ' ' && (o == 0 || buf[o - 1] == ' ')) continue;
        buf[o++] = c;
    }
    while (o > 0 && buf[o - 1] == ' ') o--;
    buf[o] = 0;
    if (!buf[0])
        snprintf(buf, (size_t)n, "BED %d", i + 1);
}

/* wf12: a file's label (basename, no extension, panel-safe) */
static void vstep_bed_label_generic(const char *path, char *buf, int n)
{
    const char *s = path ? path : "";
    const char *base = strrchr(s, '/');
    int o = 0;
    if (base) s = base + 1;
    for (; *s && *s != '.' && o < n - 1; s++) {
        char c = *s;
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                 (c >= '0' && c <= '9') || c == '-' || c == '+' || c == ':';
        if (!ok) c = ' ';
        if (c == ' ' && (o == 0 || buf[o - 1] == ' ')) continue;
        buf[o++] = c;
    }
    while (o > 0 && buf[o - 1] == ' ') o--;
    buf[o] = 0;
    if (!buf[0]) snprintf(buf, (size_t)n, "FILE");
}

/* one right-stick X flick (dir +1 = right/next, -1 = left/prev).
 * Acts only on the six track pages of the adopted firmware pages;
 * everywhere else — TESSERACT (RX is its analogue axis), the host
 * pages, ECHO, CALIB, the other firmware pages — RS-X keeps
 * exactly its framesfix behaviour (nothing). */
static void vstep_flick(int dir)
{
    static const int8_t pg_part[17] = { -1, -1, -1, -1, -1,
        0, 1, 2, 4, 5, 3, -1, -1, -1, -1, -1, -1 };   /* KICK BASS PERC EVENTS ATMOS LINE */
    int pg, part, eng, kind, count, idx;
    char a[40], b[40];
    if (breaks_active) {   /* wf13: RS-X on the BREAKS page steps its loop file */
        breaks_file_step(dir);
        return;
    }
    if (!fw_pages_active())
        return;
    pg = r36s_page_now();
    if (pg < 0 || pg >= 17 || pg_part[pg] < 0)
        return;
    part = pg_part[pg];
    eng = ps_track_engine_now(part);
    if (eng == 0) {   /* CORE: the part's TYPE, L1/R1's identical state */
        int n = ps_ntypes(part);
        if (n <= 1) {
            app_say(vstep_part_name[part], "ONE TYPE");
            return;
        }
        idx = (ps_type_now(part) + dir) % n;
        if (idx < 0) idx += n;
        ps_type(part, idx);
        app_voice_changed(part, idx);   /* bigtext-save: a hand voice step lights SAVE */
        app_say(vstep_part_name[part], ps_type_name(part, idx));
        logmsg("vstep: %s CORE type %d/%d %s\n",
               vstep_part_name[part], idx + 1, n, ps_type_name(part, idx));
        return;
    }
    if (eng < 0 || eng >= 46)
        return;
    kind = vstep_kind[eng];
    count = vstep_count(kind, part);
    if (kind == VS_BREAK || kind == VS_INSP) {   /* wf12: step the files */
        char a[48], b[48];
        if (count <= 0) {
            app_say(ps_track_engine_name(part, eng),
                    kind == VS_BREAK ? "NO BREAKS IN BANK" : "NO ORATIONS IN BANK");
            logmsg("vstep: %s %s: no files in the bank\n",
                   vstep_part_name[part], ps_track_engine_name(part, eng));
            return;
        }
        idx = trk_file_sel(part, eng);
        idx = (idx + dir) % count;
        if (idx < 0) idx += count;
        trk_file_sel_set(part, eng, idx);
        app_voice_changed(part, idx);
        vstep_bed_label_generic(kind == VS_BREAK ? samples_break_name(idx)
                                                 : samples_oration_name(idx),
                                a, sizeof a);
        snprintf(b, sizeof b, "%s %d OF %d", kind == VS_BREAK ? "BREAK" : "ORATION", idx + 1, count);
        app_say(a, b);
        logmsg("vstep: %s %s file %d/%d '%s'\n", vstep_part_name[part],
               ps_track_engine_name(part, eng), idx + 1, count,
               kind == VS_BREAK ? samples_break_name(idx) : samples_oration_name(idx));
        return;
    }
    if (count <= 0) {
        if (kind == VS_BED && part == PART_ATMOS) {
            app_say("SAMPLER", "NO BEDS IN BANK");
            logmsg("vstep: %s SAMPLER: no beds in the bank\n",
                   vstep_part_name[part]);
        } else if (kind == VS_PIECE || kind == VS_BED) {
            app_say(ps_track_engine_name(part, eng), "NOTHING TO STEP");
            logmsg("vstep: %s %s: nothing to step (the note chooses)\n",
                   vstep_part_name[part], ps_track_engine_name(part, eng));
        } else {
            app_say("ONE VOICE", "THE KNOBS SHAPE IT");
            logmsg("vstep: %s %s: one voice, the knobs shape it\n",
                   vstep_part_name[part], ps_track_engine_name(part, eng));
        }
        return;
    }
    idx = vstep_current(part, eng);
    idx = (idx + dir) % count;
    if (idx < 0) idx += count;
    vstep_idx[part][eng] = (int8_t)idx;
    app_voice_changed(part, idx);       /* bigtext-save: a hand voice step lights SAVE */
    /* vstep_par already holds the knob's value (vstep_current set
     * it): the stepper never moves the knob. */
    switch (kind) {
    case VS_SIXOP: {
        char name[16];
        macro_sixop_patch_name(eng - 1, idx, name, sizeof name);
        snprintf(b, sizeof b, "PATCH %d OF 32", idx + 1);
        app_say(name[0] ? name : "PATCH", b);
        logmsg("vstep: %s %s patch %d/32 '%s' (knob %d unmoved)\n",
               vstep_part_name[part], ps_track_engine_name(part, eng),
               idx + 1, name, ps_get(vstep_hpar[part]));
        break;
    }
    case VS_CHORD:
        snprintf(a, sizeof a, "CHORD %s", vstep_chord_name[idx]);
        snprintf(b, sizeof b, "%d OF 11", idx + 1);
        app_say(a, b);
        logmsg("vstep: %s CHORD %s (%d/11)\n",
               vstep_part_name[part], vstep_chord_name[idx], idx + 1);
        break;
    case VS_SPEECH:
        snprintf(b, sizeof b, "GROUP %d OF 6", idx + 1);
        app_say("SPEECH", b);
        logmsg("vstep: %s SPEECH group %d/6\n", vstep_part_name[part], idx + 1);
        break;
    case VS_NOISE:
        snprintf(a, sizeof a, "NOISE %s", idx == 0 ? "LP" : idx == 1 ? "BP" : "HP");
        snprintf(b, sizeof b, "%d OF 3", idx + 1);
        app_say(a, b);
        logmsg("vstep: %s NOISE mode %s (%d/3)\n",
               vstep_part_name[part], idx == 0 ? "LP" : idx == 1 ? "BP" : "HP",
               idx + 1);
        break;
    case VS_STRING:
        app_say("STRING", idx == 0 ? "STRUCTURE -" :
                          idx == 1 ? "STRUCTURE 0" : "STRUCTURE +");
        logmsg("vstep: %s STRING structure %s (%d/3)\n",
               vstep_part_name[part],
               idx == 0 ? "-" : idx == 1 ? "0" : "+", idx + 1);
        break;
    case VS_ANIMAL:
        snprintf(b, sizeof b, "SHIFT %d", idx);
        app_say("ANIMAL", b);
        logmsg("vstep: %s ANIMAL shift %d\n", vstep_part_name[part], idx);
        break;
    default:   /* VS_BED */
        vstep_bed_label(idx, a, sizeof a);
        snprintf(b, sizeof b, "BED %d OF %d", idx + 1, count);
        app_say(a, b);
        logmsg("vstep: %s SAMPLER bed %d/%d '%s'\n",
               vstep_part_name[part], idx + 1, count, samples_bed_name(idx));
        break;
    }
}

/* the part's own page parameters become the voice's four knobs */
static void trk_params(int part, macro_voice_t *v)
{
    float t = 0.5f, h = 0.5f, m = 0.5f, d = 0.5f;
    switch (part) {
    case PART_KICK:
        t = trk_p01(P_KICK_DRIVE); h = trk_p01(P_KICK_PUNCH);
        m = trk_clamp01(((float)ps_get(P_KICK_TUNE) + 12.0f) / 24.0f);
        d = trk_p01(P_KICK_DECAY);
        break;
    case PART_BASS:
        t = trk_p01(P_BASS_BITE); h = trk_p01(P_BASS_DRIVE);
        m = trk_p01(P_BASS_LEN); d = trk_p01(P_BASS_DECAY);
        break;
    case PART_PERC:
        t = trk_p01(P_HAT_TONE); h = trk_p01(P_HATS);
        m = trk_p01(P_CLAP); d = trk_p01(P_PERC_OPEN);
        break;
    case PART_LINE:
        t = trk_p01(P_LINE_BITE); h = trk_p01(P_LINE_DRIVE);
        m = trk_p01(P_LINE_LEN); d = trk_p01(P_LINE_DECAY);
        break;
    case PART_EVENTS:
        t = trk_clamp01(((float)ps_get(P_EV_PITCH) + 12.0f) / 24.0f);
        h = trk_p01(P_EV_DENSITY); m = trk_p01(P_EV_SPREAD); d = trk_p01(P_EV_RUNS);
        break;
    case PART_ATMOS:
        t = trk_p01(P_ATMOS_COLOUR); h = trk_p01(P_ATMOS_DEPTH);
        m = trk_p01(P_ATMOS_MOTION); d = trk_p01(P_ATMOS_AIR);
        break;
    }
    /* max2vstep: while a selector engine sounds, its axis feed
     * comes from the stepped index (mid-band), not the knob —
     * the knob's stored value is untouched and keeps its day
     * job. vstep_current re-derives the index first if the knob
     * has moved since (hand, dice, genre, AUTO PLAY). */
    {
        int eng = trk_loaded[part];
        if (eng >= 1 && eng < 46) {
            int kind = vstep_kind[eng];
            int count = vstep_count(kind, part);
            if (count > 0 && kind != VS_BREAK && kind != VS_INSP) {   /* wf12: file kinds ride no axis */
                float land = vstep_landing(kind, count,
                                           vstep_current(part, eng));
                if (vstep_axis(kind))
                    m = land;
                else
                    h = land;
            }
        }
    }
    macro_voice_params(v, t, h, m, d);
}

static void trk_load(int part, macro_voice_t *v, int snd)
{
    /* v31: the unified index IS the bank order — snd - 1 is the
     * raw DSP engine number, for every part alike. */
    macro_voice_engine_raw(v, snd - 1);
    macro_voice_part_hint(v, part);   /* v35: the SAMPLER reads its role from the part */
}

/* aux mixing per DSP engine (the performer's index - 1), from
 * plaits-prep/ENGINES.md §c — the port's own read of the DSP —
 * and CONFIRMED by measurement through the raw track path
 * (test_evdev.c's TRK_AUX_PROBE: out/aux RMS + correlation at
 * neutral page params): mix (1) where aux is a genuine second
 * voice (a filter split, a detuned twin, a sub, a second layer —
 * corr well under 1, real energy); out-only (0) where aux
 * duplicates out (the SixOp banks and WAVETABLE: corr +1.000),
 * is already summed into out (CHORD), or is raw excitation
 * (SPEECH; STRING at 0.32x; MODAL at 0.11x, matching the v29
 * subset measurement). NOISE's two bands measure corr +0.90 —
 * the same source through different filters — and mix per the
 * source read, as a pair. The drum trio's aux is a designed
 * second layer (corr ~0, 0.7-1.6x): v30 shipped them out-only
 * unmeasured; v31 mixes them on this evidence. */
static const int8_t trk_aux_dsp[35] = {
    1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    /* DSP: 0 VA-VCF 1, 1 PHASE DIST 1, 2-4 SIXOP 0, 5 WAVE TERRAIN 1,
     * 6 STRING MACHINE 1, 7 CHIPTUNE 1, 8 VIRTUAL ANALOG 1,
     * 9 WAVESHAPING 1, 10 FM 1, 11 GRAIN 1, 12 ADDITIVE 1,
     * 13 WAVETABLE 0, 14 CHORD 0, 15 SPEECH 0, 16 SWARM 1,
     * 17 NOISE 1, 18 PARTICLE 1, 19 STRING 0, 20 MODAL 0,
     * 21 BASS DRUM 1, 22 SNARE 1, 23 HI-HAT 1;
     * v35: DSP 24..34 (the native kits + voices) are out-only by
     * construction — the native renderer writes a zero aux. */
};

static int trk_auxmix(int part, int snd)
{
    (void)part;
    if (snd < 1 || snd > 35)
        return 0;   /* v39: indices past 35 (the seven new voices) are
                     * native and out-only, like DSP 24..34 above */
    return trk_aux_dsp[snd - 1];
}

/* v39: the audio watcher's ladder step 2 — every bank voice's
 * native state cleared in place (the loaded engines stay). */
void trk_reset_all(void)
{
    int p;
    for (p = 0; p < NPART; p++)
        if (trk_v[p])
            macro_voice_reset_state(trk_v[p]);
}

void trk_prep(uint32_t n)
{
    static float out[TRK_N], aux[TRK_N];
    int p;
    uint32_t i;
    if (n > TRK_N)
        n = TRK_N;
    for (p = 0; p < NPART; p++) {
        int snd = ps_track_snd(p);
        macro_voice_t *v;
        int mix;
        float trim;
        if (snd == 0) {
            trk_loaded[p] = 0;
            trk_pend[p] = 0;
            continue;
        }
        v = trk_v[p];
        if (!v) {
            v = trk_v[p] = macro_voice_new();
            trk_loaded[p] = 0;
            if (!v)
                continue;
        }
        if (trk_loaded[p] != snd) {
            trk_load(p, v, snd);
            trk_loaded[p] = snd;
        }
        trk_params(p, v);
        if (trk_pend[p]) {
            macro_voice_note(v, trk_pnote[p], trk_pvel[p]);
            macro_voice_trigger(v, 0);
            trk_pend[p] = 0;
        }
        macro_voice_render(v, out, aux, n);
        mix = trk_auxmix(p, snd);
        trim = trk_trim[p];
        for (i = 0; i < n; i++) {
            float sig = (out[i] + (mix ? aux[i] : 0.0f)) * trim;
            trk_buf[p][0][i] = sig;
            trk_buf[p][1][i] = sig;
            trk_send[p][i] = sig;
        }
    }
}
