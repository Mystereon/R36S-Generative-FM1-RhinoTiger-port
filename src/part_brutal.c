/* ================================================================
 * REAPPROACH / DESIGN SYSTEM v1: THE BRUTALIST TECH INTERFACE.
 *
 * Presentation ONLY. This part is called from frame_compose()
 * (part_frame.c) at present time, after the page renderer and
 * the mini-viz: it repaints the presented frame into the single
 * design-system look — one palette, one grid skeleton on every
 * page — from the LIVE state the existing accessors expose.
 * It never writes engine, DSP, tempo, persistence or control
 * state: every value below is read through the same getters
 * the old pages used (r36s_knob_name/value/bar, the fw
 * snapshot, ps_*_now). The audio path never sees this code.
 *
 * THE GRID (640x480, every paged page):
 *   HEADER   y 0..20    template name / BPM / play state
 *   FIELD    y 21..381  the template's data (frames, clipped)
 *   STRIP    y 382..441 the existing unified knob strip
 *   FOCUS    y 442..467 focused knob: name, value, R-stick job
 *   FOOTER   y 468..479 hints + template x of 8
 * The mini-viz keeps its own fixed strip at the top-right of
 * the FIELD (472..640 x 21..147, drawn by the compositor);
 * field content is laid out in x 0..468 and the panel column
 * beneath the strip — nothing is ever underneath the viz.
 * VIS and the idle saver are exempt (full-screen performance);
 * TESSERACT gets the skeleton bands only — its field, forms
 * and furniture are untouched (it has NO mini-viz, by ruling).
 *
 * THE 8 TEMPLATES replace the 24-page ring at presentation
 * level: the underlying firmware/host page (which owns the
 * controls and their semantics, unchanged) is shown as a
 * sub-page of its template. Mapping (see the build report):
 *   SEQ   <- MAIN GROOVE BREAK BUILD (+ AUTO's arrangement kin)
 *   TRACK <- KICK BASS PERC EVENTS ATMOS LINE (+ LINE_SEQ /
 *            LINE_B / LINE_BS as TRACK sub-pages)
 *   MIX   <- MIX        FX <- ECHO     GEN <- AUTO + GENRE /
 *            MACRO / DICE host pages   SYS <- GLOBAL (+ the
 *            CONTROLS manual as a SYS sub-page)
 *   TESSERACT, VIS as themselves; CALIB stays its own page.
 * ================================================================ */

/* the single palette (DESIGN-SYSTEM-v1 §2), RGB565 via C565 */
#define BR_FIELD  C565(0x0B, 0x0E, 0x11)
#define BR_PANEL  C565(0x14, 0x18, 0x1D)
#define BR_RULE   C565(0x2A, 0x31, 0x38)
#define BR_INK    C565(0xD7, 0xDE, 0xE6)
#define BR_DIM    C565(0x6B, 0x76, 0x83)
#define BR_AMBER  C565(0xFF, 0xB0, 0x00)
/* the six track hues (§2): tags, meters, step cursors only */
static const uint16_t BR_HUE[6] = {
    C565(0xFF, 0x54, 0x70),   /* KICK  */
    C565(0xB1, 0x8C, 0xFF),   /* BASS  */
    C565(0x39, 0xC2, 0xD7),   /* PERC  */
    C565(0xFF, 0xB0, 0x00),   /* EVENTS */
    C565(0x7B, 0xD8, 0x8F),   /* LINE  */
    C565(0xFF, 0x8A, 0x5C),   /* ATMOS / HOOK */
};
/* display order for SEQ/MIX rows: KICK BASS PERC EVENTS LINE ATMOS */
static const int BR_PART[6] = { PART_KICK, PART_BASS, PART_PERC, PART_EVENTS, PART_LINE, PART_ATMOS };
static const char *const BR_PNAME[6] = { "KICK", "BASS", "PERC", "EVENTS", "LINE", "ATMOS" };
static const int BR_LEVEL_PAR[6] = { P_KICK_LEVEL, P_BASS_LEVEL, P_PERC_LEVEL, P_EV_LEVEL, P_LINE_LEVEL, P_ATMOS_LEVEL };
static const int BR_LANE[6] = { LANE_KICK, LANE_BASS, LANE_PERC, LANE_EVENTS, LANE_LINE, -1 };

enum { TPL_SEQ, TPL_TRACK, TPL_MIX, TPL_FX, TPL_GEN, TPL_TESS, TPL_SYS, TPL_VIS, TPL_CALIB, NTPL_MAIN = 8 };
static const char *const TPL_NAME[9] = { "SEQ", "TRACK", "MIX", "FX", "GEN", "TESSERACT", "SYS", "VIS", "CALIB" };

static fw_state_t br_fw;

/* which template the current underlying page presents as, and
 * its sub-page label (the old page's name — nothing is hidden) */
static int brutal_template(const char **sub)
{
    *sub = r36s_page_name();
    if (vis_active || idle_active) { *sub = "VIS"; return TPL_VIS; }
    if (tess_active) { *sub = "TESSERACT"; return TPL_TESS; }
    if (scope_active) { *sub = "OSCILLOSCOPE"; return TPL_TESS; }   /* wf11: the scope wears the TESSERACT template's skeleton */
    if (breaks_active) { *sub = "BREAKS"; return TPL_TESS; }   /* wf13: BREAKS wears it too */
    if (calib_active) { *sub = "CALIB"; return TPL_CALIB; }
    if (controls_active) { *sub = "CONTROLS"; return TPL_SYS; }
    if (genre_active || macro_active || dice_active) {
        *sub = genre_active ? "GENRE" : macro_active ? "MACRO" : "DICE";
        return TPL_GEN;
    }
    if (hooks_active) { *sub = "HOOKS"; return TPL_GEN; }
    switch (r36s_page_now()) {
    case 0: case 1: case 2: case 3: return TPL_SEQ;            /* MAIN GROOVE BREAK BUILD */
    case 4: return TPL_GEN;                                    /* AUTO */
    case 5: case 6: case 7: case 8: case 9: case 10:
    case 11: case 12: case 13: return TPL_TRACK;               /* tracks + LINE_SEQ/B/BS */
    case 14: return TPL_MIX;
    case 15: return TPL_FX;                                    /* ECHO */
    case 16: return TPL_SYS;                                   /* GLOBAL */
    }
    return TPL_SEQ;
}

