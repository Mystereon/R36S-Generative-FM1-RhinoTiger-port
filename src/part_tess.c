/* ================================================================
 * max2tess: the TESSERACT page, reworked (Ian, 2026-12-14;
 * DESIGN-SYSTEM-v1.md §5.6 incl. the voice-call additions
 * (a)-(i)). A four-dimensional chaos pad: two sticks, four
 * BIPOLAR axes, and a shape that IS the pad.
 *
 * THE AXES. X = left stick left/right, Y = left stick up/down,
 * Z = right stick left/right, W = right stick up/down — each
 * -100..+100, centre exactly 0 (a small dead zone snaps a
 * resting stick to 0). The axes drive the same four sound
 * targets the max2 page drove, but as MOMENTARY OFFSETS with
 * grab-on-entry, never as absolute values:
 *
 *   X -> WARP          base +/- axis x 50   (param 0..100)
 *   Y -> REVERB        base +/- axis x 50   (param 0..100)
 *   Z -> GLITCH        base +/- axis x 50   (param 0..100)
 *   W -> ECHO FEEDBACK base +/- axis x 45   (param 0..90)
 *
 * On entering the page the four parameters' current values are
 * snapshotted as the base. While the page is open the applied
 * value is clamp(base + offset). On leaving, all four return
 * to the snapshot — spring-return, like a mod wheel. Arriving
 * with centred sticks therefore changes NOTHING: the old
 * max2 behaviour (stick centre read as 50%, so stepping onto
 * the page suddenly applied half the effect) is impossible by
 * construction.
 *
 * THE SHAPE. The render is the resultant form, never a stick
 * diagram. Four forms, cycled with FN while the page is
 * open (tess_fn, below). L2/R2 are NOT the form's — they
 * switch the knob selection on this page exactly as on every
 * other page (max2framesfix: Ian's ruling — the max2tess
 * build gave L2/R2 the form here, which left this one page
 * with no way to switch knobs. FN takes the form on this
 * page only; everywhere else FN keeps its GLOBAL jump, and
 * SELECT is not touched at all):
 *
 *   HYPERCUBE — a true tesseract (16 vertices, 32 edges),
 *     rotated in 4D (W drives the XW fold), projected
 *     4D->3D->2D, rear segments culled, depth-shaded.
 *     reapproach-morph: before any rotation, dimension k of
 *     every vertex is scaled by (1 + 0.45*axis_k/100) — the
 *     axes DEFORM the tesseract, not merely spin it (Ian,
 *     2026-12-16: "a form that actually morphs and not just
 *     spins"). HYBRID inherits the deformation.
 *   FIELDS — an organic wireframe surface from interfering
 *     spherical fields (the mock renderer's five centres),
 *     rear segments culled. reapproach-morph: the field
 *     configuration itself (source positions, strengths —
 *     sign included — and interference frequency) is a
 *     function of the axes, so a sweep reorganises the
 *     interference pattern instead of just tilting the body.
 *   24-CELL — (wf11: replaces HYBRID) the tesseract fused
 *     with its dual, the 16-cell: 24 vertices (the permutations
 *     of (±1,±1,0,0)), 96 edges, the regular polytope that
 *     exists only in 4D. Same treatment as HYPERCUBE: 4D
 *     rotation, projection, w shading, painter order, glow —
 *     and the same axis deformation (centre = true zero).
 *     The persisted form byte is unchanged: an old HYBRID
 *     selection (byte 3) lands on this form.
 *   ORGANIC — NOT wireframe: a shaded metaball body (seven
 *     Wyvill blobs) raymarched into a small internal buffer
 *     and upscaled. wf11: the blobs sit FURTHER APART (up to
 *     fully separate orbs), the live-Goom-frame skin is GONE
 *     (that skin is why it read "Goom") — the body is shaded
 *     by its own gradient and given the wireframe forms'
 *     glow (a halo pass in the upscale). It evolves on its
 *     own: blob strengths ride the six track meters and the
 *     beat envelope; the axes steer the cluster.
 *
 * The three wireframe forms GLOW: every segment is drawn as a
 * faint four-neighbour halo pass under the crisp core line.
 * All forms tumble slowly (an idle rotation the axes
 * modulate) and breathe with the beat (vis_beat_update's
 * envelope scales field strengths and the glow). Star pings —
 * small decaying stars, pooled, points only — are fired by
 * beat changes and per-track meter onsets.
 *
 * The selected form persists across power-off in
 * warp.store4's DICE record reserved byte (form + 1; 0, every
 * pre-max2tess record, reads as unset -> the FIELDS default).
 * part_macro.c's pack/boot carry the byte through a shadow so
 * neither writer erases the other.
 *
 * While the page is open the sticks belong to the pad: the
 * ev_abs reps gate the usual navigation / knob paths on
 * tess_active, exactly as CALIB keeps its sticks as an
 * exhibit. Axis values arrive from ev_abs (tess_note_abs, the
 * calib_note_abs pattern) and from the script setters
 * (tess_set_xy / tess_set_wz, DISPLAY convention: up is +).
 * ================================================================ */

static int tess_active = 0;   /* also tentatively declared before render_frame() */
static int tess_enter_page;
static float tess_ax[4];      /* raw sticks: LX, LY, RX, RY, -1..1 (right/down positive) */
static int tess_base[4];      /* the entry snapshot: WARP, REVERB, GLITCH, ECHO FB */
static int tess_applied[4];   /* the last values driven (sentinel -1) */
static int tess_form = 1;     /* 0 HYPERCUBE, 1 FIELDS, 2 24-CELL (was HYBRID), 3 ORGANIC */
static int tess_form_loaded;
static float tess_rot;        /* the idle tumble, radians */
static float tess_env;        /* the beat envelope, 0..1 */
static float tess_meter_s[6]; /* the six track meters, smoothed 0..1 */
static int tess_meter_raw[6];
static int tess_segs;         /* segments drawn by the last wireframe render */
static int tess_deform_pct;   /* reapproach-morph: the last form's largest
                               * axis deformation, % (the DEFORM readout) */

/* reapproach-morph bench hook: WARP_TESS_FREEZE=1 freezes the
 * tumble/rotation phase ONLY (tess_rot stops advancing, so every
 * rotation derived from it holds still) while the axes and their
 * deformation stay live — the rotation-controlled morph proof.
 * Inert when unset: one cached getenv per process, exactly the
 * WARP_PRESENT_DUMP precedent. Never set on device. */
static int tess_freeze(void)
{
    static int checked, val;
    if (!checked) {
        checked = 1;
        const char *e = getenv("WARP_TESS_FREEZE");
        val = (e && e[0] && e[0] != '0');
    }
    return val;
}
static const char *const tess_form_names[4] = {
    "HYPERCUBE", "FIELDS", "24-CELL", "ORGANIC"
};
static const int tess_half[4] = { 50, 50, 50, 45 };    /* half the params' ranges */
static const int tess_pmin[4] = { 0, 0, 0, 0 };
static const int tess_pmax[4] = { 100, 100, 100, 90 };

/* ---- small RGB565 helpers (local, so the page stays
 * self-contained) ------------------------------------------- */