/* one data row inside the FIELD frame (x 0..468): LABEL at the
 * left, VALUE right-aligned, NUMBER+BAR where ranged (§2) */
static void br_row(int y, const char *label, const char *value, float frac, uint16_t tag, int focused)
{
    if (focused) {
        frect(0, y - 2, 468, 24, BR_PANEL);
        frect(0, y - 2, 3, 24, BR_AMBER);
    }
    if (tag) frect(8, y + 3, 6, 10, tag);
    ftext(20, y, 2, focused ? BR_AMBER : BR_INK, label);
    if (value && value[0]) {
        int w = ftext_w(value, 2);
        ftext(300 - w, y, 2, BR_INK, value);
    }
    if (frac >= 0.0f) {
        if (frac > 1.0f) frac = 1.0f;
        frect(312, y + 4, 148, 8, BR_RULE);
        if (frac > 0.0f) frect(312, y + 4, (int)(148.0f * frac), 8, tag ? tag : BR_AMBER);
    }
}

/* the current firmware page's knobs as data rows, from y down;
 * returns the next free y. skip_k >= 0 omits one knob (SYS uses
 * it to omit the retired THEME knob). */
static int br_knob_rows(int y, int skip_k)
{
    int n = r36s_knob_count();
    if (n > 5) n = 5;
    for (int k = 0; k < n; k++) {
        if (k == skip_k) continue;
        const char *nm = r36s_knob_name(k);
        char val[40];
        int pos = 0, span = 0;
        if (!nm || !nm[0]) continue;
        r36s_knob_value(k, val, sizeof val);
        r36s_knob_bar(k, &pos, &span);
        br_row(y, nm, val, span > 0 ? (float)pos / (float)span : -1.0f, 0, k == knob_sel);
        y += 26;
    }
    return y;
}

/* SEQ field: six track rows (tag, engine, type, level bar,
 * live meter) over the underlying page's own knob rows */
static void br_field_seq(void)
{
    uint32_t tick = r36s_beat_tick();
    int cur = ps_playing() ? (int)((tick / 6u) % 16u) : -1;
    int y = 28;
    for (int i = 0; i < 6; i++) {
        int part = BR_PART[i];
        char val[64];
        snprintf(val, sizeof val, "%s", ps_track_engine_name(part, ps_track_engine_now(part)));
        br_row(y, BR_PNAME[i], val, (float)ps_get(BR_LEVEL_PAR[i]) / 100.0f, BR_HUE[i], 0);
        /* the step cursor row under each track row */
        if (BR_LANE[i] >= 0) {
            uint8_t st[24];
            int n = ps_lane(BR_LANE[i], st);
            if (n > 16) n = 16;
            for (int s = 0; s < n; s++) {
                int x = 312 + s * 9;
                uint16_t c = s == cur ? BR_HUE[i] : st[s] ? BR_DIM : BR_RULE;
                frect(x, y + 16, 6, 5, c);
            }
        }
        /* live meter at the row's right edge of the label zone */
        {
            int m = br_fw.meter_raw[part];
            frect(268, y + 16, 32, 5, BR_RULE);
            if (m > 0) frect(268, y + 16, m * 32 / 255, 5, BR_HUE[i]);
        }
        y += 34;
    }
    frect(8, y + 2, 452, 1, BR_RULE);
    y += 10;
    ftext(8, y, 2, BR_DIM, "PAGE DATA");
    y += 14;
    br_knob_rows(y, -1);
}

/* TRACK field: this track's engine/type, its knob rows, its
 * step pattern as a mini-grid, its live meter */
static void br_field_track(void)
{
    int pg = r36s_page_now();
    int part = pg == 5 ? PART_KICK : pg == 6 ? PART_BASS : pg == 7 ? PART_PERC
             : pg == 8 ? PART_EVENTS : pg == 9 ? PART_ATMOS : PART_LINE;
    int ti = part == PART_KICK ? 0 : part == PART_BASS ? 1 : part == PART_PERC ? 2
           : part == PART_EVENTS ? 3 : part == PART_LINE ? 4 : 5;
    int y = 28;
    {
        char val[64];
        snprintf(val, sizeof val, "%s", ps_track_engine_name(part, ps_track_engine_now(part)));
        br_row(y, "ENGINE", val, -1.0f, BR_HUE[ti], 0);
        y += 26;
        snprintf(val, sizeof val, "%s", ps_type_name(part, ps_type_now(part)));
        br_row(y, "TYPE", val, -1.0f, BR_HUE[ti], 0);
        y += 30;
    }
    y = br_knob_rows(y, -1);
    y += 6;
    frect(8, y, 452, 1, BR_RULE);
    y += 8;
    ftext(8, y, 2, BR_DIM, "STEPS");
    y += 14;
    if (BR_LANE[ti] >= 0) {
        uint8_t st[24];
        int n = ps_lane(BR_LANE[ti], st);
        uint32_t tick = r36s_beat_tick();
        int cur = ps_playing() ? (int)((tick / 6u) % 16u) : -1;
        for (int s = 0; s < n && s < 24; s++) {
            int x = 20 + s * 18, yy = y + (s >= 16 ? 22 : 0);
            if (s >= 16) x = 20 + (s - 16) * 18;
            uint16_t c = s == cur ? BR_AMBER : st[s] ? BR_HUE[ti] : BR_PANEL;
            frect(x, yy, 13, 16, c);
            if (!st[s]) fborder(x, yy, 13, 16, 1, BR_RULE);
        }
        y += 48;
    }
    {
        char val[24];
        int m = br_fw.meter_raw[part];
        snprintf(val, sizeof val, "%d", m * 100 / 255);
        br_row(y, "METER", val, (float)m / 255.0f, BR_HUE[ti], 0);
    }
}

/* MIX field: seven channel rows (6 tracks + HOOK strip) */
static void br_field_mix(void)
{
    int y = 28;
    for (int i = 0; i < 6; i++) {
        char val[32];
        int lvl = (i < 6) ? br_fw.par_level[i] : 0;
        /* par_level is indexed by track order; BR rows use part order via snapshot arrays */
        (void)lvl;
        snprintf(val, sizeof val, "%d %s", ps_get(BR_LEVEL_PAR[i]),
                 (br_fw.muted >> BR_PART[i]) & 1 ? "MUTE" : "");
        br_row(y, BR_PNAME[i], val, (float)ps_get(BR_LEVEL_PAR[i]) / 100.0f, BR_HUE[i],
               br_fw.mix_track == i);
        y += 30;
    }
    {
        char val[48];
        snprintf(val, sizeof val, "%d %s %s", ps_hook_level_now(),
                 ps_hook_voice_name(ps_hook_voice_now()), ps_hook_mute_now() ? "MUTE" : "");
        br_row(y, "HOOK", val, (float)ps_hook_level_now() / 100.0f, BR_HUE[5], br_fw.mix_track == 6);
        y += 34;
    }
    {
        char val[48];   /* wf13: the BREAKS host track's row (its own green; BR_HUE has six) */
        snprintf(val, sizeof val, "%d %s", ps_breaks_level_now(), ps_breaks_mute_now() ? "MUTE" : "");
        br_row(y, "BREAKS", val, (float)ps_breaks_level_now() / 100.0f, C565(0x3F, 0xE6, 0x55), br_fw.mix_track == 7);
        y += 34;
    }
    frect(8, y + 2, 452, 1, BR_RULE);
    y += 12;
    ftext(8, y, 2, BR_DIM, "SELECTED TRACK DATA (KNOB ROW BELOW)");
    y += 14;
    br_knob_rows(y, -1);
}


/* ================================================================
 * wf12 s2: THE FX PAGE'S BIG GRID + THE MASTER-BUS FX.
 *
 * The bus (fx_mix) sits on the host's master path after macro_mix,
 * before gain_apply — the hook_mix seat. It keeps a stereo capture
 * ring of the last ~4 s of the bus. When no stutter is latched and
 * no gesture is running, fx_mix copies the block into the ring and
 * returns the samples UNTOUCHED (the gate render is bit-identical;
 * the capture is a memcpy-class tap, no processing). All state is
 * session-only and defaults OFF.
 *
 * STUTTERS (14): beat-repeat — while latched, the most recent
 * slice of the cell's length, captured at punch-in, loops. Only
 * one stutter at a time: punching a second replaces the first;
 * punching the active one releases it.
 * GESTURES (4, one-shot, never latch): RISER (2-bar build of
 * filtered noise + rising sweep under the music, releasing at
 * full level at the end), DROP (the bus ducks out with a falling
 * sweep for one beat, then slams back), BABY SCRATCH (one bar of
 * forward/back-per-8th scrub over the capture), SPINBACK (the
 * capture's rate ramps fast negative for ~half a bar, then live
 * resumes clean).
 * ================================================================ */
#define FXRING_N 176400   /* 4 s at 44.1 kHz */
static float fxring[2][FXRING_N];
static uint32_t fxring_wr;
static int fx_stut_idx = -1;          /* the latched stutter cell (0..13), -1 = none */
static uint32_t fx_stut_start;        /* ring index of the captured slice's start */
static uint32_t fx_stut_len;          /* the slice's length in frames */
static uint32_t fx_stut_age;          /* frames since punch-in */
static int fx_gest = -1;              /* the running gesture (0..3), -1 = none */
static uint32_t fx_gest_t, fx_gest_total;
static float fx_gest_pos;             /* scratch/spinback read position (ring frames, float) */
static uint32_t fx_gest_nz = 0x2545F491u;
static float fx_gest_lp, fx_gest_hp;
static const char *const fx_stut_names[14] = {
    "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64",
    "1/1T", "1/2T", "1/4T", "1/8T", "1/16T", "1/32T", "1/64T"
};
static const char *const fx_gest_names[4] = { "RISER", "DROP", "SCRATCH", "SPINBACK" };
/* a stutter cell's length in frames at a BPM: cell i is the note
 * value 1/2^(i%7) of a whole note (4 beats); T cells are triplets. */