static uint16_t tess_grey(int v)
{
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return (uint16_t)(((v >> 3) << 11) | ((v >> 2) << 5) | (v >> 3));
}
static uint16_t tess_scale(uint16_t c, float f)
{
    int r = (int)(((c >> 11) & 31) * f), g = (int)(((c >> 5) & 63) * f),
        b = (int)((c & 31) * f);
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

/* the display axes: X right+, Y up+, Z right+, W up+, -100..100,
 * with the dead zone snapping a resting stick to exactly 0 */
static void tess_axes_disp(int d[4])
{
    float r[4];
    r[0] = tess_ax[0];
    r[1] = -tess_ax[1];
    r[2] = tess_ax[2];
    r[3] = -tess_ax[3];
    for (int i = 0; i < 4; i++) {
        if (r[i] > -0.08f && r[i] < 0.08f) r[i] = 0.0f;
        int v = (int)(r[i] * 100.0f + (r[i] < 0 ? -0.5f : 0.5f));
        d[i] = v < -100 ? -100 : v > 100 ? 100 : v;
    }
}

static int tess_param_now(int i)
{
    switch (i) {
    case 0: return ps_warp_amt_now();
    case 1: return ps_reverb_amt_now();
    case 2: return ps_glitch_now();
    default: return ps_get(P_ECHO_FB);
    }
}
static void tess_param_set(int i, int v)
{
    switch (i) {
    case 0: ps_warp_amt(v); break;
    case 1: ps_reverb_amt(v); break;
    case 2: ps_glitch(v); break;
    default: ps_set(P_ECHO_FB, v); break;
    }
}

/* the four axes -> the four parameters, as offsets on the
 * entry snapshot (see the header) */
static void tess_apply(void)
{
    if (!tess_active) return;
    int d[4];
    tess_axes_disp(d);
    for (int i = 0; i < 4; i++) {
        int v = tess_base[i] + d[i] * tess_half[i] / 100;
        if (v < tess_pmin[i]) v = tess_pmin[i];
        if (v > tess_pmax[i]) v = tess_pmax[i];
        if (v != tess_applied[i]) {
            tess_param_set(i, v);
            tess_applied[i] = v;
        }
    }
}

static void tess_form_load(void)
{
    if (tess_form_loaded) return;
    tess_form_loaded = 1;
    int b = dice_store_reserved_shadow;
    tess_form = (b >= 1 && b <= 4) ? b - 1 : 1;   /* unset -> FIELDS */
}

static void tess_open(void)
{
    if (!tess_active) {
        /* grab-on-entry: snapshot the parameters as they are */
        for (int i = 0; i < 4; i++) {
            tess_base[i] = tess_param_now(i);
            tess_applied[i] = -1;
        }
    }
    tess_form_load();
    tess_active = 1;
    tess_enter_page = r36s_page_now();
    live_dirty = 1;
    logmsg("tess: TESSERACT page on (form %s, base %d/%d/%d/%d)\n",
           tess_form_names[tess_form], tess_base[0], tess_base[1],
           tess_base[2], tess_base[3]);
}
static void tess_close(void)
{
    if (tess_active) {
        /* spring-return: nothing the pad did outlives the page */
        for (int i = 0; i < 4; i++) {
            tess_param_set(i, tess_base[i]);
            tess_applied[i] = -1;
        }
        logmsg("tess: TESSERACT page off (parameters restored to base)\n");
    }
    tess_active = 0;
    live_dirty = 1;
}
static void scope_open(void);   /* wf11: the OSCILLOSCOPE page (part_scope.c) sits after this one */
static int tess_select_enc(int d)
{
    if (d < 0) {
        tess_close();
        genre_open();
        logmsg("tess: TESSERACT page off (back to GENRE)\n");
        return 1;
    }
    if (d > 0) {
        tess_close();
        scope_open();
        logmsg("tess: TESSERACT page off (on to OSCILLOSCOPE)\n");
        return 1;
    }
    return 1;
}

/* FN on this page cycles the form (max2framesfix: the form's
 * home — see the header note. L2/R2 keep the knob selection
 * here as everywhere; SELECT is not touched). The choice
 * rides home in warp.store4's reserved byte, saved through
 * the DICE record so idx/mask/magic travel with it. */
static int tess_form_cycle(int d)
{
    if (!tess_active) return 0;
    tess_form_load();
    tess_form = (tess_form + (d > 0 ? 1 : 3)) & 3;
    dice_store_reserved_shadow = (uint8_t)(tess_form + 1);
    dice_sides_save();
    logmsg("tess: form %s\n", tess_form_names[tess_form]);
    live_dirty = 1;
    return 1;
}

/* ev_key's FN intercept (an assemble rep routes BTN_MODE and
 * BTN_TRIGGER_HAPPY5 here before B_GLO): while this page is
 * open, FN cycles the form and the press AND its release are
 * consumed, so the firmware never sees a half press.
 * Everywhere else it returns 0 and FN keeps its one job —
 * the GLOBAL jump — untouched. */
static int tess_fn(int press, int release)
{
    if (!tess_active) return 0;
    if (press) tess_form_cycle(+1);
    (void)release;
    return 1;
}

static void tess_poll(void)
{
    tess_apply();
    if (!tess_active) return;
    live_dirty = 1;   /* the forms animate: the present keeps cadence */
    if (r36s_page_now() != tess_enter_page) {
        tess_close();
        logmsg("tess: TESSERACT page off (firmware page changed to %s)\n",
               r36s_page_name());
    }
}

/* every axis event, normalised by the device's own range (the
 * calib_note_abs pattern; called from ev_abs by an assemble
 * rep, next to calib_note_abs). Codes: ABS_X/ABS_Y = the left
 * stick, ABS_RX/ABS_RY = the right stick. */
static void tess_note_abs(int code, int value, int mn, int mx, int have)
{
    int ax;
    if (!have) return;
    switch (code) {
    case ABS_X: ax = 0; break;
    case ABS_Y: ax = 1; break;
    case ABS_RX: ax = 2; break;
    case ABS_RY: ax = 3; break;
    default: return;
    }
    float centre = (float)(mn + mx) * 0.5f;
    float half = (float)(mx - mn) * 0.5f;
    if (half <= 0.0f) return;
    float n = ((float)value - centre) / half;
    if (n < -1.0f) n = -1.0f;
    if (n > 1.0f) n = 1.0f;
    tess_ax[ax] = n;
    if (tess_active) live_dirty = 1;
}

/* script setters (the headless proof): DISPLAY convention,
 * -100..100 per axis, up is + (tessxy sets X/Y, tesswz Z/W) */
static void tess_set_xy(int x, int y)
{
    tess_ax[0] = (float)x / 100.0f;
    tess_ax[1] = (float)-y / 100.0f;
    tess_apply();
    live_dirty = 1;
}
static void tess_set_wz(int w, int z)
{
    tess_ax[2] = (float)z / 100.0f;
    tess_ax[3] = (float)-w / 100.0f;
    tess_apply();
    live_dirty = 1;
}

/* ================= the shape ================= */

/* the five interfering spherical fields (the mock renderer's
 * centres), their strengths breathing with the track meters
 * and the beat envelope */
static const float tess_fields[5][4] = {
    { 0.30f,  0.80f,  0.52f,  0.50f},
    {-0.70f,  0.20f,  0.68f,  0.42f},
    { 0.10f, -0.85f,  0.50f, -0.36f},
    {-0.40f, -0.30f, -0.86f,  0.36f},
    { 0.85f, -0.35f, -0.40f, -0.20f},
};
/* reapproach-morph: the field CONFIGURATION is a function of
 * the axes. Each source has a sensitivity vector (which axes it
 * answers to) and a slide direction: as the axes move, a source
 * slides across the sphere along its direction, its strength
 * grows, shrinks and can change sign (a bulge becomes a dent —
 * lobes merge and split), and the interference frequency itself
 * rides W (with a little X). tess_field_cfg_setup() runs once
 * per frame from the two field consumers; at centre every
 * factor is identity and the configuration is the mock's. */
static const float tess_fsens[5][4] = {
    { 1.00f,  0.25f,  0.00f,  0.50f},
    {-0.75f,  0.50f,  0.75f,  0.00f},
    { 0.25f, -1.00f,  0.50f, -0.50f},
    {-0.50f, -0.25f, -1.00f,  0.75f},
    { 0.75f, -0.50f, -0.25f, -1.00f},
};
static const float tess_fslide[5][3] = {
    { 0.60f,  0.20f, -0.40f},
    {-0.30f,  0.70f,  0.20f},
    { 0.10f, -0.60f,  0.50f},
    {-0.50f, -0.20f, -0.60f},
    { 0.40f, -0.40f,  0.30f},
};
static float tess_fcfg[5][4];   /* centre xyz (renormalised) + strength */
static float tess_ffreq = 2.6f; /* the interference frequency */
static int tess_fcfg_ready;
static void tess_field_cfg_setup(const int d[4])
{
    float maxdev = 0.0f;
    for (int i = 0; i < 5; i++) {
        float s = 0.0f;
        for (int k = 0; k < 4; k++) s += tess_fsens[i][k] * (float)d[k];
        s /= 100.0f;                       /* the source's axis drive, ~-1..1 */
        float fac = 1.0f + 0.60f * s;      /* strength factor (sign = bulge/dent) */
        if (fac < -0.85f) fac = -0.85f;
        if (fac > 2.60f) fac = 2.60f;
        float dev = fac - 1.0f; if (dev < 0.0f) dev = -dev;
        if (dev > maxdev) maxdev = dev;
        float cx = tess_fields[i][0] + tess_fslide[i][0] * s * 0.45f;
        float cy = tess_fields[i][1] + tess_fslide[i][1] * s * 0.45f;
        float cz = tess_fields[i][2] + tess_fslide[i][2] * s * 0.45f;
        float L0 = sqrtf(tess_fields[i][0] * tess_fields[i][0]
                       + tess_fields[i][1] * tess_fields[i][1]
                       + tess_fields[i][2] * tess_fields[i][2]);
        float L1 = sqrtf(cx * cx + cy * cy + cz * cz);
        if (L1 > 1e-6f) { cx *= L0 / L1; cy *= L0 / L1; cz *= L0 / L1; }
        tess_fcfg[i][0] = cx; tess_fcfg[i][1] = cy; tess_fcfg[i][2] = cz;
        tess_fcfg[i][3] = tess_fields[i][3] * fac;
    }
    tess_ffreq = 2.6f * (1.0f + 0.30f * (float)d[3] / 100.0f
                              + 0.12f * (float)d[0] / 100.0f);
    if (tess_ffreq < 1.2f) tess_ffreq = 1.2f;
    if (tess_ffreq > 4.5f) tess_ffreq = 4.5f;
    tess_fcfg_ready = 1;
    tess_deform_pct = (int)(maxdev * 100.0f + 0.5f);
}
static float tess_field_disp(float dx, float dy, float dz, float gain)
{
    float r = 1.0f;
    for (int i = 0; i < 5; i++) {
        float str = tess_fcfg_ready ? tess_fcfg[i][3] : tess_fields[i][3];
        float s = str
                * (1.0f + 0.35f * tess_meter_s[i] + 0.45f * tess_env);
        float dot = dx * (tess_fcfg_ready ? tess_fcfg[i][0] : tess_fields[i][0])
                  + dy * (tess_fcfg_ready ? tess_fcfg[i][1] : tess_fields[i][1])
                  + dz * (tess_fcfg_ready ? tess_fcfg[i][2] : tess_fields[i][2]);
        r += gain * s * expf(tess_ffreq * (dot - 1.0f));
    }
    return r;
}

static void tess_rot4(float v[4], int i, int j, float a)
{
    float c = cosf(a), s = sinf(a), p = v[i], q = v[j];
    v[i] = p * c - q * s;
    v[j] = p * s + q * c;
}
static void tess_rot3(float v[3], int i, int j, float a)
{
    float c = cosf(a), s = sinf(a), p = v[i], q = v[j];
    v[i] = p * c - q * s;
    v[j] = p * s + q * c;
}

/* one glowing segment: a faint four-neighbour halo under the
 * crisp core (the halo pass is the segment drawn four more
 * times, offset a pixel each way, in a dimmed shade whose
 * strength breathes with the beat) */
static void tess_seg(int x0, int y0, int x1, int y1, uint16_t c)
{
    uint16_t halo = tess_scale(c, 0.16f + 0.22f * tess_env);
    vis_line(x0 + 1, y0, x1 + 1, y1, halo);
    vis_line(x0 - 1, y0, x1 - 1, y1, halo);
    vis_line(x0, y0 + 1, x1, y1 + 1, halo);
    vis_line(x0, y0 - 1, x1, y1 - 1, halo);
    vis_line(x0, y0, x1, y1, c);
    tess_segs++;
}

/* max2frames: the SHAPE FRAME is (121,58,398,290) [bigtext: was (89,58,462,290) before the rails widened] — the full
 * field between the two data columns, no preview above it —
 * so the shape centres in it and scales to it. */
#define TESS_CX 320
#define TESS_CY 203   /* the SHAPE FRAME (121,58,398,290) centre — bigtext: the rails widened, the centre held */
#define TESS_SC 64.0f   /* bigtext: scaled with the narrower shape frame (74 x 398/462) so the forms keep their old margins */

/* the tesseract's sixteen, projected to view space (x, y, z —
 * z toward the viewer), with each vertex's post-fold w kept
 * alongside (wout): the shading and the painter order read w,
 * exactly as the reference renderer (tesseract-mock/render.py)
 * does. fold is the XW rotation.
 * max2frames (Amendment 2): the old s clamp is GONE. At the
 * mock's distance d = 3.2 the folded w stays within ±sqrt(2)
 * (the XW rotation preserves the (±1,±1) norm), so s stays in
 * [0.69, 1.79] and never nears the pole — the clamp only ever
 * fired on the max2tess build's larger effective fold and was
 * part of what tore the form into shards. */
static void tess_cube_points(const int d[4], float fold, float out[16][3], float wout[16])
{
    float yz = 0.40f + tess_rot + (float)d[0] * 0.004f;
    float xy = 0.55f + (float)d[2] * 0.004f;
    float xz = 0.30f + (float)d[1] * 0.004f;
    /* reapproach-morph: genuine axis-driven DEFORMATION, applied
     * to the 4D vertices BEFORE any rotation or projection —
     * dimension k is scaled by (1 + 0.45*d[k]/100), the SAME
     * factor on every vertex's coordinate in that dimension, so
     * each axis literally stretches/squeezes its own dimension:
     * edge lengths and the silhouette change, and scaling W
     * changes the folded w magnitudes, so the projected inner
     * cell grows/shrinks against the outer through the sweep.
     * At centre every factor is exactly 1 (centre applies
     * nothing). The old rotations stay — they are the tumble,
     * no longer the whole story. */
    float df[4], vol = 1.0f;
    for (int k = 0; k < 4; k++) {
        df[k] = 1.0f + 0.45f * (float)d[k] / 100.0f;
        vol *= df[k];
    }
    tess_deform_pct = (int)((vol - 1.0f) * 100.0f
                            + ((vol - 1.0f) < 0.0f ? -0.5f : 0.5f));
    if (tess_deform_pct < 0) tess_deform_pct = -tess_deform_pct;
    for (int n = 0; n < 16; n++) {
        float v[4];
        for (int k = 0; k < 4; k++) v[k] = ((n >> k) & 1 ? 1.0f : -1.0f) * df[k];
        tess_rot4(v, 0, 3, fold);
        tess_rot4(v, 1, 2, 0.40f);
        float s = 3.2f / (3.2f - v[3]);
        float p[3] = { v[0] * s, v[1] * s, v[2] * s };
        tess_rot3(p, 1, 2, yz);
        tess_rot3(p, 0, 1, xy);
        tess_rot3(p, 0, 2, xz);
        out[n][0] = p[0];
        out[n][1] = p[1];
        out[n][2] = p[2];
        wout[n] = v[3];
    }
}
/* the reference renderer's occlusion read: brightness from w —
 * 235 at w = -1.5 down to 60 at w = +1.5. */
static int tess_w_grey(float w)
{
    int g = 235 - (int)((w + 1.5f) / 3.0f * 175.0f);
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    return g;
}
static const int tess_cube_edges[32][2] = {
    {0,1},{0,2},{0,4},{0,8},{1,3},{1,5},{1,9},{2,3},{2,6},{2,10},
    {3,7},{3,11},{4,5},{4,6},{4,12},{5,7},{5,13},{6,7},{6,14},
    {7,15},{8,9},{8,10},{8,12},{9,11},{9,13},{10,11},{10,14},
    {11,15},{12,13},{12,14},{13,15},{14,15}
};

static void tess_draw_hypercube(const int d[4], float fold)
{
    float p[16][3], wv[16];
    tess_cube_points(d, fold, p, wv);
    /* max2frames (Amendment 2): ALL 32 edges, painter-sorted by
     * mean w (far first), shaded by mean w — the reference
     * renderer's construction. The old build culled every edge
     * whose mean z was behind the centre plane (half the cube,
     * hence the spiky shards Ian was shown); the nested-cell
     * read comes from the w shading and the painter order, not
     * from hiding the rear. */
    int ord[32];
    for (int e = 0; e < 32; e++) ord[e] = e;
    for (int i = 1; i < 32; i++) {
        int o = ord[i];
        float mw = (wv[tess_cube_edges[o][0]] + wv[tess_cube_edges[o][1]]) * 0.5f;
        int j = i - 1;
        while (j >= 0 && (wv[tess_cube_edges[ord[j]][0]] + wv[tess_cube_edges[ord[j]][1]]) * 0.5f > mw) {
            ord[j + 1] = ord[j];
            j--;
        }
        ord[j + 1] = o;
    }
    for (int i = 0; i < 32; i++) {
        int e = ord[i];
        const float *a = p[tess_cube_edges[e][0]];
        const float *b = p[tess_cube_edges[e][1]];
        float mw = (wv[tess_cube_edges[e][0]] + wv[tess_cube_edges[e][1]]) * 0.5f;
        tess_seg(TESS_CX + (int)(a[0] * TESS_SC), TESS_CY - (int)(a[1] * TESS_SC),
                 TESS_CX + (int)(b[0] * TESS_SC), TESS_CY - (int)(b[1] * TESS_SC),
                 tess_grey(tess_w_grey(mw)));
    }
}

/* wf11: the 24-CELL — the tesseract (16 vertices) fused with
 * its dual the 16-cell (8 vertices): 24 vertices in the one
 * canonical table, the permutations of (±1,±1,0,0); 96 edges
 * (every pair at squared distance 2 in that table). It is the
 * only regular polytope with no 3D analogue at all. The points
 * pipeline is the hypercube's own — the SAME axis deformation
 * before rotation (centre = every factor exactly 1, applies
 * nothing), the same XW fold, projection, w shading, painter
 * order and glow — only the vertex/edge tables differ. The
 * edge table is derived from the vertex table once, on first
 * use, so the two can never disagree. */
static float tess_cell24_verts[24][4];
static int tess_cell24_edges[96][2];
static int tess_cell24_ready;
static void tess_cell24_setup(void)
{
    if (tess_cell24_ready) return;
    tess_cell24_ready = 1;
    int n = 0;
    for (int a = 0; a < 4; a++)
        for (int b = a + 1; b < 4; b++)
            for (int sa = -1; sa <= 1; sa += 2)
                for (int sb = -1; sb <= 1; sb += 2) {
                    for (int k = 0; k < 4; k++) tess_cell24_verts[n][k] = 0.0f;
                    tess_cell24_verts[n][a] = (float)sa;
                    tess_cell24_verts[n][b] = (float)sb;
                    n++;
                }
    int e = 0;
    for (int i = 0; i < 24; i++)
        for (int j = i + 1; j < 24; j++) {
            float d2 = 0.0f;
            for (int k = 0; k < 4; k++) {
                float dd = tess_cell24_verts[i][k] - tess_cell24_verts[j][k];
                d2 += dd * dd;
            }
            if (d2 > 1.9f && d2 < 2.1f && e < 96) {
                tess_cell24_edges[e][0] = i;
                tess_cell24_edges[e][1] = j;
                e++;
            }
        }
}
static void tess_cell24_points(const int d[4], float fold, float out[24][3], float wout[24])
{
    float yz = 0.40f + tess_rot + (float)d[0] * 0.004f;
    float xy = 0.55f + (float)d[2] * 0.004f;
    float xz = 0.30f + (float)d[1] * 0.004f;
    float df[4], vol = 1.0f;
    for (int k = 0; k < 4; k++) {
        df[k] = 1.0f + 0.45f * (float)d[k] / 100.0f;
        vol *= df[k];
    }
    tess_deform_pct = (int)((vol - 1.0f) * 100.0f
                            + ((vol - 1.0f) < 0.0f ? -0.5f : 0.5f));
    if (tess_deform_pct < 0) tess_deform_pct = -tess_deform_pct;
    for (int n = 0; n < 24; n++) {
        float v[4];
        for (int k = 0; k < 4; k++) v[k] = tess_cell24_verts[n][k] * df[k];
        tess_rot4(v, 0, 3, fold);
        tess_rot4(v, 1, 2, 0.40f);
        float s = 3.2f / (3.2f - v[3]);
        float p[3] = { v[0] * s, v[1] * s, v[2] * s };
        tess_rot3(p, 1, 2, yz);
        tess_rot3(p, 0, 1, xy);
        tess_rot3(p, 0, 2, xz);
        out[n][0] = p[0];
        out[n][1] = p[1];
        out[n][2] = p[2];
        wout[n] = v[3];
    }
}
static void tess_draw_cell24(const int d[4], float fold)
{
    tess_cell24_setup();
    float p[24][3], wv[24];
    tess_cell24_points(d, fold, p, wv);
    int ord[96];
    for (int e = 0; e < 96; e++) ord[e] = e;
    for (int i = 1; i < 96; i++) {
        int o = ord[i];
        float mw = (wv[tess_cell24_edges[o][0]] + wv[tess_cell24_edges[o][1]]) * 0.5f;
        int j = i - 1;
        while (j >= 0 && (wv[tess_cell24_edges[ord[j]][0]] + wv[tess_cell24_edges[ord[j]][1]]) * 0.5f > mw) {
            ord[j + 1] = ord[j];
            j--;
        }
        ord[j + 1] = o;
    }
    for (int i = 0; i < 96; i++) {
        int e = ord[i];
        const float *a = p[tess_cell24_edges[e][0]];
        const float *b = p[tess_cell24_edges[e][1]];
        float mw = (wv[tess_cell24_edges[e][0]] + wv[tess_cell24_edges[e][1]]) * 0.5f;
        tess_seg(TESS_CX + (int)(a[0] * TESS_SC), TESS_CY - (int)(a[1] * TESS_SC),
                 TESS_CX + (int)(b[0] * TESS_SC), TESS_CY - (int)(b[1] * TESS_SC),
                 tess_grey(tess_w_grey(mw)));
    }
}

static void tess_fields_point(float u, float v, const int d[4], float out[3])
{
    float x = sinf(v) * cosf(u), y = cosf(v), z = sinf(v) * sinf(u);
    float r = tess_field_disp(x, y, z, 1.45f * (1.0f + 0.25f * tess_env));
    float p[3] = { x * r * 1.15f,
                   y * r * (0.88f + (float)d[1] * 0.0015f),
                   z * r };
    tess_rot3(p, 1, 2, 0.40f + tess_rot * 0.8f + (float)d[0] * 0.004f);
    tess_rot3(p, 0, 1, 0.55f + (float)d[2] * 0.004f);
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
}
static void tess_draw_fields(const int d[4])
{
    tess_field_cfg_setup(d);   /* reapproach-morph: sources/strengths/frequency follow the axes */
    const int NU = 48, NV = 22;
    const float R = TESS_SC * 1.30f;   /* max2frames: the reference renderer's R ratio (was 1.6 — the body overflowed its field) */
    float prev[3], cur[3];
    for (int j = 0; j <= NV; j++) {          /* latitude rings */
        float v = (float)M_PI * (float)j / (float)NV;
        tess_fields_point(0.0f, v, d, prev);
        for (int i = 1; i <= NU; i++) {
            float u = 2.0f * (float)M_PI * (float)i / (float)NU;
            tess_fields_point(u, v, d, cur);
            float mz = (prev[2] + cur[2]) * 0.5f;
            if (mz > 0.02f) {
                int g = 90 + (int)(150.0f * mz);
                tess_seg(TESS_CX + (int)(prev[0] * R), TESS_CY - (int)(prev[1] * R),
                         TESS_CX + (int)(cur[0] * R), TESS_CY - (int)(cur[1] * R),
                         tess_grey(g));
            }
            prev[0] = cur[0]; prev[1] = cur[1]; prev[2] = cur[2];
        }
    }
    for (int i = 0; i < NU; i += 2) {        /* longitude lines */
        float u = 2.0f * (float)M_PI * (float)i / (float)NU;
        tess_fields_point(u, 0.0f, d, prev);
        for (int j = 1; j <= NV; j++) {
            float v = (float)M_PI * (float)j / (float)NV;
            tess_fields_point(u, v, d, cur);
            float mz = (prev[2] + cur[2]) * 0.5f;
            if (mz > 0.02f) {
                int g = 90 + (int)(150.0f * mz);
                tess_seg(TESS_CX + (int)(prev[0] * R), TESS_CY - (int)(prev[1] * R),
                         TESS_CX + (int)(cur[0] * R), TESS_CY - (int)(cur[1] * R),
                         tess_grey(g));
            }
            prev[0] = cur[0]; prev[1] = cur[1]; prev[2] = cur[2];
        }
    }
}

/* ================= ORGANIC: the metaball body =================
 * Seven Wyvill blobs raymarched into a small internal buffer
 * (tiers 160x120 / 128x96 / 96x72 — the tier steps DOWN when
 * the measured render time says so, before any frame is
 * dropped) and bilinear-upscaled into the shape field. The
 * skin is the shared Goom frame (vis_goom_buf, stepped here
 * through the same single instance the VIS page uses),
 * sampled in object space so it rides the body as it evolves,
 * and shaded by the field gradient. Blob strengths ride the
 * track meters and the beat; the axes steer the cluster
 * (X/Y shift it, Z spreads it, W fattens the merge). */

#define TESS_ORG_MAXW 160
#define TESS_ORG_MAXH 120
#define TESS_ORG_BUDGET_MS 8.0f   /* max2framesfix: one render over this and the tier drops at once (see the render's tail) */
static uint16_t tess_org_buf[TESS_ORG_MAXW * TESS_ORG_MAXH];
static uint8_t tess_org_hit[TESS_ORG_MAXW * TESS_ORG_MAXH];
static const int tess_org_tiers[3][2] = { {160, 120}, {128, 96}, {96, 72} };
static int tess_org_tier = 1;   /* max2framesfix: START at 128x96 — the top tier is earned, not assumed (see the cost cap at the render's tail) */
static float tess_org_ms;         /* EMA of the raymarch cost */
static int tess_org_frames;
static float tess_org_blob[7][4]; /* centre xyz + strength, per render */

static float tess_org_field(float x, float y, float z)
{
    float f = 0.0f;
    for (int i = 0; i < 7; i++) {
        float dx = x - tess_org_blob[i][0];
        float dy = y - tess_org_blob[i][1];
        float dz = z - tess_org_blob[i][2];
        float d2 = dx * dx + dy * dy + dz * dz;
        const float R2 = 0.9025f;   /* 0.95^2 */
        if (d2 < R2) {
            float t = 1.0f - d2 / R2;
            f += tess_org_blob[i][3] * t * t;
        }
    }
    return f;
}

static void tess_org_setup(const int d[4])
{
    float rot = tess_rot;
    /* reapproach-morph: X/Y used to shift the WHOLE cluster by
     * one shared offset — a translation, not a deformation.
     * Each blob now answers X and Y with its own weight, so an
     * X/Y sweep pulls the blobs apart differentially: the
     * cluster's internal geometry — and so the merged body's
     * silhouette — genuinely changes, instead of the same body
     * sliding sideways. Z spread and the W-driven iso (the
     * merge threshold, in tess_draw_organic) were already
     * differential and stay. */
    static const float wx[6] = { 0.45f, 1.05f, 0.65f, 1.25f, 0.80f, 1.10f };
    static const float wy[6] = { 1.10f, 0.55f, 1.25f, 0.45f, 0.95f, 0.65f };
    float deform = 0.0f;
    for (int i = 0; i < 6; i++) {
        float a0 = (float)i * 1.0472f;
        float wob = 0.16f * tess_meter_s[i];
        /* wf11: the ring sits much further out (0.55 -> 0.92 in
         * x/z, 0.35 -> 0.58 in y) — with the Wyvill radius held
         * at 0.95 the blobs now meet only when the meters and
         * the beat swell them, and at rest read as separate
         * orbs around the centre blob (Ian: "further apart,
         * even possibly separate"). */
        float cx = cosf(a0 + rot * 0.30f) * (0.92f + wob);
        float cy = sinf(a0 * 1.3f + rot * 0.23f) * 0.58f;
        float cz = sinf(a0 - rot * 0.27f) * 0.92f;
        float spread = 1.0f + (float)d[2] * 0.002f;
        tess_org_blob[i][0] = cx * spread + (float)d[0] * 0.004f * wx[i];
        tess_org_blob[i][1] = cy * spread + (float)d[1] * 0.004f * wy[i];
        tess_org_blob[i][2] = cz * spread;
        tess_org_blob[i][3] = 0.55f + 0.75f * tess_meter_s[i] + 0.50f * tess_env;
        float dxw = (float)d[0] * 0.004f * (wx[i] - 0.8833f);
        float dyw = (float)d[1] * 0.004f * (wy[i] - 0.8833f);
        float dd = sqrtf(dxw * dxw + dyw * dyw) / 0.95f * 100.0f;
        if (dd > deform) deform = dd;
    }
    tess_org_blob[6][0] = 0.10f * sinf(rot * 0.41f) + (float)d[0] * 0.003f;
    tess_org_blob[6][1] = 0.10f * cosf(rot * 0.33f) + (float)d[1] * 0.003f;
    tess_org_blob[6][2] = 0.0f;
    tess_org_blob[6][3] = 0.85f + 0.30f * tess_env;
    {   /* the readout: the largest of the differential X/Y pull,
         * the Z spread and the W iso shift, in % */
        float sp = (float)d[2] * 0.2f; if (sp < 0.0f) sp = -sp;
        float is = (float)d[3] * 0.002f / 0.55f * 100.0f; if (is < 0.0f) is = -is;
        if (sp > deform) deform = sp;
        if (is > deform) deform = is;
        tess_deform_pct = (int)(deform + 0.5f);
    }
}

static void tess_draw_organic(const int d[4])
{
    struct timeval t0, t1;
    gettimeofday(&t0, NULL);
    /* wf11: no vis_goom_step() any more — the Goom skin is gone. */
    tess_org_setup(d);
    int W = tess_org_tiers[tess_org_tier][0];
    int H = tess_org_tiers[tess_org_tier][1];
    float iso = 0.55f - (float)d[3] * 0.002f;
    if (iso < 0.30f) iso = 0.30f;
    if (iso > 0.85f) iso = 0.85f;
    float drift = tess_rot * 0.05f;
    for (int j = 0; j < H; j++) {
        float oy = 1.16f - 2.32f * (float)j / (float)(H - 1);
        for (int i = 0; i < W; i++) {
            float ox = -1.55f + 3.10f * (float)i / (float)(W - 1);
            int idx = j * TESS_ORG_MAXW + i;
            tess_org_hit[idx] = 0;
            if (ox * ox + oy * oy > 3.61f) continue;   /* beyond the body's reach */
            float z = 1.5f, pz = z, hz = 0.0f;
            int hit = 0;
            for (int sIdx = 0; sIdx < 31; sIdx++) {
                float f = tess_org_field(ox, oy, z);
                if (f >= iso) {
                    if (sIdx == 0) { hz = z; hit = 1; break; }
                    float lo = z, hi = pz;
                    for (int b = 0; b < 3; b++) {
                        float mid = (lo + hi) * 0.5f;
                        if (tess_org_field(ox, oy, mid) >= iso) lo = mid;
                        else hi = mid;
                    }
                    hz = lo;
                    hit = 1;
                    break;
                }
                pz = z; z -= 0.1f;
            }
            if (!hit) continue;
            /* the normal: -gradient of the field at the hit */
            const float E = 0.06f;
            float f0 = tess_org_field(ox, oy, hz);
            float gx = tess_org_field(ox + E, oy, hz) - f0;
            float gy = tess_org_field(ox, oy + E, hz) - f0;
            float gz = tess_org_field(ox, oy, hz + E) - f0;
            float gl = sqrtf(gx * gx + gy * gy + gz * gz);
            if (gl < 1e-6f) continue;
            float nx = -gx / gl, ny = -gy / gl, nz = -gz / gl;
            /* wf11: the body's own shading — no skin. A cool
             * deep base (indigo) rising through teal with the
             * diffuse light, so each separated orb reads as a
             * lit glass ball; the rim term below adds the warm
             * glow edge. (void)drift: the old skin's object-space
             * drift went with the skin. */
            (void)drift;
            float dl = nx * 0.45f + ny * 0.75f + nz * 0.65f;
            if (dl < 0.0f) dl = 0.0f;
            int sr = 46 + (int)(30.0f * dl);
            int sg = 64 + (int)(150.0f * dl);
            int sb = 128 + (int)(110.0f * dl);
            float diff = 0.30f + 0.70f * dl;
            float rim = 1.0f - (nz < 0 ? -nz : nz);
            rim = rim * rim * rim * (0.45f + 0.35f * tess_env);
            int r = (int)(sr * diff) + (int)(rim * 255.0f);
            int g = (int)(sg * diff) + (int)(rim * 226.0f);
            int b = (int)(sb * diff) + (int)(rim * 160.0f);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            tess_org_buf[idx] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
            tess_org_hit[idx] = 1;
        }
    }
    /* bilinear upscale into the shape field (misses leave the
     * page's own background showing through).
     * max2frames: the box fills the SHAPE FRAME (121,58,398,290) [bigtext: was (89,58,462,290) before the rails widened],
     * sized to the body's own aspect (the field is 3.10 x 2.32):
     * (137,70,374,268). */
    const int X0 = 137, Y0 = 70, OW = 374, OH = 268;
    for (int y = 0; y < OH; y++) {
        float fy = (float)y / (float)(OH - 1) * (float)(H - 1);
        int j0 = (int)fy, j1 = j0 + 1 < H ? j0 + 1 : j0;
        float ty = fy - (float)j0;
        for (int x = 0; x < OW; x++) {
            float fx = (float)x / (float)(OW - 1) * (float)(W - 1);
            int i0 = (int)fx, i1 = i0 + 1 < W ? i0 + 1 : i0;
            float tx = fx - (float)i0;
            const int ii[4] = { i0, i1, i0, i1 };
            const int jj[4] = { j0, j0, j1, j1 };
            const float ww[4] = { (1.0f - tx) * (1.0f - ty), tx * (1.0f - ty),
                                  (1.0f - tx) * ty, tx * ty };
            float wsum = 0.0f, r = 0.0f, g = 0.0f, b = 0.0f;
            for (int k = 0; k < 4; k++) {
                int id2 = jj[k] * TESS_ORG_MAXW + ii[k];
                if (!tess_org_hit[id2]) continue;
                uint16_t c = tess_org_buf[id2];
                r += ((c >> 11) & 31) * ww[k] * 8.226f;
                g += ((c >> 5) & 63) * ww[k] * 4.048f;
                b += (c & 31) * ww[k] * 8.226f;
                wsum += ww[k];
            }
            if (wsum <= 0.0f) {
                /* wf11: the GLOW halo — a miss whose internal
                 * neighbourhood holds the body draws a dim copy
                 * of the nearest hit's colour, so the orbs carry
                 * the wireframe forms' halo instead of a hard
                 * cut-out edge. One internal pixel of reach. */
                int hx = -1, hy = -1;
                static const int ndx[4] = { 1, -1, 0, 0 };
                static const int ndy[4] = { 0, 0, 1, -1 };
                int ci = (int)(fx + 0.5f), cj = (int)(fy + 0.5f);
                for (int k = 0; k < 4 && hx < 0; k++) {
                    int ii2 = ci + ndx[k], jj2 = cj + ndy[k];
                    if (ii2 < 0 || jj2 < 0 || ii2 >= W || jj2 >= H) continue;
                    if (tess_org_hit[jj2 * TESS_ORG_MAXW + ii2]) { hx = ii2; hy = jj2; }
                }
                if (hx < 0) continue;
                uint16_t hc = tess_org_buf[hy * TESS_ORG_MAXW + hx];
                int hr = (int)(((hc >> 11) & 31) * 8.226f * 0.30f);
                int hg = (int)(((hc >> 5) & 63) * 4.048f * 0.30f);
                int hb = (int)((hc & 31) * 8.226f * 0.30f);
                fpx(X0 + x, Y0 + y, (uint16_t)(((hr >> 3) << 11) | ((hg >> 2) << 5) | (hb >> 3)));
                continue;
            }
            int ri = (int)(r / wsum), gi = (int)(g / wsum), bi = (int)(b / wsum);
            if (ri > 255) ri = 255;
            if (gi > 255) gi = 255;
            if (bi > 255) bi = 255;
            fpx(X0 + x, Y0 + y, (uint16_t)(((ri >> 3) << 11) | ((gi >> 2) << 5) | (bi >> 3)));
        }
    }
    gettimeofday(&t1, NULL);
    float ms = (float)(t1.tv_sec - t0.tv_sec) * 1000.0f
             + (float)(t1.tv_usec - t0.tv_usec) / 1000.0f;
    tess_org_ms = tess_org_ms * 0.8f + ms * 0.2f;
    /* max2framesfix: THE COST CAP (Ian, on device: with ORGANIC
     * up, the music glitches and breaks up — the raymarch was
     * starving the single-threaded loop on the RK3326, and the
     * old rule only stepped down after a 20-frame average
     * crossed 12 ms, far too late). Now: a SINGLE render over
     * budget steps the tier down at once, so the next frame
     * renders cheaper and one slow frame can never become a
     * stutter train. The way back up is deliberately slower —
     * 40 consecutive frames with the average under the cheap
     * line earn one tier — and the form starts at 128x96, so
     * the top tier has to be earned on whatever silicon runs
     * it. The audio path always gets its slice: the raymarch
     * can never hold the loop longer than one over-budget
     * frame at a given tier. */
    if (ms > TESS_ORG_BUDGET_MS && tess_org_tier < 2) {
        tess_org_tier++;
        tess_org_frames = 0;
        logmsg("tess: ORGANIC render %.1f ms over the %.0f ms budget — internal res down to %dx%d at once\n",
               ms, TESS_ORG_BUDGET_MS, tess_org_tiers[tess_org_tier][0],
               tess_org_tiers[tess_org_tier][1]);
    } else if (++tess_org_frames >= 40) {
        tess_org_frames = 0;
        if (tess_org_ms < 3.5f && tess_org_tier > 0) {
            tess_org_tier--;
            logmsg("tess: ORGANIC render %.1f ms avg — internal res up to %dx%d\n",
                   tess_org_ms, tess_org_tiers[tess_org_tier][0],
                   tess_org_tiers[tess_org_tier][1]);
        }
    }
}

/* ================= star pings =================
 * A small pool of decaying stars fired by the beat and by
 * per-track meter onsets. Points only — a centre and arms
 * whose ink fades with age; no alpha blocks, no hard cut. */

#define TESS_PINGS 40
static struct { float x, y; int age, life; uint16_t col; } tess_ping[TESS_PINGS];
static int tess_ping_next;
static uint32_t tess_lcg = 0x2545F491u;
static float tess_rand(void)
{
    tess_lcg = tess_lcg * 1103515245u + 12345u;
    return (float)((tess_lcg >> 16) & 0x7FFF) / 32768.0f;
}
static void tess_ping_spawn(float x, float y, int life, uint16_t col)
{
    tess_ping[tess_ping_next].x = x;
    tess_ping[tess_ping_next].y = y;
    tess_ping[tess_ping_next].age = 0;
    tess_ping[tess_ping_next].life = life;
    tess_ping[tess_ping_next].col = col;
    tess_ping_next = (tess_ping_next + 1) % TESS_PINGS;
}
static void tess_pings_draw(void)
{
    static const int dxs[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    static const int dys[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    for (int i = 0; i < TESS_PINGS; i++) {
        if (tess_ping[i].life <= 0) continue;
        float frac = (float)tess_ping[i].age / (float)tess_ping[i].life;
        if (frac >= 1.0f) { tess_ping[i].life = 0; continue; }
        float pulse = frac < 0.5f ? frac * 2.0f : (1.0f - frac) * 2.0f;
        int arm = 1 + (int)(3.0f * pulse);
        uint16_t c = tess_scale(tess_ping[i].col, 1.0f - frac);
        int cx = (int)tess_ping[i].x, cy = (int)tess_ping[i].y;
        fpx(cx, cy, c);
        for (int k = 0; k < 8; k++) {
            int len = k < 4 ? arm : arm - 1;
            if (len < 1) len = 1;
            fpx(cx + dxs[k] * len, cy + dys[k] * len, c);
        }
        tess_ping[i].age++;
    }
}

/* ================= the page ================= */

static void render_tess(void)
{
    tess_apply();
    /* the musical state the forms feed on */
    float env = 0.0f;
    int beat_changed = vis_beat_update(r36s_beat_tick(), &env);
    tess_env = env;
    int disp[4];
    tess_axes_disp(disp);
    for (int i = 0; i < 6; i++) {
        char what[12];
        snprintf(what, sizeof what, "meter%d", i);
        int got = 0;
        r36s_expect(what, &got);
        int prev = tess_meter_raw[i];
        tess_meter_raw[i] = got;
        float m = (float)got / 255.0f;
        if (m > tess_meter_s[i]) tess_meter_s[i] = m;
        else tess_meter_s[i] *= 0.92f;
        if (got - prev > 70) {   /* a track onset: ping it */
            float a = (float)i * 1.0472f + tess_rot;
            tess_ping_spawn(TESS_CX + cosf(a) * TESS_SC * 1.05f,
                            TESS_CY - sinf(a) * TESS_SC * 1.05f,
                            22, i & 1 ? 0x07FFu : 0xF81Fu);
        }
    }
    if (beat_changed) {
        for (int k = 0; k < 2; k++) {
            float a = tess_rand() * 6.2832f;
            float rr = TESS_SC * (0.75f + 0.4f * tess_rand());
            tess_ping_spawn(TESS_CX + cosf(a) * rr, TESS_CY - sinf(a) * rr,
                            26, k ? 0xFFFFu : 0xFDE0u);
        }
    }
    if (!tess_freeze()) tess_rot += 0.006f + 0.010f * env;   /* reapproach-morph bench hook: freeze the tumble only */

    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    hostpage_frame();
    /* max2frames: the HEADER FRAME (4,4,632,54) — full width:
     * this page has NO preview frame (the page is a viz in its
     * own right, the designer's word), so nothing is reserved
     * at the top-right. */
    frm_push_clip(4, 4, 632, 54);
    ftext(8, 6, 2, C_TEXT, "TESSERACT");
    {
        int x = 8 + ftext_w("TESSERACT", 2) + 8;
        ftext(x, 6, 2, C_DIMT, page_pos_text());
    }
    ftext(8, 44, 2, C_DIMT, "FOUR AXES - THE SHAPE IS THE PAD");
    frm_pop();

    /* max2frames: the SHAPE FRAME (121,58,398,290) [bigtext: was (89,58,462,290) before the rails widened] — the full
     * field between the data columns, below the header; the
     * form and its star pings are clipped by it and cannot
     * reach the columns, the header or the stick strip. */
    frm_push_clip_box(121, 58, 398, 290);
    tess_segs = 0;
    float fold = 0.70f + (float)disp[3] * 0.008f + tess_rot * 0.25f;
    switch (tess_form) {
    case 0: tess_draw_hypercube(disp, fold); break;
    case 1: tess_draw_fields(disp); break;
    case 2: tess_draw_cell24(disp, fold); break;
    default: tess_draw_organic(disp); break;
    }
    tess_pings_draw();
    frm_pop();

    /* the left data column — the shared data-column element in
     * its own frame (4,58,80,296), running the full height now
     * there is no preview above it */
    {
        char b[40];
        const char *an[4] = { "X", "Y", "Z", "W" };
        const char *pn[4] = { "WARP", "REVERB", "GLITCH", "ECHOFB" };
        el_col_begin(4, 58, 112, 296, "AXIS DATA");
        for (int i = 0; i < 4; i++) {
            snprintf(b, sizeof b, "%s  %+05d", an[i], disp[i]);
            el_col_row(C_TEXT, b);
        }
        el_col_gap();
        el_col_row(0xFDE0u, "APPLIED");
        for (int i = 0; i < 4; i++) {
            int v = tess_applied[i] < 0 ? tess_base[i] : tess_applied[i];
            snprintf(b, sizeof b, "%-6s %3d", pn[i], v);
            el_col_row(C_TEXT, b);
        }
        el_col_gap();
        el_col_row(0xFDE0u, "BASE");
        for (int i = 0; i < 4; i++) {
            snprintf(b, sizeof b, "%-6s %3d", pn[i], tess_base[i]);
            el_col_row(C_DIMT, b);
        }
        el_col_gap();
        snprintf(b, sizeof b, "BEAT %u", (unsigned)(r36s_beat_tick() / 24u));
        el_col_row(C_DIMT, b);
        snprintf(b, sizeof b, "ENV %d%%", (int)(env * 100.0f));
        el_col_row(C_DIMT, b);
        el_col_end();
    }
    /* the right data column — from the top of the page now:
     * no mini-viz strip owns the top-right any more (the page
     * is a viz in its own right) */
    {
        char b[40];
        el_col_begin(524, 58, 112, 296, "FORM");
        el_col_row(0xFDE0u, tess_form_names[tess_form]);
        el_col_gap();
        if (tess_form == 0) {
            el_col_row(C_TEXT, "VERTICES 16");
            snprintf(b, sizeof b, "EDGES %d/32", tess_segs);
            el_col_row(C_TEXT, b);
            el_col_row(C_DIMT, "CELLS 8");
            el_col_row(C_DIMT, "PROJ 4D>3D>2D");
        } else if (tess_form == 1) {
            el_col_row(C_TEXT, "RINGS 23+24");
            snprintf(b, sizeof b, "SEGS %d", tess_segs);
            el_col_row(C_TEXT, b);
            el_col_row(C_DIMT, "FIELDS 5");
            el_col_row(C_DIMT, "PROJ SPH>3D");
        } else if (tess_form == 2) {
            el_col_row(C_TEXT, "VERTICES 24");
            snprintf(b, sizeof b, "SEGS %d/96", tess_segs);
            el_col_row(C_TEXT, b);
            el_col_row(C_DIMT, "CELLS 24");
            el_col_row(C_DIMT, "PROJ 4D>3D>2D");
        } else {
            el_col_row(C_TEXT, "BLOBS 7");
            snprintf(b, sizeof b, "RES %dx%d", tess_org_tiers[tess_org_tier][0],
                     tess_org_tiers[tess_org_tier][1]);
            el_col_row(C_TEXT, b);
            snprintf(b, sizeof b, "RENDER %.1fMS", tess_org_ms);
            el_col_row(C_DIMT, b);
            el_col_row(C_DIMT, "SKIN GLOW");   /* wf11: the Goom skin is gone; the body glows instead */
        }
        el_col_gap();
        el_col_row(C_DIMT, "OCCLUSION ON");
        {
            int deg = (int)(tess_rot * 57.29578f) % 360;
            snprintf(b, sizeof b, "ROT %d", deg);
            el_col_row(C_DIMT, b);
            int fd = (int)(fold * 57.29578f);
            snprintf(b, sizeof b, "FOLD %d", fd);
            el_col_row(C_DIMT, b);
            snprintf(b, sizeof b, "DEFORM %d%%", tess_deform_pct);
            el_col_row(C_DIMT, b);
        }
        el_col_end();
    }
    /* the bottom stick strip: the sticks demoted to indicators,
     * in its own frame above the knob strip */
    frm_push_clip(206, 352, 434, 30);
    {
        ftext(206, 364, 2, C_DIMT, "L X/Y");
        ftext(398, 364, 2, C_DIMT, "R Z/W");
        ftext(478, 364, 2, C_DIMT, "FN FORM");   /* max2framesfix: FN, not L2/R2 (they switch knobs here too) */
        for (int sIdx = 0; sIdx < 2; sIdx++) {
            int bx = sIdx ? 348 : 252, by = 354;
            fborder(bx, by, 40, 26, 1, ch_border);
            frect(bx + 20, by + 2, 1, 22, ch_dim);
            frect(bx + 2, by + 13, 36, 1, ch_dim);
            int dx = bx + 20 + (int)(tess_ax[sIdx * 2] * 15.0f);
            int dy = by + 13 + (int)(tess_ax[sIdx * 2 + 1] * 8.0f);
            frect(dx - 2, dy - 2, 5, 5, 0xFDE0u);
        }
    }
    frm_pop();
    frm_push_clip(4, 442, 632, 20);   /* max2frames: the FOOTER FRAME */
    ftext(8, 448, 2, C_DIMT, "STICKS STEER THE SOUND - CENTRE APPLIES NOTHING");
    frm_pop();
    el_knob_strip();   /* v29e: the frame (GLOBAL's knobs, as everywhere) */
}