static uint32_t fx_stut_frames(int idx, int bpm)
{
    if (bpm < 50) bpm = 50;
    if (bpm > 250) bpm = 250;
    double beats = 4.0 / (double)(1 << (idx % 7));
    if (idx >= 7) beats *= 2.0 / 3.0;
    uint32_t f = (uint32_t)(beats * 60.0 / (double)bpm * 44100.0 + 0.5);
    return f ? f : 1;
}
static uint32_t fx_beat_frames(int bpm)
{
    if (bpm < 50) bpm = 50;
    if (bpm > 250) bpm = 250;
    return (uint32_t)(60.0 / (double)bpm * 44100.0 + 0.5);
}
static void fxbus_stutter_set(int idx)   /* -1 = release */
{
    if (idx < 0) { fx_stut_idx = -1; return; }
    fx_stut_len = fx_stut_frames(idx, ps_bpm());
    fx_stut_start = (fxring_wr + FXRING_N - (fx_stut_len % FXRING_N)) % FXRING_N;
    fx_stut_age = 0;
    fx_stut_idx = idx;
}
static int fxbus_stutter_now(void) { return fx_stut_idx; }
static void fxbus_fire(int gest)
{
    uint32_t beat = fx_beat_frames(ps_bpm());
    fx_gest = gest;
    fx_gest_t = 0;
    fx_gest_lp = fx_gest_hp = 0.0f;
    switch (gest) {
    case 0: fx_gest_total = beat * 8; break;   /* RISER: 2 bars */
    case 1: fx_gest_total = beat; break;       /* DROP: 1 beat */
    case 2: fx_gest_total = beat * 4; fx_gest_pos = (float)fxring_wr; break;   /* SCRATCH: 1 bar */
    default: fx_gest_total = beat * 2; fx_gest_pos = (float)fxring_wr; break;  /* SPINBACK: ~half a bar */
    }
}
static int fxbus_gesture_now(void) { return fx_gest; }
static float fx_noise(void)
{
    fx_gest_nz ^= fx_gest_nz << 13; fx_gest_nz ^= fx_gest_nz >> 17; fx_gest_nz ^= fx_gest_nz << 5;
    return (float)(fx_gest_nz >> 8) * (1.0f / 8388608.0f) - 1.0f;
}
static float fx_ring_at(int ch, float pos)
{
    int i0 = (int)pos;
    float fr = pos - (float)i0;
    i0 %= FXRING_N; if (i0 < 0) i0 += FXRING_N;
    int i1 = i0 + 1 < FXRING_N ? i0 + 1 : 0;
    return fxring[ch][i0] * (1.0f - fr) + fxring[ch][i1] * fr;
}
static void fx_mix(int16_t *pcm, uint32_t frames)
{
    /* capture first: the ring always holds the last ~4 s of the
     * dry bus, whatever the FX state (stutters punch in on the
     * MOST RECENT slice). */
    for (uint32_t i = 0; i < frames; i++) {
        fxring[0][fxring_wr] = (float)pcm[2 * i] * (1.0f / 32768.0f);
        fxring[1][fxring_wr] = (float)pcm[2 * i + 1] * (1.0f / 32768.0f);
        fxring_wr = fxring_wr + 1 < FXRING_N ? fxring_wr + 1 : 0;
    }
    if (fx_stut_idx < 0 && fx_gest < 0) return;   /* bypass: samples untouched */
    for (uint32_t i = 0; i < frames; i++) {
        float l = (float)pcm[2 * i] * (1.0f / 32768.0f);
        float r = (float)pcm[2 * i + 1] * (1.0f / 32768.0f);
        if (fx_stut_idx >= 0) {
            uint32_t pos = fx_stut_age % fx_stut_len;
            uint32_t ri = fx_stut_start + pos;
            if (ri >= FXRING_N) ri -= FXRING_N;
            l = fxring[0][ri];
            r = fxring[1][ri];
            fx_stut_age++;
        }
        if (fx_gest >= 0) {
            float t = fx_gest_total ? (float)fx_gest_t / (float)fx_gest_total : 1.0f;
            switch (fx_gest) {
            case 0: {   /* RISER: filtered noise + rising sweep under the music */
                float nz = fx_noise();
                float fc = 300.0f + 5000.0f * t * t;
                float c = 1.0f - expf(-6.2831853f * fc / 44100.0f);
                fx_gest_lp += c * (nz - fx_gest_lp);
                fx_gest_hp += 0.02f * ((fx_gest_lp - fx_gest_hp) - fx_gest_hp);
                float bp = fx_gest_lp - fx_gest_hp;
                float sw = sinf(6.2831853f * (150.0f + 1400.0f * t) * (float)fx_gest_t / 44100.0f);
                float g = t * t * 0.55f;
                l += (bp * 0.8f + sw * 0.25f) * g;
                r += (bp * 0.8f - sw * 0.25f) * g;
                break;
            }
            case 1: {   /* DROP: duck out with a falling sweep, slam back at the end */
                float env = t < 0.25f ? 1.0f - t / 0.25f : 0.0f;
                float sw = sinf(6.2831853f * (1800.0f * (1.0f - t) + 60.0f) * (float)fx_gest_t / 44100.0f);
                l = l * env + sw * (1.0f - env) * 0.3f * (t < 0.9f ? 1.0f : 0.0f);
                r = r * env + sw * (1.0f - env) * 0.3f * (t < 0.9f ? 1.0f : 0.0f);
                break;
            }
            case 2: {   /* BABY SCRATCH: per-8th forward/back scrub over the capture */
                float eighth = (float)fx_gest_total / 8.0f;
                float ph = fmodf((float)fx_gest_t, eighth) / eighth;         /* 0..1 in the 8th */
                float tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f;        /* forward, back */
                float base = (float)fx_gest_t - fmodf((float)fx_gest_t, eighth);
                float pos = (float)((int)fx_gest_pos - (int)fx_gest_total) + base + tri * eighth;
                l = fx_ring_at(0, pos);
                r = fx_ring_at(1, pos);
                break;
            }
            default: {   /* SPINBACK: rate ramps fast negative, then live resumes */
                float rate = -6.0f * (0.3f + 0.7f * t);
                fx_gest_pos += rate;
                l = fx_ring_at(0, fx_gest_pos);
                r = fx_ring_at(1, fx_gest_pos);
                break;
            }
            }
            fx_gest_t++;
            if (fx_gest_t >= fx_gest_total) fx_gest = -1;
        }
        int32_t sl = (int32_t)(l * 32767.0f), sr = (int32_t)(r * 32767.0f);
        if (sl > 32767) sl = 32767; else if (sl < -32768) sl = -32768;
        if (sr > 32767) sr = 32767; else if (sr < -32768) sr = -32768;
        pcm[2 * i] = (int16_t)sl;
        pcm[2 * i + 1] = (int16_t)sr;
    }
}

/* ---- the grid: 34 active cells (16 held + 14 stutters + 4
 * gestures) in labelled family rows of 8 slots; spare slots are
 * labelled blanks, never fake effects. ---- */
enum { FXC_HELD, FXC_STUT, FXC_GEST, FXC_BLANK };
typedef struct { int8_t kind, id; const char *label; } fxcell_t;
static const fxcell_t fx_grid[5][8] = {
    { {FXC_STUT,0,"1/1"},{FXC_STUT,1,"1/2"},{FXC_STUT,2,"1/4"},{FXC_STUT,3,"1/8"},
      {FXC_STUT,4,"1/16"},{FXC_STUT,5,"1/32"},{FXC_STUT,6,"1/64"},{FXC_BLANK,0,"SPARE"} },
    { {FXC_STUT,7,"1/1T"},{FXC_STUT,8,"1/2T"},{FXC_STUT,9,"1/4T"},{FXC_STUT,10,"1/8T"},
      {FXC_STUT,11,"1/16T"},{FXC_STUT,12,"1/32T"},{FXC_STUT,13,"1/64T"},{FXC_BLANK,0,"SPARE"} },
    { {FXC_GEST,0,"RISER"},{FXC_GEST,1,"DROP"},{FXC_GEST,2,"SCRATCH"},{FXC_GEST,3,"SPINBACK"},
      {FXC_BLANK,0,"SPARE"},{FXC_BLANK,0,"SPARE"},{FXC_BLANK,0,"SPARE"},{FXC_BLANK,0,"SPARE"} },
    { {FXC_HELD,0,""},{FXC_HELD,1,""},{FXC_HELD,2,""},{FXC_HELD,3,""},
      {FXC_HELD,4,""},{FXC_HELD,5,""},{FXC_HELD,6,""},{FXC_HELD,7,""} },
    { {FXC_HELD,8,""},{FXC_HELD,9,""},{FXC_HELD,10,""},{FXC_HELD,11,""},
      {FXC_HELD,12,""},{FXC_HELD,13,""},{FXC_HELD,14,""},{FXC_HELD,15,""} },
};
static const char *const fx_row_names[5] = { "STUTTER", "STUTTER T", "GESTURES", "HELD 1-8", "HELD 9-16" };
static int fx_cur_row, fx_cur_col;            /* the FX-page cursor */
static uint16_t fx_host_held;                 /* held cells punched from this page */
static int fxgrid_cell_count(void)
{
    int n = 0;
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 8; c++)
            if (fx_grid[r][c].kind != FXC_BLANK) n++;
    return n;
}
static void fxgrid_cursor_move(int dx, int dy)
{
    fx_cur_col += dx;
    fx_cur_row += dy;
    if (fx_cur_col < 0) fx_cur_col = 0;
    if (fx_cur_col > 7) fx_cur_col = 7;
    if (fx_cur_row < 0) fx_cur_row = 0;
    if (fx_cur_row > 4) fx_cur_row = 4;
}
static const char *fxgrid_cell_name(const fxcell_t *cell, char *buf, int n)
{
    if (cell->kind == FXC_HELD) return ps_fx_name(cell->id);
    if (cell->kind == FXC_BLANK) { snprintf(buf, (size_t)n, "SPARE"); return buf; }
    return cell->label;
}
static void fxgrid_punch_cell(int row, int col)
{
    const fxcell_t *cell;
    char nb[24];
    if (row < 0 || row > 4 || col < 0 || col > 7) return;
    cell = &fx_grid[row][col];
    switch (cell->kind) {
    case FXC_HELD: {
        int on = (fx_host_held >> cell->id) & 1;
        fx_host_held = (uint16_t)(on ? (fx_host_held & ~(1u << cell->id))
                                     : (fx_host_held | (1u << cell->id)));
        ps_fx(cell->id, !on);
        app_say(ps_fx_name(cell->id), !on ? "HELD" : "OFF");
        logmsg("fxgrid: held %s %s\n", ps_fx_name(cell->id), !on ? "on" : "off");
        break;
    }
    case FXC_STUT:
        if (fxbus_stutter_now() == cell->id) {
            fxbus_stutter_set(-1);
            app_say(fx_stut_names[cell->id], "STUTTER OFF");
            logmsg("fxgrid: stutter %s off\n", fx_stut_names[cell->id]);
        } else {
            fxbus_stutter_set(cell->id);
            app_say(fx_stut_names[cell->id], "STUTTER ON");
            logmsg("fxgrid: stutter %s on (%u frames at %d BPM)\n",
                   fx_stut_names[cell->id], (unsigned)fx_stut_len, ps_bpm());
        }
        break;
    case FXC_GEST:
        fxbus_fire(cell->id);
        app_say(fx_gest_names[cell->id], "FIRED");
        logmsg("fxgrid: gesture %s fired\n", fx_gest_names[cell->id]);
        break;
    default:
        app_say("SPARE", "BLANK CELL");
        break;
    }
    (void)nb;
    live_dirty = 1;
}
static void fxgrid_punch(void) { fxgrid_punch_cell(fx_cur_row, fx_cur_col); }
/* the FX page is firmware page 15 (ECHO) with no host overlay up */
static int fxgrid_active(void)
{
    return fw_pages_active() && r36s_page_now() == 15 &&
           !macro_active && !dice_active && !hooks_active && !genre_active &&
           !calib_active && !controls_active && !tess_active && !scope_active;
}
/* left-stick cursor drive, FX page only (called from ev_abs via an
 * assembler rep): a deflection past the deadzone moves the cursor
 * one cell (edge-latched per axis, like the voice stepper) and the
 * event is consumed; inside the deadzone nothing is consumed and
 * the stick keeps its ordinary jobs.
 * wf12fix: the second argument is the NORMALISED deflection (-1..1)
 * that ev_abs computes from the current device's EVIOCGABS range —
 * the same value the VIS steering rides, one source of truth for
 * the range. WF12 took the raw evdev value and tested it against
 * ±12000, a scale the R36S's sticks can never reach (the ADC
 * layout reports 0..4095, centre ~2047; some units report small
 * signed ranges like -1800..1800), so dir was always 0 on hardware
 * and the cursor never moved. The deadzone is 0.3 of full travel,
 * the v18 path's proportion. */
static int fxgrid_stick(int code, float snorm)
{
    static int lat_x, lat_y;
    int dir = snorm > 0.3f ? 1 : snorm < -0.3f ? -1 : 0;
    if (!fxgrid_active()) { lat_x = lat_y = 0; return 0; }
    if (code == 0) {   /* ABS_X */
        if (dir && !lat_x) fxgrid_cursor_move(dir, 0);
        lat_x = dir;
    } else if (code == 1) {   /* ABS_Y */
        if (dir && !lat_y) fxgrid_cursor_move(0, dir);
        lat_y = dir;
    } else return 0;
    if (dir) { idle_note_input(); live_dirty = 1; return 1; }
    return 0;
}

/* FX field: the ECHO page's knobs + the uncontrolled-until-now
 * readouts the audit listed as live state (kind, reverb, glitch) */
static void br_field_fx(void)
{
    /* wf12 s2 layout: the whole field is 21..381 and the big grid
     * must fit under the knob + readout rows, so this page uses a
     * compact 22 px row pitch (the other pages keep theirs). */
    int y = 26;
    {
        int n = r36s_knob_count();
        if (n > 5) n = 5;
        for (int k = 0; k < n; k++) {
            const char *nm = r36s_knob_name(k);
            char val[40];
            int pos = 0, span = 0;
            if (!nm || !nm[0]) continue;
            r36s_knob_value(k, val, sizeof val);
            r36s_knob_bar(k, &pos, &span);
            br_row(y, nm, val, span > 0 ? (float)pos / (float)span : -1.0f, 0, k == knob_sel);
            y += 22;
        }
    }
    y += 2;
    frect(8, y, 452, 1, BR_RULE);
    y += 6;
    {
        char val[32];
        snprintf(val, sizeof val, "%s", ps_echo_kind_name(ps_echo_kind_now()));
        br_row(y, "ECHO KIND", val, -1.0f, 0, 0);
        y += 22;
        snprintf(val, sizeof val, "%d", ps_reverb_amt_now());
        br_row(y, "REVERB", val, (float)ps_reverb_amt_now() / 100.0f, 0, 0);
        y += 22;
        snprintf(val, sizeof val, "%d", ps_glitch_now());
        br_row(y, "GLITCH", val, (float)ps_glitch_now() / 100.0f, 0, 0);
        y += 22;
        snprintf(val, sizeof val, "%d", ps_warp_amt_now());
        br_row(y, "WARP", val, (float)ps_warp_amt_now() / 100.0f, 0, 0);
        y += 26;
    }
    /* the big grid: 34 active cells at 40x20 (the old cells were
     * 20x16), family rows labelled at the left, the left-stick
     * cursor outlined in amber, the cell under it named below. */
    ftext(8, y, 2, BR_DIM, "FX GRID - L-STICK MOVES, A PUNCHES");
    y += 15;
    for (int r = 0; r < 5; r++) {
        int yy = y + r * 24;
        ftext(8, yy + 5, 1, BR_DIM, fx_row_names[r]);
        for (int c = 0; c < 8; c++) {
            const fxcell_t *cell = &fx_grid[r][c];
            int x = 92 + c * 47, on = 0;
            uint16_t fill = BR_PANEL;
            if (cell->kind == FXC_HELD) on = (int)(((br_fw.fx_held | fx_host_held) >> cell->id) & 1);
            else if (cell->kind == FXC_STUT) on = fxbus_stutter_now() == cell->id;
            else if (cell->kind == FXC_GEST) on = fxbus_gesture_now() == cell->id;
            if (on) fill = BR_AMBER;
            if (cell->kind == FXC_BLANK) fill = BR_FIELD;
            frect(x, yy, 40, 20, fill);
            if (!on) fborder(x, yy, 40, 20, 1, BR_RULE);
            {
                char nb[24];
                const char *nm = fxgrid_cell_name(cell, nb, sizeof nb);
                int tw = ftext_w(nm, 1);
                if (tw <= 38)
                    ftext(x + (40 - tw) / 2, yy + 6, 1, on ? BR_FIELD : BR_DIM, nm);
            }
            if (r == fx_cur_row && c == fx_cur_col)
                fborder(x - 2, yy - 2, 44, 24, 2, BR_AMBER);
        }
    }
    y += 5 * 24 + 2;
    if (y + 12 <= 381) {
        char b[64], nb[24];
        const fxcell_t *cell = &fx_grid[fx_cur_row][fx_cur_col];
        const char *nm = fxgrid_cell_name(cell, nb, sizeof nb);
        const char *st = cell->kind == FXC_HELD ? (((br_fw.fx_held | fx_host_held) >> cell->id) & 1 ? "HELD" : "OFF")
                       : cell->kind == FXC_STUT ? (fxbus_stutter_now() == cell->id ? "LATCHED" : "READY")
                       : cell->kind == FXC_GEST ? "ONE-SHOT" : "BLANK";
        snprintf(b, sizeof b, "CURSOR %s - %s", nm, st);
        ftext(8, y, 2, BR_AMBER, b);
    }
}

/* SYS field (GLOBAL): settings in the open + the persistence
 * table printed (§1.5 / §5.7). The THEME knob (K2) is RETIRED:
 * it is not drawn as a control; one look is hard-coded. */
static void br_field_sys(void)
{
    int y = 28;
    y = br_knob_rows(y, 1 /* skip THEME */);
    {
        char val[32];
        snprintf(val, sizeof val, "%s", br_fw.set_dirty ? "UNSAVED" : "SAVED");
        br_row(y, "SAVE (SELECT)", val, -1.0f, 0, 0);
        y += 26;
        br_row(y, "THEME", "RETIRED - ONE LOOK", -1.0f, 0, 0);
        y += 26;
        /* wf12 s5: the render mode (session-only, boots native;
         * toggled on the CONTROLS page with X, or --render640) */
        br_row(y, "RENDER", warp_render640_now() ? "640X480" : "NATIVE", -1.0f, 0, 0);
        y += 34;
    }
    ftext(8, y, 2, BR_DIM, "PERSISTENCE - WHAT SAVES WHERE");
    y += 14;
    {
        static const char *const lines[] = {
            "STORE0  SETTINGS + PICKS    ON SAVE (SELECT)",   /* bigtext-save: the picks (engines + voices) save with the settings now */
            "STORE2  GENRE + LOCK        IMMEDIATE",
            "STORE3  TIMEOUT             IMMEDIATE",
            "STORE4  DICE SIDES          IMMEDIATE",
            "SESSION HOOK MACRO          LOST AT POWER-OFF",
            "SESSION PERF WARP REVERB GLITCH MUTES",
        };
        for (unsigned i = 0; i < sizeof lines / sizeof *lines; i++) {
            ftext(8, y, 2, BR_INK, lines[i]);
            y += 14;
        }
    }
    y += 6;
    ftext(8, y, 2, BR_DIM, "BUILD WF14");
    ftext(8, y + 14, 2, BR_DIM, "LOG BUFFERED - AUDIO RESET: CONTROLS PAGE (SYS SUB)");
}

/* GEN field for the AUTO firmware page (host GEN pages keep
 * their own field; the skeleton bands still apply) */
static void br_field_gen_fw(void)
{
    int y = 28;
    y = br_knob_rows(y, -1);
    y += 4;
    frect(8, y, 452, 1, BR_RULE);
    y += 10;
    {
        char val[32];
        snprintf(val, sizeof val, "%s", r36s_autoplay_on() ? "ON" : "OFF");
        br_row(y, "AUTO PLAY", val, -1.0f, 0, 0);
        y += 26;
        snprintf(val, sizeof val, "%s", genre_locked_now() ? "LOCKED" : "FREE");
        br_row(y, "GENRE LOCK", val, -1.0f, 0, 0);
    }
}

/* the panel column beneath the mini-viz strip (firmware pages):
 * world / genre / hook / section as data, in their own frame */
static void br_panel(void)
{
    frm_push_clip(472, 148, 168, 233);
    frect(472, 148, 168, 233, BR_FIELD);
    frect(472, 148, 168, 1, BR_RULE);
    ftext(480, 156, 2, BR_DIM, "WORLD");
    ftext(480, 170, 2, BR_INK, ps_world_name(ps_world_now()));
    ftext(480, 192, 2, BR_DIM, "GENRE");
    if (genre_sel != GENRE_OFF) {
        /* bigtext: the name alone under its GENRE label (the stacked
         * label is the prefix now) — the full "GENRE <name>" line no
         * longer fits this column at sc2; the GENRE page keeps it. */
        char b[40];
        snprintf(b, sizeof b, "%s%s", genre_status_name(),
                 genre_defs[genre_sel].fit == GEN_FIT_SKETCH ? " *" : "");
        ftext(480, 206, 2, genre_defs[genre_sel].fit == GEN_FIT_SKETCH ? BR_AMBER : BR_INK, b);
    }
    ftext(480, 228, 2, BR_DIM, "HOOK");
    if (hook_sel != HOOK_OFF) {
        /* bigtext: the name alone, as GENRE above. A muted hook keeps
         * its MUTED suffix — the name is what gives, trimmed a glyph
         * at a time to the column. */
        char nm[32], b[48];
        int muted = ps_hook_mute_now();
        snprintf(nm, sizeof nm, "%s", hook_name(hook_sel));
        for (;;) {
            snprintf(b, sizeof b, "%s%s", nm, muted ? " MUTED" : "");
            if (ftext_w(b, 2) <= 152 || strlen(nm) <= 1) break;
            nm[strlen(nm) - 1] = 0;
        }
        ftext(480, 242, 2, muted ? BR_DIM : BR_INK, b);
    }
    ftext(480, 264, 2, BR_DIM, "SECTION");
    {
        static const char *const SEC[3] = { "PHRASE", "BREAK", "BUILD" };
        char b[32];
        snprintf(b, sizeof b, "%s %d/%d", SEC[br_fw.section < 0 ? 0 : br_fw.section > 2 ? 2 : br_fw.section],
                 br_fw.sec_bar, br_fw.sec_len);
        ftext(480, 278, 2, BR_INK, b);
    }
    ftext(480, 300, 2, BR_DIM, "BEAT");
    {
        char b[24];
        snprintf(b, sizeof b, "%u", (unsigned)(r36s_beat_tick() / 24u));
        ftext(480, 314, 2, BR_INK, b);
    }
    if (br_fw.msg_on) {
        ftext(480, 336, 2, BR_AMBER, br_fw.msg0);
        ftext(480, 352, 2, BR_AMBER, br_fw.msg1);
    }
    frm_pop();
}

static void brutal_compose(void)
{
    if (vis_active || idle_active || warp_splash_on()) return;   /* VIS: no skeleton */
    const char *sub = "";
    int tpl = brutal_template(&sub);
    int fw_page = !tess_active && !scope_active && !breaks_active && !calib_active && !controls_active && !genre_active &&
                  !macro_active && !dice_active && !hooks_active;
    r36s_fw_snapshot(&br_fw);

    if (fw_page) {
        /* FIELD frame: repaint x 0..468, y 21..381 in the one look */
        frm_push_clip(0, 21, 468, 360);
        frect(0, 21, 468, 360, BR_FIELD);
        switch (tpl) {
        case TPL_SEQ: br_field_seq(); break;
        case TPL_TRACK: br_field_track(); break;
        case TPL_MIX: br_field_mix(); break;
        case TPL_FX: br_field_fx(); break;
        case TPL_SYS: br_field_sys(); break;
        case TPL_GEN: br_field_gen_fw(); break;
        default: br_field_seq(); break;
        }
        frm_pop();
        if (tpl == TPL_SYS) {
            /* the strip's K2 cell, repainted at present time so
             * the live layer's selected-name redraw (which still
             * knows the knob as THEME) cannot resurrect the
             * retired theme on this page */
            frm_push_clip(124, 386, 112, 52);
            frect(124, 386, 112, 52, 0x0000u);
            ftext(130, 390, 2, knob_sel == 1 ? BR_AMBER : BR_DIM, "LOOK");
            ftext(130, 418, 2, BR_INK, "ONE");
            frm_pop();
        }
        br_panel();
        /* the panel column's strip-zone cell (x 472..640, y 382..441):
         * the old status cluster painted its play indicator over its
         * own MACRO label here. DSv1 repaints the cell and redraws
         * the two facts as data. The four knob cells (x < 472) are
         * untouched — the strip keeps its own frame. */
        frm_push_clip(472, 382, 168, 60);
        frect(472, 382, 168, 60, BR_FIELD);
        frect(472, 382, 168, 1, BR_RULE);
        ftext(480, 390, 2, BR_DIM, "STATUS");
        ftext(480, 404, 2, r36s_playing() ? BR_AMBER : BR_DIM, r36s_playing() ? "PLAYING" : "STOPPED");
        ftext(480, 426, 2, BR_DIM, page_pos_text());
        frm_pop();
    }

    /* HEADER frame */
    frm_push_clip(0, 0, 640, 21);
    frect(0, 0, 640, 21, BR_PANEL);
    frect(0, 20, 640, 1, BR_RULE);
    ftext(6, 3, 3, BR_INK, TPL_NAME[tpl]);
    {
        char b[48];
        int x = 6 + ftext_w(TPL_NAME[tpl], 3) + 10;
        ftext(x, 6, 2, BR_DIM, sub);
        snprintf(b, sizeof b, "%d BPM", ps_bpm());
        ftext(400, 6, 2, BR_AMBER, b);
        ftext(520, 6, 2, r36s_playing() ? BR_AMBER : BR_DIM, r36s_playing() ? "PLAY" : "STOP");
    }
    frm_pop();

    /* FOCUS BAR frame: the focused knob, its value, and what
     * the right stick does to it (§3) */
    frm_push_clip(0, 442, 640, 26);
    frect(0, 442, 640, 26, BR_PANEL);
    frect(0, 442, 640, 1, BR_RULE);
    frect(0, 444, 3, 22, BR_AMBER);
    {
        const char *nm = r36s_knob_name(knob_sel);
        char val[40], b[96];
        int pos = 0, span = 0;
        if (macro_active || dice_active || breaks_active) {
            /* the strip's own cells are the focus truth here:
             * use whichever cell the page marks selected */
            for (int k = 0; k < 4; k++) {
                const char *cn = NULL; char cv[40]; int cs = 0;
                if (host_strip_cell(k, &cn, cv, sizeof cv, &cs) && cs) {
                    snprintf(b, sizeof b, "%s  %s  R-STICK ADJUSTS - L2/R2 SELECTS", cn ? cn : "", cv);
                    ftext(10, 448, 2, BR_INK, b);
                    goto focus_done;
                }
            }
        }
        r36s_knob_value(knob_sel, val, sizeof val);
        r36s_knob_bar(knob_sel, &pos, &span);
        if (tpl == TPL_TRACK)
            snprintf(b, sizeof b, "K%d %s  %s  R-STICK Y ADJUSTS - X STEPS VOICE", knob_sel + 1, nm ? nm : "", val);
        else
            snprintf(b, sizeof b, "K%d %s  %s  R-STICK ADJUSTS", knob_sel + 1, nm ? nm : "", val);
        if (span > 0) {
            char r[32];
            snprintf(r, sizeof r, "  [%d..%d]", 0, span);
            strncat(b, r, sizeof b - strlen(b) - 1);
        }
        ftext(10, 448, 2, BR_INK, b);
    }
focus_done:
    frm_pop();

    /* FOOTER frame */
    frm_push_clip(0, 468, 640, 12);
    frect(0, 468, 640, 12, BR_FIELD);
    frect(0, 468, 640, 1, BR_RULE);
    ftext(6, 470, 2, BR_DIM, "L2/R2 KNOB  DPAD PAGE  L1/R1 ALGO  FN GLOBAL/TESS/SCOPE  START PLAY");
    {
        char b[24];
        if (tpl == TPL_CALIB) snprintf(b, sizeof b, "CALIB OWN PAGE");
        else if (tpl == TPL_TESS) snprintf(b, sizeof b, "TESSERACT 6/8");
        else snprintf(b, sizeof b, "%s %d/8", TPL_NAME[tpl], tpl + 1);
        ftext(634 - ftext_w(b, 2), 470, 2, BR_DIM, b);
    }
    frm_pop();
}
