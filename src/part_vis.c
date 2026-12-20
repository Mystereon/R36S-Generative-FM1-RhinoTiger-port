/* ------------------------------------------------------------- VIS page (v14) --- */
/* The visualisation page — added in v14. A HOST-owned page, like the ECHO live
 * layer: the firmware keeps running underneath (audio, AUTO PLAY,
 * knobs), but the frame is ours instead of the firmware's LCD +
 * live panel. Navigation: VIS sits one SELECT step past GLOBAL, the
 * last firmware page — the firmware's page_go() clamps there, so a
 * SELECT right at GLOBAL is a no-op for the firmware and the host
 * takes it as "open VIS"; SELECT left from VIS closes it back to
 * GLOBAL; any other firmware page change (page button, R3 to ECHO,
 * ...) closes it too (vis_poll, called after every app_frame).
 * R3 still jumps to ECHO.
 *
 * SIX MODES (v14 — the single spectrum design was
 * replaced by a cyclable set). A (the bottom face button) cycles the
 * mode while VIS is on: on VIS, A does NOT play its white-key note,
 * it only changes the mode; off VIS, A behaves as before (white key
 * F3 / ECHO punch). The mode persists for the session and its name
 * is shown in the title row. Modes:
 *   0 SPECTRUM — 24 FFT bars + the scrolling waveform strip (the
 *     original design).
 *   1 SCOPE — the scrolling waveform big, across the whole page.
 *   2 PLASMA — a classic sine plasma field, computed at 80x42 and
 *     upscaled 8x; palette is the firmware's part hues, brightness
 *     pulsing with the beat.
 *   3 VECTOR — a mid/side vectorscope (mono sum horizontal, stereo
 *     difference vertical, zoomed so the figure opens up), crisp
 *     lines, no fill.
 *   4 PLANETS — six bodies (one per part hue) orbiting a pulsing
 *     sun; speed and size follow the beat and the spectrum bars,
 *     with short fading trails.
 *   5 ORGANIC — four slowly drifting wobbly blobs (sine-warped
 *     discs, fan-filled), morphing with the beat and the level.
 * SIX MORE (v16 — more custom modes, chosen over Goom and over a
 * projectM investigation):
 *   6 TUNNEL — a 3D wireframe tunnel rushing at the viewer; ring
 *     speed pulses with the beat, rings in the part hues.
 *   7 STARFIELD — stars flying out from the centre; speed scales
 *     with the level and bursts on the beat.
 *   8 KALEIDOSCOPE — a low-res sine field (80x42, like PLASMA),
 *     mirrored into four quadrants; hue is a positional mosaic
 *     that slowly flows with time, brightness comes from the field
 *     + the spectrum bars + the beat.
 *   9 FIRE — a flame field rising from the bottom (integer heat
 *     grid 160x84, upscaled 4x, updated bottom-up so the heat
 *     cascades); the base is seeded with noise scaled by the bass
 *     level and the beat.
 *  10 RADIAL — the spectrum as 24 circular bars radiating from a
 *     pulsing hub (distinct from the linear SPECTRUM bars).
 *  11 WAVE — an undulating 3D wireframe landscape grid; height
 *     from the waveform ring and the FFT bands, perspective from
 *     a low viewpoint, horizon at the top of the content area.
 * ONE MORE (v17 — after the v16 modes landed, the Goom work
 * went in too):
 *  12 GOOM — the real Goom 2k4 visualiser (vendored GStreamer core,
 *     LGPL-2.0+, src/goom/ — see goom-prep/README.md), rendered at
 *     160x120 and upscaled 4x into the frame (v22: was 320x240 + 2x,
 *     and every VIS frame — see the tempering note at
 *     vis_render_goom; now 160x120 at half rate, 15 fps). Goom
 *     analyses the PCM itself (its own FFT and beat detection)
 *     and picks its own zoom-filter modes on its beat events
 *     (forceMode 0 = auto — the authentic behaviour); the
 *     tentacles, flying stars and fractals are layered by Goom's
 *     own state machine, not selectable. Goom makes its own colours
 *     — the picture is Goom's, the chrome (title, beat border, info
 *     block) stays ours. Cost ~1.4 ms per 15 fps frame under qemu
 *     (v22 measurement — was ~5.3 ms at 320x240/30 fps with a
 *     26 ms tail); a drop-frame rule skips one Goom update
 *     after an overrun so a spike frame cannot starve the engine.
 * FOURTEEN MORE (v22 — recognisable places, alive with the music;
 * prototyped standalone in vis22-prep/, pasted in after CONWAY):
 *  26 FOREST — dusk forest, three pine rows, fireflies, moon; beat
 *     flashes the fireflies, one tree per band, level drives mist.
 *  27 LAKE — sunset lake, far-shore mountains, sun reflection,
 *     reeds and a dock; beat spawns ripple rings, one ripple per
 *     band, level drives the reflection shimmer.
 *  28 SKY — open daytime sky, clouds, sun with rays, birds; beat
 *     pulses the rays, one cloud per band, level drives drift.
 *  29 BEACH — blue sky and sun, sea with waves, sand, palms, an
 *     umbrella and a beach ball; beat rolls a wave crest in, one
 *     wave per band, level drives the sun glare.
 *  30 DESERT — orange sky, big sun, layered dunes, cacti, mesas and
 *     a camel; beat pulses the sun halo, one dune ridge per band,
 *     level drives the dust.
 *  31 CLUB — dark room, dance-floor grid, disco ball, lasers,
 *     speakers, dancing silhouettes; beat flashes the ball and
 *     sweeps the lasers, one laser per band, level drives strobe.
 *  32 CAMP — night campsite, stars and moon, a tent with a warm
 *     glow, a campfire, a stump and tree silhouettes; beat flares
 *     the fire, one flame tongue per band, level drives fireflies.
 *  33 FARM — day farm, patchwork fields, a dirt road, a red barn,
 *     a windmill, fences, cows and sheep, hay bales; beat steps
 *     the windmill blades, one fence post per band, level drives
 *     the sun and the windmill speed.
 *  34 CITY — dusk skyline, purple/orange sky, moon, a dark street
 *     with reflections, lit windows, a tower, streetlights; beat
 *     flashes the windows, one building per band, level drives
 *     the streetlight glow.
 *  35 OCEAN — blue sky and sun, sea, a sailboat, a whale tail, a
 *     dolphin, seagulls, a lighthouse; beat breaks a wave and
 *     spouts the whale, one wave per band, level drives glitter.
 *  36 MOUNTAINS — blue/purple sky, sun, clouds, three ridge depths,
 *     a valley lake, snowcaps, pines, an eagle; beat glints the
 *     snowcaps, one peak per band, level drives cloud drift.
 *  37 SPACE — black sky, twinkling stars, a ringed planet, a moon,
 *     a rocket, a nebula; beat spawns a shooting star, one star
 *     cluster per band, level drives the ring glow.
 *  38 RAIN — grey storm sky, wet pavement, puddles, rain streaks, a
 *     streetlight, splashes, lightning; beat flashes lightning,
 *     one rain column per band, level drives splash size.
 *  39 SUNSET — sunset gradient sky, a big low sun, silhouette
 *     hills, a lone tree, birds; beat extends the sun rays, one
 *     cloud per band, level drives the sun size and the birds.
 * ONE MORE (vis1 prototype — a branch experiment, not a release):
 *  40 DANCER — a silhouette dancer in the State of the Art
 *     (Spaceballs, Amiga 1992) spirit: a segmented figure (head,
 *     torso, upper/lower arms, upper/lower legs) drawn as filled
 *     polygons, poses generated procedurally from joint angles —
 *     no stored animation frames. The beat drives the bounce and
 *     the alternating step, the hat bands shimmer the elbows,
 *     phrase boundaries (4 bars) pick a new pose, AUTO PLAY
 *     chapter changes trigger a spin, and pose changes morph
 *     (the eased joints travel over a few frames, SOTA-style)
 *     rather than snap. Energy (the smoothed level) scales how
 *     frantic the figure is; quiet passages shrink it to a sway.
 * All modes share the beat-pulse frame border and the info block
 * (world name, BPM 136, AUTO PLAY state, selected knob in red —
 * v13's knob-select works on VIS too: the left stick drives the
 * selected knob here whatever the GRID/MACRO mode is) — except
 * while the idle screensaver is active (v27): then the title row,
 * the info block and the beat border are all hidden and the VIS is
 * the pure picture, full-frame, no text at all. Waking restores
 * them exactly as they were.
 *
 * What drives what (nothing static, nothing invented):
 *   - spectrum bars: 256-point FFT of the mono mix of the latest
 *     rendered block, log-scaled, fast attack / slow release.
 *   - waveform/scope: the raw rendered PCM, newest right.
 *   - beat pulse: the engine's beat (ps_ui.tick, 24 ticks per
 *     beat — the same count the firmware's own per-beat jolt uses),
 *     bright on the beat and falling away as u*u.
 *   - world colours: NO invented palette. Bars/planets/blobs cycle
 *     the firmware's six part hues (PART_HUE, via part_col() — the
 *     firmware's own drifting hue, sway/jolt/drop included); the
 *     world name is the firmware's own rainbow (HUE_MAGENTA +
 *     hue.shift, -70 per character, lifted); the background is a
 *     darkened part colour.
 * Cost: the FFT is 256 points (~2k butterflies, a few us); plasma
 * is 80x42 cells with a precomputed sine table; the rest is a few
 * thousand pixel writes per present (capped at ~30 Hz by the
 * present logic). The drift/phase logs prove the cost per mode
 * (see README) — no mode may drag the engine under realtime.
 */
static void ppm_write(const char *path);   /* defined in the ppm splice, below */

/* v27: the idle screensaver (part_idle.c, below) — the tentative
 * `static int idle_active;` merges with the definition there, as
 * vis_active/hooks_active/calib_active do in the live layer. It is
 * declared here because part_vis.c is assembled before part_idle.c
 * and render_vis() must read it (the idle VIS hides the HUD). */
static int idle_active;

/* v18: the beat-pulse frame border is DARK RED, not the magenta the
 * v14-v17 border used (the KICK part's colour). 0x8000 is RGB565
 * half-brightness red: R=16/31, G=0, B=0 — it reads clearly as dark
 * red against the black frame and every mode picture, and it dims
 * sensibly through dim565() (0x8000 -> 0x4000) for the faintest
 * 1-px step. The mode-name colour, the VECTOR magenta lines, the
 * world rainbow and every other part hue are untouched — border
 * only.
 * v32: the border takes the live theme's border colour (ch_border,
 * part_theme.c) — NEON's is 0x8000 itself, so NEON is unchanged. */
#define VIS_BEAT_BORDER_COL ch_border

/* --- FFT: 256-point radix-2, float, Hann window. No library: the
 * host must not gain a dependency for one small transform. --- */
#define VIS_FFT_N 256
static float vis_fft_re[VIS_FFT_N], vis_fft_im[VIS_FFT_N], vis_fft_win[VIS_FFT_N];
static int vis_fft_win_ready;
static void vis_fft_init(void)
{
    if (vis_fft_win_ready) return;
    for (int n = 0; n < VIS_FFT_N; n++)
        vis_fft_win[n] = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * (float)n / 255.0f);
    vis_fft_win_ready = 1;
}
/* mag[0..127]: magnitudes of the first half of the spectrum. */
static void vis_fft(const float *in, float *mag)
{
    vis_fft_init();
    for (int i = 0; i < VIS_FFT_N; i++) {
        vis_fft_re[i] = in[i] * vis_fft_win[i];
        vis_fft_im[i] = 0.0f;
    }
    for (int i = 1, j = 0; i < VIS_FFT_N; i++) {
        int bit = VIS_FFT_N / 2;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = vis_fft_re[i]; vis_fft_re[i] = vis_fft_re[j]; vis_fft_re[j] = t;
            t = vis_fft_im[i]; vis_fft_im[i] = vis_fft_im[j]; vis_fft_im[j] = t;
        }
    }
    for (int len = 2; len <= VIS_FFT_N; len <<= 1) {
        float ang = -2.0f * (float)M_PI / (float)len;
        float wr = cosf(ang), wi = sinf(ang);
        for (int i = 0; i < VIS_FFT_N; i += len) {
            float cwr = 1.0f, cwi = 0.0f;
            for (int k = 0; k < len / 2; k++) {
                float ur = vis_fft_re[i + k], ui = vis_fft_im[i + k];
                float vr = vis_fft_re[i + k + len / 2] * cwr - vis_fft_im[i + k + len / 2] * cwi;
                float vi = vis_fft_re[i + k + len / 2] * cwi + vis_fft_im[i + k + len / 2] * cwr;
                vis_fft_re[i + k] = ur + vr; vis_fft_im[i + k] = ui + vi;
                vis_fft_re[i + k + len / 2] = ur - vr; vis_fft_im[i + k + len / 2] = ui - vi;
                float nwr = cwr * wr - cwi * wi; cwi = cwr * wi + cwi * wr; cwr = nwr;
            }
        }
    }
    for (int k = 0; k < VIS_FFT_N / 2; k++)
        mag[k] = sqrtf(vis_fft_re[k] * vis_fft_re[k] + vis_fft_im[k] * vis_fft_im[k]);
}
/* --- bands: 24 log-spaced bands over bins 1..127, fast attack /
 * slow release so the bars dance. --- */
#define VIS_BARS 24
static int vis_band_lo[VIS_BARS], vis_band_hi[VIS_BARS];
static float vis_bar[VIS_BARS];
static int vis_bands_ready;
static void vis_bands_init(void)
{
    if (vis_bands_ready) return;
    for (int b = 0; b < VIS_BARS; b++) {
        double e0 = pow(128.0, (double)b / VIS_BARS);
        double e1 = pow(128.0, (double)(b + 1) / VIS_BARS);
        int lo = (int)(e0 + 0.5), hi = (int)(e1 + 0.5);
        if (lo < 1) lo = 1;
        if (hi <= lo) hi = lo + 1;
        if (hi > 128) hi = 128;
        vis_band_lo[b] = lo;
        vis_band_hi[b] = hi;
    }
    vis_bands_ready = 1;
}
static void vis_bands_update(const float *mag)
{
    vis_bands_init();
    for (int b = 0; b < VIS_BARS; b++) {
        float m = 0.0f;
        for (int k = vis_band_lo[b]; k < vis_band_hi[b]; k++)
            if (mag[k] > m) m = mag[k];
        /* log scale: a full-scale sine lands ~1.0, typical music
         * bins 0.4..0.8, silence 0. */
        float h = log2f(1.0f + m / 512.0f) / 8.0f;
        if (h > 1.0f) h = 1.0f;
        if (h < 0.0f) h = 0.0f;
        vis_bar[b] = h > vis_bar[b] ? h : vis_bar[b] * 0.82f;
    }
}
/* --- beat: the engine's tick (24 per beat). Returns 1 when the beat
 * index advanced since the last call; *env_out is the pulse envelope
 * (1 just after the beat, falling as u*u through it — the firmware's
 * own per-beat jolt shape). --- */
static uint32_t vis_last_beat;
static int vis_beat_seen;
static int vis_beat_update(uint32_t tick, float *env_out)
{
    uint32_t beat = tick / 24u;
    int changed = 0;
    if (!vis_beat_seen) {
        vis_beat_seen = 1;
        vis_last_beat = beat;
    } else if (beat != vis_last_beat) {
        vis_last_beat = beat;
        changed = 1;
    }
    if (env_out) {
        float u = 1.0f - (float)(tick % 24u) / 24.0f;
        *env_out = u * u;
    }
    return changed;
}
/* --- audio feed: the rendered PCM (post-gain, pre-tape — what the
 * engine is playing). Called once per rendered block from the main
 * loops. Mono mix for the FFT/scope, left/right rings for VECTOR. --- */
#define VIS_WAVE_N 2048
static int16_t vis_wave[VIS_WAVE_N];
static int16_t vis_wave_l[VIS_WAVE_N], vis_wave_r[VIS_WAVE_N];
static int vis_wave_wr;
static int vis_fft_dirty;
static void vis_feed(const int16_t *pcm, uint32_t frames)
{
    for (uint32_t i = 0; i < frames; i++) {
        int32_t m = ((int32_t)pcm[2 * i] + (int32_t)pcm[2 * i + 1]) >> 1;
        vis_wave[vis_wave_wr] = (int16_t)m;
        vis_wave_l[vis_wave_wr] = pcm[2 * i];
        vis_wave_r[vis_wave_wr] = pcm[2 * i + 1];
        vis_wave_wr = (vis_wave_wr + 1) & (VIS_WAVE_N - 1);
    }
    vis_fft_dirty = 1;
}
/* --- level: the mean of the FFT bands (0..1) — the port's
 * vis_level(), what the prep harness's simulated-level helper did. The
 * five new modes that read the level (SYNTHWAVE, WARP, MILKDROP,
 * MATRIX, CONWAY) use this; the port's vis_bar[] is the real feed. --- */
static float vis_level(void)
{
    float s = 0.0f;
    for (int b = 0; b < VIS_BARS; b++) s += vis_bar[b];
    return s / (float)VIS_BARS;
}

/* v33: vis_hsv is defined with the v22 scenes below; the v19
 * modes above them (SYNTHWAVE's indicator) use it too now. */
static uint16_t vis_hsv(int h, int sat, int v);

/* ================================================================
 * v33: SCENE LIFE — the cast rule and the story rule
 * (vis-dancer-prep/VIS-LIFE-CAST.md, on top of the idle lives in
 * VIS-LIFE-DESIGN.md). Every scene has a CAST: each member is tied
 * to ONE track and moves with that track's level and onsets, on
 * top of its own idle behaviour loop. Some members play out little
 * stories, triggered by musical events (a track dropping out or
 * entering, a chapter change, the HOOK entering).
 *
 * The ears: the six parts already hold a live peak meter each —
 * r36s_expect("meterN") reads ps_ui.meter[N] (0..255, held) for
 * N = PART_KICK 0, PART_BASS 1, PART_PERC 2, PART_LINE 3,
 * PART_EVENTS 4, PART_ATMOS 5 (psy.h's order, which is also the
 * VC_ order below). HOOK's meter is ps_hook_meter_now() (0..1).
 * MACRO has no part meter — v33 adds one host-side, fed by
 * macro_mix() (ps_macro_meter_now(), part_macro.c; see r36s.h for
 * why the accessor was chosen over a vis_level() proxy).
 *
 * vis_cast_update() runs once at the top of every scene renderer
 * (only one scene renders per frame, so the state advances once
 * per frame; the unit tests drive renderers directly and get the
 * same one-update-per-call behaviour). It maintains, per track:
 *   vc_lvl — a smoothed level (fast attack, slow release);
 *   vc_on  — an onset pulse: 1.0 when the raw meter jumps faster
 *            than its falloff, decaying ~0.90/frame;
 *   vc_sil — how many frames the raw meter has sat at ~0 (the
 *            "track dropped out" story trigger).
 * Plus two frame-scoped edges: vc_chapter_edge (AUTO PLAY moved
 * to a new chapter) and vc_hook_edge (the HOOK's meter rose from
 * silence — the hook entering), and vc_brake (the mean level fell
 * suddenly — a break, for SYNTHWAVE's brake flare).
 * A meter read is a few integer loads; the frame gradients still
 * dominate every scene's cost, as the design's cost rule says.
 * ================================================================ */
enum { VC_KICK, VC_BASS, VC_PERC, VC_LINE, VC_EVENTS, VC_ATMOS,
       VC_HOOK, VC_MACRO, VC_NTRK };
static float vc_raw[VC_NTRK], vc_prev[VC_NTRK];
static float vc_lvl[VC_NTRK], vc_on[VC_NTRK];
static int vc_sil[VC_NTRK];
static int vc_chapter = -1, vc_chapter_edge, vc_hook_edge;
static float vc_prev_level, vc_brake;
static void vis_cast_update(void)
{
    int t, got;
    char what[8];
    float hook_was = vc_raw[VC_HOOK];   /* last frame's, for the entry edge */
    for (t = 0; t < 6; t++) {
        got = 0;
        snprintf(what, sizeof what, "meter%d", t);
        r36s_expect(what, &got);
        vc_raw[t] = (float)got / 255.0f;
    }
    vc_raw[VC_HOOK] = ps_hook_meter_now();
    vc_raw[VC_MACRO] = ps_macro_meter_now();
    for (t = 0; t < VC_NTRK; t++) {
        float r = vc_raw[t];
        if (r - vc_prev[t] > 0.20f) vc_on[t] = 1.0f;
        else vc_on[t] *= 0.90f;
        vc_lvl[t] += (r - vc_lvl[t]) * (r > vc_lvl[t] ? 0.35f : 0.06f);
        vc_sil[t] = (r < 0.03f) ? vc_sil[t] + 1 : 0;
        vc_prev[t] = r;
    }
    got = -1;
    r36s_expect("chapter", &got);
    vc_chapter_edge = 0;
    if (vc_chapter < 0) vc_chapter = got;
    else if (got != vc_chapter) { vc_chapter = got; vc_chapter_edge = 1; }
    vc_hook_edge = (hook_was <= 0.05f && vc_raw[VC_HOOK] > 0.05f) ? 1 : 0;
    {
        float lv = vis_level();
        if (vc_prev_level - lv > 0.05f) vc_brake = 1.0f;
        else vc_brake *= 0.92f;
        vc_prev_level = lv;
    }
}
/* a cast member's ear: smoothed level / onset pulse, 0..1 */
static float vc_l(int t) { return vc_lvl[t]; }
static float vc_o(int t) { return vc_on[t]; }
/* the cast's own dice (each scene grew its own LCG; the new
 * members share this one) */
/* ================================================================
 * v33: the traced cast's shared stage machinery — declared here,
 * above the scenes, because the company now lives in CLUB and
 * SPACE borrows a cameo; the definitions stay with the DANCER
 * mode below (this block stood there until v32; only the
 * declarations moved, nothing about the DANCER mode changed).
 * ================================================================ */
enum { VDTRT_SOLID, VDTRT_INVERT, VDTRT_MOIRE, VDTRT_OUTLINE, VDTRT_GOOM, VDTRT_N };
static int vis_dancer_part;          /* rim colour's part, advances per phrase */
/* the cast: per-figure stage state (primary outline, afterimage) */
/* the cast: per-figure stage state (primary outline, afterimage).
 * v34 appends the new blood AFTER the shipped five — the ids of
 * HER..MOON are a tested contract and do not move. */
enum { VDF_HER, VDF_HER2, VDF_HIM, VDF_BEAVIS, VDF_MOON,
       VDF_DUETL, VDF_DUETR, VDF_PAIRM, VDF_PAIRF, VDF_SOLOF,
       VDF_DJ, VDF_PODIUML, VDF_PODIUMR, VDF_GLIDE, VDF_ROBOT, VDF_BREAK,
       VDF_SHUFFLE, VDF_CYBERGOTH, VDF_ZOMBIE, VDF_FESTROBOT, VDF_N };
static int vd_fig_x[VDF_N][DFR_POINTS], vd_fig_y[VDF_N][DFR_POINTS];
static int vd_fig_tx[VDF_N][DFR_POINTS], vd_fig_ty[VDF_N][DFR_POINTS];
static int vd_fig_trail[VDF_N];
static int vd_fig_init[VDF_N];
static int vd_ens_swaps;   /* glitch swaps inside an ensemble phrase */
static int vd_smear_fig = -1;   /* the figure the v29e smear tracks */
/* staged instances (an ensemble/chorus phrase paints several) */
#define VD_MAX_INST 5
static int vd_ix[VD_MAX_INST][DFR_POINTS], vd_iy[VD_MAX_INST][DFR_POINTS];
static int vd_inst_n;   /* instances staged by the last stage call */
static void vd_fig_loop(int fig, int phrase, const uint8_t **data, int *nfr);
static void vis_dancer_calc(int inst, const uint8_t *data, int nfr,
                            uint32_t tick, int playing,
                            float cx, float S, float bounce, float lift,
                            uint32_t toff);
static void vis_dancer_paint(const int *px, const int *py, int trt,
                             float env, uint16_t rim, int field_cx);
static void vis_dancer_outline(const int *px, const int *py, int n, uint16_t c);

/* ================================================================
 * v34: the CLUB stage (the tableau + the conversation routine).
 * The rendering lives with the DANCER machinery below (it needs
 * the new cast headers); vis_render_club calls these hooks. The
 * stage transform is fixed here so the renderer and the test
 * probes share one set of numbers: the set (stage_geometry.h,
 * 256x144 box) is drawn at x0=64, top=183, scale 1.8 — deck line
 * (box y 85) at screen 336, booth line (box y 82) at screen 330,
 * podium centres at box x 94 / 185, the booth centre at box 142.
 * ================================================================ */
#define CLUB_STG_X0 64
#define CLUB_STG_TOP 183
#define CLUB_STG_SS 1.8f
#define CLUB_STG_DECK_Y  (CLUB_STG_TOP + 153)  /* 85 * 1.8 = 153.0 */
#define CLUB_STG_BOOTH_Y (CLUB_STG_TOP + 147)  /* 82 * 1.8 = 147.6 */
#define CLUB_STG_PDL_CX  (CLUB_STG_X0 + 169)   /* 94 * 1.8 = 169.2 */
#define CLUB_STG_DJ_CX   (CLUB_STG_X0 + 256)   /* 142 * 1.8 = 255.6 */
#define CLUB_STG_PDR_CX  (CLUB_STG_X0 + 333)   /* 185 * 1.8 = 333.0 */
static void vis_club_set_draw(void);
static void vis_club_set_draw_at(int x0, int top, float ss);   /* v37: the set at a caller's transform (DANCEFLOOR) */
static void vis_club_stage_fig(int slot, int fig, int li, float cx, float S,
                               float lift, float bounce, float env,
                               uint16_t rim, uint32_t tick, int playing);   /* v36: fwd — the DANCER stage phrase stages through it */
static void vis_club_v34_tableau(float env, int phrase, uint32_t tick, int playing);
static int vis_club_v34_conv_update(uint32_t tick, int playing, int phrase);
static void vis_club_v34_conv_draw(float env, float bounce);
const uint8_t *vis_club_set_outline(int *n);
static int vis_desert_conv_on(void);
/* --- filled polygon (scanline): used by the car body, the mountain
 * ridges and the maze Rex. Points are (px[i], py[i]), n >= 3. --- */
static void vis_polyfill(const int *px, const int *py, int n, uint16_t c)
{
    int ymin = 480, ymax = -1;
    for (int i = 0; i < n; i++) {
        if (py[i] < ymin) ymin = py[i];
        if (py[i] > ymax) ymax = py[i];
    }
    if (ymin < 0) ymin = 0;
    if (ymax > 479) ymax = 479;
    for (int y = ymin; y <= ymax; y++) {
        int xs[32], k = 0;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            int y0 = py[i], y1 = py[j];
            if ((y0 <= y && y < y1) || (y1 <= y && y < y0)) {
                int x = px[i] + (y - y0) * (px[j] - px[i]) / (y1 - y0);
                if (k < 32) xs[k++] = x;
            }
        }
        /* insertion sort (k is small) */
        for (int i = 1; i < k; i++) {
            int t = xs[i], j = i - 1;
            while (j >= 0 && xs[j] > t) { xs[j + 1] = xs[j]; j--; }
            xs[j + 1] = t;
        }
        for (int i = 0; i + 1 < k; i += 2)
            frect(xs[i], y, xs[i + 1] - xs[i] + 1, 1, c);
    }
}
/* vis_plasma.h — plasma-ball stamping for the 3D tumbling modes
 * (v19 feed, the 2026-12-03 direction: "use plasma balls
 * so the edges merge").
 *
 * Instead of drawing projected 3D points as hard-edged cubes or
 * dots, each point is stamped as a soft glowing sphere — a radial
 * gradient, bright at the centre fading to transparent at the edge —
 * blended ADDITIVELY into the framebuffer. Where two balls overlap
 * their brightness adds and their edges merge into one continuous
 * glow (a metaball look): the tumbling shapes read as flowing,
 * merged plasma rather than a grid of separate blocks.
 *
 * The merge only works if the balls overlap: the ball radius must
 * be at least the spacing between adjacent samples on a curve.
 * That is why there are three sprite sizes (see below) and why the
 * modes sample their curves densely — a radius-12 ball cannot
 * merge samples 35 px apart, so the cube edges and the helix
 * strands use the radius-20 sprite with ~20 px sample spacing.
 *
 * Cost: the falloff is a precomputed sprite; the stamp loop only
 * visits the nonzero sprite pixels, so a ball is ~450 (medium),
 * ~110 (small) or ~1100 (large) unpack/add/clamp/repack
 * operations. The colour of each ball comes from the mode's
 * palette (the firmware's part hues) — the additive merge works
 * in the part hues, not just white.
 *
 * For the port (v19 builder): paste this helper into part_vis.c
 * above the new modes (it uses only fpx/frame640, which are already
 * there). It does NOT apply to SYNTHWAVE, RADAR, INVADERS or MAZE
 * — those stay line art / phosphor dots / blocky sprites / raycast
 * walls, as specified.
 */
#pragma once

/* --- the sprites: radial falloff (1-(r/R)^2)^2, stored as flat
 * lists of (dx, dy, value) for the nonzero pixels only, so the
 * stamp loop never visits a zero pixel.
 *   SMALL  12x12, radius 6   (~110 px)  — far / small balls
 *   MEDIUM 24x24, radius 12  (~450 px)  — the default ball
 *   LARGE  40x40, radius 20  (~1100 px) — near balls, and any
 *   curve whose samples are ~20 px apart (cube edges, helix
 *   strands, the lissajous loop): the radius must cover the gap. --- */
struct vis_pball_px { int8_t dx, dy; uint8_t v; };
#define VIS_PLASMA_MAXTAB (40 * 40)
static struct vis_pball_px vis_pball_tab_s[VIS_PLASMA_MAXTAB];
static struct vis_pball_px vis_pball_tab_m[VIS_PLASMA_MAXTAB];
static struct vis_pball_px vis_pball_tab_l[VIS_PLASMA_MAXTAB];
static int vis_pball_ns, vis_pball_nm, vis_pball_nl;
static int vis_pball_ready;

static int vis_pball_build(struct vis_pball_px *tab, int R)
{
    int n = 0;
    for (int dy = -R; dy < R; dy++)
        for (int dx = -R; dx < R; dx++) {
            float r2 = (float)(dx * dx + dy * dy) / (float)(R * R);
            if (r2 >= 1.0f) continue;
            float f = 1.0f - r2;
            int v = (int)(f * f * 255.0f + 0.5f);
            if (v < 4) continue;
            tab[n].dx = (int8_t)dx;
            tab[n].dy = (int8_t)dy;
            tab[n].v = (uint8_t)v;
            n++;
        }
    return n;
}
static void vis_pball_init(void)
{
    if (vis_pball_ready) return;
    vis_pball_ns = vis_pball_build(vis_pball_tab_s, 6);
    vis_pball_nm = vis_pball_build(vis_pball_tab_m, 12);
    vis_pball_nl = vis_pball_build(vis_pball_tab_l, 20);
    vis_pball_ready = 1;
}
/* --- additive stamp: add (sprite * colour * gain) into the frame.
 * col is an RGB565 colour; gain is 0..255 (255 = full). size is
 * 0 = medium (24x24), 1 = small (12x12), 2 = large (40x40).
 * Channels are unpacked, added, clamped at 255 and repacked — no
 * channel bleed. Out-of-frame pixels are clipped. --- */
static void vis_pball_stamp(int cx, int cy, uint16_t col, int gain, int size)
{
    vis_pball_init();
    const struct vis_pball_px *tab;
    int n;
    switch (size) {
    case 1: tab = vis_pball_tab_s; n = vis_pball_ns; break;
    case 2: tab = vis_pball_tab_l; n = vis_pball_nl; break;
    default: tab = vis_pball_tab_m; n = vis_pball_nm; break;
    }
    int cr = (col >> 11) & 31, cg = (col >> 5) & 63, cb = col & 31;
    /* per-channel 8-bit targets (0..255) for this ball */
    int tr = cr * 255 / 31, tg = cg * 255 / 63, tb = cb * 255 / 31;
    for (int i = 0; i < n; i++) {
        int x = cx + tab[i].dx, y = cy + tab[i].dy;
        if ((unsigned)x >= 640u || (unsigned)y >= 480u) continue;
        int a = (tab[i].v * gain) >> 8;   /* 0..255 */
        if (a < 2) continue;
        uint16_t px = frame640[y * 640 + x];
        int r = ((px >> 11) & 31) * 255 / 31 + (tr * a >> 8);
        int g = ((px >> 5) & 63) * 255 / 63 + (tg * a >> 8);
        int b = (px & 31) * 255 / 31 + (tb * a >> 8);
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        frame640[y * 640 + x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    }
}

/* Forward declarations: vis_line/vis_disc/vis_circle are defined
 * below (with the v14 modes); the pasted v19 helpers use them. */
static void vis_line(int x0, int y0, int x1, int y1, uint16_t c);
static void vis_disc(int cx, int cy, int r, uint16_t c);
static void vis_circle(int cx, int cy, int r, uint16_t c);

/* vis_warp.h — MilkDrop-style feedback warp helper (v19 feed).
 *
 * The signature MilkDrop effect: keep a low-res buffer, draw the
 * spectrum into it as coloured shapes, then warp the buffer (zoom
 * toward the centre + a slight rotation) and feed it back, so the
 * picture flows and tunnels. Used by WARP (160x120) and MILKDROP
 * (80x60, as the background layer under the waveform ring and the
 * rotating triangle).
 *
 * How it works, per frame:
 *   1. vis_warp_step() resamples src into dst with a rotation
 *      (rot, radians) and a zoom (>1 = the picture grows toward
 *      the viewer). The resample is fixed-point (one cosf/sinf
 *      per frame, then integer math per pixel) and samples a 2x2
 *      average, which blurs the feedback — the MilkDrop softness
 *      — and fades it by decay (0..255, ~242 = a half-life of
 *      ~12 frames). Out-of-range samples read as black, so the
 *      picture zooms in from black edges.
 *   2. vis_warp_inject() draws the spectrum into dst: one small
 *      additive disc per band, placed on a slowly rotating ring,
 *      radius and brightness from the band level, in the band's
 *      part hue (offset by hue_off for MILKDROP's colour cycling).
 *      The injected blobs are warped in the following frames, so
 *      they flow outward into the tunnel.
 *   3. vis_warp_upscale() copies the low-res buffer to the full
 *      640x480 frame, nearest neighbour (the same retro upscale
 *      PLASMA and KALEIDOSCOPE use in the port).
 *
 * For the port (v19 builder): paste this helper into part_vis.c
 * above the new modes (it uses only frame640, vis_bar[] and
 * r36s_vis_part_col(), which are already there).
 */
#pragma once

/* --- the warp: fixed-point resample with 2x2 average + decay --- */
/* --- one small additive disc in a low-res buffer --- */
/* --- inject the spectrum: one disc per band on a rotating ring --- */
/* --- upscale a low-res buffer to the full 640x480 frame --- */
/* vis_ring.h — radial waveform ring helper (v19 feed).
 *
 * The classic MilkDrop waveform shape: the audio waveform drawn
 * as a glowing closed ring that pulses and morphs with the beat.
 * Used by WAVEFORM (the ring on its own) and MILKDROP (the ring
 * on top of the warp background).
 *
 * The ring reads vis_wave[]/vis_wave_wr exactly like the port's
 * SCOPE does (the last 1280 samples, stride 10, giving n samples
 * around the ring). In the harness vis_wave[] is synthesised from
 * vis_bar (see vis_common.h); in the port it is the real PCM ring
 * fed by vis_feed().
 *
 * Vertex i sits at angle rot + i/n * 2pi, radius r0 + sample*55
 * + a star modulation (16 * sin(angle * lobes) * (0.4 + env*0.6))
 * — the lobes (3..8) are stepped on the beat by the caller, so
 * the star shape morphs in time with the music. The ring breathes
 * with env (the caller folds that into r0) and rotates slowly
 * (the caller advances rot). The colour cycles around the ring by
 * part hue, offset by hue_rot. The ring is drawn as dim discs at
 * each vertex (the glow) with bright segments between them.
 *
 * For the port (v19 builder): paste this helper into part_vis.c
 * above the new modes (it uses only vis_wave[]/vis_wave_wr,
 * vis_disc/vis_line and r36s_vis_part_col(), which are already
 * there). n must be <= 160.
 */
#pragma once

/* --- modes: A cycles them while VIS is on (see ev_key); the script
 * "vmode" action does the same for the qemu proof. Persists for the
 * session. --- */
/* max2frames: THE ROSTER CUT (the designer's word, 2026-12-14:
 * "lose all the vis bar tesseract and the dancers"). Four modes
 * survive — every one of them a dancer visualisation:
 *   DANCER     the company, solo and together, with treatments
 *   CLUB       the whole stage actor, the room, the lasers
 *   GOOMSTAGE  the dancers on the Goom
 *   DANCEFLOOR the stage actor over a perspective floor, the
 *              company dancing in front of it
 * Everything else — SPECTRUM/FFT included — is deleted, code
 * and all. Mode 0 (DANCER) is the power-on default. */
enum { VIS_DANCER, VIS_CLUB, VIS_GOOMSTAGE, VIS_DANCEFLOOR, VIS_WAREHOUSE, VIS_CAMPFIRE, VIS_DESERT, VIS_CATHEDRAL, VIS_PIER, VIS_CATS, VIS_WF11, VIS_NMODES };
static int vis_mode;
static const char *vis_mode_names[VIS_NMODES] =
    { "DANCER", "CLUB", "GOOMSTAGE", "DANCEFLOOR", "WAREHOUSE RAIN", "CAMPFIRE", "DESERT ROADSIDE", "LIGHT CATHEDRAL", "SEAFRONT PIER", "DANCING CATS", "WARP FACTOR 11" };
static const char *vis_mode_name(void) { return vis_mode_names[vis_mode]; }
static void vis_mode_cycle(void)
{
    vis_mode = (vis_mode + 1) % VIS_NMODES;
    live_dirty = 1;
    logmsg("vis: mode %s\n", vis_mode_names[vis_mode]);
}
/* ================================================================
 * max2framesfix: THE MERGE — VIS mode changes blend, they do
 * not hard-cut (Ian: "the way Goom merges between its
 * patterns"). One held frame buffer keeps the last presented
 * VIS picture; when the mode that produced it differs from
 * the mode now on screen, the outgoing picture scales up
 * slightly — zooming past the observer — while fading into
 * the incoming mode's live frames over ~0.5 s. The composite
 * runs at present level (render_frame's VIS branch calls
 * vis_trans_composite after render_vis), so every trigger —
 * the A cycle, the CYCLE advance, the idle screensaver's own
 * stepping and entry — merges the same way, and every mode
 * pair in the roster is covered. Any real input ends a merge
 * at once (vis_trans_skip, called from ev_key / ev_abs). The
 * audio path and the present tiers are untouched: this only
 * ever rewrites frame640 after the mode has rendered.
 * ================================================================ */
#define VIS_TRANS_MS 500u
static uint16_t vis_hold[640 * 480];   /* the one held frame */
static int vis_hold_have;              /* a VIS frame is held */
static int vis_hold_mode = -1;         /* the mode it shows */
static uint32_t vis_trans_t0;          /* merge start (now_ms); 0 = no merge */

static void vis_trans_skip(void)
{
    vis_trans_t0 = 0;
}

static void vis_trans_blend(float k)
{
    /* the held frame, zooming gently past the observer
     * (x1.00 -> x1.14 across the merge, centre-anchored,
     * nearest-sampled) while its weight falls 1 -> 0 */
    int inv_q = (int)(256.0f / (1.0f + 0.14f * k));
    int a_q = (int)((1.0f - k) * 256.0f);
    int b_q = 256 - a_q;
    for (int y = 0; y < 480; y++) {
        int sy = 240 + (((y - 240) * inv_q) >> 8);
        if (sy < 0) sy = 0; else if (sy > 479) sy = 479;
        const uint16_t *hrow = vis_hold + (size_t)sy * 640;
        uint16_t *drow = frame640 + (size_t)y * 640;
        for (int x = 0; x < 640; x++) {
            int sx = 320 + (((x - 320) * inv_q) >> 8);
            if (sx < 0) sx = 0; else if (sx > 639) sx = 639;
            uint16_t hp = hrow[sx], dp = drow[x];
            int r = (((hp >> 11) & 31) * a_q + ((dp >> 11) & 31) * b_q) >> 8;
            int g = (((hp >> 5) & 63) * a_q + ((dp >> 5) & 63) * b_q) >> 8;
            int b = ((hp & 31) * a_q + (dp & 31) * b_q) >> 8;
            drow[x] = (uint16_t)((r << 11) | (g << 5) | b);
        }
    }
}

static void vis_trans_composite(void)
{
    if (vis_hold_have && vis_hold_mode != vis_mode && !vis_trans_t0) {
        vis_trans_t0 = now_ms;   /* the mode changed under us: merge */
        logmsg("vis: merge %s -> %s\n", vis_mode_names[vis_hold_mode],
               vis_mode_names[vis_mode]);
    }
    if (vis_trans_t0) {
        uint32_t el = now_ms - vis_trans_t0;
        if (el >= VIS_TRANS_MS) vis_trans_t0 = 0;
        else vis_trans_blend((float)el / (float)VIS_TRANS_MS);
    }
    if (!vis_trans_t0) {
        /* settled: this frame becomes the held one, so the next
         * change merges from what was truly on screen */
        memcpy(vis_hold, frame640, sizeof vis_hold);
        vis_hold_have = 1;
        vis_hold_mode = vis_mode;
    }
}
/* --- navigation: SELECT right past GLOBAL opens VIS; SELECT left
 * from VIS closes it; anything else that moves the firmware page
 * closes it too (vis_poll). Returns 1 when the turn was consumed. --- */
static int vis_active = 0;   /* also tentatively declared before render_frame() */
static int vis_enter_page;
static int vis_select_enc(int d)
{
    int held = 0;
    r36s_expect("held", &held);
    if (held) return 0;   /* logo up: no VIS yet */
    if (vis_active) {
        if (d < 0) {
            vis_active = 0;
            live_dirty = 1;
            logmsg("vis: VIS page off (back to %s)\n", r36s_page_name());
        }
        return 1;   /* at the end of the cycle: right does nothing */
    }
    if (d > 0 && r36s_page_now() == r36s_page_count() - 1) {
        vis_active = 1;
        vis_enter_page = r36s_page_now();
        live_dirty = 1;
        logmsg("vis: VIS page on (SELECT right past %s)\n", r36s_page_name());
        return 1;
    }
    return 0;   /* not consumed: the caller injects the turn normally */
}
static void vis_poll(void)
{
    if (!vis_active) return;
    if (r36s_page_now() != vis_enter_page) {
        vis_active = 0;
        live_dirty = 1;
        logmsg("vis: VIS page off (firmware page changed to %s)\n", r36s_page_name());
    }
}
/* --- PPM capture for the scripted proof: "ppm" writes
 * <stem>-<n>.ppm (stem from --ppm, default out.ppm). --- */
static const char *vis_ppm_stem = "out.ppm";
static int vis_ppm_n;
static void vis_ppm_write(void)
{
    char path[700], base[600];
    const char *stem = vis_ppm_stem;
    size_t len = strlen(stem);
    if (len > 4 && strcmp(stem + len - 4, ".ppm") == 0)
        snprintf(base, sizeof base, "%.*s", (int)(len - 4), stem);
    else
        snprintf(base, sizeof base, "%s", stem);
    vis_ppm_n++;
    snprintf(path, sizeof path, "%s-%d.ppm", base, vis_ppm_n);
    ppm_write(path);
    logmsg("vis: wrote %s (VIS %s)\n", path, vis_active ? "on" : "off");
}
/* --- drawing helpers (fpx clips, so these are safe at any coords). --- */
static void vis_line(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fpx(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void vis_disc(int cx, int cy, int r, uint16_t c)
{
    if (r < 1) r = 1;
    for (int dy = -r; dy <= r; dy++) {
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        frect(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}
static void vis_circle(int cx, int cy, int r, uint16_t c)
{
    for (int i = 0; i < 128; i++) {
        float a = 2.0f * (float)M_PI * (float)i / 128.0f;
        fpx(cx + (int)(r * cosf(a)), cy + (int)(r * sinf(a)), c);
    }
}
/* --- mode renderers: content area y 26..360, x 0..639. --- */
/* SPECTRUM (the original design): waveform strip on top, 24 bars. */
/* SCOPE: the waveform big, across the whole content area. */
/* PLASMA: classic sine field at 80x42, upscaled 8x. The palette is
 * the firmware's part hues (via part_col, so the hue sway is in
 * it); brightness ramps with the field and pulses with the beat. */
#define VIS_PLASMA_W 80
#define VIS_PLASMA_H 42
#define VIS_PLASMA_Y0 26
static int16_t vis_sin_tab[256];



/* VECTOR: a mid/side vectorscope — horizontal is the mono sum,
 * vertical is the stereo difference. The mix is mostly centred
 * (side RMS ~0.015 vs mid ~0.2), so the sum is zoomed x2 and the
 * difference x10; no channel delay — a delayed right channel turns
 * every kick transient into fake side energy and pins the figure
 * to the rails. Crisp lines, no fill. */
/* PLANETS: six bodies (one per part hue) orbiting a pulsing sun.
 * Speed follows the beat, size follows the spectrum bars, trails
 * fade behind them. */





/* ORGANIC: four slowly drifting wobbly blobs (sine-warped discs,
 * fan-filled). Centres wander, radii pulse with the beat and the
 * level, warp follows the level. */


/* --- v16 modes: six more, same rules —
 * software-rendered, audio-reactive, firmware part hues only,
 * cheap enough to keep drift r > 1. --- */
/* TUNNEL: a 3D wireframe tunnel rushing at the viewer. Ten rings of
 * 12 points; each ring's depth cycles 1..11 (near rings wrap to the
 * back), the rush speed pulses with the beat, and the rings slowly
 * rotate. Nearer rings are brighter; spokes join consecutive rings. */

/* STARFIELD: stars flying out from the centre. Speed scales with the
 * level and bursts on the beat; a star that passes the viewer
 * respawns at the far end. Positions come from a small LCG so the
 * field is deterministic (the render tests rely on it). */



/* KALEIDOSCOPE: a low-res sine field (80x42, like PLASMA), mirrored
 * into four quadrants — flip H, flip V, flip both — so the pattern
 * is symmetric about both axes. Hue is fixed by position (a stable
 * mandala); brightness comes from the field + the spectrum bar under
 * the cell + the beat. Palette precomputed per present (6 hues x 16
 * brightness steps), so the per-cell cost is one lookup and four
 * 4x4 block stamps — the same pixel count as PLASMA. */

/* FIRE: a flame field rising from the bottom. Integer heat grid
 * 160x84 (upscaled 4x into the content area); the bottom rows are
 * seeded with noise scaled by the bass level and the beat, heat
 * rises one row per present and cools as it climbs. Palette maps
 * heat to the part hues (magenta base, bright acid tip). */


/* RADIAL: the spectrum as 24 circular bars radiating from a pulsing
 * hub — the same 24 bands as SPECTRUM, but polar, so the two modes
 * read completely differently. Bars are 3 lines thick with a bright
 * tip; the hub ring breathes with the beat. */
/* WAVE: an undulating 3D wireframe landscape. A 32x16 grid seen from
 * a low viewpoint — far rows (top, near the horizon) are compressed,
 * near rows (bottom) spread wide; height comes from the waveform
 * ring (along a row) plus the FFT band under the column, scaled by
 * the beat. Rows and columns are drawn as lines in the part hues. */
#define VIS_WAVE_COLS 32
#define VIS_WAVE_ROWS 16
/* --- v17 GOOM: the real Goom 2k4 visualiser (vendored GStreamer
 * core, src/goom/, LGPL-2.0+ — see goom-prep/README.md). Lifecycle:
 * goom_init(160, 120) once, lazily, on the first GOOM present (so
 * the other modes never pay for it), kept for the session.
 * v22 TEMPERING — why: the device stutters the audio while GOOM is
 * active. Measured on qemu-aarch64 (v22proof/goom-measure, 1770
 * frames after warmup, engine audio looped): at 320x240 goom_update
 * averages 5.29 ms but p95 is 8.15 ms and the max is 26.27 ms
 * (the upscale adds up to 27 ms on one outlier frame) — the worst
 * frame costs ~54 ms, ~9x the 5.8 ms audio-block budget, and the
 * host loop is single-threaded, so that spike stalls audio by
 * that much. At 160x120 the update averages 2.79 ms, p95 4.49 ms,
 * max 8.15 ms, and the upscale 0.12 ms — the tail is gone. So
 * v22 renders Goom at 160x120 AND at half rate (every other VIS
 * frame, 15 fps): the two together give ~1.4 ms/frame average and
 * ~4.2 ms worst on qemu, and even at 2x real-CPU cost the worst
 * frame is ~8.4 ms (~1.5 audio blocks, absorbed by the 1.5 s ALSA
 * buffer). Half rate alone would leave the 26 ms tail; 160x120
 * alone would leave a 30 fps spike frequency — the combination
 * is what kills the stutter. Visual cost: a softer 4x upscale
 * and 15 fps, which suits Goom's slow flow; the look is
 * otherwise unchanged (same modes, same palette, same auto
 * forceMode 0). The audio feed is the latest 512 stereo samples
 * from the PCM rings. Output is 32-bit BGRA on little-endian;
 * it is converted to RGB565 and upscaled 4x into the whole
 * frame, and the title/info HUD strips are drawn solid over it
 * (render_vis draws the text after the mode picture). Drop-frame
 * rule (kept as a backstop): an update over 20 ms skips the
 * next one (the last frame is simply shown again). --- */
#include "goom/goom.h"
#define VIS_GOOM_W 160   /* v22: 160x120 (was 320x240) — tempering, see above */
#define VIS_GOOM_H 120
static PluginInfo *vis_goom;      /* kept for the session once inited */
static uint32_t vis_goom_buf[VIS_GOOM_W * VIS_GOOM_H];   /* Goom renders here */
static int vis_goom_ready;
static int vis_goom_skip;         /* drop-frame: skip one update after an overrun */
static uint32_t vis_goom_us;      /* last goom_update cost, us */
static uint32_t vis_goom_overruns;   /* overruns this session */
static int vis_goom_half;         /* v22: half-rate toggle — update every other VIS frame (15 fps) */
/* v33: the Goom engine step, factored out of vis_render_goom —
 * the DANCER mode's GOOM FILL treatment steps the same engine
 * (one instance, one buffer) while it is on stage. Same contract
 * as always: init once, half-rate updates (15 fps), an update
 * over 20 ms skips the next one. */
static void vis_goom_step(void)
{
    if (!vis_goom_ready) {
        vis_goom = goom_init(VIS_GOOM_W, VIS_GOOM_H);
        if (vis_goom) goom_set_screenbuffer(vis_goom, vis_goom_buf);
        vis_goom_ready = 1;
        logmsg("vis: GOOM init %s (160x120, 15 fps, auto mode)\n", vis_goom ? "ok" : "FAILED");
    }
    /* v22: half rate — update on alternate calls only. */
    vis_goom_half = !vis_goom_half;
    if (vis_goom && !vis_goom_skip && vis_goom_half) {
        gint16 data[2][512];
        for (int i = 0; i < 512; i++) {
            int idx = (vis_wave_wr - 512 + i) & (VIS_WAVE_N - 1);
            data[0][i] = vis_wave_l[idx];
            data[1][i] = vis_wave_r[idx];
        }
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        goom_update(vis_goom, data, 0, 15.0f);   /* forceMode 0 = auto, 15 fps now */
        clock_gettime(CLOCK_MONOTONIC, &t1);
        vis_goom_us = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000000u
                                 + (uint32_t)((t1.tv_nsec - t0.tv_nsec) / 1000));
        if (vis_goom_us > 20000u) { vis_goom_skip = 1; vis_goom_overruns++; }
    } else if (vis_goom_skip) {
        vis_goom_skip = 0;
    }
}
/* v35: the Goom field as a stage backdrop (GOOMSTAGE/GOOMCUBE).
 * The GOOM mode's own blit, dressed for company: the title strip
 * stays solid (the chrome draws its text on it), but there is NO
 * bottom strip — the cast's floor / the cube live there. Instead
 * the field is dimmed one half-step under the info band
 * (y >= 348) so the info text keeps its contrast against the
 * bright field. While idle: the pure field — no strip, no dim
 * (the v27 rule). */
static void vis_goom_field(void)
{
    vis_goom_step();
    if (!vis_goom) return;
    for (int y = 0; y < VIS_GOOM_H; y++) {
        const uint32_t *src = vis_goom_buf + (size_t)y * VIS_GOOM_W;
        int dim = (!idle_active && 4 * y >= 348);
        for (int x = 0; x < VIS_GOOM_W; x++) {
            uint32_t px = src[x];
            uint16_t c = (uint16_t)((((px >> 19) & 0x1Fu) << 11)
                                  | (((px >> 10) & 0x3Fu) << 5)
                                  | ((px >> 3) & 0x1Fu));
            if (dim) c = dim565(c);
            for (int dy = 0; dy < 4; dy++) {
                uint16_t *row = frame640 + (4 * y + dy) * 640 + 4 * x;
                row[0] = c; row[1] = c; row[2] = c; row[3] = c;
            }
        }
    }
    if (!idle_active)
        frect(0, 0, 640, 26, r36s_vis_part_col(1, 14));
}

/* --- the frame: 640x480, drawn with the live panel's helpers. --- */
/* vis_synthwave.c — SYNTHWAVE mode (v19 feed).
 * The classic synthwave meme: a car on a scrolling road.
 *
 * Picture (content area y 26..360, horizon at y 200):
 *   - a striped synthwave sun on the horizon (magenta fading to
 *     gold, with horizontal stripe gaps that widen toward the
 *     bottom — the classic look), pulsing gently with the beat;
 *   - two mountain ridgelines (dim violet far, dim blue near) along
 *     the horizon, drawn as filled polygons from a fixed peak table;
 *   - a perspective road grid on the ground: depth rows that rush
 *     toward the viewer (scroll speed follows the beat and the
 *     level) and vertical lines fanning from the vanishing point,
 *     in cyan; the two road edges are highlighted in acid;
 *   - a simple car silhouette at the bottom centre (line art:
 *     body, cabin, wheels, tail lights), bouncing a few pixels on
 *     the beat.
 * Palette: the firmware's part hues + the synthwave pink/gold sun.
 * All line/polygon drawing — cheap (a few hundred line/span writes
 * plus the sun's ~6k span pixels).
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_synthwave(float env)
 * env is the port's beat envelope (1 just after the beat, falling
 * as u*u). Slots into the A-cycle after GOOM as mode 13, with the
 * name "SYNTHWAVE" in vis_mode_names[]. Uses only names already in
 * part_vis.c (fpx/frect/vis_line/vis_polyfill — vis_polyfill must
 * be added to part_vis.c too, or the car/mountain polygons drawn
 * with the existing helpers; the harness provides it in
 * vis_common.h).
 */

/* v33 cast state: the sun stripes' crawl (EVENTS), the car's
 * lane drift, wheel angle and indicator (KICK). */


/* v36: ARGUMENT WITH THE SUN — the dip, the flare count, the latch. */




/* vis_radar.c — RADAR mode (v19 feed).
 * A WW2 phosphor-green radar scope.
 *
 * Picture: a circular scope centred (320,193), radius 155, with
 * range rings, a crosshair and bearing ticks — all phosphor green.
 * A radial sweep line rotates (one full rotation per 6 beats, so
 * the sweep speed is tied to the tempo); a short afterglow wedge
 * trails behind it. Targets (blips) spawn ON THE BEAT at a random
 * bearing and range and fade with phosphor persistence; when the
 * sweep passes over a blip it flashes bright again, then decays —
 * the classic radar behaviour.
 *
 * Basis: the cube library's renderPhosphorRadar (CubeFXWeb) — a
 * diagonal sweep (x+y == sweep) on a 5x5 layer, Manhattan range
 * rings (distance 2 and 3), a bright centre and a fixed blinking
 * blip at (4,1). This mode is the same idea scaled up to a real
 * scope: a true rotating radial sweep, circular range rings, and
 * beat-spawned blips with phosphor decay instead of one fixed blip.
 * The phosphor colour is P1 green (a touch of yellow in the green),
 * monochrome — the only monochrome mode, which is the point: it
 * reads as a radar, not as another part-hue picture.
 *
 * Cost: trivial — a 128-point circle, 3 rings, a crosshair, ~6
 * sweep lines and up to 12 small discs per frame.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_radar(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances (the return value of vis_beat_update() — render_vis
 * currently discards it, so capture it and pass it to the modes
 * that need it). Slots into the A-cycle after SYNTHWAVE as mode 14,
 * name "RADAR". Uses only names already in part_vis.c.
 */






/* P1 phosphor green: green with a touch of yellow. v 0..255. */
/* vis_invaders.c — INVADERS mode (v19 feed).
 * Space Invaders to the beat.
 *
 * Picture: the classic 5x11 formation (squid on top, crabs in the
 * middle, octopuses at the bottom), drawn as blocky pixel sprites
 * scaled 2x, one part hue per row. The formation STEPS on every
 * beat — sideways, and down a row + reversing when it hits the
 * edge, exactly like the arcade game. The invaders flash bright on
 * the beat and animate their legs (two frames, alternating per
 * beat). A player ship at the bottom sways with the bass and fires
 * a laser bolt every 4th beat; a hit flashes the invader white
 * with a small explosion.
 *
 * Basis: the cube library's pattern 18 (renderInvaders) — two
 * 6-voxel invaders stepping every 360 ms, reversing at the edges
 * and stepping one layer deeper (invaderDepth), with a red laser
 * voxel cycling up. This mode is the same march logic with the
 * BEAT as the step clock and a full 5x11 arcade formation instead
 * of two voxels. The invaders use the part hues (one per row)
 * rather than the cube's green: green would collide with RADAR's
 * monochrome phosphor green, and the part hues tie the formation
 * to the port's palette.
 *
 * Cost: 55 sprites x ~40 lit pixels x 2x2 stamps ≈ 9k pixel writes
 * per frame — cheap.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_invaders(float env, int beat)
 * beat is 1 on the frame the beat index advances (the return value
 * of vis_beat_update()). Slots into the A-cycle after RADAR as
 * mode 15, name "INVADERS". Uses only names already in part_vis.c.
 */







   /* formation left edge */
    /* formation top edge */

      /* leg animation frame, toggles per beat */


   /* -1 = no bolt in flight */

/* vis_maze.c — MAZE mode (v19 feed).
 * 3D Monster Maze (the ZX Spectrum classic), first-person.
 *
 * Picture: a raycast maze at low internal resolution — 160 columns
 * (one ray per column, 4 px wide each), FOV 60 deg, DDA through a
 * fixed 16x16 map. The viewer auto-walks forward (faster on the
 * beat); at a junction it picks a random open direction and turns
 * smoothly. Wall slices are shaded by distance in the firmware's
 * part hues (hue by cell, brightness falling with distance), so the
 * corridors read as coloured neon walls.
 *
 * The T-Rex: a monster silhouette stands at the end of the corridor
 * ahead (drawn as a filled polygon, scaled by its distance). It
 * stalks closer on every beat; when it is close (under ~1.5 cells)
 * it turns bright red and swells — the warning. If the player turns
 * away or the corridor changes, the Rex falls back to the far end
 * of the new corridor.
 *
 * Cost: 160 rays x DDA (a handful of steps each) + 160 slice rects
 * + one polygon fill — a few thousand operations per frame.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_maze(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after INVADERS as mode 16,
 * name "MAZE". Uses only names already in part_vis.c, plus
 * vis_polyfill (add it to part_vis.c with the mode, or draw the Rex
 * with the existing helpers).
 */

   /* player, cell units */
        /* heading, radians */
       /* target heading (turns smoothly) */
 /* Rex distance ahead, cells */

/* T-Rex silhouette, facing left, in a 100x100 box. Classic Monster
 * Maze Rex: big head with an open jaw, body, two legs, tail. */



/* vis_vectcube.c — VECTCUBE mode (v19 feed).
 * Cube pattern 01, Red Vector Cube, as a flat plasma projection.
 *
 * The cube library's renderRedVectorCube rotates a 3x3x3 wireframe
 * (rotateInverse over the 5x5x5 voxel grid, lighting the voxels
 * near the cube's edges) and tumbles it on three axes. This mode is
 * the same shape at 640x480: the 12 edges of a cube, sampled at 13
 * points each (156 balls), rotated on three axes and perspective-
 * projected. Each point is stamped as a plasma ball (vis_plasma.h),
 * so where the edges cross the balls merge into glowing tubes —
 * the wireframe reads as a flowing plasma cube, not a grid of dots.
 *
 * Beat: the rotation speeds up on the beat and the whole cube
 * breathes (its scale pulses with env) — the Pulse Cube (pattern
 * 24) idea folded in, so the cube is not just tumbling but
 * pounding. Each edge takes one part hue, so the tumbling cube
 * reads as a rainbow wireframe and overlapping balls of different
 * hues merge additively into new colours.
 *
 * Cost: 12 edges x 13 samples = 156 balls (large sprite near,
 * medium far) — ~150k additive operations per frame. See the README
 * cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_vectcube(float env)
 * env is the port's beat envelope. vis_plasma.h's helper must be
 * pasted into part_vis.c above the new modes (it uses only
 * fpx/frame640). Slots into the A-cycle after MAZE as mode 17,
 * name "VECTCUBE". Uses only names already in part_vis.c, plus
 * vis_pball_stamp().
 */


/* the 8 vertices, half-size 1 */

/* the 12 edges, as vertex pairs */


/* vis_helix.c — HELIX mode (v19 feed).
 * Cube pattern 15, DNA Helix, as a flat plasma projection.
 *
 * The cube library's renderDNAHelix draws two strands winding
 * around the vertical axis (phase = millis>>4; per layer z, angle
 * a = phase + z*50, one strand at (sin a, sin(a+64)), the other
 * opposite, aqua and magenta, with a dim rung at every even layer).
 * This mode is the same helix at 640x480: 50 levels, two strands
 * of plasma balls (cyan and magenta) winding around a tilted
 * vertical axis, with dim violet rungs, the whole helix slowly
 * winding. Where the strands cross in projection the balls merge
 * into a single glow — the plasma look.
 *
 * Beat: the helix's phase advances faster on the beat (the strands
 * wind faster when the kick lands) and the balls brighten with env.
 *
 * Cost: 50 levels x 2 strands + 25 rungs = 125 balls, the strands
 * stamped with the large sprite — ~140k additive operations per
 * frame, the most expensive of the eight. See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_helix(float env)
 * env is the port's beat envelope. vis_plasma.h's helper must be
 * pasted into part_vis.c above the new modes. Slots into the
 * A-cycle after VECTCUBE as mode 18, name "HELIX". Uses only names
 * already in part_vis.c, plus vis_pball_stamp().
 */


   /* radians, about the X axis */

/* vis_vortex.c — VORTEX mode (v19 feed).
 * Cube pattern 49, Black Hole Vortex, as a flat plasma projection.
 *
 * The cube library's renderBlackHoleVortex samples the 5x5x5
 * volume and lights the voxels on a spiral ribbon
 * (ribbon = sin(atan2(dy,dx) + t*1.2 + r*2.7 + dz*0.8)) — a
 * swirling accretion disc around a dark centre. This mode is the
 * same disc at 640x480: three spiral arms of plasma balls winding
 * into a dark centre, the whole disc rotating, each ball spiralling
 * slowly inward and respawning at the rim when it reaches the
 * centre. The balls merge into a glowing disc with a dark hole —
 * the plasma look. Colours heat up toward the centre (gold rim,
 * acid mid, magenta core).
 *
 * Beat: the disc's rotation and the inward spiral speed pulse with
 * env, and the rim flares (brightens) on the beat.
 *
 * Cost: 72 balls (large outer, medium mid, small inner) — ~60k
 * additive operations per frame. See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_vortex(float env)
 * env is the port's beat envelope. vis_plasma.h's helper must be
 * pasted into part_vis.c above the new modes. Slots into the
 * A-cycle after HELIX as mode 19, name "VORTEX". Uses only names
 * already in part_vis.c, plus vis_pball_stamp().
 */





/* vis_lissajous.c — LISSAJOUS mode (v19 feed).
 * Cube pattern 55, Lissajous Ripple, as a flat plasma projection.
 *
 * The cube library's renderLissajousRipple draws 20 samples of a
 * 3:2 Lissajous curve (x = 2 + 1.78 sin(3a), y = 2 + 1.78
 * sin(2a + 1.05), with a travelling ripple lifting z on the
 * crests), each sample in a hue that cycles along the curve. This
 * mode is the same curve at 640x480: 24 samples of the 3:2
 * Lissajous loop, tilted in 3D so it reads as a flowing ring, the
 * ripple lifting balls toward the viewer (bigger, brighter) on the
 * crests. The hue cycles along the curve (one part hue per sample
 * step), and where the curve crosses itself the balls merge into
 * one glow — the plasma look.
 *
 * Beat: the curve's phase advances faster on the beat and the
 * balls brighten with env.
 *
 * Cost: 48 balls stamped with the large sprite — ~53k additive
 * operations per frame. See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_lissajous(float env)
 * env is the port's beat envelope. vis_plasma.h's helper must be
 * pasted into part_vis.c above the new modes. Slots into the
 * A-cycle after VORTEX as mode 20, name "LISSAJOUS". Uses only
 * names already in part_vis.c, plus vis_pball_stamp().
 */


   /* radians, about the X axis */

/* vis_warp.c — WARP mode (v19 feed).
 * The signature MilkDrop feedback warp, hand-built (not projectM —
 * projectM is still gated on the EGL probe (not yet run)).
 *
 * Picture: a low-res 160x120 buffer holds the picture. Each frame
 * it is warped (zoom toward the centre + a slight rotation) and
 * fed back, so the picture flows and tunnels; the spectrum is
 * drawn into the buffer as coloured blobs (one per band, on a
 * slowly rotating ring), so the blobs stream outward into the
 * tunnel. The buffer is upscaled 4x to the screen (the same retro
 * upscale PLASMA uses). The warp reads as the classic MilkDrop
 * zoom/rotation tunnel: the picture never sits still, old content
 * flows out and fades, new content is born at the centre.
 *
 * Beat: the zoom grows with env (1.012 + level*0.02 + env*0.03,
 * so the tunnel rushes on the beat) and the rotation speeds up
 * with env (0.006 + env*0.018 rad/frame); the centre glows
 * brighter on the beat. The injection blobs' radius and
 * brightness follow their band level.
 *
 * Cost: one 160x120 fixed-point warp (19,200 px, 2x2 average +
 * decay) + 24 tiny injection discs + a 4x upscale. See the
 * README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_warp(float env)
 * env is the port's beat envelope. vis_warp.h's helpers must be
 * pasted into part_vis.c above the new modes. Slots into the
 * A-cycle after LISSAJOUS as mode 21, name "WARP". Uses only
 * names already in part_vis.c, plus vis_warp_step() /
 * vis_warp_inject() / vis_warp_upscale() / vis_warp_disc().
 */








/* vis_waveform.c — WAVEFORM mode (v19 feed).
 * The classic MilkDrop waveform shape, hand-built.
 *
 * Picture: the audio waveform drawn as a glowing closed ring —
 * 128 vertices, radius = base + waveform sample, with a star
 * modulation (3..8 lobes) that steps on the beat, so the ring
 * morphs from a circle into a star and back in time with the
 * music. The ring breathes with the beat envelope (base radius
 * 100 + env*28), rotates slowly (faster on the beat), and its
 * colours cycle around the ring by part hue (one hue step per
 * beat). A small pulsing disc beats at the centre — the heart
 * of the ring.
 *
 * The waveform comes from vis_wave[]/vis_wave_wr, read exactly
 * like the port's SCOPE does (the last 1280 samples, stride 10).
 * In the harness vis_wave[] is synthesised from vis_bar (see
 * vis_common.h); in the port it is the real PCM ring fed by
 * vis_feed() — the v19 builder wires nothing new.
 *
 * Distinct from SCOPE (a flat scrolling line across the page)
 * and VECTOR (a Lissajous/vector scope): this is a closed,
 * rotating, star-morphing ring in the part hues.
 *
 * Beat: the ring breathes and the rotation speeds up with env;
 * the lobes and the hue step change on the beat.
 *
 * Cost: 128 vertices (one vis_wave read + sin/cos each) + 128
 * glow discs + 128 short segments. See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_waveform(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the
 * beat index advances (the return value of vis_beat_update() —
 * render_vis currently discards it, so capture it and pass it
 * to the modes that need it). vis_ring.h's helper must be pasted
 * into part_vis.c above the new modes. Slots into the A-cycle
 * after WARP as mode 22, name "WAVEFORM". Uses only names
 * already in part_vis.c, plus vis_ring_draw().
 */





/* vis_milkdrop.c — MILKDROP mode (v19 feed).
 * The full MilkDrop preset feel in one mode, hand-built (not
 * projectM — projectM is still gated on the EGL probe (not yet run)).
 *
 * Picture: three layers at once —
 *   1. a warp background (the WARP feedback tunnel at 80x60,
 *      even softer than WARP's 160x120, upscaled 8x),
 *   2. the radial waveform ring on top of it (96 vertices, the
 *      same ring WAVEFORM draws, smaller and brighter),
 *   3. a rotating triangle (with an inner inverted triangle)
 *      spinning at the centre, stepping on the beat.
 * And the whole palette hue-cycles: the warp injection blobs
 * and the ring step one part hue every 4 frames, so the colours
 * drift around the wheel while the picture tunnels and spins.
 *
 * Distinct from WARP and WAVEFORM: WARP is the tunnel on its
 * own (no foreground, no shape); WAVEFORM is the ring on its
 * own on a black field (no warp background). MILKDROP is all of
 * it at once — a busy, layered preset — and it reads as a
 * different picture from either parent: a soft tunnelling
 * background with a crisp glowing ring and a spinning triangle
 * on top, the colours cycling.
 *
 * Beat: the warp zoom/rotation and the ring breathe with env;
 * the triangle steps on the beat (0.05 rad per beat on top of
 * its continuous spin); the hue cycles continuously.
 *
 * Cost: one 80x60 warp (4,800 px) + an 8x upscale + the ring
 * (96 vertices) + two triangles. See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_milkdrop(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the
 * beat index advances (the return value of vis_beat_update()).
 * vis_warp.h's and vis_ring.h's helpers must be pasted into
 * part_vis.c above the new modes. Slots into the A-cycle after
 * WAVEFORM as mode 23, name "MILKDROP". Uses only names already
 * in part_vis.c, plus vis_warp_step() / vis_warp_inject() /
 * vis_warp_upscale() / vis_ring_draw().
 */












/* vis_matrix.c — MATRIX mode (v19 feed).
 * The Matrix digital rain, in 3-D — and audio reactive, and
 * tumbling in time with the music (the 2026-12-03 directions
 * 07:32–07:34).
 *
 * Picture: 48 glyph streams live in a 3-D volume (x ±1.6,
 * y ±1.2, z ±1.2) and are projected onto the screen with a
 * perspective divide, so the rain has depth — streams near the
 * viewer are big, fast and bright; streams far away are small,
 * slow and dim; the whole thing reads as flying through the
 * rain. The depth (z) drives the glyph size, the fall speed and
 * the brightness. Each stream has a bright head and a fading
 * trail (the cube's four levels: head, 150, 72, 26, then
 * fainter).
 *
 * The entire field also tumbles around all three axes (pitch,
 * yaw, roll) — a slow continuous turn of the whole volume,
 * like the tumbling cube — and the tumble is in time with the
 * music: the rotation advances with the beat envelope and steps
 * on every beat, so the field turns in time rather than drifting
 * at a fixed rate. The rain still falls through the tumbling
 * volume (the streams fall in the field's own frame while the
 * field itself rotates), so the glyphs sweep around the screen
 * as the field turns.
 *
 * Audio reactive (the spectrum/level drives it in real time,
 * not just a beat pulse):
 *   - level (mean of vis_bar) -> fall speed (x0.45 quiet to
 *     x2.3 loud) and overall brightness;
 *   - each stream is bound to one spectrum band (stream % 24):
 *     the band's level is that stream's brightness, and a band
 *     below 0.12 leaves its stream dormant (faint, slow);
 *   - the beat flashes the heads and respawns a burst of
 *     streams, so a loud moment visibly thickens the rain.
 *
 * Basis: the cube library's pattern 09, Matrix Rain
 * (renderMatrixRain) — dense green 3-D streams in a 5x5x5
 * volume, a head per column stepping down (phase-gated), a
 * bright head with three green trail levels above it, the whole
 * frame faded each step. This mode is the same logic scaled up
 * to a real 3-D field: 48 streams (not 25 columns), each with
 * its own head, phase, speed and spectrum band, falling through
 * the volume and projected flat with a perspective divide.
 * The cube's streams fall in the cube's own frame; here they
 * fall in the field's frame while the field tumbles.
 *
 * Glyphs are simple blocks/dots, not the firmware font: the
 * cube's rain is voxel-based (no characters), hundreds of font
 * glyphs per frame would blow the budget, and at 3–14 px the
 * blocks read as glyphs anyway. Green, the classic Matrix
 * green, with the bright head + fading trail.
 *
 * Cost: 48 streams, one 3-axis rotation of the head point each
 * (the fall direction is rotated once per frame, shared) +
 * up to 8 projected glyphs per stream (~384 glyphs, small
 * rects). See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_matrix(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the
 * beat index advances (the return value of vis_beat_update()).
 * Slots into the A-cycle after MILKDROP as mode 24, name
 * "MATRIX". Uses only names already in part_vis.c (vis_bar[],
 * vis_level(), frect, r36s_vis_part_col() is not needed —
 * the greens are built here).
 */
#define VIS_MAT_STREAMS 48
#define VIS_MAT_MAXLEN 8
#define VIS_MAT_CAM 3.5f      /* camera distance from the field centre */
#define VIS_MAT_FOCAL 420.0f  /* perspective focal length, px — the field
                               * spans ~380 px wide at the camera plane */

struct vis_mat_stream {
    float x, y, z;      /* head position in the field */
    float speed;        /* world units per frame at level 1 */
    int band;           /* spectrum band 0..23 */
    int len;            /* trail length in glyphs, 4..8 */
};




/* Matrix green from a brightness 0..255 (pure green, a touch of
 * blue for depth). */
/* bright head: near-white green, the cube's (140,255,160). */
/* vis_conway.c — CONWAY mode (v19 feed).
 * Conway's Game of Life, audio reactive (the 2026-12-03 ask
 * 07:33: "maybe a conways?").
 *
 * Picture: a 2-D Life on an 80x60 grid, each cell an 8x8 block
 * on the 640x480 screen — gliders, blinkers and still lifes
 * evolving in the firmware's part hues, newborn cells bright
 * white, older cells dimming through the hue cycle as they age.
 *
 * 2-D, not the cube's 3-D: the classic B3/S23 patterns (gliders,
 * guns, blinkers) are 2-D and read best flat, the grid is cheap
 * (4,800 cells), and the cube's 3-D B5/S45 rule projected flat
 * would be an overlapping blur of three layers. The cube's
 * contribution is the idea and the discipline: pattern 19 runs
 * a self-playing automaton that reseeds itself when the board
 * dies out or goes stale (living < 4 or > 90, or generation
 * > 75) — this mode does the same, so it never goes dead on
 * screen. The grid wraps toroidally, so gliders never die at
 * the edges.
 *
 * Audio reactive: the audio seeds new cells and drives the
 * update rate and the colour —
 *   - the beat births a burst of cells (4 + level*36), placed
 *     in the columns whose spectrum band is loud (band -> x
 *     range), so a loud moment visibly reseeds the board;
 *   - every frame a few more cells drip in, more when loud
 *     (level*3 per frame);
 *   - the level drives the evolution rate (0.25 generations per
 *     frame quiet, ~1.5 loud) and the brightness (55% quiet to
 *     full loud).
 * Quiet moments let the Life settle into its own patterns;
 * loud moments stir it up again.
 *
 * Auto-reseed: if the live count drops below 24, or above
 * 4,200 (overcrowded), or the population is unchanged for 40
 * generations (a still life or an oscillator has taken over),
 * the board is reseeded with a random soup (~28% density) plus
 * two gliders — so the mode never goes dead or static.
 *
 * Cost: one generation is 4,800 cells x 8 neighbours (~38k
 * ops); the rate is at most ~1.5 generations per frame; drawing
 * is one 8x8 block per live cell (typically a few hundred).
 * See the README cost table.
 *
 * Port integration (v19 builder): function signature
 *   static void vis_render_conway(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the
 * beat index advances (the return value of vis_beat_update()).
 * Slots into the A-cycle after MATRIX as mode 25, name
 * "CONWAY". Uses only names already in part_vis.c (vis_bar[],
 * vis_level(), frect, r36s_vis_part_col()).
 */










/* --- v22: standalone HSV -> RGB565 (from vis22-prep/vis_common.h).
 * The v19 modes never needed it (they used r36s_vis_part_col);
 * the v22 scene modes use it for natural colours (sky gradients,
 * sun, sand, sea) that are not one of the six part hues. --- */
static uint16_t vis_hsv(int h, int sat, int v)
{
    h %= 360; if (h < 0) h += 360;
    if (sat < 0) sat = 0;
    if (sat > 255) sat = 255;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    int hi = h / 60, f = (h % 60) * 255 / 60;
    int p = v * (255 - sat) / 255;
    int q = v * (255 - sat * f / 255) / 255;
    int t = v * (255 - sat * (255 - f) / 255) / 255;
    int r, g, b;
    switch (hi) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* --- v22 scene modes (14): recognisable places, alive with the
 * music — prototyped standalone in vis22-prep/ (see its README),
 * then pasted in here verbatim except vis_sim_level -> the
 * port's vis_level(). Each scene has a horizon, a sky, ground,
 * and details that follow the beat envelope, the spectrum bands
 * (vis_bar[24]) and/or the mean level (vis_level()) — the mapping
 * is stated in each file's header. Slots 26..39 after CONWAY. --- */

/* vis_forest.c — FOREST mode (v22 feed).
 *
 * A dusk forest: a deep green-blue sky gradient with a pale moon
 * and a few stars, a dark forest floor, and three rows of pine
 * trees at different depths (far row small and bright, near row
 * large and dark). Fireflies drift over the floor and a low mist
 * hangs between the trunks.
 *
 * Music — what follows what:
 *   BEAT (env)    — the fireflies flash brighter just after the
 *                   beat and dim through it.
 *   SPECTRUM      — one tree per band (24 trees across the width);
 *                   each tree's height and brightness follow its
 *                   band, so the treeline dances with the music.
 *   LEVEL         — the mist brightness and the moon's glow follow
 *                   the mean level (vis_level()).
 *
 * Cost: the sky and floor are banded frect gradients (the whole
 * frame is painted once), the trees are 48 small polyfill
 * triangles, the fireflies are 32 small discs. No per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_forest(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */






/* v33 cast state: the chapter-scatter clock, the mist drift and
 * the falling leaf (LINE's member). */


   /* v36: increments per leaf — the escort binds to one */
/* vis_lake.c — LAKE mode (v22 feed).
 *
 * A sunset lake: an orange/pink sky gradient with a low sun,
 * dark mountain silhouettes on the far shore, and the lower half
 * as water carrying the sun's reflection column. Reeds frame the
 * near shore at both edges and a small sailboat drifts on the
 * right. Ripples ring across the water.
 *
 * Music — what follows what:
 *   BEAT (beat)   — a ripple ring spawns at the centre of the
 *                   water on the beat and expands and fades.
 *   SPECTRUM      — one ripple per band (24 small rings across
 *                   the water); each ring's radius and brightness
 *                   follow its band.
 *   LEVEL         — the sun's reflection shimmer brightness
 *                   follows the mean level (vis_level()).
 *
 * Cost: the sky and water are banded frect gradients (the whole
 * frame is painted once), the ripples are 28 thin circles, the
 * reflection is 24 short rects, the reeds/boat/mountains are a
 * handful of lines and polygons. No per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_lake(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */




/* v33 cast state: the boat's crossing, the dragonfly, the fish,
 * the bird flock. */






/* vis_sky.c — SKY mode (v22 feed).
 *
 * An open daytime sky: the whole frame is sky, a blue gradient
 * fading to a pale horizon, with a sun and rays at upper right,
 * drifting clouds, and birds crossing the picture.
 *
 * Music — what follows what:
 *   BEAT (env)    — the sun's rays extend and brighten just after
 *                   the beat and pull back through it.
 *   SPECTRUM      — one cloud per band (24 clouds); each cloud's
 *                   size and brightness follow its band.
 *   LEVEL         — cloud drift speed and bird activity follow
 *                   the mean level (vis_level()): quiet
 *                   moments drift slowly with few birds, loud
 *                   moments hurry the clouds and fill the sky
 *                   with birds.
 *
 * Cost: the sky is a banded frect gradient (the whole frame is
 * painted once), the clouds are 72 small discs, the sun is a disc
 * plus 12 ray lines, the birds are 16 short lines. No per-pixel
 * loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_sky(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */



/* v33 cast state: the flock's crossing + startle, the kite. */



/* v36 (SCENE STORIES): the passenger's ride + her cloud. */


/* vis_beach.c — BEACH mode (v22 feed).
 *
 * A bright beach: blue sky with a sun, a middle band of sea with
 * rolling waves, and warm yellow sand across the lower half.
 * Two palm trees lean over the sand, a striped umbrella stands
 * near the water's edge, and a beach ball rests on the sand.
 *
 * Music — what follows what:
 *   BEAT (beat)   — a wave crest rolls in on the beat, starting
 *                   at the far sea and running to the shoreline
 *                   before fading.
 *   SPECTRUM      — one wave per band (24 wave lines across the
 *                   sea); each wave's height and foam brightness
 *                   follow its band.
 *   LEVEL         — the sun glare brightness and the umbrella
 *                   stripe brightness follow the mean level
 *                   (vis_level()).
 *
 * Cost: sky, sea and sand are banded frect gradients (the whole
 * frame is painted once), the waves are ~2,600 short rects, the
 * palms/umbrella/ball are a few dozen lines and polygons. No
 * per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_beach(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
   /* 0 = no crest running */



/* v33 cast state: the ball's physics, the crab, the coconut,
 * the lingering crest flecks, the palms' sway. */




   /* 0 hanging, 1 falling, 2 resting */






/* vis_desert.c — DESERT mode (v22 feed).
 *
 * A hot desert: an orange/pink sky gradient with a big sun, flat
 * mesas on the horizon, and layered dunes in warm sand colours
 * rolling to the bottom of the frame. Saguaro cacti stand on the
 * mid dune, a camel silhouette crosses the near dune, and dust
 * drifts through the air.
 *
 * Music — what follows what:
 *   BEAT (env)    — the sun's halo pulses on the beat (radius and
 *                   brightness swell just after the beat).
 *   SPECTRUM      — one dune ridge per band: each of the 24 peaks
 *                   of the dune ridgelines follows its band, so
 *                   the dunes rise and fall with the music.
 *   LEVEL         — the sun brightness and the drifting
 *                   dust-particle speed follow the mean level
 *                   (vis_level()).
 *
 * Cost: the sky is a banded frect gradient, the three dune ridges
 * are three polyfill polygons, the mesas/cacti/camel are a few
 * polygons and rects, the dust is 28 tiny rects. No per-pixel
 * loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_desert(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */





/* v33 cast state: the flower openness (EVENTS), the camel's
 * crossing (KICK) and the dust devil (BASS). The camel's x and
 * walking flag are the unit tests' window into the scene. */


/* max2frames: the camel's x / walking flag and the chicken's
 * state / x stay declared — the v33 test probes below read them
 * (the unit tests' window); their writers were the DESERT and
 * FARM renderers, which the roster cut removed. */







/* v36 (SCENE STORIES): the meeting + the flower (see the renderer). */



/* vis_club.c — CLUB mode (v22 feed).
 * A nightclub interior.
 *
 * Picture: a dark room. A violet back wall with neon strips, a
 * ceiling with a truss, and a perspective dance-floor grid rushing
 * to a vanishing point at (320,300). A disco ball hangs top-centre
 * on a rod, its facets rotating and flashing. Speaker stacks stand
 * at both sides, their cones pulsing with the bass. Four dancing
 * silhouettes bounce on the floor under coloured glow pools.
 *
 * Music mapping:
 *   BEAT (env/beat) — the disco ball flashes (facet brightness
 *     follows env) and the laser sweep kicks (sweep speed and
 *     offset follow env); the strobe bar fires when env is high.
 *   SPECTRUM (vis_bar[24]) — one laser beam per band, fanning
 *     down from the disco ball: beam length and brightness follow
 *     its band (band i -> beam i, hue by part i%6).
 *   LEVEL (vis_level) — strobe intensity, dancer bounce
 *     height and floor-grid glow follow the level.
 *
 * Cost: ~24 laser lines, ~30 ball facets, 4 dancers, 2 speaker
 * stacks — all cheap primitives, no per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_club(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static float vis_club_spin;    /* disco-ball facet rotation */
static float vis_club_sweep;   /* laser sweep phase */
static int vis_club_frame;
/* v33 cast state: the speaker onset ring, the strobe cooldown
 * (the comfort gate) and the head-turn story's clock + offset. */
static float club_ring;
static int club_strobe_cool, club_head_turn, club_head_dx;
static int vis_club_lead_fig = -1;   /* the traced lead on stage (tests) */

/* one dancing silhouette: dark body, arms raised, on a glow pool */
static void vis_club_dancer(int x, int base_y, int yoff, int part)
{
    int y = base_y + yoff;
    uint16_t body = vis_hsv(270, 220, 70);
    uint16_t glow = r36s_vis_part_col(part, 35);
    vis_disc(x, base_y + 6, 18, glow);
    vis_disc(x + club_head_dx, y - 46, 9, body);        /* head (v33: turns to the stage) */
    {
        int bx[4] = { x - 12, x + 12, x + 8, x - 8 };   /* torso */
        int by[4] = { y - 36, y - 36, y - 8, y - 8 };
        vis_polyfill(bx, by, 4, body);
    }
    /* v33: the arms swing now — they were frozen mid-cheer. A
     * slow swing on the frame clock, phase-shifted per dancer. */
    {
        float sw = sinf(vis_club_frame * 0.23f + (float)part * 1.7f);
        vis_line(x - 10, y - 32, x - 22 + (int)(sw * 6.0f), y - 54 + (int)(sw * 3.0f), body);  /* arms up */
        vis_line(x + 10, y - 32, x + 22 - (int)(sw * 6.0f), y - 54 - (int)(sw * 3.0f), body);
    }
    vis_line(x - 5, y - 8, x - 12, y + 2, body);        /* legs */
    vis_line(x + 5, y - 8, x + 12, y + 2, body);
}

/* one speaker stack: 3 boxes. v33 cast: the cones belong to
 * BASS — their throw follows the BASS part's meter (they used to
 * ride spectrum bands 0/1), and a BASS onset throws an expanding
 * ring off the cone (club_ring, driven in vis_render_club). */
/* v34: the CLUB STAGE set — the traced stage geometry
 * (stage_geometry.h) drawn as line art under the living cast:
 * slab, deck, booth plinths, railings, stairs, at the fixed
 * CLUB_STG_* transform. Dim steel so the figures own the light. */
static void vis_club_set_draw_at(int x0, int top, float ss)
{
    int n = 0, i;
    const uint8_t *o = vis_club_set_outline(&n);
    uint16_t c = vis_hsv(265, 150, 62);
    if (!o || n < 3) return;
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        int ax = x0 + (int)(o[i * 2 + 1] * ss);
        int ay = top + (int)(o[i * 2 + 0] * ss);
        int bx = x0 + (int)(o[j * 2 + 1] * ss);
        int by = top + (int)(o[j * 2 + 0] * ss);
        vis_line(ax, ay, bx, by, c);
    }
    /* the deck edge itself, a touch brighter — the line the
     * podium dancers stand on (box x 22.5..236 at deck height;
     * 22.5 keeps the CLUB transform's +40 start exact) */
    vis_line(x0 + (int)(22.5f * ss), top + (int)(85.0f * ss),
             x0 + (int)(236.0f * ss), top + (int)(85.0f * ss),
             vis_hsv(265, 150, 95));
}

static void vis_club_set_draw(void)
{
    vis_club_set_draw_at(CLUB_STG_X0, CLUB_STG_TOP, CLUB_STG_SS);
}

/* ================================================================
 * max2: THE WHOLE STAGE AS ONE ACTOR (the designer's correction,
 * 2026-12-12: the club-stage GIF — stage, speakers, DJ, both
 * podium dancers — is ONE complete animated actor, not separate
 * pieces). The intact frames were re-traced from the banked
 * source (rotoscope/frames_stage) into stage_actor_frames.h:
 * one silhouette per frame, the whole stage in a single
 * polygon. CLUB and DANCEFLOOR draw it as the backdrop across
 * the top ~half of the screen; the separately traced company
 * performs on the floor below, as before. The old separated
 * pieces (stage_geometry set, vis_club_stage_fig tableau) stay
 * in the tree — GOOMSTAGE and the scene visits still use them —
 * but CLUB and DANCEFLOOR no longer compose the stage from
 * parts.
 * ================================================================ */
#include "stage_actor_frames.h"

static int stage_actor_frame;   /* the frame currently shown */
static int stage_actor_drawn;   /* draws since boot (probe) */
int vis_stage_frame_now(void) { return stage_actor_frame; }
int vis_stage_drawn(void) { return stage_actor_drawn; }

/* draw the whole stage at (x0, top), scaled by ss. The frame
 * advances with the beat while playing (~12 fps at 136 BPM:
 * the beat tick runs 24 per beat, so a new traced frame every
 * 4 ticks) and holds while stopped — the cast's own convention. */
static void vis_stage_actor_draw(int x0, int top, float ss,
                                 uint32_t tick, int playing)
{
    int fi = playing ? (int)((tick / 4u) % (uint32_t)STAGE_NFRAMES)
                     : stage_actor_frame;
    stage_actor_frame = fi;
    stage_actor_drawn++;
    const uint16_t (*pts)[2] = &stage_points_flat[stage_frame_off[fi]];
    int n = (int)(stage_frame_off[fi + 1] - stage_frame_off[fi]);
    if (n > STAGE_POINTS_MAX) n = STAGE_POINTS_MAX;
    static int px[STAGE_POINTS_MAX], py[STAGE_POINTS_MAX];
    for (int i = 0; i < n; i++) {
        px[i] = x0 + (int)((float)pts[i][0] * ss);
        py[i] = top + (int)((float)pts[i][1] * ss);
    }
    /* the mass in a stage-lit purple (the cast's SOLID body
     * hue, lifted in value so the stage reads as lit from
     * across the room — at the figures' value 30 the whole
     * stage went near-black against the room), the set's
     * steel for the edge */
    vis_polyfill(px, py, n, vis_hsv(268, 175, 64));
    for (int i = 0; i < n; i++)
        vis_line(px[i], py[i], px[(i + 1) % n], py[(i + 1) % n],
                 vis_hsv(265, 150, 62));
    /* the deck line, brighter — where the podiums stand */
    int dy = top + (int)((float)STAGE_DECK_Y * ss);
    vis_line(x0 + 4, dy, x0 + (int)((float)STAGE_BOX_W * ss) - 4, dy,
             vis_hsv(265, 150, 110));
}

/* the spotlight star twinkles the designer asked for: a handful of
 * hashed star positions over the stage, each lit for a few
 * frames in a long cycle — at most a couple alight at once,
 * small four-point stars. Subtle by construction. */
static void vis_stage_twinkles(int x0, int top, int w, int h, uint32_t frame)
{
    for (int i = 0; i < 7; i++) {
        uint32_t s = (uint32_t)(i + 1) * 2654435761u;
        int sx = x0 + (int)((s >> 9) % (uint32_t)(w > 8 ? w - 8 : 1)) + 4;
        int sy = top + (int)((s >> 21) % (uint32_t)(h > 8 ? h - 8 : 1)) + 4;
        uint32_t ph = (frame + (uint32_t)i * 41u) % 97u;
        if (ph > 6u) continue;
        uint16_t c = vis_hsv(45, 50, 210 - (int)ph * 26);
        frect(sx - 3, sy, 7, 1, c);
        frect(sx, sy - 3, 1, 7, c);
    }
}

static void vis_render_club(float env, int beat)
{
    float level = vis_level();
    int i;
    (void)beat;
    vis_cast_update();   /* v33: the cast's ears */
    vis_club_frame++;
    /* v33 cast: the disco ball belongs to EVENTS — its spin has
     * inertia, fed by the EVENTS level and kicked by its onsets;
     * the speakers' onset ring and the strobe gate tick here. */
    vis_club_spin += 0.03f + env * 0.08f + vc_l(VC_EVENTS) * 0.10f
                   + vc_o(VC_EVENTS) * 0.35f;
    vis_club_sweep += 0.05f + env * 0.12f;
    if (vc_o(VC_BASS) > 0.75f) club_ring = 1.0f;
    club_ring *= 0.93f;
    if (club_strobe_cool > 0) club_strobe_cool--;
    if (vc_hook_edge) club_head_turn = 64;   /* the story: heads turn */
    if (club_head_turn > 0) club_head_turn--;

    /* --- room: ceiling, back wall, floor --- */
    frect(0, 0, 640, 70, vis_hsv(270, 220, 16));
    frect(0, 64, 640, 6, vis_hsv(270, 200, 40));
    for (i = 0; i < 4; i++)
        frect(0, 70 + i * 58, 640, 58, vis_hsv(272, 210, 26 + i * 6));
    frect(0, 300, 640, 180, vis_hsv(265, 200, 22));
    /* neon strips on the wall/floor boundary */
    vis_line(0, 300, 640, 300, r36s_vis_part_col(2, 120 + (int)(level * 80)));
    vis_line(140, 80, 140, 292, r36s_vis_part_col(0, 90 + (int)(env * 100)));
    vis_line(500, 80, 500, 292, r36s_vis_part_col(4, 90 + (int)(env * 100)));
    /* perspective floor grid, vanishing point (320,300) */
    for (i = 0; i <= 6; i++) {
        int bx = 320 + (i - 3) * 130;
        vis_line(320, 300, bx, 480, vis_hsv(280, 200, 55 + (int)(level * 60)));
    }
    {
        static const int rows[] = { 308, 320, 336, 356, 382, 414, 452 };
        for (i = 0; i < 7; i++)
            vis_line(0, rows[i], 640, rows[i], vis_hsv(280, 200, 55 + (int)(level * 60)));
    }

    /* max2: THE WHOLE STAGE goes down as one actor — stage,
     * speakers, DJ and both podium dancers in a single traced
     * silhouette across the top half of the room (it replaces
     * the v34 composition of separated set + stacks + ball +
     * tableau, which was the error the designer corrected: the GIF is
     * one actor, not pieces). The room's floor, the company
     * line and the crowd below are untouched. */
    {
        uint32_t t = r36s_beat_tick();
        vis_stage_actor_draw(70, 8, 0.488f, t, ps_playing());
        vis_stage_twinkles(70, 8, 500, 190, vis_club_frame);
    }

    /* --- lasers: one beam per band, fanning down from above
     * the stage. Beam length and brightness follow the band;
     * the whole fan sweeps, kicking on the beat. (max2: the
     * fan's origin moved up to the rigging now the ball is
     * part of the stage actor.) --- */
    {
        float sweep = 0.25f * sinf(vis_club_sweep) + env * 0.15f;
        float al = vc_l(VC_ATMOS);   /* v33 cast: the lasers belong to ATMOS */
        for (i = 0; i < 24; i++) {
            float band = vis_bar[i];
            float a = -1.2f + (float)i * (2.4f / 23.0f) + sweep
                    + sinf(vis_club_frame * 0.05f + (float)i * 0.9f)
                      * (0.03f + 0.10f * al);   /* per-beam wander, wider as ATMOS breathes */
            float len = 140.0f + band * 280.0f + al * 50.0f;
            int ex = 320 + (int)(sinf(a) * len);
            int ey = 14 + (int)(cosf(a) * len);
            vis_line(320, 14, ex, ey,
                     r36s_vis_part_col(i % 6, 110 + (int)(band * 145)));
        }
    }

    /* --- strobe bar: fires when the beat and the level are high.
     * v33 comfort gate (the design's strobe rule): at most one
     * flash per ~2 beats — a 28-frame cooldown after each fire. --- */
    if (env > 0.7f && club_strobe_cool <= 0) {
        int v = (int)(env * level * 255.0f);
        frect(0, 0, 640, 3, vis_hsv(0, 0, v));
        vis_disc(60, 40, 7, vis_hsv(0, 0, v));
        vis_disc(580, 40, 7, vis_hsv(0, 0, v));
        club_strobe_cool = 28;
    }

    /* --- v33: THE COMPANY MOVES IN. The rotoscoped cast takes
     * up residence on its home stage: the lead rotates HER / HIM
     * / HER 2 phrase by phrase under a treatment that rotates
     * slower (a full pass of all five treatments every 15
     * phrases), and the other two hold the backing line upstage
     * at a beat's stagger — a chorus line, not a clone chorus
     * (the calc's toff staggers within the 2-beat loop, so the
     * delay is a beat, not a phrase — the machinery's grain).
     * Same instance machinery as the DANCER stage: vd_fig_loop +
     * vis_dancer_calc into vd_ix/vd_iy, vis_dancer_paint, and
     * the first instance of each figure becomes its vd_fig_x/y
     * primary. The primitive dancers move out to the edges as
     * the crowd (below). --- */
    {
        static const int club_figs[3] = { VDF_HER, VDF_HIM, VDF_HER2 };
        uint32_t tick = r36s_beat_tick();
        int phrase = (int)((tick / 24u) / 16u);
        int lead = club_figs[phrase % 3];
        int ctrt = (phrase / 3) % VDTRT_N;
        int playing = ps_playing();
        float bounce = env * 6.0f;
        uint16_t rim = r36s_vis_part_col(phrase % 6, 120 + (int)(env * 120.0f));
        vis_dancer_part = phrase % 6;
        if (ctrt == VDTRT_GOOM) vis_goom_step();
        /* max2: no separated tableau here any more — the DJ and
         * the podium dancers are inside the whole-stage actor
         * drawn above. (vis_club_v34_tableau itself stays: the
         * GOOMSTAGE mode still composes from it.) The
         * conversation's state machine decides whether the pair
         * has the floor this frame. */
        {
            int conv = vis_club_v34_conv_update(tick, playing, phrase);
            for (i = 0; i < 3; i++) {
                int fig = (i < 2) ? club_figs[(phrase + 1 + i) % 3] : lead;
                int trt = (i < 2) ? VDTRT_SOLID : ctrt;
                float cx = (i == 0) ? 216.0f : (i == 1) ? 424.0f : 320.0f;
                float S = (i < 2) ? 0.60f : 0.95f;
                float lift = (i < 2) ? 10.0f : -6.0f;
                uint32_t toff = (i < 2) ? (uint32_t)(12 * (i + 1)) : 0u;
                const uint8_t *data; int nfr, p;
                if (conv && i == 2) break;   /* the pair has the floor */
                vd_fig_loop(fig, phrase, &data, &nfr);
                vis_dancer_calc(i, data, nfr, tick, playing, cx, S, bounce, lift, toff);
                vis_dancer_paint(vd_ix[i], vd_iy[i], trt, env, rim, (int)cx);
                /* the story's rim flash: the hook just walked in */
                if (i == 2 && club_head_turn > 56)
                    vis_dancer_outline(vd_ix[i], vd_iy[i], DFR_POINTS, vis_hsv(0, 0, 255));
                /* each figure appears once here, so this instance is
                 * its primary (the probe/afterimage source) */
                for (p = 0; p < DFR_POINTS; p++) {
                    vd_fig_x[fig][p] = vd_ix[i][p];
                    vd_fig_y[fig][p] = vd_iy[i][p];
                }
                vd_fig_init[fig] = 1;
            }
            /* the pair, downstage centre, in front of the backing
             * line — and the crowd watches them (conv_draw holds
             * club_head_turn up for the crowd block below). */
            if (conv) vis_club_v34_conv_draw(env, bounce);
            /* probe hook for the unit tests: the lead on stage —
             * during the conversation, the pair leads */
            vis_club_lead_fig = conv ? VDF_PAIRM : lead;
        }
    }

    /* --- the crowd: the four primitives, out at the edges now,
     * bounce height follows the level (and the beat); while the
     * head-turn story runs their heads turn to the stage. --- */
    {
        static const int dx[4] = { 100, 152, 488, 540 };
        for (i = 0; i < 4; i++) {
            float ph = 0.5f + 0.5f * sinf(vis_club_frame * 0.22f + (float)i * 1.7f);
            int yoff = -(int)((level * 14.0f + env * 8.0f) * ph);
            club_head_dx = club_head_turn > 0 ? (dx[i] < 320 ? 3 : -3) : 0;
            vis_club_dancer(dx[i], 440, yoff, i % 6);
        }
        club_head_dx = 0;
    }
}
/* v33 test hook: which traced figure leads in CLUB (-1 = none yet) */
int vis_club_probe_lead(void) { return vis_club_lead_fig; }

/* vis_camp.c — CAMP mode (v22 feed).
 * A night campsite.
 *
 * Picture: a dark starry sky with a moon over dark grass (horizon
 * at y=280). Pine silhouettes frame both edges. A triangular tent
 * stands left of centre with warm light glowing from its door; a
 * campfire burns right of centre on a stone ring with crossed
 * logs; a tree stump sits in the foreground. Fireflies drift over
 * the grass.
 *
 * Music mapping:
 *   BEAT (env/beat) — the campfire flares on the beat: every
 *     flame tongue grows by env*22 px.
 *   SPECTRUM (vis_bar[24]) — one flame tongue per band (bands
 *     0..5 -> 6 tongues): flame height follows its band.
 *   LEVEL (vis_level) — firefly brightness, the tent-door
 *     glow and the fire's halo radius follow the level.
 *
 * Cost: 60 star dots, 6 flame tongues (2 triangles each), 10
 * fireflies, a handful of discs/polygons — all cheap primitives.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_camp(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static uint32_t vis_camp_seed = 90210u;




/* one pine silhouette: trunk + three stacked triangles */
/* v33 cast state: the sparks (PERC), the owl (EVENTS), the
 * mushroom's kick pulse (KICK), the log-shift flare. */




      /* v36: the owl's gaze is on the door / the dancer */
     /* v36: the watch beat's progress, ticks */

/* vis_farm.c — FARM mode (v22 feed).
 * A daytime farm.
 *
 * Picture: a blue sky with a sun and drifting clouds over a
 * horizon at y=250. Below it, green patchwork fields crossed by a
 * dirt road. A red barn with a white door and a grey silo stand
 * right; a windmill with four rotating blades stands left. A
 * fence runs across the middle ground, three sheep and a cow graze,
 * and hay bales sit in the foreground.
 *
 * Music mapping:
 *   BEAT (env/beat) — the windmill blades step (0.30 rad) on
 *     every beat, on top of their continuous spin.
 *   SPECTRUM (vis_bar[24]) — one fence post per band (band i ->
 *     post i, 24 posts): post height follows its band.
 *   LEVEL (vis_level) — sun brightness and windmill spin
 *     speed follow the level.
 *
 * Cost: fields/road/barn/windmill are a few rects and polygons,
 * 24 fence posts, 4 animals — all cheap primitives.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_farm(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
   /* windmill blade angle */

/* v33 cast state: the flock's startle clock (BASS), the
 * windmill's flywheel + creak (LINE), the chickens (PERC) and
 * the crossing story, the pig (ATMOS), the cow (KICK). The
 * story chicken's state/x are the unit tests' window in. */



enum { FCH_HOME, FCH_CROSS, FCH_DRINK, FCH_RETURN,
       FCH_STANDOFF, FCH_SCURRY };   /* v35: the Standoff (SCENE STORIES) */




/* v35 (SCENE STORIES — FARM: The Standoff): when the story
 * chicken meets the cow at the trough with KICK live, they hold
 * a standoff: the flock watches (heads up), the cow aims her
 * head, and the music decides — a strong KICK onset and the cow
 * wins (the chicken scurries back and drinks from the far edge,
 * head high); two quiet beats and the chicken wins (she drinks
 * dead centre while the cow turns away). PERC returning
 * dissolves it — the shipped crossing retakes her. */



/* v36: THE COMFORTER — the pig's waddle (see the flock block). */



/* one sheep: white wool body, dark head, legs. v33: the head
 * has two postures — down grazing (its graze loop's phase) or
 * up, alert (the flock startle). v36: the legs trot — when the
 * sheep is actually walking (its wander is carrying it), the
 * legs scissor with the walk phase; standing sheep keep the
 * shipped stance. */
/* v33 test hooks: the camel's crossing and the story chicken. */

  /* lit-window pattern, steps on beat */
/* v33 cast state: the antenna's kick flash (KICK), the car
 * (LINE), the faulty streetlight (ATMOS). */




/* v36: THE WINDOW ARGUMENT (see the window loop). */



/* vis_ocean.c — OCEAN mode (v22 feed).
 * The open sea.
 *
 * Picture: a blue sky with a sun and drifting clouds over a
 * horizon at y=150. The lower two-thirds is water in deepening
 * blue bands, crossed by 24 wave crests. A sailboat bobs
 * mid-frame; a whale's tail breaks the surface left of centre
 * and spouts on the beat; seagulls drift overhead; a lighthouse
 * on a distant rock sweeps its beam across the sky at the right.
 *
 * Music mapping:
 *   BEAT (env/beat) — the whale spouts on the beat: a spray of
 *     white droplets above the tail, height following env.
 *   SPECTRUM (vis_bar[24]) — one wave per band (band i -> wave
 *     row i): wave height (amplitude) and brightness follow its
 *     band.
 *   LEVEL (vis_level) — sun glitter on the water and the
 *     sailboat's bobbing follow the level.
 *
 * Cost: 24 wave polylines (~32 short segments each), a few
 * dozen discs/lines for the boat, whale, gulls and lighthouse —
 * all cheap primitives, no per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_ocean(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */

/* sine lookup, sin(2*pi*k/256)*1024 — the wave loop reads the
 * table instead of calling sinf 792 times a frame (qemu's
 * softfloat sinf is the expensive part of this mode). Hardcoded
 * integers, so the waves are bit-identical on x86 and aarch64. */


/* v33 cast state: the whale's dive cycle (BASS), the boat's
 * drift (LINE), the gulls' scatter and dive (PERC). */
enum { WH_SURFACE, WH_DIVE, WH_UNDER, WH_RISE };


   /* v36: THE ESCORT (see the gull block) */


/* vis_mountains.c — MOUNTAINS mode (v22 feed).
 * A mountain valley at midday.
 *
 * Picture (full frame, horizon ridges at y ~300-395):
 *   - sky: a clear blue-to-pale-lavender gradient with a warm sun
 *     (top right) and drifting white clouds;
 *   - three layered mountain ridges in depth (far = pale lavender,
 *     mid = violet, near = dark indigo), each ridge an 8-peak
 *     ridgeline drawn as filled quads down to its base;
 *   - snow-capped peaks on the far and mid ridges (white caps on
 *     the tallest peaks);
 *   - a dark green meadow strip below the near ridge, then a
 *     valley lake at the bottom with drifting shimmer streaks;
 *   - pine trees on the lower slopes of the near ridge;
 *   - an eagle soaring across the sky.
 *
 * Music:
 *   (a) BEAT — the snowcaps glint on the beat (cap brightness
 *       190 + env*65, plus a bright sparkle disc on the tallest
 *       peak while env is high);
 *   (b) SPECTRUM — one peak per band: 24 peaks (8 per ridge x 3
 *       ridges), each peak's height follows its own spectrum band;
 *   (c) LEVEL — the cloud drift speed and the eagle's soar height
 *       follow the level (clouds drift faster and the eagle flies
 *       higher when loud).
 *
 * Cost: a 300-row sky gradient (~190k px), three 8-peak ridges
 * (24 quads), a lake + meadow, ~10 pines, 4 clouds, one eagle —
 * a few hundred thousand pixel writes, no per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_mountains(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static uint32_t vis_mountains_seed = 4242u;
static uint32_t vis_mountains_rand(void)
{
    vis_mountains_seed = vis_mountains_seed * 1664525u + 1013904223u;
    return vis_mountains_seed >> 8;
}






/* peak tables, recomputed each frame from the spectrum bands */





/* pine positions along the near ridge (x only; y from the ridge) */


/* near-ridge surface height at x (linear interp between peaks) */
/* v33 cast state: the eagle's climb (LINE), the falling cone
 * (BASS), the avalanche (EVENTS), the lake fish (KICK). */




/* v36 (SCENE STORIES): THE HELD BREATH's clock + arm phrase. */


/* vis_space.c — SPACE mode (v22 feed).
 * Deep space.
 *
 * Picture (full frame, near-black field):
 *   - a black field with twinkling stars: 24 star clusters plus a
 *     scatter of faint background stars;
 *   - a large ringed planet, lower left, banded in orange / violet /
 *     blue with a tilted gold ring (back half behind the planet,
 *     front half in front);
 *   - a small cratered moon, top right;
 *   - a coloured nebula cloud (overlapping magenta / violet / cyan
 *     discs), lower right;
 *   - a little rocket flying diagonally up to the right, its flame
 *     flickering with the beat.
 *
 * Music:
 *   (a) BEAT — a shooting star streaks across the sky on the beat
 *       (spawns on the beat, lives ~12 frames, bright head with a
 *       fading trail);
 *   (b) SPECTRUM — one star cluster per band: each cluster's star
 *       brightness follows its own spectrum band (24 clusters);
 *   (c) LEVEL — the planet's ring glow and the nebula brightness
 *       follow the level (ring v 90..255, nebula v 30..120).
 *
 * Cost: one full-frame fill (~307k px), ~160 star discs, the
 * planet's ~128 band rows, a 2x32-segment ring ellipse, a few
 * nebula discs and the rocket — no per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_space(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static uint32_t vis_space_seed = 9001u;
static uint32_t vis_space_rand(void)
{
    vis_space_seed = vis_space_seed * 1664525u + 1013904223u;
    return vis_space_seed >> 8;
}


/* 24 star clusters, one per spectrum band */



/* faint background stars */

/* rocket flight */

/* v36 (SCENE STORIES): the rendezvous / orbit shared state —
 * her centroid (published by her block each frame, read by the
 * rocket's the next), and the two beats' flags. */


/* shooting star state */





/* one half of the tilted ring ellipse (a0..a1 radians); the back
 * half (sin < 0, above the planet centre) is drawn before the
 * planet, the front half after it. */
/* v33 cast state: the planet's band drift (BASS) and storm
 * spot (EVENTS), the satellite's pass (PERC). */

/* vis_rain.c — RAIN mode (v22 feed).
 * A rainy street at night.
 *
 * Picture (full frame, horizon at y 300):
 *   - sky: a dark grey storm gradient with slow dark cloud blobs
 *     and a distant building skyline along the horizon (a few lit
 *     windows);
 *   - ground: wet pavement, darker toward the viewer, with three
 *     flat puddles that catch the light;
 *   - a streetlight at the left: pole, lamp head, a warm glow disc
 *     and a light cone down to the pavement, plus its reflection
 *     shimmering in the puddle below;
 *   - falling rain: slanted streaks in 24 columns across the
 *     frame, each column's density and speed following its band;
 *   - splashes: expanding rings in the puddles;
 *   - lightning: a jagged bolt from a cloud to the ground, with
 *     the whole sky brightening while it flashes.
 *
 * Music:
 *   (a) BEAT — lightning flashes on the beat: the sky brightens
 *       for ~4 frames after every beat, and every third beat
 *       throws a jagged bolt;
 *   (b) SPECTRUM — one rain column per band: column density
 *       (2 + band*6 streaks) and fall speed (10 + band*9 px/frame)
 *       follow its band;
 *   (c) LEVEL — splash size (max radius 3 + level*7) and the
 *       streetlight reflection brightness (v 90 + level*165)
 *       follow the level.
 *
 * Cost: two full-frame gradients (~307k px), 24 rain columns of
 * a few short lines each, a handful of discs/ellipses and up to
 * 16 splash rings — no per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_rain(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static uint32_t vis_rain_seed = 31337u;
static int vis_rain_frame;

/* drifting storm clouds */



/* skyline buildings: x, width, height above the horizon */

/* lit windows: building index, offset x, offset y (from horizon) */

/* puddles: centre x, centre y, radius x, radius y */

/* splashes: expanding rings in the puddles */




/* lightning */
      /* frames left of the sky brightening */
     /* beats since start (bolt every 3rd) */



/* flat ellipse (a puddle, a cloud) via per-row spans */
/* v36: a splash at a chosen spot (the flooded stretch's rings,
 * the rain dancer's answering rings). */
/* v36 (SCENE STORIES): the blackout's clock + the flooded
 * stretch's flag (see vis_render_rain). */


/* v33 cast state: the lamp drip (KICK) and the distant car
 * (LINE). */




/* vis_sunset.c — SUNSET mode (v22 feed).
 * Sunset over hills.
 *
 * Picture (full frame, horizon at y ~300):
 *   - the whole sky is a sunset gradient: deep purple at the top,
 *     through pink to bright orange at the horizon;
 *   - a big low sun on the horizon with rays, half-sunk behind
 *     the hills;
 *   - clouds lit from below: warm orange bellies with purple
 *     undersides, drifting slowly;
 *   - two dark silhouette hill ridges across the bottom, a lone
 *     tree on the near hill, and birds flying across the sky.
 *
 * Music:
 *   (a) BEAT — the sun pulses on the beat: its rays extend
 *       (R + 16 + env*30) and brighten (v 200 + env*55);
 *   (b) SPECTRUM — one cloud per band: each cloud's glow
 *       (v 80 + band*175) and width follow its own spectrum band
 *       (24 clouds);
 *   (c) LEVEL — the sun's size/glow (R 50 + level*16, glow v
 *       170 + level*60) and bird activity (2 + level*8 birds
 *       visible, flying faster when loud) follow the level.
 *
 * Cost: a 300-row sky gradient plus a dark ground fill (~307k px),
 * 24 clouds (two flat ellipses each), two 8-peak silhouette
 * ridges, the sun's discs + 12 rays, one tree and up to 10 birds
 * — no per-pixel loops.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_sunset(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static uint32_t vis_sunset_seed = 777u;
static uint32_t vis_sunset_rand(void)
{
    vis_sunset_seed = vis_sunset_seed * 1664525u + 1013904223u;
    return vis_sunset_seed >> 8;
}

static int vis_sunset_frame;

/* clouds: one per band */



/* hill peaks (fixed tables) */


/* birds */





/* flat ellipse via per-row spans */
/* near-hill surface height at x (linear interp between peaks) */
/* v33 cast state: the sun's long arc (ATMOS), the perched
 * bird (PERC's tree), the cottage window (KICK). */

   /* 0 gone, 1 perched, 2 flying off */


/* vis_dancer.c — DANCER mode (vis1 prototype).
 * A dancing silhouette in the State of the Art spirit.
 *
 * Picture (full frame): a dark stage — a deep indigo gradient, a
 * halo of part-hue light behind the figure with two concentric
 * rings (the SOTA backdrop nod), a floor line at y=434 with a
 * glow pool under the dancer, and 24 stage lights along the
 * floor's front edge, one per spectrum band.
 *
 * v2 (rotoscope): the LEAD figure is a real dancer, traced from
 * filmed footage the way Spaceballs made the original — outlines
 * stored as 64-point polygons (dancer_frames.h, see
 * vis-dancer-prep/rotoscope/SOURCES.md), played back beat-locked
 * (one loop per 2 beats, loops alternate per phrase) and MORPHED
 * point-for-point between stored frames. A TREATMENT system
 * re-skins her per phrase, SOTA-section-style: SOLID (dark body,
 * part-hue rim), INVERT (bright body, dark rim), MOIRE (animated
 * interference plasma clipped inside the silhouette), OUTLINE
 * (rim only). GLITCH is punctuation, not a treatment: slice /
 * ghost displacement fired on treatment cuts, chapter changes,
 * fills and energy peaks; a treatment cut also leaves an
 * AFTERIMAGE — the outgoing outline fades over ~8 frames.
 * v29e adds two more layers over the lead: RGB SPLIT (the edge
 * in two hue channels, offset driven by the bass bands) and
 * DATAMOSH SMEAR (a fast move snapshots the outline; stretched
 * copies drag behind the figure for a few frames).
 * v31: the lead becomes a COMPANY — the cast system below (HER,
 * HER 2, HIM, the guest, and the rare moon guest) rotates solos,
 * duets, an ensemble and chorus/zoom events through the same
 * treatment language; the v29e layers ride the lead instance.
 *
 * The v1 procedural figure is not deleted: demoted to a BACKING
 * dancer — the same segmented silhouette (head, torso, upper and
 * lower arms, upper and lower legs, filled polygon limbs via
 * vis_dancer_seg), drawn smaller, dimmer, stage-left, running the
 * pose scheduler a phrase behind the lead. Its joint angles are
 * computed each frame from a pose table, eased toward the target
 * so pose changes morph, plus procedural overlays (bounce, sway,
 * arm swing, step) on the beat phase.
 *
 * Music — what follows what:
 *   BEAT (env + tick phase) — the body drops on the beat (env),
 *     the feet step alternately (lift peaks mid-beat), the head
 *     nods, the halo swells.
 *   SPECTRUM — bass (bands 0..3) arms the fill jump; hats
 *     (bands 19..23) shimmer the elbows at double time; the 24
 *     stage lights ARE the bands.
 *   LEVEL (smoothed) — the energy: scales the bounce, the swing
 *     and which poses the scheduler may pick. Quiet = a sway,
 *     loud = points, struts and jumps.
 *   PHRASE (every 4 bars, from the beat count) — a new pose is
 *     picked; the rim colour's part advances.
 *   CHAPTER (au.cur, via r36s_expect) — a spin (the figure's
 *     x-squash sweeps through zero and lands mirrored) and a
 *     fresh pose.
 *
 * Cost: the gradient and floor are banded frects (the whole
 * frame painted once, like every scene), the halo is two discs,
 * the figure is ~24 small polyfills (rim + main passes) — no
 * per-pixel loops, no low-res buffer needed.
 *
 * Port integration (vis1 builder): function signature
 *   static void vis_render_dancer(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the
 * beat index advances. Slots into the A-cycle after SUNSET.
 * Uses only names already in part_vis.c.
 */
struct vis_dpose {
    float lean;        /* torso tilt in the screen plane, deg */
    float pelvis;      /* pelvis roll, deg */
    float head;        /* head tilt against the torso, deg */
    float sh_l, el_l;  /* left shoulder (0 = down, 170 = up), elbow bend */
    float sh_r, el_r;
    float hip_l, knee_l;
    float hip_r, knee_r;
    float crouch;      /* 0..1: root drop + knee bend bias */
};
enum { VDP_GROOVE, VDP_ARMS_UP, VDP_POINT_R, VDP_POINT_L,
       VDP_LEAN_L, VDP_LEAN_R, VDP_CROUCH, VDP_STRUT, VDP_NPOSES };
static const struct vis_dpose vis_dposes[VDP_NPOSES] = {
    /* lean pelvis head  sh_l el_l  sh_r el_r  hip_l knee_l hip_r knee_r crouch */
    {   3,   0,   -3,    22,  18,    22,  18,    9,   10,    9,   10,   0.12f },  /* GROOVE */
    {  -2,   0,   -6,   158,  18,   166,  26,   13,    8,   13,    8,   0.04f },  /* ARMS_UP */
    {   7,   3,    7,    28,  92,    96,   4,   12,   10,    8,   14,   0.10f },  /* POINT_R */
    {  -7,  -3,   -7,    96,   4,    28,  92,    8,   14,   12,   10,   0.10f },  /* POINT_L */
    { -13,  -5,    5,    58,  26,    18,  64,   17,    9,    6,   15,   0.18f },  /* LEAN_L */
    {  13,   5,   -5,    18,  64,    58,  26,    6,   15,   17,    9,   0.18f },  /* LEAN_R */
    {   9,   0,   -8,    42,  38,    42,  38,   15,   20,   15,   20,   0.72f },  /* CROUCH */
    {  -5,   4,    4,   118,  34,    32,  78,   20,    6,    7,   22,   0.08f },  /* STRUT */
};
#define VIS_DANCER_FLOOR 434
static struct vis_dpose vis_dancer_cur, vis_dancer_tgt;
static int vis_dancer_pose = VDP_GROOVE;
static int vis_dancer_frame;
static int vis_dancer_init;
static int vis_dancer_last_bar = -1;
static int vis_dancer_last_chapter = -1;
/* vis_dancer_part (the rim colour's part) is declared with the
 * shared cast block above the scenes — CLUB sets it too. */
static float vis_dancer_energy;      /* smoothed level, 0..1 */
static float vis_dancer_spin = -1.0f;   /* 0..1 while a spin runs, else -1 */
static float vis_dancer_face = 1.0f;    /* +1 / -1: the resting x-squash */
static float vis_dancer_jump = -1.0f;   /* 0..1 while a jump runs, else -1 */
static int vis_dancer_jump_pending;
static uint32_t vis_dancer_seed = 2718u;
static uint32_t vis_dancer_rand(void)
{
    vis_dancer_seed = vis_dancer_seed * 1664525u + 1013904223u;
    return vis_dancer_seed >> 8;
}
static void vis_dancer_ease(struct vis_dpose *cur, const struct vis_dpose *tgt, float k)
{
    cur->lean   += (tgt->lean   - cur->lean)   * k;
    cur->pelvis += (tgt->pelvis - cur->pelvis) * k;
    cur->head   += (tgt->head   - cur->head)   * k;
    cur->sh_l   += (tgt->sh_l   - cur->sh_l)   * k;
    cur->el_l   += (tgt->el_l   - cur->el_l)   * k;
    cur->sh_r   += (tgt->sh_r   - cur->sh_r)   * k;
    cur->el_r   += (tgt->el_r   - cur->el_r)   * k;
    cur->hip_l  += (tgt->hip_l  - cur->hip_l)  * k;
    cur->knee_l += (tgt->knee_l - cur->knee_l) * k;
    cur->hip_r  += (tgt->hip_r  - cur->hip_r)  * k;
    cur->knee_r += (tgt->knee_r - cur->knee_r) * k;
    cur->crouch += (tgt->crouch - cur->crouch) * k;
}
/* the backing dancer's pending pose: picked a phrase ahead and
 * applied at the next phrase boundary, so it dances a phrase
 * behind the lead. */
static struct vis_dpose vis_dancer_back_pending;
/* pick the backing dancer's next pose: the energy gates the
 * repertoire, and the current pose is never repeated straight away. */
static void vis_dancer_pick(void)
{
    static const int calm[] = { VDP_GROOVE, VDP_LEAN_L, VDP_LEAN_R, VDP_CROUCH };
    static const int mid[]  = { VDP_GROOVE, VDP_LEAN_L, VDP_LEAN_R, VDP_CROUCH,
                                VDP_POINT_L, VDP_POINT_R, VDP_STRUT };
    static const int full[] = { VDP_GROOVE, VDP_LEAN_L, VDP_LEAN_R, VDP_CROUCH,
                                VDP_POINT_L, VDP_POINT_R, VDP_STRUT, VDP_ARMS_UP };
    const int *set = calm;
    int n = 4;
    if (vis_dancer_energy > 0.52f) { set = full; n = 8; }
    else if (vis_dancer_energy > 0.30f) { set = mid; n = 7; }
    int pick = set[vis_dancer_rand() % (unsigned)n];
    if (pick == vis_dancer_pose) pick = set[(vis_dancer_rand() + 1u) % (unsigned)n];
    if (pick == vis_dancer_pose) pick = VDP_GROOVE;
    vis_dancer_pose = pick;
    vis_dancer_back_pending = vis_dposes[pick];
}
/* one limb segment as a tapered filled quad (w0/w1 = full widths) */
static void vis_dancer_seg(int x0, int y0, int x1, int y1, int w0, int w1, uint16_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int len = (int)sqrtf((float)(dx * dx + dy * dy));
    if (len < 1) len = 1;
    int pxn = -dy * 64 / len, pyn = dx * 64 / len;   /* unit perpendicular x64 */
    int ax[4], ay[4];
    ax[0] = x0 + pxn * w0 / 128; ay[0] = y0 + pyn * w0 / 128;
    ax[1] = x0 - pxn * w0 / 128; ay[1] = y0 - pyn * w0 / 128;
    ax[2] = x1 - pxn * w1 / 128; ay[2] = y1 - pyn * w1 / 128;
    ax[3] = x1 + pxn * w1 / 128; ay[3] = y1 + pyn * w1 / 128;
    vis_polyfill(ax, ay, 4, c);
}
/* limb widths scale (the backing dancer is drawn at 0.62) */
static float vis_dancer_wscale = 1.0f;
/* the whole figure in one colour (two passes: rim, then body) */
static void vis_dancer_draw(const int *jx, const int *jy, uint16_t c)
{
    enum { HC, NK, HD, SL, EL, WL, SR, ER, WR, PL, KL, AL, PR, KR, AR };
    float w = vis_dancer_wscale;
    vis_dancer_seg(jx[PL], jy[PL], jx[PR], jy[PR], (int)(17 * w), (int)(17 * w), c);  /* pelvis */
    vis_dancer_seg(jx[HC], jy[HC], jx[NK], jy[NK], (int)(34 * w), (int)(29 * w), c);  /* torso */
    vis_dancer_seg(jx[NK], jy[NK], jx[HD], jy[HD], (int)(10 * w), (int)(10 * w), c);  /* neck */
    vis_disc(jx[HD], jy[HD], (int)(15 * w), c);                                      /* head */
    vis_dancer_seg(jx[SL], jy[SL], jx[EL], jy[EL], (int)(11 * w), (int)(9 * w), c);   /* arm L */
    vis_dancer_seg(jx[EL], jy[EL], jx[WL], jy[WL], (int)(9 * w), (int)(7 * w), c);
    vis_dancer_seg(jx[SR], jy[SR], jx[ER], jy[ER], (int)(11 * w), (int)(9 * w), c);   /* arm R */
    vis_dancer_seg(jx[ER], jy[ER], jx[WR], jy[WR], (int)(9 * w), (int)(7 * w), c);
    vis_dancer_seg(jx[PL], jy[PL], jx[KL], jy[KL], (int)(15 * w), (int)(12 * w), c);  /* leg L */
    vis_dancer_seg(jx[KL], jy[KL], jx[AL], jy[AL], (int)(12 * w), (int)(8 * w), c);
    vis_dancer_seg(jx[PR], jy[PR], jx[KR], jy[KR], (int)(15 * w), (int)(12 * w), c);  /* leg R */
    vis_dancer_seg(jx[KR], jy[KR], jx[AR], jy[AR], (int)(12 * w), (int)(8 * w), c);
}

/* ================================================================
 * The lead figure: a real rotoscoped dancer (dancer_frames.h —
 * traced from filmed footage, see vis-dancer-prep/rotoscope/).
 * Playback is beat-locked: one stored loop per 2 beats, loops
 * alternate per phrase (4 bars), and consecutive stored frames
 * are morphed point-for-point (every frame shares the 64-point
 * arc-length parameterisation — the original demo's tween trick,
 * resampled to a common parameterisation exactly as theirs was).
 *
 * TREATMENTS re-skin her per phrase, the way the 1992 demo kept
 * re-skinning its dancer section by section:
 *   SOLID   — dark body, part-hue rim offset up-left.
 *   INVERT  — the negative: bright part-hue body, dark rim.
 *   MOIRE   — animated interference plasma clipped INSIDE the
 *             silhouette (she becomes a window onto pattern),
 *             computed on 2x2 blocks like GOOM's economy, with
 *             the rim drawn over the top.
 *   OUTLINE — the figure reduced to its edge only.
 * GLITCH is punctuation over any treatment: slice displacement
 * (MOIRE) or ghost outlines + tear bars (the fills), fired on
 * treatment cuts, chapter changes, fills and energy peaks for
 * ~3 frames. A treatment cut also snapshots the outgoing outline
 * as an AFTERIMAGE that fades over ~8 frames.
 *
 * THE CAST (v31, ported from the vis2 prototype; grown in v34
 * and v36): HER is joined by traced guests — HER 2
 * (dancer2_frames.h), HIM (male_frames.h) and, in the guest
 * slot, BEAVIS (beavis_frames.h) — and by the v34 silhouette
 * films (the DUET and PAIR couples, SOLO-F, the podium pair
 * and the DJ). All figures share the
 * 64-point / 208x256-box format, so one calc/paint path stages
 * any of them. Phrases rotate on a 15-phrase cycle (~106 s at
 * 136 BPM; the slot map lives at vis_dancer_stage below):
 * solos and duets are the staple; slots 8 and 9 are EVENTS, the
 * minority by design — the ENSEMBLE (the company together at
 * differing scales, each figure carrying a DIFFERENT
 * treatment, with glitch tears swapping treatments and scales
 * mid-phrase) and, alternating by cycle, a clone CHORUS of HER
 * or a ZOOM solo (scale grows across the phrase and snaps back
 * on the cut; every figure also breathes gently with the level
 * envelope); slot 14 is THE STAGE (v36). The v1 stick figure
 * backs HER's solos only (slot 0). The MOON GUEST
 * (moon_frames.h) is rarer still: once in four cycles it takes
 * the guest slot instead of the regular guest — OUTLINE
 * treatment only, never named on screen, an occasional treat
 * rather than a cast member.
 *
 * COPYRIGHT: the guest outlines are personal-preview material
 * (see the headers and rotoscope/SOURCES.md) — Beavis is
 * MTV/Paramount copyright; HER 2, HIM and the moon guest are
 * unverified-provenance GIF traces. This is a personal build:
 * none of the guests ship in a public release.
 * ================================================================ */
/* v32: dancer_frames.h is included early in host.c now — the
 * tiny play-indicator dancer (assemble_host.py's v20 block)
 * needs HER points before this file. The other cast headers
 * stay here. */
#include "dancer2_frames.h"
#include "male_frames.h"
#include "beavis_frames.h"
#include "moon_frames.h"
/* v34: the new blood — the four silhouette sources traced
 * 2026-12-09 (rotoscope/DUET-SOURCE.md): the duet pair, the
 * conversation pair (+ their one-shot conversation data), the
 * soloist, and the CLUB stage company (DJ, podium dancers, the
 * stage set itself). All supplied for this build, origin
 * unstated — personal-preview family; none of them ship
 * publicly. */
#include "duet_l_frames.h"
#include "duet_r_frames.h"
#include "pair_m_frames.h"
#include "pair_f_frames.h"
#include "pair_conv_frames.h"
#include "solo_f_frames.h"
#include "dj_frames.h"
#include "podium_l_frames.h"
#include "podium_r_frames.h"
#include "stage_geometry.h"
/* VIS rollout (2026-12-17): traced from generated video, licence-clean */
#include "moonwalk_frames.h"
#include "robot_frames.h"
#include "break_frames.h"
/* WF11 (2026-12-18): four more, traced the same way from video
 * generated for this build (wf11-work/trace_wf11.py) */
#include "shuffle_frames.h"
#include "cybergoth_frames.h"
#include "zombie_frames.h"
#include "frobot_frames.h"
#include "cat_frames_left.h"
#include "cat_frames_right.h"
/* the treatment + cast enums, the per-figure stage state and the
 * instance buffers are declared with the v33 cast block above the
 * scenes (CLUB's resident company and SPACE's cameo use them);
 * vis_dancer_trt itself stays here with the DANCER mode. */
static int vis_dancer_trt = VDTRT_SOLID;
/* v29e: two more glitch layers over the lead figure — in v31
 * they ride the stage's lead instance (the first figure staged
 * each frame: HER in her solos, exactly as v29e shipped).
 * RGB SPLIT — the silhouette's edge drawn twice more, offset
 * left/right into two hue channels; the offset follows the bass
 * bands, so a heavy low end tears the edge wide and a quiet
 * passage closes it to nothing. vis_dancer_rgb_dx keeps the
 * last offset (the tests read it).
 * DATAMOSH SMEAR — when the figure's centroid travels fast
 * (a kick, a turn), the current outline is snapshotted; for the
 * next few frames, stretched copies of it drag behind the
 * figure toward its new position, fading — the datamosh drag.
 * vis_dancer_smear_update does the bookkeeping once per drawn
 * frame; the draw happens in vis_dancer_stage, around the lead
 * instance's paint. */
static int vis_dancer_rgb_dx;
static int vis_dancer_smear_x[DFR_POINTS], vis_dancer_smear_y[DFR_POINTS];
static int vis_dancer_smear_age;                 /* frames left; 0 = inactive */
static int vis_dancer_smear_cx, vis_dancer_smear_cy;   /* the snapshot's centroid */
static int vis_dancer_cur_cx, vis_dancer_cur_cy;       /* this frame's centroid */
static int vis_dancer_prev_cx = -1, vis_dancer_prev_cy;
#define VD_SMEAR_FRAMES 5
#define VD_SMEAR_MIN_SPEED 7   /* px/frame of centroid travel that arms a smear */
static int vis_dancer_rgb_offset(void)
{
    float bass = (vis_bar[0] + vis_bar[1] + vis_bar[2] + vis_bar[3]) * 0.25f;
    int dx = (int)(bass * 11.0f);
    return dx < 0 ? 0 : dx > 11 ? 11 : dx;
}
static void vis_dancer_smear_update(const int *px, const int *py)
{
    int cx = 0, cy = 0, i;
    for (i = 0; i < DFR_POINTS; i++) { cx += px[i]; cy += py[i]; }
    cx /= DFR_POINTS; cy /= DFR_POINTS;
    vis_dancer_cur_cx = cx; vis_dancer_cur_cy = cy;
    if (vis_dancer_prev_cx >= 0 && vis_dancer_smear_age <= 0) {
        int dx = cx - vis_dancer_prev_cx, dy = cy - vis_dancer_prev_cy;
        if (dx * dx + dy * dy >= VD_SMEAR_MIN_SPEED * VD_SMEAR_MIN_SPEED) {
            for (i = 0; i < DFR_POINTS; i++) {
                vis_dancer_smear_x[i] = px[i];
                vis_dancer_smear_y[i] = py[i];
            }
            vis_dancer_smear_cx = cx; vis_dancer_smear_cy = cy;
            vis_dancer_smear_age = VD_SMEAR_FRAMES;
        }
    }
    vis_dancer_prev_cx = cx; vis_dancer_prev_cy = cy;
}
#define VD_MASK_W 336
#define VD_MASK_H 400
static int vis_dancer_glitch;
static int vis_dancer_glitch_dx[8];
static int vis_dancer_glitch_y[3];
#define VD_MASK_W 336
#define VD_MASK_H 400
static uint8_t vis_dancer_mask[VD_MASK_W * VD_MASK_H];

static void vis_dancer_glitch_start(void)
{
    vis_dancer_glitch = 3;
    for (int s = 0; s < 8; s++)
        vis_dancer_glitch_dx[s] = (int)(vis_dancer_rand() % 25u) - 12;
    for (int s = 0; s < 3; s++)
        vis_dancer_glitch_y[s] = (int)(vis_dancer_rand() % 300u);
    /* in an ensemble phrase (slot 8) a tear also swaps the
     * company's treatments — and, on alternate tears, two
     * figures' scales (vis_dancer_stage reads vd_ens_swaps) */
    {
        uint32_t t = r36s_beat_tick();
        if ((int)((t / 24u) / 16u) % 10 == 8) vd_ens_swaps++;
    }
}
static void vis_dancer_outline(const int *px, const int *py, int n, uint16_t c)
{
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        vis_line(px[i], py[i], px[j], py[j], c);
    }
}
static void vis_dancer_filloff(const int *px, const int *py, int n,
                               int dx, int dy, uint16_t c)
{
    int ox[DFR_POINTS], oy[DFR_POINTS];
    for (int i = 0; i < n; i++) { ox[i] = px[i] + dx; oy[i] = py[i] + dy; }
    vis_polyfill(ox, oy, n, c);
}
/* The silhouette mask, shared by MOIRE and (v33) GOOM FILL:
 * rasterise the 64-point outline into vis_dancer_mask (origin at
 * the bounding box's top-left, returned in box[4]). Returns 0
 * when the figure is too big for the mask — the callers fall
 * back to a flat polyfill, exactly as MOIRE always did. */
static int vis_dancer_mask_build(const int *px, const int *py, int *box)
{
    int xmin = 640, xmax = 0, ymin = 480, ymax = 0, p;
    for (p = 0; p < DFR_POINTS; p++) {
        if (px[p] < xmin) xmin = px[p];
        if (px[p] > xmax) xmax = px[p];
        if (py[p] < ymin) ymin = py[p];
        if (py[p] > ymax) ymax = py[p];
    }
    if (xmax - xmin >= VD_MASK_W || ymax - ymin >= VD_MASK_H) return 0;
    memset(vis_dancer_mask, 0, (size_t)VD_MASK_W * VD_MASK_H);
    for (int y = ymin; y <= ymax; y++) {
        int xs[32], k = 0;
        for (p = 0; p < DFR_POINTS; p++) {
            int j = (p + 1) % DFR_POINTS;
            int y0 = py[p], y1 = py[j];
            if ((y0 <= y && y < y1) || (y1 <= y && y < y0)) {
                int x = px[p]
                      + (y - y0) * (px[j] - px[p]) / (y1 - y0);
                if (k < 32) xs[k++] = x;
            }
        }
        for (int i = 1; i < k; i++) {
            int t = xs[i], j = i - 1;
            while (j >= 0 && xs[j] > t) { xs[j + 1] = xs[j]; j--; }
            xs[j + 1] = t;
        }
        for (int i = 0; i + 1 < k; i += 2) {
            int xa = xs[i] < xmin ? xmin : xs[i];
            int xb = xs[i + 1] > xmax ? xmax : xs[i + 1];
            for (int x = xa; x <= xb; x++)
                vis_dancer_mask[(y - ymin) * VD_MASK_W + (x - xmin)] = 1;
        }
    }
    box[0] = xmin; box[1] = xmax; box[2] = ymin; box[3] = ymax;
    return 1;
}
/* MOIRE: rasterise the silhouette into a mask, then composite an
 * animated interference field through it on 2x2 blocks. Takes any
 * figure's points + the field centre (the figure's stage centre),
 * so guests and ensemble members moire exactly like HER. */
static void vis_dancer_moire(const int *px, const int *py,
                             float env, uint16_t rim, int field_cx)
{
    int box[4];
    if (!vis_dancer_mask_build(px, py, box)) {
        vis_polyfill(px, py, DFR_POINTS, rim);
        return;
    }
    int xmin = box[0], xmax = box[1], ymin = box[2], ymax = box[3];
    uint16_t pal[64];
    for (int i = 0; i < 64; i++) {
        int v = 24 + (i & 15) * 13 + (int)(env * 36.0f);
        if (v > 255) v = 255;
        pal[i] = r36s_vis_part_col((vis_dancer_part + (i >> 4)) % 6, v);
    }
    int t = vis_dancer_frame * 2;
    int gl = vis_dancer_glitch > 0;
    for (int by = ymin & ~1; by <= ymax; by += 2) {
        int gdx = gl ? vis_dancer_glitch_dx[((by - ymin) / 48) & 7] : 0;
        for (int bx = xmin & ~1; bx <= xmax; bx += 2) {
            int hit = 0;
            for (int yy = 0; yy < 2 && !hit; yy++)
                for (int xx = 0; xx < 2 && !hit; xx++) {
                    int mx = bx + xx - gdx - xmin, my = by + yy - ymin;
                    if (mx >= 0 && mx < VD_MASK_W && my >= 0 && my < VD_MASK_H)
                        hit = vis_dancer_mask[my * VD_MASK_W + mx];
                }
            if (!hit) continue;
            int dx = bx - field_cx, dy = by - (VIS_DANCER_FLOOR - 190);
            int d1 = (dx * dx + dy * dy) >> 6;
            int v = vis_sin_tab[(d1 + t) & 255]
                  + vis_sin_tab[(bx * 2 - t * 3) & 255]
                  + vis_sin_tab[(by * 3 + d1 - t) & 255];
            int inten = (v + 384) >> 1;
            if (inten > 255) inten = 255;
            if (inten < 0) inten = 0;
            uint16_t c = pal[inten >> 2];
            for (int yy = 0; yy < 2; yy++) {
                int sy = by + yy;
                if (sy < 0 || sy > 479) continue;
                uint16_t *rowp = frame640 + sy * 640;
                for (int xx = 0; xx < 2; xx++) {
                    int sx = bx + xx;
                    if (sx >= 0 && sx < 640) rowp[sx] = c;
                }
            }
        }
    }
    vis_dancer_outline(px, py, DFR_POINTS, rim);
}
/* GOOM FILL (v33): the live Goom buffer sampled inside the
 * silhouette — the goom brought to the dance. Same clip machinery
 * as MOIRE (the shared mask, 2x2 blocks), but instead of a
 * computed interference field each block samples the Goom frame:
 * the figure's bounding box maps onto the whole 160x120 Goom
 * picture, so the dancer becomes a window of flowing liquid
 * light, still beat-locked by the shared calc. The engine is
 * stepped by the caller (vis_goom_step) on phrases that stage
 * this treatment; if Goom failed to init, the fill degrades to
 * the flat rim polyfill, MOIRE's own fallback. The block count
 * is kept for the unit tests (vis_dancer_probe_goom_blocks). */
static int vis_dancer_goom_blocks;
static void vis_dancer_goomfill(const int *px, const int *py, uint16_t rim)
{
    int box[4];
    vis_dancer_goom_blocks = 0;
    if (!vis_goom || !vis_dancer_mask_build(px, py, box)) {
        vis_polyfill(px, py, DFR_POINTS, rim);
        return;
    }
    int xmin = box[0], xmax = box[1], ymin = box[2], ymax = box[3];
    int bw = xmax - xmin, bh = ymax - ymin;
    if (bw < 8 || bh < 8) { vis_polyfill(px, py, DFR_POINTS, rim); return; }
    for (int by = ymin & ~1; by <= ymax; by += 2) {
        int gy = (by - ymin) * (VIS_GOOM_H - 1) / bh;
        const uint32_t *src = vis_goom_buf + (size_t)gy * VIS_GOOM_W;
        for (int bx = xmin & ~1; bx <= xmax; bx += 2) {
            int hit = 0;
            for (int yy = 0; yy < 2 && !hit; yy++)
                for (int xx = 0; xx < 2 && !hit; xx++) {
                    int mx = bx + xx - xmin, my = by + yy - ymin;
                    if (mx >= 0 && mx < VD_MASK_W && my >= 0 && my < VD_MASK_H)
                        hit = vis_dancer_mask[my * VD_MASK_W + mx];
                }
            if (!hit) continue;
            int gx = (bx - xmin) * (VIS_GOOM_W - 1) / bw;
            uint32_t spx = src[gx];
            uint16_t c = (uint16_t)((((spx >> 19) & 0x1Fu) << 11)
                                  | (((spx >> 10) & 0x3Fu) << 5)
                                  | ((spx >> 3) & 0x1Fu));
            vis_dancer_goom_blocks++;
            for (int yy = 0; yy < 2; yy++) {
                int sy = by + yy;
                if (sy < 0 || sy > 479) continue;
                uint16_t *rowp = frame640 + sy * 640;
                for (int xx = 0; xx < 2; xx++) {
                    int sx = bx + xx;
                    if (sx >= 0 && sx < 640) rowp[sx] = c;
                }
            }
        }
    }
    vis_dancer_outline(px, py, DFR_POINTS, rim);
}

/* ---- calc: morph one figure's loop into an instance buffer.
 * The 2-beat lock is shared by every figure: one stored loop per
 * 2 beats, consecutive frames morphed point-for-point. cx/S place
 * and scale the shared 208x256 box on stage; lift raises the
 * baseline (upstage figures stand higher); toff staggers a clone's
 * phase. Bounce (the caller's env term) lands the feet. ---- */
static void vis_dancer_calc(int inst, const uint8_t *data, int nfr,
                            uint32_t tick, int playing,
                            float cx, float S, float bounce, float lift,
                            uint32_t toff)
{
    float fpos;
    if (playing) fpos = (float)((tick + toff) % 48u) / 48.0f * (float)nfr;
    else fpos = fmodf((float)vis_dancer_frame * 0.30f, (float)nfr);
    int k0 = (int)fpos;
    float fr = fpos - (float)k0;
    int k1 = (k0 + 1) % nfr;
    for (int p = 0; p < DFR_POINTS; p++) {
        const uint8_t *a = data + (k0 * DFR_POINTS + p) * 2;
        const uint8_t *b = data + (k1 * DFR_POINTS + p) * 2;
        float bx = (float)a[1] + ((float)b[1] - (float)a[1]) * fr;
        float by = (float)a[0] + ((float)b[0] - (float)a[0]) * fr;
        vd_ix[inst][p] = (int)(cx + (bx - (float)DFR_BOX_W * 0.5f) * S);
        vd_iy[inst][p] = (int)((float)VIS_DANCER_FLOOR - lift
                               - ((float)(DFR_BOX_H - 1) - by) * S - bounce);
    }
}

/* ---- paint: one figure under one treatment (the v29d language,
 * unchanged) + the glitch ghosts. The glitch counter itself is
 * owned by vis_dancer_stage and decremented once per frame. ---- */
/* v35 (GOOMSTAGE): the silhouette paint — the inverse of GOOM
 * FILL. The figure is a near-black cut-out with the part-colour
 * rim, whatever treatment the rotation assigned: SOLID / INVERT /
 * GOOM all land on the plain silhouette, MOIRE and OUTLINE land
 * on the outline-emphasis variant (a second rim pass, a pixel
 * over) — MOIRE and GOOM FILL themselves do not apply here, the
 * inversion is the point. The glitch punctuation (offset rim
 * ghosts + the dark tear bars) rides along, as do the stage's
 * afterimages / RGB split / smear, which draw outlines directly
 * and never come through here. vd_silh is set only around
 * GOOMSTAGE's stage call; the DANCER and CLUB paints are
 * untouched. The moon guest's slot keeps the OUTLINE treatment
 * he always had — here its emphasis variant, still no body
 * colour beyond the near-black. */
static int vd_silh;
static void vis_dancer_paint_silh(const int *px, const int *py, int trt,
                                  float env, uint16_t rim)
{
    int p;
    uint16_t body = vis_hsv(268, 200, 10);   /* near-black, a violet soul */
    (void)env;
    vis_polyfill(px, py, DFR_POINTS, body);
    vis_dancer_outline(px, py, DFR_POINTS, rim);
    if (trt == VDTRT_OUTLINE || trt == VDTRT_MOIRE) {
        int ox[DFR_POINTS], oy[DFR_POINTS];
        for (p = 0; p < DFR_POINTS; p++) { ox[p] = px[p] + 1; oy[p] = py[p]; }
        vis_dancer_outline(ox, oy, DFR_POINTS, rim);
    }
    if (vis_dancer_glitch > 0) {
        int gx[DFR_POINTS], gy[DFR_POINTS];
        for (p = 0; p < DFR_POINTS; p++) { gx[p] = px[p] + vis_dancer_glitch_dx[2]; gy[p] = py[p]; }
        vis_dancer_outline(gx, gy, DFR_POINTS, rim);
        for (p = 0; p < DFR_POINTS; p++) { gx[p] = px[p] + vis_dancer_glitch_dx[5]; }
        vis_dancer_outline(gx, gy, DFR_POINTS,
                           r36s_vis_part_col((vis_dancer_part + 2) % 6, 200));
        for (int s = 0; s < 3; s++) {
            int ty = VIS_DANCER_FLOOR - 330 + vis_dancer_glitch_y[s];
            if (ty > 40 && ty < VIS_DANCER_FLOOR)
                frect(180, ty, 320, 3, vis_hsv(268, 190, 12));
        }
    }
}

static void vis_dancer_paint(const int *px, const int *py, int trt,
                             float env, uint16_t rim, int field_cx)
{
    int p;
    if (vd_silh) { vis_dancer_paint_silh(px, py, trt, env, rim); return; }   /* v35: GOOMSTAGE */
    uint16_t body = vis_hsv(268, 190, 30);
    switch (trt) {
    case VDTRT_INVERT:
        vis_dancer_filloff(px, py, DFR_POINTS, -3, -3, body);
        vis_polyfill(px, py, DFR_POINTS, rim);
        break;
    case VDTRT_OUTLINE:
        vis_polyfill(px, py, DFR_POINTS, vis_hsv(262, 190, 15));
        vis_dancer_outline(px, py, DFR_POINTS, rim);
        /* a second line pass, a pixel over, for edge weight */
        {
            int ox[DFR_POINTS], oy[DFR_POINTS];
            for (p = 0; p < DFR_POINTS; p++) { ox[p] = px[p] + 1; oy[p] = py[p]; }
            vis_dancer_outline(ox, oy, DFR_POINTS, rim);
        }
        break;
    case VDTRT_MOIRE:
        vis_dancer_moire(px, py, env, rim, field_cx);
        break;
    case VDTRT_GOOM:
        vis_dancer_goomfill(px, py, rim);
        break;
    default: /* VDTRT_SOLID */
        vis_dancer_filloff(px, py, DFR_POINTS, -3, -3, rim);
        vis_polyfill(px, py, DFR_POINTS, body);
        break;
    }

    /* glitch punctuation over the filled treatments (MOIRE slices
     * displace inside vis_dancer_moire instead) */
    if (vis_dancer_glitch > 0) {
        if (trt == VDTRT_SOLID || trt == VDTRT_INVERT) {
            int gx[DFR_POINTS], gy[DFR_POINTS];
            for (p = 0; p < DFR_POINTS; p++) { gx[p] = px[p] + vis_dancer_glitch_dx[2]; gy[p] = py[p]; }
            vis_dancer_outline(gx, gy, DFR_POINTS, rim);
            for (p = 0; p < DFR_POINTS; p++) { gx[p] = px[p] + vis_dancer_glitch_dx[5]; }
            vis_dancer_outline(gx, gy, DFR_POINTS,
                               r36s_vis_part_col((vis_dancer_part + 2) % 6, 200));
            for (int s = 0; s < 3; s++) {
                int ty = VIS_DANCER_FLOOR - 330 + vis_dancer_glitch_y[s];
                if (ty > 40 && ty < VIS_DANCER_FLOOR)
                    frect(180, ty, 320, 3, vis_hsv(268, 190, 12));
            }
        } else if (trt == VDTRT_OUTLINE) {
            int gx[DFR_POINTS], gy[DFR_POINTS];
            for (p = 0; p < DFR_POINTS; p++) { gx[p] = px[p] + vis_dancer_glitch_dx[3]; gy[p] = py[p]; }
            vis_dancer_outline(gx, gy, DFR_POINTS,
                               r36s_vis_part_col((vis_dancer_part + 2) % 6, 200));
        }
    }
}

/* a figure's loop table entry */
static void vd_fig_loop(int fig, int phrase,
                        const uint8_t **data, int *nfr)
{
    switch (fig) {
    case VDF_HER2: {
        int li = phrase % WFR_NLOOPS;
        *data = wfr_loops[li].data; *nfr = wfr_loops[li].frames;
        break;
    }
    case VDF_HIM: {
        int li = phrase % MFR_NLOOPS;
        *data = mfr_loops[li].data; *nfr = mfr_loops[li].frames;
        break;
    }
    case VDF_BEAVIS:
        *data = bfr_loops[0].data; *nfr = bfr_loops[0].frames;
        break;
    case VDF_MOON:
        *data = lfr_loops[0].data; *nfr = lfr_loops[0].frames;
        break;
    /* v34: the new blood — same per-phrase loop alternation,
     * except the loop index also counts cycles: each new figure
     * owns exactly one slot in the 14-phrase rotation, and a
     * fixed slot's phrases all share a parity, so plain
     * phrase % NLOOPS would pin one loop forever. */
    case VDF_DUETL: {
        int li = (phrase + phrase / 14) % DTL_NLOOPS;
        *data = dtl_loops[li].data; *nfr = dtl_loops[li].frames;
        break;
    }
    case VDF_DUETR: {
        int li = (phrase + phrase / 14) % DTR_NLOOPS;
        *data = dtr_loops[li].data; *nfr = dtr_loops[li].frames;
        break;
    }
    case VDF_PAIRM: {
        int li = (phrase + phrase / 14) % PAM_NLOOPS;
        *data = pam_loops[li].data; *nfr = pam_loops[li].frames;
        break;
    }
    case VDF_PAIRF: {
        int li = (phrase + phrase / 14) % PAF_NLOOPS;
        *data = paf_loops[li].data; *nfr = paf_loops[li].frames;
        break;
    }
    case VDF_SOLOF: {
        int li = (phrase + phrase / 14) % SFF_NLOOPS;
        *data = sff_loops[li].data; *nfr = sff_loops[li].frames;
        break;
    }
    /* the CLUB stage company: phrase-parity defaults — the CLUB
     * renderer picks their loops by track energy and only falls
     * back on these when it asks vd_fig_loop at all. */
    case VDF_DJ:
        *data = djf_loops[0].data; *nfr = djf_loops[0].frames;
        break;
    case VDF_PODIUML: {
        int li = phrase % PDL_NLOOPS;
        *data = pdl_loops[li].data; *nfr = pdl_loops[li].frames;
        break;
    }
    case VDF_PODIUMR:
        *data = pdr_loops[0].data; *nfr = pdr_loops[0].frames;
        break;
    case VDF_GLIDE: {
        int li = (phrase + phrase / 14) % MWK_NLOOPS;
        *data = mwk_loops[li].data; *nfr = mwk_loops[li].frames;
        break;
    }
    case VDF_ROBOT: {
        int li = (phrase + phrase / 14) % RBT_NLOOPS;
        *data = rbt_loops[li].data; *nfr = rbt_loops[li].frames;
        break;
    }
    case VDF_BREAK: {
        int li = (phrase + phrase / 14) % BRK_NLOOPS;
        *data = brk_loops[li].data; *nfr = brk_loops[li].frames;
        break;
    }
    /* WF11: the new company — same per-phrase loop alternation
     * as the rollout solos (their slots sit in the 22-phrase
     * rotation; the /14 term is the house formula, kept). */
    case VDF_SHUFFLE: {
        int li = (phrase + phrase / 14) % SHF_NLOOPS;
        *data = shf_loops[li].data; *nfr = shf_loops[li].frames;
        break;
    }
    case VDF_CYBERGOTH: {
        int li = (phrase + phrase / 14) % CYG_NLOOPS;
        *data = cyg_loops[li].data; *nfr = cyg_loops[li].frames;
        break;
    }
    case VDF_ZOMBIE: {
        int li = (phrase + phrase / 14) % ZOM_NLOOPS;
        *data = zom_loops[li].data; *nfr = zom_loops[li].frames;
        break;
    }
    case VDF_FESTROBOT: {
        int li = (phrase + phrase / 14) % FRB_NLOOPS;
        *data = frb_loops[li].data; *nfr = frb_loops[li].frames;
        break;
    }
    default: { /* VDF_HER */
        int li = phrase % DFR_NLOOPS;
        *data = dfr_loops[li].data; *nfr = dfr_loops[li].frames;
        break;
    }
    }
}

/* ================================================================
 * VIS rollout: THE MELD + fullscreen stick steering.
 * Meld: on phrase cuts / chapter changes (and bass onsets) the
 * staged instances' points are pulled toward the mean outline
 * (translated to each instance's own centroid) before painting;
 * 2 dim ghost outlines of the pulled points ride along. The pull
 * is EXACTLY skipped when the effective env < 0.01, so the
 * no-event path is bit-identical to the pre-rollout stage.
 * Cost cap (the ORGANIC lesson): the pull is timed in the
 * vis_goom_us pattern; an EMA over ~1500us thins (no ghosts,
 * halved k), over ~3000us disables the pull for 30 frames.
 * Steering: vis_idle_steer is called from ev_abs (assembler rep)
 * BEFORE idle_on_input, only stores while idle_active; every
 * application below is gated on idle_active and non-zero steer
 * values, and idle_exit() zeroes the values.
 * ================================================================ */
static float vis_meld_env;            /* 0..1 event envelope */
static float vis_meld_level = 0.8f;   /* per-scene scale, set by renderers */
static int vis_meld_hold;             /* frames of hold before decay */
static float vis_meld_prev_energy;
static uint32_t vis_meld_us;          /* last pull cost, us */
static float vis_meld_us_ema;
static int vis_meld_disable;          /* frames of cost-cap disable left */
static float vis_steer_lx, vis_steer_ly, vis_steer_rx, vis_steer_ry;
static float vis_steer_zoom = 1.0f;   /* recomputed per stage/cats frame */
static int vis_steer_pan;             /* px, recomputed per scene frame */
static void vis_meld_trigger(float energy)
{
    float e = 0.45f + energy;
    if (e > 1.0f) e = 1.0f;
    if (e > vis_meld_env) vis_meld_env = e;
    vis_meld_hold = 6;
}
static float vis_meld_eff(void)
{
    float e = vis_meld_env;
    if (idle_active) {
        /* wf12 s8: symmetric — right stick UP raises the meld, DOWN
         * releases it (before WF12 down did nothing). */
        float b = -vis_steer_ry;
        e += b * 0.8f;
    }
    if (e < 0.0f) e = 0.0f;
    if (e > 1.0f) e = 1.0f;
    return e;
}
float vis_meld_env_now(void) { return vis_meld_eff(); }
/* wf12 s8: step the VIS mode by d (wrapping) — the fullscreen
 * D-pad L/R job. vis_mode_cycle() above is the +1 case. */
static void vis_mode_step(int d)
{
    vis_mode = ((vis_mode + d) % VIS_NMODES + VIS_NMODES) % VIS_NMODES;
    logmsg("vis: mode %s (step %+d)\n", vis_mode_names[vis_mode], d);
}
uint32_t vis_meld_us_now(void) { return vis_meld_us; }
void vis_meld_probe_fire(float energy) { vis_meld_trigger(energy); }
void vis_meld_probe_set(float e)
{
    if (e < 0.0f) e = 0.0f;
    if (e > 1.0f) e = 1.0f;
    vis_meld_env = e;
    vis_meld_hold = 6;
}
static int vis_idle_steer(int axis, float norm)
{
    if (!idle_active) return 0;
    if (axis < 0 || axis > 3) return 0;
    if (norm < -1.0f) norm = -1.0f;
    if (norm > 1.0f) norm = 1.0f;
    if (axis == 0) vis_steer_lx = norm;
    else if (axis == 1) vis_steer_ly = norm;
    else if (axis == 2) vis_steer_rx = norm;
    else vis_steer_ry = norm;
    return 1;
}
/* Apply the meld to vd_ix/vd_iy for ni instances (figs may be
 * NULL; used only for the single-instance afterimage fallback).
 * Called after every instance's calc and BEFORE any paint. */
static void vis_meld_apply(int ni, const int *figs, float energy)
{
    /* bass onset: a fast energy jump spikes the meld */
    if (energy - vis_meld_prev_energy > 0.20f) vis_meld_trigger(energy);
    vis_meld_prev_energy = energy;
    if (vis_meld_hold > 0) vis_meld_hold--;
    else {
        vis_meld_env *= 0.94f;
        if (vis_meld_env < 0.01f) vis_meld_env = 0.0f;
    }
    float eff = vis_meld_eff();
    if (eff < 0.01f || ni <= 0) return;   /* no-event path: untouched, bit-identical */
    if (vis_meld_disable > 0) { vis_meld_disable--; return; }
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int thin = (vis_meld_us_ema > 1500.0f) ? 1 : 0;
    float k = 0.55f * eff * vis_meld_level * (thin ? 0.5f : 1.0f);
    if (ni >= 2) {
        static int mx[DFR_POINTS], my[DFR_POINTS];
        int mcx = 0, mcy = 0, i, p;
        for (p = 0; p < DFR_POINTS; p++) {
            int sx = 0, sy = 0;
            for (i = 0; i < ni; i++) { sx += vd_ix[i][p]; sy += vd_iy[i][p]; }
            mx[p] = sx / ni; my[p] = sy / ni;
            mcx += mx[p]; mcy += my[p];
        }
        mcx /= DFR_POINTS; mcy /= DFR_POINTS;
        for (i = 0; i < ni; i++) {
            int cx = 0, cy = 0;
            for (p = 0; p < DFR_POINTS; p++) { cx += vd_ix[i][p]; cy += vd_iy[i][p]; }
            cx /= DFR_POINTS; cy /= DFR_POINTS;
            for (p = 0; p < DFR_POINTS; p++) {
                int tx = mx[p] - mcx + cx, ty = my[p] - mcy + cy;
                vd_ix[i][p] += (int)((float)(tx - vd_ix[i][p]) * k);
                vd_iy[i][p] += (int)((float)(ty - vd_iy[i][p]) * k);
            }
        }
    } else if (figs && figs[0] >= 0 && figs[0] < VDF_N && vd_fig_trail[figs[0]] > 0) {
        int f = figs[0], p;
        for (p = 0; p < DFR_POINTS; p++) {
            vd_ix[0][p] += (int)((float)(vd_fig_tx[f][p] - vd_ix[0][p]) * k);
            vd_iy[0][p] += (int)((float)(vd_fig_ty[f][p] - vd_iy[0][p]) * k);
        }
    }
    /* wf12 s7: the sideways meld lean — RX biases the pull
     * horizontally: every pulled point (and the ghost outlines
     * drawn below from the same points) shifts by steer x eff,
     * symmetric about centre. Exactly zero at centre steer: the
     * branch is skipped and the path is the pre-WF12 one. The
     * steer values themselves already die with idle (idle_exit
     * zeroes them), like LX/LY/RY. */
    if (idle_active && vis_steer_rx != 0.0f) {
        int lean = (int)(vis_steer_rx * eff * 28.0f);
        if (lean)
            for (int i = 0; i < ni; i++)
                for (int p = 0; p < DFR_POINTS; p++)
                    vd_ix[i][p] += lean;
    }
    if (eff > 0.25f && !thin) {
        uint16_t gc = r36s_vis_part_col(vis_dancer_part, 36 + (int)(eff * 50.0f));
        for (int i = 0; i < ni; i++) {
            vis_dancer_outline(vd_ix[i], vd_iy[i], DFR_POINTS, gc);
            vis_dancer_outline(vd_ix[i], vd_iy[i], DFR_POINTS, dim565(gc));
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    vis_meld_us = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000000
                             + (t1.tv_nsec - t0.tv_nsec) / 1000);
    vis_meld_us_ema = (vis_meld_us_ema <= 0.0f) ? (float)vis_meld_us
                      : vis_meld_us_ema * 0.9f + (float)vis_meld_us * 0.1f;
    if (vis_meld_us_ema > 3000.0f) vis_meld_disable = 30;
}

/* ---- the stage: who dances this phrase, where, how big, under
 * which treatment. The 15-phrase rotation (phrase = 16 beats; v36: 15th slot added,
 * v34 extended the v31 10-phrase rotation — slots 0-4, 6-9 are
 * the shipped map untouched, the new blood takes 5 and 10-13,
 * HER 2's second solo moved 5 -> 12):
 *   0 HER solo        1 HIM solo       2 HER 2 solo
 *   3 DUET A          4 GUEST        5 SILHOUETTE DUET
 *   6 DUET B          7 HIM solo
 *   8 ENSEMBLE (event)   9 CHORUS / ZOOM (event, alternating)
 *  10 SOLO-F (featured) 11 PAIR DUET  12 HER 2 solo
 *  13 HER solo (bookend)
 *  15 GLIDE featured solo   16 ROBOT featured solo   17 BREAK featured solo
 *     (VIS rollout: the new traced figures, cx 320, S ~1.0, the
 *     rotation's current treatment — the SOLOF slot-10 pattern.)
 *  14 THE STAGE (v36: the CLUB stage comes home — the set, the
 *     DJ at her booth and the podium dancers, staged big; the
 *     rotation grows 14 -> 15 phrases to hold it. In v34's CLUB
 *     tableau the DJ read poorly, buried behind the company
 *     lead; here the trio IS the act and she is the tallest
 *     figure on the stage — see vis_dancer_stage_tableau.)
 * Duets: HER (slot 3) or HER 2 (slot 6) stage-left, HIM right,
 * one shared scale and treatment — the pair are one act.
 * Slot 5 is the silhouette duet as its source choreographed it:
 * DUET-L dances from the top; DUET-R holds her statue pose for
 * the phrase's first 96 ticks (the source's 2-second hold), then
 * comes alive on a loop clock that starts when she wakes.
 * Slot 11 is the conversation pair at source-true relative
 * scale: PAIR-F at 0.85x PAIR-M's scale. In both new duets a
 * MOIRE treatment lands on the larger figure only (the smaller
 * takes OUTLINE) — the ensemble's MOIRE-to-largest rule.
 * ENSEMBLE: the company together — HIM small upstage, HER 2
 * mid-scale, HER large downstage — each under a DIFFERENT
 * treatment (base + draw index + glitch swaps, mod 4, so at
 * most one MOIRE at a time), and an odd swap count exchanges
 * the upstage/downstage scales.
 * SCALE MODEL ("zoomy"): every figure's scale breathes with
 * the level envelope (x1 + 0.10*env); the ZOOM event grows its
 * soloist across the phrase (x1.00 -> x1.35 of base, plus an
 * env swell x1 + 0.15*env) and snaps back on the phrase cut. */
/* v36: THE STAGE phrase's tableau — the CLUB trio on the
 * DANCER stage, staged through the CLUB machinery
 * (vis_club_stage_fig) at DANCER scales. The DJ is the tallest
 * figure (S 1.05 against the podiums' 0.62, on the raised booth
 * line) and there is no company lead in front of her — the two
 * faults that buried her in v34's CLUB tableau. Loop choice
 * mirrors the CLUB tableau's ears: the DJ throws her arms up on
 * a HOOK peak, PODIUM-L steps to a busy LINE, PODIUM-R grooves
 * while PERC speaks.
 * max2framesfix (Ian): the DJ doubles — S 2.10, a main
 * character. This tableau is the ONLY place she is staged at
 * figure scale: it serves the DANCER and GOOMSTAGE modes (the
 * shared vis_dancer_stage), and nothing else changes — CLUB
 * shows the whole-stage actor, DANCEFLOOR has its own trio at
 * its own scale. The anchoring is by construction: the calc
 * plants the figure's base on FLOOR - lift at ANY scale, so
 * her booth line stays planted as she grows. (The mini-viz
 * preview downscales this same picture, so she is big there
 * too while the stage phrase runs — the shared draw path,
 * stated rather than hidden.) */
static void vis_dancer_stage_tableau(float env, int phrase, uint32_t tick, int playing)
{
    vis_cast_update();   /* the cast's ears (the DANCER renderer does not run it) */
    float hook = vc_l(VC_HOOK);
    int dj_peak = (vc_raw[VC_HOOK] > 0.05f &&
                   (hook > 0.40f || vc_o(VC_HOOK) > 0.55f));
    vis_club_stage_fig(0, VDF_DJ, dj_peak ? 1 : 0, (float)CLUB_STG_DJ_CX, 2.10f,   /* max2framesfix: was 1.05 — the DJ at twice the scale */
                       (float)(VIS_DANCER_FLOOR - CLUB_STG_BOOTH_Y),
                       hook * 5.0f, env,
                       r36s_vis_part_col(phrase % 6, 120 + (int)(env * 120.0f)),
                       tick, playing);
    float line = vc_l(VC_LINE);
    int pdl = (line > 0.5f) ? 2 : (phrase & 1);
    vis_club_stage_fig(1, VDF_PODIUML, pdl, (float)CLUB_STG_PDL_CX, 0.62f,
                       (float)(VIS_DANCER_FLOOR - CLUB_STG_DECK_Y),
                       env * 4.0f + line * 3.0f, env,
                       r36s_vis_part_col(PART_LINE, 120 + (int)(env * 120.0f)),
                       tick, playing);
    float perc = vc_l(VC_PERC);
    int pdr = (perc > 0.35f || vc_o(VC_PERC) > 0.5f) ? 0 : 1;
    vis_club_stage_fig(2, VDF_PODIUMR, pdr, (float)CLUB_STG_PDR_CX, 0.62f,
                       (float)(VIS_DANCER_FLOOR - CLUB_STG_DECK_Y),
                       env * 4.0f + perc * 3.0f, env,
                       r36s_vis_part_col(PART_PERC, 120 + (int)(env * 120.0f)),
                       tick, playing);
}

static void vis_dancer_stage(float env, float energy, uint32_t tick, int playing)
{
    int phrase = (int)((tick / 24u) / 16u);
    int slot = phrase % 22;   /* VIS rollout: 18 slots — 15 GLIDE, 16 ROBOT, 17 BREAK featured solos added; WF11: 22 — 18 SHUFFLE, 19 CYBERGOTH, 20 ZOMBIE, 21 FESTIVE ROBOT */
    int cycle = phrase / 22;
    float bounce = env * (3.0f + 7.0f * energy);
    float sway = 6.0f * sinf((float)vis_dancer_frame * 0.01f);
    float zb = 1.0f + 0.10f * env;             /* envelope breathing */
    uint16_t rim = r36s_vis_part_col(vis_dancer_part, 120 + (int)(env * 120.0f));
    struct { int fig, trt; float cx, S, lift; uint32_t toff; uint32_t tick; } inst[VD_MAX_INST];
    int ni = 0, f, i, p;
    switch (slot) {
    case 0: case 13:
        inst[ni++] = (typeof(inst[0])){ VDF_HER, vis_dancer_trt, 336.0f + sway, 1.45f * zb, 0.0f, 0 };
        break;
    case 1: case 7:
        inst[ni++] = (typeof(inst[0])){ VDF_HIM, vis_dancer_trt, 336.0f + sway, 1.45f * zb, 0.0f, 0 };
        break;
    case 2: case 12:
        inst[ni++] = (typeof(inst[0])){ VDF_HER2, vis_dancer_trt, 336.0f + sway, 1.45f * zb, 0.0f, 0 };
        break;
    case 5: { /* the SILHOUETTE DUET, with her statue entrance */
        int trt_l = vis_dancer_trt, trt_r = vis_dancer_trt;
        uint32_t ptick = tick % 384u;
        uint32_t rtick = (ptick < 96u) ? (tick - ptick) : (tick - 96u);
        if (vis_dancer_trt == VDTRT_MOIRE) trt_r = VDTRT_OUTLINE;
        inst[ni++] = (typeof(inst[0])){ VDF_DUETL, trt_l, 198.0f + sway, 1.12f * zb, 0.0f, 0, 0 };
        inst[ni++] = (typeof(inst[0])){ VDF_DUETR, trt_r, 448.0f + sway, 1.12f * zb, 0.0f, 0, rtick };
        break;
    }
    case 10:
        inst[ni++] = (typeof(inst[0])){ VDF_SOLOF, vis_dancer_trt, 336.0f + sway, 1.45f * zb, 0.0f, 0 };
        break;
    case 11: { /* the PAIR DUET — she at 0.85x his scale */
        int trt_m = vis_dancer_trt, trt_f = vis_dancer_trt;
        if (vis_dancer_trt == VDTRT_MOIRE) trt_f = VDTRT_OUTLINE;
        inst[ni++] = (typeof(inst[0])){ VDF_PAIRM, trt_m, 198.0f + sway, 1.12f * zb, 0.0f, 0, 0 };
        inst[ni++] = (typeof(inst[0])){ VDF_PAIRF, trt_f, 448.0f + sway, 1.12f * 0.85f * zb, 0.0f, 0, 0 };
        break;
    }
    case 4:
        /* the guest slot: the regular guest dances here — except
         * once in four cycles, when the MOON GUEST takes it
         * instead, OUTLINE only: an occasional treat. */
        if (cycle % 4 == 3)
            inst[ni++] = (typeof(inst[0])){ VDF_MOON, VDTRT_OUTLINE, 336.0f + sway, 1.45f * zb, 0.0f, 0 };
        else
            inst[ni++] = (typeof(inst[0])){ VDF_BEAVIS, vis_dancer_trt, 336.0f + sway, 1.45f * zb, 0.0f, 0 };
        break;
    case 3: case 6: {
        int left = (slot == 3) ? VDF_HER : VDF_HER2;
        inst[ni++] = (typeof(inst[0])){ left, vis_dancer_trt, 198.0f + sway, 1.12f * zb, 0.0f, 0 };
        inst[ni++] = (typeof(inst[0])){ VDF_HIM, vis_dancer_trt, 448.0f + sway, 1.12f * zb, 0.0f, 0 };
        break;
    }
    case 8: { /* ENSEMBLE — drawn upstage first */
        float s_small = 0.74f, s_big = 1.38f;
        int t_him, t_her2, t_her, big;
        float sc_him, sc_her;
        if (vd_ens_swaps & 1) { float t = s_small; s_small = s_big; s_big = t; }
        t_him = (vis_dancer_trt + 0 + vd_ens_swaps) % VDTRT_N;
        t_her2 = (vis_dancer_trt + 1 + vd_ens_swaps) % VDTRT_N;
        t_her = (vis_dancer_trt + 2 + vd_ens_swaps) % VDTRT_N;
        /* MOIRE always lands on the largest figure on stage
         * (vis2 fix pass): the interference field's features are
         * sized for a wide silhouette — on a narrow figure the
         * rings stack into discrete coloured discs and the dancer
         * dissolves into blobs (HER 2 at mid scale was the proof3
         * casualty). The phrase's treatment SET is unchanged;
         * only the assignment moves. HIM's scale is s_small,
         * HER 2's is 1.02, HER's is s_big. */
        sc_him = s_small; sc_her = s_big;
        big = (sc_him >= 1.02f && sc_him >= sc_her) ? 0
            : (sc_her >= 1.02f) ? 2 : 1;
        if (big == 0 && t_him != VDTRT_MOIRE) {
            if (t_her2 == VDTRT_MOIRE) { t_her2 = t_him; t_him = VDTRT_MOIRE; }
            else if (t_her == VDTRT_MOIRE) { t_her = t_him; t_him = VDTRT_MOIRE; }
        } else if (big == 1 && t_her2 != VDTRT_MOIRE) {
            if (t_him == VDTRT_MOIRE) { t_him = t_her2; t_her2 = VDTRT_MOIRE; }
            else if (t_her == VDTRT_MOIRE) { t_her = t_her2; t_her2 = VDTRT_MOIRE; }
        } else if (big == 2 && t_her != VDTRT_MOIRE) {
            if (t_him == VDTRT_MOIRE) { t_him = t_her; t_her = VDTRT_MOIRE; }
            else if (t_her2 == VDTRT_MOIRE) { t_her2 = t_her; t_her = VDTRT_MOIRE; }
        }
        inst[ni++] = (typeof(inst[0])){ VDF_HIM, t_him, 330.0f + sway, s_small * zb, 30.0f, 0 };
        inst[ni++] = (typeof(inst[0])){ VDF_HER2, t_her2, 452.0f + sway, 1.02f * zb, 6.0f, 0 };
        inst[ni++] = (typeof(inst[0])){ VDF_HER, t_her, 208.0f + sway, s_big * zb, 0.0f, 0 };
        break;
    }
    case 15:
        inst[ni++] = (typeof(inst[0])){ VDF_GLIDE, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 16:
        inst[ni++] = (typeof(inst[0])){ VDF_ROBOT, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 17:
        inst[ni++] = (typeof(inst[0])){ VDF_BREAK, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 18:
        inst[ni++] = (typeof(inst[0])){ VDF_SHUFFLE, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 19:
        inst[ni++] = (typeof(inst[0])){ VDF_CYBERGOTH, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 20:
        inst[ni++] = (typeof(inst[0])){ VDF_ZOMBIE, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 21:
        inst[ni++] = (typeof(inst[0])){ VDF_FESTROBOT, vis_dancer_trt, 320.0f + sway, 1.0f * zb, 0.0f, 0 };
        break;
    case 14: /* v36: THE STAGE — painted in the paint phase below
              * (the set + the CLUB tableau at DANCER scales); no
              * inst[] entries. */
        break;
    default: /* slot 9: the alternating event */
        if ((cycle & 1) == 0) { /* CHORUS: HER x5, staggered */
            static const float cxs[VD_MAX_INST] = { 84.0f, 212.0f, 340.0f, 468.0f, 596.0f };
            static const float scs[VD_MAX_INST] = { 0.72f, 0.88f, 1.00f, 0.88f, 0.72f };
            for (i = 0; i < VD_MAX_INST; i++)
                inst[ni++] = (typeof(inst[0])){ VDF_HER, vis_dancer_trt, cxs[i] + sway, scs[i] * 0.98f * zb, 0.0f, (uint32_t)(i * 8) };
        } else { /* ZOOM: HIM grows across the phrase, snaps back */
            float prog = (float)((tick / 24u) % 64u) / 64.0f;
            float S = 1.45f * (1.0f + 0.35f * prog) * (1.0f + 0.15f * env);
            inst[ni++] = (typeof(inst[0])){ VDF_HIM, vis_dancer_trt, 336.0f + sway, S, 0.0f, 0 };
        }
        break;
    }

    /* VIS rollout: fullscreen stick zoom (idle only; exactly 1.0 otherwise) */
    vis_steer_zoom = idle_active ? (1.0f + 0.18f * (-vis_steer_ly)) : 1.0f;
    if (idle_active && vis_steer_ly != 0.0f)
        for (i = 0; i < ni; i++) inst[i].S *= vis_steer_zoom;

    /* afterimages first: each figure's outgoing outline, fading */
    for (f = 0; f < VDF_N; f++) {
        if (vd_fig_trail[f] > 0) {
            vis_dancer_outline(vd_fig_tx[f], vd_fig_ty[f], DFR_POINTS,
                               r36s_vis_part_col(vis_dancer_part, 24 + vd_fig_trail[f] * 7));
            vd_fig_trail[f]--;
        }
    }
    /* v36: THE STAGE phrase paints here — the set first, then
     * the trio over it (the CLUB tableau's own order). */
    if (slot == 14) {
        vis_club_set_draw();
        vis_dancer_stage_tableau(env, phrase, tick, playing);
        vis_meld_apply(0, NULL, energy);
        vd_inst_n = 0;
        if (vis_dancer_glitch > 0) vis_dancer_glitch--;
        return;
    }
    /* the instances, in draw order; the first instance of each
     * figure becomes its primary (the afterimage source) */
    for (i = 0; i < ni; i++) {
        const uint8_t *data; int nfr;
        vd_fig_loop(inst[i].fig, phrase, &data, &nfr);
        vis_dancer_calc(i, data, nfr, inst[i].tick ? inst[i].tick : tick,
                        playing, inst[i].cx, inst[i].S,
                        bounce, inst[i].lift, inst[i].toff);
        if (i == 0) {
            /* v29e's lead layers ride the lead instance: the
             * DATAMOSH SMEAR bookkeeping, the smear drag and the
             * RGB SPLIT fringes, drawn under the body exactly as
             * vis_dancer_lead drew them (the afterimages already
             * went down above). The smear tracks one figure: a
             * new lead resets it, so a cut never drags a stranger's
             * outline across the stage. */
            if (inst[0].fig != vd_smear_fig) {
                vd_smear_fig = inst[0].fig;
                vis_dancer_prev_cx = -1;
                vis_dancer_smear_age = 0;
            }
            vis_dancer_smear_update(vd_ix[0], vd_iy[0]);
            if (vis_dancer_smear_age > 0) {
                int mvx = vis_dancer_cur_cx - vis_dancer_smear_cx;
                int mvy = vis_dancer_cur_cy - vis_dancer_smear_cy;
                for (int s = 3; s >= 1; s--) {
                    int ox[DFR_POINTS], oy[DFR_POINTS];
                    int bright = (30 + vis_dancer_smear_age * 12) * s / 3;
                    for (p = 0; p < DFR_POINTS; p++) {
                        ox[p] = vis_dancer_smear_x[p] + mvx * s / 4;
                        oy[p] = vis_dancer_smear_y[p] + mvy * s / 4;
                    }
                    vis_dancer_outline(ox, oy, DFR_POINTS,
                                       r36s_vis_part_col(vis_dancer_part, bright));
                }
                vis_dancer_smear_age--;
            }
            vis_dancer_rgb_dx = vis_dancer_rgb_offset();
            if (vis_dancer_rgb_dx > 0) {
                int ox[DFR_POINTS], oy[DFR_POINTS];
                for (p = 0; p < DFR_POINTS; p++) { ox[p] = vd_ix[0][p] - vis_dancer_rgb_dx; oy[p] = vd_iy[0][p]; }
                vis_dancer_outline(ox, oy, DFR_POINTS, r36s_vis_part_col((vis_dancer_part + 2) % 6, 170));
                for (p = 0; p < DFR_POINTS; p++) { ox[p] = vd_ix[0][p] + vis_dancer_rgb_dx; }
                vis_dancer_outline(ox, oy, DFR_POINTS, r36s_vis_part_col((vis_dancer_part + 4) % 6, 170));
            }
        }
    }
    /* VIS rollout: THE MELD — all instances' points are in, pull
     * them toward the mean outline before any paint. */
    {
        int mfigs[VD_MAX_INST];
        for (i = 0; i < ni; i++) mfigs[i] = inst[i].fig;
        vis_meld_apply(ni, mfigs, energy);
    }
    for (i = 0; i < ni; i++) {
        vis_dancer_paint(vd_ix[i], vd_iy[i], inst[i].trt, env, rim, (int)inst[i].cx);
        {
            int seen = 0;
            for (int q = 0; q < i; q++) if (inst[q].fig == inst[i].fig) seen = 1;
            if (!seen) {
                for (p = 0; p < DFR_POINTS; p++) {
                    vd_fig_x[inst[i].fig][p] = vd_ix[i][p];
                    vd_fig_y[inst[i].fig][p] = vd_iy[i][p];
                }
                vd_fig_init[inst[i].fig] = 1;
            }
        }
    }
    vd_inst_n = ni;
    if (vis_dancer_glitch > 0) vis_dancer_glitch--;
}

/* ---- vis2 prototype test hooks (test_evdev.c drives the cast
 * through these; the cast's statics stay private). Figure ids
 * match the VDF_* enum above: 0 HER, 1 HER 2, 2 HIM, 3 BEAVIS,
 * 4 MOON, 5 DUET-L, 6 DUET-R, 7 PAIR-M, 8 PAIR-F, 9 SOLO-F,
 * 10 DJ, 11 PODIUM-L, 12 PODIUM-R, 13 GLIDE, 14 ROBOT, 15 BREAK,
 * 16 SHUFFLE, 17 CYBERGOTH, 18 ZOMBIE, 19 FESTIVE ROBOT. */
int vis_dancer_probe_loops(int fig, int li, const uint8_t **data, int *nfr)
{
    const uint8_t *d; int n;
    if (li < 0) return -1;
    switch (fig) {
    case VDF_HER:
        if (li >= DFR_NLOOPS) return -1;
        d = dfr_loops[li].data; n = dfr_loops[li].frames; break;
    case VDF_HER2:
        if (li >= WFR_NLOOPS) return -1;
        d = wfr_loops[li].data; n = wfr_loops[li].frames; break;
    case VDF_HIM:
        if (li >= MFR_NLOOPS) return -1;
        d = mfr_loops[li].data; n = mfr_loops[li].frames; break;
    case VDF_BEAVIS:
        if (li >= BFR_NLOOPS) return -1;
        d = bfr_loops[li].data; n = bfr_loops[li].frames; break;
    case VDF_MOON:
        if (li >= LFR_NLOOPS) return -1;
        d = lfr_loops[li].data; n = lfr_loops[li].frames; break;
    case VDF_DUETL:
        if (li >= DTL_NLOOPS) return -1;
        d = dtl_loops[li].data; n = dtl_loops[li].frames; break;
    case VDF_DUETR:
        if (li >= DTR_NLOOPS) return -1;
        d = dtr_loops[li].data; n = dtr_loops[li].frames; break;
    case VDF_PAIRM:
        if (li >= PAM_NLOOPS) return -1;
        d = pam_loops[li].data; n = pam_loops[li].frames; break;
    case VDF_PAIRF:
        if (li >= PAF_NLOOPS) return -1;
        d = paf_loops[li].data; n = paf_loops[li].frames; break;
    case VDF_SOLOF:
        if (li >= SFF_NLOOPS) return -1;
        d = sff_loops[li].data; n = sff_loops[li].frames; break;
    case VDF_DJ:
        if (li >= DJF_NLOOPS) return -1;
        d = djf_loops[li].data; n = djf_loops[li].frames; break;
    case VDF_PODIUML:
        if (li >= PDL_NLOOPS) return -1;
        d = pdl_loops[li].data; n = pdl_loops[li].frames; break;
    case VDF_PODIUMR:
        if (li >= PDR_NLOOPS) return -1;
        d = pdr_loops[li].data; n = pdr_loops[li].frames; break;
    case VDF_GLIDE:
        if (li >= MWK_NLOOPS) return -1;
        d = mwk_loops[li].data; n = mwk_loops[li].frames; break;
    case VDF_ROBOT:
        if (li >= RBT_NLOOPS) return -1;
        d = rbt_loops[li].data; n = rbt_loops[li].frames; break;
    case VDF_BREAK:
        if (li >= BRK_NLOOPS) return -1;
        d = brk_loops[li].data; n = brk_loops[li].frames; break;
    case VDF_SHUFFLE:
        if (li >= SHF_NLOOPS) return -1;
        d = shf_loops[li].data; n = shf_loops[li].frames; break;
    case VDF_CYBERGOTH:
        if (li >= CYG_NLOOPS) return -1;
        d = cyg_loops[li].data; n = cyg_loops[li].frames; break;
    case VDF_ZOMBIE:
        if (li >= ZOM_NLOOPS) return -1;
        d = zom_loops[li].data; n = zom_loops[li].frames; break;
    case VDF_FESTROBOT:
        if (li >= FRB_NLOOPS) return -1;
        d = frb_loops[li].data; n = frb_loops[li].frames; break;
    default:
        return -1;
    }
    if (data) *data = d;
    if (nfr) *nfr = n;
    return 1;
}
int vis_dancer_probe_fig(int fig, int *cx, int *h)
{
    if (fig < 0 || fig >= VDF_N || !vd_fig_init[fig]) return 0;
    int sx = 0, a = 9999, b = -1;
    for (int p = 0; p < DFR_POINTS; p++) {
        sx += vd_fig_x[fig][p];
        if (vd_fig_y[fig][p] < a) a = vd_fig_y[fig][p];
        if (vd_fig_y[fig][p] > b) b = vd_fig_y[fig][p];
    }
    if (cx) *cx = sx / DFR_POINTS;
    if (h) *h = b - a;
    return 1;
}
int vis_dancer_probe_inst(int inst, int *x0, int *x1)
{
    if (inst < 0 || inst >= vd_inst_n) return 0;
    int a = 9999, b = -1;
    for (int p = 0; p < DFR_POINTS; p++) {
        if (vd_ix[inst][p] < a) a = vd_ix[inst][p];
        if (vd_ix[inst][p] > b) b = vd_ix[inst][p];
    }
    if (x0) *x0 = a;
    if (x1) *x1 = b;
    return 1;
}
void vis_dancer_probe_reset(void)
{
    for (int f = 0; f < VDF_N; f++) vd_fig_init[f] = 0;
    vis_dancer_trt = VDTRT_SOLID;
}
/* v33: test hooks for the GOOM FILL treatment — force the lead's
 * treatment, and read how many 2x2 blocks the last goomfill
 * painted (proof the fill engaged, not just the fallback). */
void vis_dancer_probe_set_trt(int t) { vis_dancer_trt = t; }
int vis_dancer_probe_goom_blocks(void) { return vis_dancer_goom_blocks; }

/* ================================================================
 * v34: the CLUB stage — the tableau and the conversation,
 * defined here with the cast headers (vis_render_club calls the
 * hooks declared at the top of the cast section).
 * ================================================================ */
const uint8_t *vis_club_set_outline(int *n)
{
    if (n) *n = STG_POINTS;
    return &stg_outline[0][0];
}

/* tableau staging record (tests): intended baselines + centres */
static int club_tab_base[VDF_N], club_tab_cx[VDF_N], club_tab_loop[VDF_N];

static void vis_club_stage_fig(int slot, int fig, int li, float cx, float S,
                               float lift, float bounce, float env,
                               uint16_t rim, uint32_t tick, int playing)
{
    const uint8_t *data; int nfr, p;
    if (vis_dancer_probe_loops(fig, li, &data, &nfr) < 0) return;
    vis_dancer_calc(slot, data, nfr, tick, playing, cx, S, bounce, lift, 0);
    vis_dancer_paint(vd_ix[slot], vd_iy[slot], VDTRT_SOLID, env, rim, (int)cx);
    for (p = 0; p < DFR_POINTS; p++) {
        vd_fig_x[fig][p] = vd_ix[slot][p];
        vd_fig_y[fig][p] = vd_iy[slot][p];
    }
    vd_fig_init[fig] = 1;
    club_tab_base[fig] = (int)((float)VIS_DANCER_FLOOR - lift);
    club_tab_cx[fig] = (int)cx;
    club_tab_loop[fig] = li;
}

/* ---- the conversation: a one-shot routine. The pair performs
 * their exchange (pair_conv_frames.h: Point -> Answer ->
 * Presentation -> Squat -> Answer; 57 frames over 288 ticks =
 * 12 beats) while the club watches. Occasional by design: a
 * HOOK entry starts it whenever the cooldown has passed; a
 * chapter change is the backstop (and additionally waits for a
 * prior run or phrase 24, so a hook-less set still sees it —
 * eventually, not often). A 4-phrase cooldown follows every
 * run. The DJ's duck passage is NOT in this data and never will
 * be: it fragmented in every extraction (DUET-SOURCE.md). ---- */
#define CLUB_CONV_TICKS 288.0f
static int club_conv_active, club_conv_frame = -1, club_conv_runs;
static float club_conv_prog;
static uint32_t club_conv_last_tick;
static int club_conv_cool_until;
/* v35: the pair plays ONE venue at a time — CLUB and the DESERT
 * restaging share this gate: the beat tick at which the pair
 * last finished in the OTHER venue (and which venue it was).
 * A venue's own cooldown is its own business (CLUB keeps its
 * 4 phrases); the tour gate only stops the pair being booked
 * across town within 8 phrases of a show, and never while the
 * other venue has them on stage. */
static uint32_t pair_tour_last_end;
static int pair_tour_last_venue;   /* 1 = CLUB, 2 = DESERT */
/* v36: the dance-off's courtesy — is the conversation on? */
static int vis_club_v34_conv_update(uint32_t tick, int playing, int phrase)
{
    if (club_conv_active) {
        if (playing) club_conv_prog += (float)(tick - club_conv_last_tick);
        if (club_conv_prog >= CLUB_CONV_TICKS) {
            club_conv_active = 0;
            club_conv_frame = -1;
            club_conv_runs++;
            club_conv_cool_until = phrase + 4;
            pair_tour_last_end = tick;   /* v35: the pair played CLUB */
            pair_tour_last_venue = 1;
        } else {
            club_conv_frame = (int)(club_conv_prog / CLUB_CONV_TICKS * (float)PCV_FRAMES);
        }
    } else if (phrase >= club_conv_cool_until && !vis_desert_conv_on() &&
               (pair_tour_last_venue != 2 || tick - pair_tour_last_end >= 3072u) &&
               (vc_hook_edge ||
                (vc_chapter_edge && (club_conv_runs > 0 || phrase >= 24)))) {
        club_conv_active = 1;
        club_conv_prog = 0.0f;
        club_conv_frame = 0;
    }
    club_conv_last_tick = tick;
    return club_conv_active;
}

/* one-shot morph: like vis_dancer_calc but the frame position
 * is the caller's and the sequence never wraps. */
static void vis_conv_calc(int inst, const uint8_t *data, float fpos,
                          float cx, float S, float bounce, float lift)
{
    int k0 = (int)fpos, k1;
    float fr;
    if (k0 < 0) k0 = 0;
    if (k0 > PCV_FRAMES - 1) k0 = PCV_FRAMES - 1;
    fr = fpos - (float)k0;
    if (fr < 0.0f) fr = 0.0f;
    if (fr > 1.0f) fr = 1.0f;
    k1 = (k0 + 1 < PCV_FRAMES) ? k0 + 1 : k0;
    for (int p = 0; p < DFR_POINTS; p++) {
        const uint8_t *a = data + (k0 * DFR_POINTS + p) * 2;
        const uint8_t *b = data + (k1 * DFR_POINTS + p) * 2;
        float bx = (float)a[1] + ((float)b[1] - (float)a[1]) * fr;
        float by = (float)a[0] + ((float)b[0] - (float)a[0]) * fr;
        vd_ix[inst][p] = (int)(cx + (bx - (float)DFR_BOX_W * 0.5f) * S);
        vd_iy[inst][p] = (int)((float)VIS_DANCER_FLOOR - lift
                               - ((float)(DFR_BOX_H - 1) - by) * S - bounce);
    }
}

static void vis_club_v34_conv_draw(float env, float bounce)
{
    float fpos = club_conv_prog / CLUB_CONV_TICKS * (float)PCV_FRAMES;
    uint16_t rim = r36s_vis_part_col(vis_dancer_part, 120 + (int)(env * 120.0f));
    int p;
    vis_conv_calc(0, &pcvm_conv[0][0][0], fpos, 238.0f, 0.98f, bounce, -6.0f);
    vis_dancer_paint(vd_ix[0], vd_iy[0], VDTRT_SOLID, env, rim, 238);
    if (club_conv_prog < 24.0f)   /* the entry flash, on him */
        vis_dancer_outline(vd_ix[0], vd_iy[0], DFR_POINTS, vis_hsv(0, 0, 255));
    for (p = 0; p < DFR_POINTS; p++) {
        vd_fig_x[VDF_PAIRM][p] = vd_ix[0][p];
        vd_fig_y[VDF_PAIRM][p] = vd_iy[0][p];
    }
    vd_fig_init[VDF_PAIRM] = 1;
    vis_conv_calc(1, &pcvf_conv[0][0][0], fpos, 402.0f, 0.98f * 0.85f, bounce, -6.0f);
    vis_dancer_paint(vd_ix[1], vd_iy[1], VDTRT_SOLID, env, rim, 402);
    for (p = 0; p < DFR_POINTS; p++) {
        vd_fig_x[VDF_PAIRF][p] = vd_ix[1][p];
        vd_fig_y[VDF_PAIRF][p] = vd_iy[1][p];
    }
    vd_fig_init[VDF_PAIRF] = 1;
    club_head_turn = 48;   /* the crowd watches the exchange */
}

/* v34 test hooks: the stage transform, the tableau placements,
 * and the conversation's state. */
int vis_club_probe_stage(int *deck_y, int *booth_y)
{
    if (deck_y) *deck_y = CLUB_STG_DECK_Y;
    if (booth_y) *booth_y = CLUB_STG_BOOTH_Y;
    return 1;
}
int vis_club_probe_tableau(int fig, int *base, int *cx)
{
    if (fig != VDF_DJ && fig != VDF_PODIUML && fig != VDF_PODIUMR) return 0;
    if (!vd_fig_init[fig]) return 0;
    if (base) *base = club_tab_base[fig];
    if (cx) *cx = club_tab_cx[fig];
    return 1;
}
int vis_club_probe_conv(void) { return club_conv_active ? club_conv_frame : -1; }
int vis_club_probe_conv_runs(void) { return club_conv_runs; }
int vis_club_probe_tableau_loop(int fig)
{
    if (fig != VDF_DJ && fig != VDF_PODIUML && fig != VDF_PODIUMR) return -1;
    if (!vd_fig_init[fig]) return -1;
    return club_tab_loop[fig];
}

/* ================================================================
 * v35 (SCENE STORIES): the portable actor visit + the DESERT
 * restaging of the conversation.
 * ================================================================ */
#define VIS_VISIT_TICKS 384.0f   /* one phrase: 16 beats */

/* ---- the conversation, restaged in the DESERT: the pair's
 * one-shot at the base of the near dune, in desert light. Same
 * rarity discipline as CLUB, an 8-phrase cooldown of its own,
 * and the shared pair gate — one venue at a time. The camel,
 * if its crossing brings it near, pauses and watches (the
 * desert renderer holds it while this runs). ---- */
#define DESERT_CONV_TICKS 288.0f
static int desert_conv_active, desert_conv_frame = -1;




static int vis_desert_conv_on(void) { return desert_conv_active; }
int vis_desert_probe_conv(void) { return desert_conv_active ? desert_conv_frame : -1; }

/* v35: the cast's phrase cut, shared by the DANCER and GOOMSTAGE
 * modes so the company's clock is one clock whichever stage it
 * dances on: the rim colour's part advances, every figure's
 * outgoing outline is snapshotted as a fading afterimage, the
 * ensemble's swaps reset, the treatment advances and the cut
 * glitches. (The FK figure's own phrase business — the pose
 * swap, the spin — stays in vis_render_dancer.) */
static void vis_dancer_phrase_cut(void)
{
    int i;
    vis_dancer_part = (vis_dancer_part + 1) % 6;
    for (int f = 0; f < VDF_N; f++) {
        if (vd_fig_init[f]) {
            for (i = 0; i < DFR_POINTS; i++) {
                vd_fig_tx[f][i] = vd_fig_x[f][i];
                vd_fig_ty[f][i] = vd_fig_y[f][i];
            }
            vd_fig_trail[f] = 8;
        }
    }
    vd_ens_swaps = 0;
    vis_dancer_trt = (vis_dancer_trt + 1) % VDTRT_N;
    vis_dancer_glitch_start();
    vis_meld_trigger(vis_dancer_energy);   /* VIS rollout: phrase cuts fire the meld */
}

/* v35: the halo gobo — the WARP logo as an SD asset
 * (plates/warp_logo.png beside the theme plates), loaded once,
 * lazily, with the plates' own fallback: if the file is absent
 * or unreadable the halo renders exactly as it always has.
 * The art is downsampled once into a fixed 168x117 RGB565
 * buffer (the size it is drawn at, inside the halo's inner
 * disc). */
#define VIS_LOGO_W 168
#define VIS_LOGO_H 117
static uint16_t vis_logo_px[VIS_LOGO_W * VIS_LOGO_H];
static int vis_logo_state;   /* 0 untried, 1 loaded, -1 absent */
static void vis_logo_load(void)
{
    char path[640];
    int w = 0, h = 0, n = 0;
    unsigned char *img;
    vis_logo_state = -1;
    snprintf(path, sizeof path, "%s/plates/warp_logo.png", store_dir);
    img = stbi_load(path, &w, &h, &n, 3);
    if (!img) {
        logmsg("vis: %s — %s (the halo stays stock)\n", path, stbi_failure_reason());
        return;
    }
    for (int y = 0; y < VIS_LOGO_H; y++)
        for (int x = 0; x < VIS_LOGO_W; x++) {
            const unsigned char *p = img + ((size_t)(y * h / VIS_LOGO_H) * w + (x * w / VIS_LOGO_W)) * 3;
            vis_logo_px[y * VIS_LOGO_W + x] = C565(p[0], p[1], p[2]);
        }
    stbi_image_free(img);
    vis_logo_state = 1;
    logmsg("vis: %s loaded (%dx%d, drawn %dx%d on the halo)\n", path, w, h, VIS_LOGO_W, VIS_LOGO_H);
}
/* the gobo itself: the logo projected onto the inner disc —
 * the art's black is the stencil's mask (the disc colour shows
 * through it), the art's bright colours land at backdrop
 * brightness, breathing with the same pulse that drives the
 * inner disc's value (v_in, 30..76). Circular-clipped to the
 * disc; the dancers draw over it, in front, as always. */
static void vis_logo_gobo(int cx, int cy, uint16_t disc, int v_in)
{
    float sc = (float)v_in / 64.0f;
    int x0 = cx - VIS_LOGO_W / 2, y0 = cy - VIS_LOGO_H / 2;
    int dr = (disc >> 11) & 31, dg = (disc >> 5) & 63, db = disc & 31;
    for (int y = 0; y < VIS_LOGO_H; y++) {
        int sy = y0 + y;
        if (sy < 0 || sy > 479) continue;
        int dy = sy - cy;
        for (int x = 0; x < VIS_LOGO_W; x++) {
            int sx = x0 + x;
            if (sx < 0 || sx > 639) continue;
            int dx = sx - cx;
            if (dx * dx + dy * dy > 88 * 88) continue;
            uint16_t lp = vis_logo_px[y * VIS_LOGO_W + x];
            int lr = (lp >> 11) & 31, lg = (lp >> 5) & 63, lb = lp & 31;
            float kr = (float)lr / 31.0f, kg = (float)lg / 63.0f, kb = (float)lb / 31.0f;
            float k = kr > kg ? kr : kg;   /* the stencil: brightest channel wins */
            if (kb > k) k = kb;
            if (k <= 0.0f) continue;       /* mask black: the disc stands */
            int r = dr + (int)(((float)lr * sc - (float)dr) * k);
            int g = dg + (int)(((float)lg * sc - (float)dg) * k);
            int b = db + (int)(((float)lb * sc - (float)db) * k);
            if (r < 0) r = 0; if (r > 31) r = 31;
            if (g < 0) g = 0; if (g > 63) g = 63;
            if (b < 0) b = 0; if (b > 31) b = 31;
            frame640[sy * 640 + sx] = (uint16_t)((r << 11) | (g << 5) | b);
        }
    }
}

static void vis_render_dancer(float env, int beat)
{
    const float D2R = (float)M_PI / 180.0f;
    uint32_t tick = r36s_beat_tick();
    int beatcount = (int)(tick / 24u);
    float phase = (float)(tick % 24u) / 24.0f;         /* 0..1 through the beat */
    float level = vis_level();
    float bass = (vis_bar[0] + vis_bar[1] + vis_bar[2] + vis_bar[3]) * 0.25f;
    float hat = (vis_bar[19] + vis_bar[20] + vis_bar[21] + vis_bar[22] + vis_bar[23]) * 0.2f;
    int playing = ps_playing();
    int i;

    if (!vis_dancer_init) {
        vis_dancer_init = 1;
        vis_dancer_cur = vis_dancer_tgt = vis_dposes[VDP_GROOVE];
        vis_dancer_back_pending = vis_dposes[VDP_GROOVE];
    }
    vis_dancer_frame++;

    /* --- energy: the smoothed level; a stopped engine idles --- */
    {
        float tgt_e = playing ? level * 1.9f : 0.07f;
        if (tgt_e > 1.0f) tgt_e = 1.0f;
        vis_dancer_energy += (tgt_e - vis_dancer_energy) * 0.05f;
    }
    float energy = vis_dancer_energy;
    float amp = 0.35f + 0.65f * energy;                /* overlay amplitude */

    /* --- chapter change: spin + a fresh pose --- */
    {
        int chap = -1;
        r36s_expect("chapter", &chap);
        if (vis_dancer_last_chapter < 0) vis_dancer_last_chapter = chap;
        else if (chap != vis_dancer_last_chapter) {
            vis_dancer_last_chapter = chap;
            if (vis_dancer_spin < 0.0f) vis_dancer_spin = 0.0f;
            vis_dancer_pick();
            vis_dancer_glitch_start();          /* the lead tears on a chapter cut */
        }
    }

    /* --- the scheduler, on the beat --- */
    if (beat && playing) {
        int bar = beatcount / 4;
        if (vis_dancer_last_bar < 0) vis_dancer_last_bar = bar;
        if (bar != vis_dancer_last_bar) {
            vis_dancer_last_bar = bar;
            if (bar % 4 == 0) {                        /* phrase boundary */
                /* backing dancer: the pending pose becomes active
                 * (it dances a phrase behind the lead); pick next. */
                vis_dancer_tgt = vis_dancer_back_pending;
                if ((vis_dancer_rand() % 100u) < 85u) vis_dancer_pick();
                /* the cast's cut (v35: shared with GOOMSTAGE —
                 * see vis_dancer_phrase_cut). */
                vis_dancer_phrase_cut();
                if (energy > 0.55f && vis_dancer_spin < 0.0f
                    && (vis_dancer_rand() % 100u) < 30u)
                    vis_dancer_spin = 0.0f;
            }
        }
        /* a bass-heavy last beat of the bar arms a fill jump */
        if (beatcount % 4 == 3 && bass > 0.72f) vis_dancer_jump_pending = 1;
        if (vis_dancer_jump_pending && vis_dancer_jump < 0.0f && energy > 0.4f) {
            vis_dancer_jump = 0.0f;
            vis_dancer_jump_pending = 0;
            vis_dancer_glitch_start();          /* fills tear the lead, briefly */
        }
        /* rare tears on high-energy peaks */
        if (energy > 0.8f && (vis_dancer_rand() % 100u) < 6u)
            vis_dancer_glitch_start();
    }

    /* --- ease toward the pose (the SOTA morph) --- */
    vis_dancer_ease(&vis_dancer_cur, &vis_dancer_tgt, 0.30f);
    struct vis_dpose p = vis_dancer_cur;

    /* --- continuous overlays on the beat phase --- */
    float w2 = 2.0f * (float)M_PI * phase;
    p.lean   += 3.0f * sinf(w2) * amp;
    p.pelvis += 4.0f * sinf(w2) * amp;
    p.head   += 7.0f * env + 2.0f * sinf(2.0f * w2);
    {
        float swing = 9.0f * sinf(w2) * amp;
        p.sh_l += swing;
        p.sh_r -= swing;
        float shim = hat * 16.0f * sinf(2.0f * w2);
        p.el_l += shim;
        p.el_r -= shim;
    }
    float lift = sinf((float)M_PI * phase);            /* peaks mid-beat */
    if (beatcount % 2 == 0) { p.knee_l += 15.0f * lift * amp; p.hip_l += 6.0f * lift * amp; }
    else                    { p.knee_r += 15.0f * lift * amp; p.hip_r += 6.0f * lift * amp; }
    p.knee_l += env * 6.0f;
    p.knee_r += env * 6.0f;
    p.knee_l += p.crouch * 34.0f;
    p.knee_r += p.crouch * 34.0f;

    /* --- spin / jump envelopes --- */
    float squash = vis_dancer_face;
    if (vis_dancer_spin >= 0.0f) {
        vis_dancer_spin += 1.0f / 9.0f;
        if (vis_dancer_spin >= 1.0f) {
            vis_dancer_spin = -1.0f;
            vis_dancer_face = -vis_dancer_face;
            squash = vis_dancer_face;
        } else {
            squash = vis_dancer_face * cosf(vis_dancer_spin * (float)M_PI);
        }
    }
    float jump_y = 0.0f, jump_bell = 0.0f;
    if (vis_dancer_jump >= 0.0f) {
        vis_dancer_jump += 1.0f / 10.0f;
        if (vis_dancer_jump >= 1.0f) vis_dancer_jump = -1.0f;
        else {
            jump_bell = sinf(vis_dancer_jump * (float)M_PI);
            jump_y = jump_bell * (24.0f + 26.0f * energy);
            p.sh_l += (150.0f - p.sh_l) * jump_bell * 0.8f;
            p.sh_r += (150.0f - p.sh_r) * jump_bell * 0.8f;
            p.knee_l += jump_bell * 26.0f;
            p.knee_r += jump_bell * 26.0f;
        }
    }

    /* --- forward kinematics --- */
    enum { HC, NK, HD, SL, EL, WL, SR, ER, WR, PL, KL, AL, PR, KR, AR, NJ };
    int jx[NJ], jy[NJ];
    float hx = 320.0f + 12.0f * sinf(vis_dancer_frame * 0.008f);
    float hy = VIS_DANCER_FLOOR - 96.0f + p.crouch * 12.0f
             + env * (3.0f + 7.0f * energy) - jump_y;
    float sl = sinf(p.lean * D2R), cl = cosf(p.lean * D2R);
    float sp = sinf(p.pelvis * D2R), cp = cosf(p.pelvis * D2R);
    jx[HC] = (int)hx; jy[HC] = (int)hy;
    jx[PL] = (int)(hx - cp * 11.0f); jy[PL] = (int)(hy - sp * 11.0f);
    jx[PR] = (int)(hx + cp * 11.0f); jy[PR] = (int)(hy + sp * 11.0f);
    jx[NK] = (int)(hx + sl * 62.0f); jy[NK] = (int)(hy - cl * 62.0f);
    jx[SL] = (int)(jx[NK] - cl * 17.0f); jy[SL] = (int)(jy[NK] - sl * 17.0f);
    jx[SR] = (int)(jx[NK] + cl * 17.0f); jy[SR] = (int)(jy[NK] + sl * 17.0f);
    jx[HD] = (int)(jx[NK] + sl * 21.0f + cl * sinf(p.head * D2R) * 9.0f);
    jy[HD] = (int)(jy[NK] - cl * 21.0f + sl * sinf(p.head * D2R) * 9.0f);
    /* arms: angle from straight down, + = outward and up; the
     * elbow bend folds the forearm back toward the body */
    {
        float a = p.sh_l * D2R, b = (p.sh_l - p.el_l) * D2R;
        jx[EL] = (int)(jx[SL] - sinf(a) * 40.0f); jy[EL] = (int)(jy[SL] + cosf(a) * 40.0f);
        jx[WL] = (int)(jx[EL] - sinf(b) * 38.0f); jy[WL] = (int)(jy[EL] + cosf(b) * 38.0f);
        a = p.sh_r * D2R; b = (p.sh_r - p.el_r) * D2R;
        jx[ER] = (int)(jx[SR] + sinf(a) * 40.0f); jy[ER] = (int)(jy[SR] + cosf(a) * 40.0f);
        jx[WR] = (int)(jx[ER] + sinf(b) * 38.0f); jy[WR] = (int)(jy[ER] + cosf(b) * 38.0f);
    }
    /* legs: the shin folds back toward vertical as the knee bends */
    {
        float kl = p.knee_l > 60.0f ? 60.0f : p.knee_l;
        float kr = p.knee_r > 60.0f ? 60.0f : p.knee_r;
        float a = p.hip_l * D2R, b = p.hip_l * (1.0f - 0.7f * kl / 60.0f) * D2R;
        jx[KL] = (int)(jx[PL] - sinf(a) * 52.0f); jy[KL] = (int)(jy[PL] + cosf(a) * 52.0f);
        jx[AL] = (int)(jx[KL] - sinf(b) * 52.0f); jy[AL] = (int)(jy[KL] + cosf(b) * 52.0f);
        a = p.hip_r * D2R; b = p.hip_r * (1.0f - 0.7f * kr / 60.0f) * D2R;
        jx[KR] = (int)(jx[PR] + sinf(a) * 52.0f); jy[KR] = (int)(jy[PR] + cosf(a) * 52.0f);
        jx[AR] = (int)(jx[KR] + sinf(b) * 52.0f); jy[AR] = (int)(jy[KR] + cosf(b) * 52.0f);
    }
    /* ground clamp: the lower foot rests on the floor (off while
     * a jump is airborne) */
    if (vis_dancer_jump < 0.0f) {
        int low = jy[AL] > jy[AR] ? jy[AL] : jy[AR];
        int dy = VIS_DANCER_FLOOR - low;
        for (i = 0; i < NJ; i++) jy[i] += dy;
    }
    /* spin squash around the body's centre line */
    if (squash < 0.999f) {
        for (i = 0; i < NJ; i++)
            jx[i] = (int)hx + (int)((jx[i] - (int)hx) * squash);
    }

    /* --- the stage --- */
    for (i = 0; i < 16; i++) {
        float t = (float)i / 15.0f;
        frect(0, i * 30, 640, 30,
              vis_hsv(262 - (int)(14.0f * t), 190, 13 + (int)(13.0f * t)));
    }
    frect(0, VIS_DANCER_FLOOR, 640, 480 - VIS_DANCER_FLOOR, vis_hsv(258, 170, 17));
    /* halo + rings behind the lead, swelling on the beat */
    {
        int cx = (int)(336.0f + 6.0f * sinf((float)vis_dancer_frame * 0.01f)), cy = jy[HC] - 40;
        int v_in = 30 + (int)(env * 30.0f) + (int)(energy * 16.0f);
        vis_disc(cx, cy, 128, r36s_vis_part_col(vis_dancer_part, 20 + (int)(env * 22.0f) + (int)(energy * 14.0f)));
        vis_disc(cx, cy, 88, r36s_vis_part_col(vis_dancer_part, v_in));
        /* v35: the WARP logo as a gobo on the inner disc (Ian:
         * "what is the central circle?? could it have the warp
         * logo scaled on it?") — absent asset, stock halo. */
        if (vis_logo_state == 0) vis_logo_load();
        if (vis_logo_state > 0)
            vis_logo_gobo(cx, cy, r36s_vis_part_col(vis_dancer_part, v_in), v_in);
        uint16_t rc = r36s_vis_part_col((vis_dancer_part + 3) % 6, 52 + (int)(env * 40.0f));
        vis_circle(cx, cy, 104 + (int)(env * 7.0f), rc);
        vis_circle(cx, cy, 148 + (int)(env * 10.0f), dim565(rc));
    }
    /* floor glow pool + the floor line */
    vis_disc((int)(336.0f + 6.0f * sinf((float)vis_dancer_frame * 0.01f)), VIS_DANCER_FLOOR + 4, 34, r36s_vis_part_col(vis_dancer_part, 34 + (int)(env * 26.0f)));
    frect(0, VIS_DANCER_FLOOR, 640, 2, vis_hsv(255, 120, 40 + (int)(env * 50.0f)));
    /* stage lights: one per band along the floor's front edge */
    for (i = 0; i < 24; i++) {
        int v = 36 + (int)(vis_bar[i] * 200.0f);
        vis_disc(16 + i * 26, 468, 3, r36s_vis_part_col(i % 6, v));
    }

    /* --- the backing dancer: the v1 FK figure, remapped smaller
     * and stage-left, dimmer — rim pass, then the silhouette.
     * vis2: it backs HER's solos only (cast slot 0); in duet,
     * ensemble and event phrases the traced cast is the show. --- */
    if ((int)((tick / 24u) / 16u) % 10 == 0) {
        const float BS = 0.62f;
        for (i = 0; i < NJ; i++) {
            jx[i] = 150 + (int)((jx[i] - 320) * BS);
            jy[i] = VIS_DANCER_FLOOR - (int)((VIS_DANCER_FLOOR - jy[i]) * BS);
        }
        int rx[NJ], ry[NJ];
        for (i = 0; i < NJ; i++) { rx[i] = jx[i] - 2; ry[i] = jy[i] - 2; }
        vis_dancer_wscale = BS;
        vis_dancer_draw(rx, ry, r36s_vis_part_col(vis_dancer_part, 52 + (int)(env * 40.0f)));
        vis_dancer_draw(jx, jy, vis_hsv(268, 160, 17));
        vis_dancer_wscale = 1.0f;
        /* feet: a tick forward from each ankle */
        int fd = squash >= 0.0f ? 7 : -7;
        vis_dancer_seg(jx[AL], jy[AL], jx[AL] + fd, jy[AL] + 1, 5, 4, vis_hsv(268, 160, 17));
        vis_dancer_seg(jx[AR], jy[AR], jx[AR] + fd, jy[AR] + 1, 5, 4, vis_hsv(268, 160, 17));
    }

    /* --- v33: GOOM FILL steps the Goom engine on the phrases
     * that stage it — the lead's own treatment, or any of the
     * ensemble's three assignments. The buffer then holds a live
     * Goom frame for vis_dancer_goomfill to sample. --- */
    {
        int slot = (int)((tick / 24u) / 16u) % 10;
        int need = (vis_dancer_trt == VDTRT_GOOM);
        if (slot == 8) {
            for (int k = 0; k < 3 && !need; k++)
                if ((vis_dancer_trt + k) % VDTRT_N == VDTRT_GOOM) need = 1;
        }
        if (need) vis_goom_step();
    }

    /* --- the cast: this phrase's traced figures under their
     * treatments (SOLID / INVERT / MOIRE / OUTLINE / GOOM, per-figure in
     * ensemble phrases), glitch and afterimages woven in --- */
    vis_meld_level = 0.8f;
    vis_dancer_stage(env, energy, tick, playing);
}

/* ================================================================
 * v35: GOOMSTAGE (mode 41) — the DANCER turned inside out (Ian:
 * "another vis based on the dancer vis but inverted, so that it
 * is goom layer but the dancers are silhouettes overlayed,
 * rather than the goom layer showing on them"). The Goom field
 * is the stage; the same company, the same 15-phrase rotation,
 * staging and beat-lock, dances OVER it as near-black
 * silhouettes with part-colour rims (vis_dancer_paint_silh).
 * The scheduler state is the DANCER mode's own (the phrase cut
 * is shared — vis_dancer_phrase_cut), so flipping between the
 * two stages never restarts the show. The FK figure and the
 * DANCER stage set (halo, floor, lights) are that mode's own
 * dressing and are not drawn here. Treatments shipped: dark
 * SOLID, outline emphasis (for the rotation's OUTLINE/MOIRE
 * slots), GLITCH slices, AFTERIMAGE — MOIRE and GOOM FILL do
 * not apply, the inversion is the point.
 * ================================================================ */
static void vis_render_goomstage(float env, int beat)
{
    uint32_t tick = r36s_beat_tick();
    int beatcount = (int)(tick / 24u);
    float level = vis_level();
    int playing = ps_playing();

    vis_dancer_frame++;
    /* energy: the same smoothing as the DANCER mode (shared state) */
    {
        float tgt_e = playing ? level * 1.9f : 0.07f;
        if (tgt_e > 1.0f) tgt_e = 1.0f;
        vis_dancer_energy += (tgt_e - vis_dancer_energy) * 0.05f;
    }
    /* chapter change: the cast tears on the cut, as on the
     * DANCER stage (the FK pose/spin business is that mode's). */
    {
        int chap = -1;
        r36s_expect("chapter", &chap);
        if (vis_dancer_last_chapter < 0) vis_dancer_last_chapter = chap;
        else if (chap != vis_dancer_last_chapter) {
            vis_dancer_last_chapter = chap;
            vis_dancer_glitch_start();
        }
    }
    if (beat && playing) {
        int bar = beatcount / 4;
        if (vis_dancer_last_bar < 0) vis_dancer_last_bar = bar;
        if (bar != vis_dancer_last_bar) {
            vis_dancer_last_bar = bar;
            if (bar % 4 == 0) vis_dancer_phrase_cut();
        }
        /* rare tears on high-energy peaks, as the DANCER mode */
        if (vis_dancer_energy > 0.8f && (vis_dancer_rand() % 100u) < 6u)
            vis_dancer_glitch_start();
    }

    vis_goom_field();
    vis_meld_level = 0.8f;
    vd_silh = 1;
    vis_dancer_stage(env, vis_dancer_energy, tick, playing);
    vd_silh = 0;
}

/* ================================================================
 * v35: GOOMCUBE (mode 42) — a tumbling cube over the Goom field,
 * a dancer glued to each face (Ian: "can we do a tumbling 3d
 * cube with occlusion and a dancer on each face of the cube?
 * again on a goom layer?").
 *
 * Occlusion is exact by construction: the six face normals are
 * rotated with the cube, a face shows only when its normal
 * points at the camera (nz < 0), and the visible faces (three
 * at any generic angle) are filled far-to-near (painter's
 * order) with opaque quads — nothing behind can bleed through.
 * Each dancer's 64-point outline is mapped onto its face's
 * plane in cube space (u along the face's right, v up, the
 * traced box inset to 0.90 of the half-size), rotated and
 * perspective-projected with the face — no texture buffers;
 * containment is preserved by the projection, so a figure can
 * never spill off its face. Faces: +Z HER, -Z HIM, +X HER 2,
 * -X SOLO-F, +Y DUET-L, -Y PAIR-F — the six most readable
 * loops, each on the shared 2-beat morph clock.
 * ================================================================ */





/* the visible faces for a tumble angle, in painter's order
 * (far first). Returns the count (3 at generic angles); cz[]
 * receives each face's rotated normal z (centroid depth). */
/* ================================================================
 * v37: DANCEFLOOR (mode 43) — Ian's design, dictated 2026-12-09:
 * the club stage brought home as a room of its own. The traced
 * stage trio — the DJ at her booth, a podium dancer either side —
 * stands in the UPPER screen, full-time and continuous (not a
 * rotation cameo: the v36 DANCER stage phrase showed her for
 * half a minute in seven, and Ian could not find her). Below,
 * the dance floor: a CROWD of the Warp actors at ONE uniform
 * scale, each on their own loop phase and treatment. Over the
 * top, a mirror ball — present but MUTED (Ian: "fairly muted
 * over the top of everything otherwise it would be too much"):
 * dim silver, dim facets, a few faint sparkles. Behind the
 * stage, the Goom field at half brightness as the lit back wall
 * (the GOOMSTAGE pattern: the field behind, the cast in front,
 * readability is the law).
 *
 * Layout (640x480): the set (stage_geometry.h, 256x144 box) at
 * scale 1.45, top y=30 — it spans y 30..239, deck line at 153,
 * booth line at 148. The DJ stands a touch larger than the
 * podium dancers (0.44 vs 0.40 — she is a torso in her data and
 * the v34/v36 lesson is that she must never read small). The
 * crowd's feet are on the shared floor (VIS_DANCER_FLOOR, 434)
 * at the uniform scale DF_CROWD_S; heads land near y 280, clear
 * of the stage. The ball hangs at top centre (320, 44), r 13,
 * drawn after the set and backdrop but BEFORE the cast, so no
 * figure is ever washed by it; only the sparkles ride over the
 * cast, at a whisper.
 * ================================================================ */
#define DF_STG_SS    1.45f
#define DF_STG_TOP   30
#define DF_STG_X0    134   /* (640 - 256*1.45) / 2 = 134.4 */
#define DF_STG_DECK_Y  (DF_STG_TOP + 123)   /* 85 * 1.45 = 123.25 */
#define DF_STG_BOOTH_Y (DF_STG_TOP + 118)   /* 82 * 1.45 = 118.9 */
#define DF_STG_PDL_CX  (DF_STG_X0 + 136)    /* 94 * 1.45 = 136.3 */
#define DF_STG_DJ_CX   (DF_STG_X0 + 205)    /* 142 * 1.45 = 205.9 */
#define DF_STG_PDR_CX  (DF_STG_X0 + 268)    /* 185 * 1.45 = 268.25 */
#define DF_DJ_S      0.44f
#define DF_PODIUM_S  0.40f
#define DF_CROWD_S   0.60f
#define DF_CROWD_N   6

static uint32_t vis_df_frame;
static float df_ball_spin;
/* last-render layer stats, for the unit tests (the findability
 * lesson: assert the layers, not just the mode's existence) */
static int df_stat_crowd, df_stat_stage, df_stat_ball, df_stat_goom;
static float df_stat_s[DF_CROWD_N];

int vis_df_probe(int *crowd, float *scales, int *stage, int *ball, int *goom)
{
    if (crowd) *crowd = df_stat_crowd;
    if (scales) for (int i = 0; i < DF_CROWD_N; i++) scales[i] = df_stat_s[i];
    if (stage) *stage = df_stat_stage;
    if (ball) *ball = df_stat_ball;
    if (goom) *goom = df_stat_goom;
    return 1;
}

/* the Goom field as the room's lit back wall: the upper band
 * only (screen y 0..243), dimmed one half-step so the cast owns
 * the light, with the title strip kept solid while the chrome
 * is up (vis_goom_field's rule). */
static void vis_df_goom_band(void)
{
    vis_goom_step();
    if (!vis_goom) return;
    df_stat_goom = 1;
    for (int y = 0; y < 61; y++) {
        const uint32_t *src = vis_goom_buf + (size_t)y * VIS_GOOM_W;
        for (int x = 0; x < VIS_GOOM_W; x++) {
            uint32_t px = src[x];
            uint16_t c = (uint16_t)((((px >> 19) & 0x1Fu) << 11)
                                  | (((px >> 10) & 0x3Fu) << 5)
                                  | ((px >> 3) & 0x1Fu));
            c = dim565(c);
            for (int dy = 0; dy < 4; dy++) {
                uint16_t *row = frame640 + (4 * y + dy) * 640 + 4 * x;
                row[0] = c; row[1] = c; row[2] = c; row[3] = c;
            }
        }
    }
    if (!idle_active)
        frect(0, 0, 640, 26, r36s_vis_part_col(1, 14));
}

/* the mirror ball, muted: a dim silver disc, sparse dim facets
 * turning slowly, a gentle swing. No halo flash (CLUB's ball
 * flashes; this one must not). Peak value anywhere is 89 of
 * 255 — it hangs over the room, never over the cast's light. */
static void vis_df_ball(float env)
{
    df_ball_spin += 0.020f + env * 0.030f;
    int cx = 320 + (int)(5.0f * sinf(df_ball_spin * 0.37f));
    int cy = 44, r = 13;
    vis_line(cx, 26, cx, cy - r, vis_hsv(0, 0, 38));
    vis_disc(cx, cy, r, vis_hsv(0, 0, 50));
    float cs = cosf(df_ball_spin), sn = sinf(df_ball_spin);
    for (int fr = -2; fr <= 2; fr++) {
        for (int fc = -2; fc <= 2; fc++) {
            int rx = (int)(fc * 5 * cs - fr * 5 * sn);
            int ry = (int)(fc * 5 * sn + fr * 5 * cs);
            if (rx * rx + ry * ry > 10 * 10) continue;
            int v = 56 + ((fc * 37 + fr * 61 + (int)(df_ball_spin * 40.0f)) & 31);
            frect(cx + rx - 2, cy + ry - 2, 4, 4, vis_hsv(0, 0, v));
        }
    }
    df_stat_ball = 1;
}

/* one crowd dancer: the shared machinery (vd_fig_loop picks the
 * figure's loop for the phrase; vis_dancer_calc places it on
 * the floor; vis_dancer_paint dresses it), staged and painted
 * in one pass, its outline kept as the figure's primary. */
static void vis_df_crowd_fig(int slot, int fig, int trt, float cx, float S,
                             float bounce, float env, uint16_t rim,
                             uint32_t tick, int playing, uint32_t toff)
{
    const uint8_t *data; int nfr, p;
    int phrase = (int)((tick / 24u) / 16u);
    vd_fig_loop(fig, phrase, &data, &nfr);
    vis_dancer_calc(slot, data, nfr, tick, playing, cx, S, bounce, 0.0f, toff);
    vis_dancer_paint(vd_ix[slot], vd_iy[slot], trt, env, rim, (int)cx);
    for (p = 0; p < DFR_POINTS; p++) {
        vd_fig_x[fig][p] = vd_ix[slot][p];
        vd_fig_y[fig][p] = vd_iy[slot][p];
    }
    vd_fig_init[fig] = 1;
}

static void vis_render_dancefloor(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    int phrase = (int)((tick / 24u) / 16u);
    int i;
    vis_dancer_frame++;   /* the stopped-engine morph clock, shared */
    vis_df_frame++;
    vis_cast_update();    /* the cast's ears */
    df_stat_crowd = 0; df_stat_stage = 0; df_stat_ball = 0; df_stat_goom = 0;

    /* --- the room: the Goom back wall above, the floor below --- */
    vis_df_goom_band();
    frect(0, 244, 640, 236, vis_hsv(265, 200, 16));
    vis_line(0, 244, 640, 244, vis_hsv(265, 150, 58));
    {
        static const int frows[] = { 292, 344, 398 };
        for (i = 0; i < 3; i++)
            vis_line(0, frows[i], 640, frows[i], vis_hsv(280, 180, 32));
    }
    vis_line(0, VIS_DANCER_FLOOR, 640, VIS_DANCER_FLOOR, vis_hsv(265, 150, 66));

    /* --- max2: THE WHOLE STAGE as one actor across the top
     * half (replacing the separated set + stage trio — the GIF
     * is one actor, not pieces), then the ball over the room.
     * The crowd below is untouched. --- */
    vis_stage_actor_draw(74, 2, 0.48f, tick, playing);
    df_stat_stage = 1;
    vis_stage_twinkles(74, 2, 492, 170, vis_df_frame);
    vis_df_ball(env);

    /* --- the dance floor: the crowd, ONE uniform scale for
     * every dancer (Ian explicit), each on their own loop phase
     * and treatment, in their own part colour — a crowd, not a
     * clone chorus. The shared envelope breathing applies to all
     * alike, so they stay the same size as each other at every
     * instant. --- */
    {
        static const int figs[DF_CROWD_N] = { VDF_HER, VDF_HIM, VDF_HER2,
                                              VDF_SOLOF, VDF_DUETL, VDF_PAIRF };
        static const int trts[DF_CROWD_N] = { VDTRT_SOLID, VDTRT_OUTLINE, VDTRT_INVERT,
                                              VDTRT_SOLID, VDTRT_OUTLINE, VDTRT_INVERT };
        float S = DF_CROWD_S * (1.0f + 0.05f * env);
        float bounce = env * 5.0f;
        for (i = 0; i < DF_CROWD_N; i++) {
            float cx = 72.0f + (float)i * 102.0f;
            uint16_t rim = r36s_vis_part_col(i, 140 + (int)(env * 110.0f));
            vis_df_crowd_fig(i % VD_MAX_INST, figs[i], trts[i], cx, S,
                             bounce, env, rim, tick, playing, (uint32_t)(i * 8));
            df_stat_s[i] = S;
            df_stat_crowd++;
        }
    }

    /* --- the ball's sparkles, over everything, at a whisper --- */
    for (i = 0; i < 5; i++) {
        float tw = sinf(df_ball_spin * (0.9f + 0.13f * (float)i) + (float)i * 2.4f);
        if (tw < 0.55f) continue;
        int sx = 320 + (int)(sinf(df_ball_spin * 0.53f + (float)i * 1.7f) * (56.0f + 20.0f * (float)i));
        int sy = 58 + (int)((float)((vis_df_frame / 7u + (unsigned)(i * 29)) % 120u));
        frect(sx, sy, 2, 2, vis_hsv(0, 0, 72));
    }
}

/* ================================================================
 * v29e: the unified lower knob strip — the firmware frame's
 * bottom row, drawn on every host page so paging between a
 * firmware page and a host page no longer breaks the frame.
 * Geometry is the firmware's own: the LCD knob row sits at LCD
 * (6+i*59, 194) with its values at LCD y 209; the LCD is copied
 * x2 into the frame, so names land at frame (12+i*118, 390) and
 * values at (12+i*118, 418), size 2 — the same cells render_live
 * touches up on firmware pages (the selected knob's name red,
 * 0xF800; unselected names dim, as in the host's KNOB lines).
 * Content is the underlying page's real knobs: every host page
 * overlays GLOBAL, so the strip shows GLOBAL's K1..K4 names and
 * live values — and the right stick really does turn them from
 * any host page, so the strip tells the truth. Two pages
 * override cells through host_strip_cell (part_macro.c): DICE
 * puts SIDES in K1 (the stick sets it there, K1 selected), and
 * MACRO shows its parameter window (its stick flow is the param
 * flow). On VIS a fifth cell at x 486 — the live panel's column
 * on firmware pages — carries CYCLE, the VIS page's own toggle
 * (B on the page; in the saver, A and B step by hand). The idle
 * screensaver does NOT draw this strip: the saver stays a
 * frameless pure picture (the v27 rule, reaffirmed in v29e).
 * ================================================================ */
static void knob_strip_draw(void)
{
    /* v32 (theming v2): the strip's per-theme treatment (ch_style,
     * part_theme.c). Presence, geometry and truthfulness are the
     * v29e frame's — only the styling moves: a band, rules, an
     * inverted/blocked/underlined selected cell. NEON is CH_PLAIN,
     * the stock look. Block styles draw the cell in ch_sel with
     * ch_band as the ink on it. */
    if (ch_style == CH_BAND)
        frect(0, 386, 640, 50, ch_band);
    if (ch_style == CH_DBLRULE) {
        frect(0, 383, 640, 2, ch_sel);
        frect(0, 387, 640, 1, ch_sel);
    }
    if (ch_style == CH_CELLRULES)
        for (int k = 1; k < 5; k++)
            frect(6 + k * 118, 388, 1, 44, ch_dim);
    for (int k = 0; k < 4; k++) {
        const char *nm = NULL;
        char val[32];
        int sel = (k == knob_sel);
        val[0] = 0;
        if (!host_strip_cell(k, &nm, val, sizeof val, &sel)) {
            nm = r36s_knob_name(k);
            r36s_knob_value(k, val, sizeof val);
        }
        if (!nm || !nm[0]) continue;
        int x = 12 + k * 118;
        int block = sel && (ch_style == CH_INVERT || ch_style == CH_BLOCK || ch_style == CH_GOLDBLOCK);
        if (block)
            frect(x - 5, 387, 116, 46, ch_sel);
        if (sel && ch_style == CH_TICKS) {
            frect(x - 5, 387, 12, 2, ch_sel); frect(x - 5, 387, 2, 12, ch_sel);
            frect(x + 99, 387, 12, 2, ch_sel); frect(x + 109, 387, 2, 12, ch_sel);
            frect(x - 5, 431, 12, 2, ch_sel); frect(x - 5, 421, 2, 12, ch_sel);
            frect(x + 99, 431, 12, 2, ch_sel); frect(x + 109, 421, 2, 12, ch_sel);
        }
        if (sel && ch_style == CH_BRACKETS) {
            frect(x - 6, 387, 2, 47, ch_sel); frect(x - 6, 387, 10, 2, ch_sel); frect(x - 6, 432, 10, 2, ch_sel);
            frect(x + 112, 387, 2, 47, ch_sel); frect(x + 104, 387, 10, 2, ch_sel); frect(x + 104, 432, 10, 2, ch_sel);
        }
        uint16_t nmcol = block ? ch_band : sel ? (ch_style == CH_UNDERLINE ? C_TEXT : ch_sel) : C_DIMT;
        ftext(x, 390, 2, nmcol, nm);
        if (sel && ch_style == CH_UNDERLINE)
            frect(x, 402, ftext_w(nm, 2), 2, ch_sel);
        if (val[0]) {
            int vx = x;
            if (ch_style == CH_DBLRULE) {   /* INFRA: values right-aligned in their cells */
                int vw = ftext_w(val, 2);
                if (vw < 106) vx = x + 106 - vw;
            }
            ftext(vx, 418, 2, block ? ch_band : C_TEXT, val);
        }
    }
    if (vis_active) {
        int on = vis_cycle_on();
        ftext(486, 390, 2, on ? C_LATCH : C_DIMT, "CYCLE");
        ftext(486, 418, 2, C_TEXT, on ? "ON" : "OFF");
    }
}

/* ================================================================
 * VIS rollout scenes (2026-12-17): five staged environments + the
 * DANCING CATS mode. Shared prologue copied from vis_render_goomstage:
 * vis_dancer_frame++, shared energy smoothing toward level,
 * chapter-change -> glitch (+meld), phrase boundary while playing
 * -> vis_dancer_phrase_cut(). Each scene paints a layered backdrop,
 * stages the full actor company via vis_dancer_stage, then adds its
 * own light/particle layer. Cheap primitives only, seeded LCG,
 * no heap, no per-pixel floating point.
 * ================================================================ */
static uint32_t vis_scene_seed = 424243u;
static uint32_t vis_scene_rand(void)
{
    vis_scene_seed = vis_scene_seed * 1664525u + 1013904223u;
    return vis_scene_seed >> 8;
}
static float vis_scene_begin(float meld_scale)
{
    uint32_t tick = r36s_beat_tick();
    int beatcount = (int)(tick / 24u);
    int playing = ps_playing();
    vis_meld_level = meld_scale;
    vis_steer_pan = idle_active ? (int)(vis_steer_lx * 30.0f) : 0;
    vis_dancer_frame++;
    {
        float tgt_e = playing ? vis_level() * 1.9f : 0.07f;
        if (tgt_e > 1.0f) tgt_e = 1.0f;
        vis_dancer_energy += (tgt_e - vis_dancer_energy) * 0.05f;
    }
    {
        int chap = -1;
        r36s_expect("chapter", &chap);
        if (vis_dancer_last_chapter < 0) vis_dancer_last_chapter = chap;
        else if (chap != vis_dancer_last_chapter) {
            vis_dancer_last_chapter = chap;
            vis_dancer_glitch_start();
            vis_meld_trigger(vis_dancer_energy);
        }
    }
    /* phrase boundary: reuse the beat scheduler state via a local
     * bar tracker keyed on the shared last-bar is DANCER's own, so
     * scenes track bars through vis_beat's caller env: use the
     * tick-derived bar directly against a scene static. */
    {
        static int scene_last_bar = -1;
        int bar = beatcount / 4;
        if (scene_last_bar < 0) scene_last_bar = bar;
        if (bar != scene_last_bar) {
            scene_last_bar = bar;
            if (bar % 4 == 0 && playing) vis_dancer_phrase_cut();
        }
    }
    return vis_dancer_energy;
}
static void vis_scene_gradient(int h0, int s0, int v0, int h1, int v1)
{
    for (int i = 0; i < 16; i++) {
        float t = (float)i / 15.0f;
        frect(0, i * 30, 640, 30, vis_hsv(h0 + (int)((h1 - h0) * t), s0,
              v0 + (int)((v1 - v0) * t)));
    }
}
static void vis_scene_stars(int n, int ymax, uint32_t seed)
{
    uint32_t s = seed;
    for (int i = 0; i < n; i++) {
        s = s * 1664525u + 1013904223u; int x = (int)((s >> 8) % 640u);
        s = s * 1664525u + 1013904223u; int y = (int)((s >> 8) % (uint32_t)ymax);
        s = s * 1664525u + 1013904223u; int v = 60 + (int)((s >> 8) % 160u);
        if (((vis_dancer_frame + i) & 15) == 0) v = v / 2;
        fpx(x + vis_steer_pan, y, vis_hsv(220, 40, v));
        if (v > 180) fpx(x + vis_steer_pan + 1, y, vis_hsv(220, 40, v / 2));
    }
}
static void vis_scene_ellipse(int cx, int cy, int rx, int ry, uint16_t c)
{
    for (int dy = -ry; dy <= ry; dy++) {
        int w = rx * (ry - (dy < 0 ? -dy : dy)) / (ry > 0 ? ry : 1);
        frect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

/* --- WAREHOUSE RAIN --- */
static void vis_render_warehouse(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    float energy = vis_scene_begin(1.0f);
    int pan = vis_steer_pan;
    int vpx = 320 + pan, vpy = 190;
    vis_scene_gradient(255, 120, 10, 255, 22);
    /* back wall + converging side columns */
    frect(140 + pan, 90, 360, 250, vis_hsv(255, 90, 26));
    for (int i = 0; i < 4; i++) {
        int bx = 40 + i * 30, tx = 150 + i * 22;
        int px[4] = { bx + pan, bx + 26 + pan, tx + 16 + pan, tx + pan };
        int py[4] = { 40, 40, 100, 340 };
        vis_polyfill(px, py, 4, vis_hsv(255, 80, 16 + i * 3));
        int bx2 = 640 - bx - 26, tx2 = 640 - tx - 16;
        int qx[4] = { bx2 + pan, bx2 + 26 + pan, tx2 + 16 + pan, tx2 + pan };
        vis_polyfill(qx, py, 4, vis_hsv(255, 80, 16 + i * 3));
    }
    /* sodium glow pool centre-back */
    vis_disc(vpx, 300, 70, vis_hsv(32, 210, 26 + (int)(energy * 30.0f)));
    vis_disc(vpx, 300, 38, vis_hsv(32, 200, 44 + (int)(energy * 40.0f)));
    /* skylight beams */
    for (int b = 0; b < 3; b++) {
        int tx = 190 + b * 120 + pan;
        int px[4] = { tx, tx + 44, tx + 96, tx - 30 };
        int py[4] = { 0, 0, 330, 330 };
        vis_polyfill(px, py, 4, vis_hsv(210, 60, 20 + (int)(vis_bar[b * 4] * 26.0f)));
    }
    /* floor */
    frect(0, 340, 640, 140, vis_hsv(255, 100, 14));
    for (int r = 0; r < 6; r++) {
        int y = 352 + r * r * 3 + r * 8;
        if (y < 478) vis_line(0, y, 640, y, vis_hsv(255, 80, 24));
    }
    vis_line(60 + pan, 480, vpx, vpy, vis_hsv(255, 80, 20));
    vis_line(580 + pan, 480, vpx, vpy, vis_hsv(255, 80, 20));
    vis_dancer_stage(env, energy, tick, playing);
    /* rain inside: ~90 slanted streaks, respawning by frame LCG */
    for (int i = 0; i < 90; i++) {
        uint32_t s = 12345u + (uint32_t)i * 977u;
        s = s * 1664525u + 1013904223u; int x = (int)((s >> 8) % 640u);
        s = s * 1664525u + 1013904223u; int sp = 9 + (int)((s >> 8) % 8u);
        int y = (int)(((uint32_t)i * 53u + (uint32_t)vis_dancer_frame * (uint32_t)sp) % 470u);
        vis_line(x + pan, y, x - 4 + pan, y + 14, vis_hsv(210, 50, 90 + (i % 5) * 22));
    }
    /* puddle shimmer: dash rows brightening with the bass bands */
    for (int r = 0; r < 8; r++) {
        int y = 372 + r * 13;
        int v = 30 + (int)(vis_bar[r % 4] * 150.0f);
        for (int d = 0; d < 10; d++) {
            int x = ((d * 67 + r * 29 + vis_dancer_frame) % 620) + pan;
            frect(x, y, 16, 2, vis_hsv(32, 150, v));
        }
    }
    /* beat strobe on phrase cuts (glitch state is the cut marker) */
    if (vis_dancer_glitch > 0 && energy > 0.35f)
        frect(0, 0, 640, 60, vis_hsv(210, 30, 60 + (int)(energy * 60.0f)));
}

/* --- CAMPFIRE (legacy CAMP note: night, stars, moon, pines, tent, fire) --- */
static void vis_render_campfire(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    float energy = vis_scene_begin(0.7f);
    int pan = vis_steer_pan;
    float level = vis_level();
    vis_scene_gradient(235, 160, 8, 235, 18);
    vis_scene_stars(70, 200, 777u);
    vis_disc(556 + pan, 58, 20, vis_hsv(45, 60, 150));   /* moon */
    vis_disc(549 + pan, 52, 17, vis_hsv(235, 120, 10));
    frect(0, 300, 640, 180, vis_hsv(130, 120, 12));      /* grass */
    /* pine silhouettes both sides */
    for (int side = 0; side < 2; side++) {
        for (int tr = 0; tr < 3; tr++) {
            int cx = side ? (586 - tr * 34 + pan) : (54 + tr * 34 + pan);
            int base = 330 + tr * 18, h = 130 - tr * 16;
            for (int lvl = 0; lvl < 3; lvl++) {
                int w = 34 - lvl * 8, y = base - h + lvl * (h / 3);
                int px[3] = { cx - w, cx + w, cx };
                int py[3] = { y + h / 3 + 12, y + h / 3 + 12, y };
                vis_polyfill(px, py, 3, vis_hsv(140, 140, 9));
            }
            frect(cx - 2, base, 4, 18, vis_hsv(30, 120, 10));
        }
    }
    /* tent silhouette left of centre, warm window */
    {
        int px[3] = { 120 + pan, 260 + pan, 190 + pan };
        int py[3] = { 348, 348, 262 };
        vis_polyfill(px, py, 3, vis_hsv(260, 100, 16));
        frect(172 + pan, 306, 34, 42, vis_hsv(35, 220, 60 + (int)(level * 130.0f)));
    }
    /* campfire centre-back: stone ring, logs, one tongue per band 0..5 */
    vis_disc(320 + pan, 402, 46, vis_hsv(35, 200, 22 + (int)(level * 40.0f)));
    for (int b = 0; b < 6; b++) {
        int fx = 320 + pan + (b - 3) * 9 + 4;
        int fh = 22 + (int)(vis_bar[b] * 62.0f) + (int)(env * 22.0f);
        int px[3] = { fx - 8, fx + 8, fx + ((b & 1) ? 3 : -3) };
        int py[3] = { 404, 404, 404 - fh };
        vis_polyfill(px, py, 3, vis_hsv(18 + b * 5, 230, 90 + (int)(vis_bar[b] * 140.0f)));
    }
    for (int st = 0; st < 9; st++) {
        int sx = 282 + pan + st * 10;
        vis_disc(sx, 410 + ((st & 1) ? 5 : 0), 5, vis_hsv(0, 0, 52));
    }
    vis_line(292 + pan, 414, 348 + pan, 402, vis_hsv(28, 180, 44));
    vis_line(292 + pan, 402, 348 + pan, 414, vis_hsv(28, 180, 44));
    vis_dancer_stage(env, energy, tick, playing);
    /* embers rising + fireflies at the edges */
    for (int i = 0; i < 22; i++) {
        uint32_t s = 555u + (uint32_t)i * 331u;
        s = s * 1664525u + 1013904223u; int drift = (int)((s >> 8) % 41u) - 20;
        int y = 400 - (int)(((uint32_t)i * 37u + (uint32_t)vis_dancer_frame * 2u) % 170u);
        int x = 320 + pan + drift + (int)(sinf((float)(vis_dancer_frame + i * 7) * 0.05f) * 8.0f);
        fpx(x, y, vis_hsv(28, 230, 90 + (i % 4) * 36));
    }
    for (int i = 0; i < 12; i++) {
        int x = (i < 6 ? 20 + i * 14 : 520 + (i - 6) * 16) + pan;
        int y = 300 + (int)(sinf((float)(vis_dancer_frame + i * 23) * 0.03f) * 22.0f);
        vis_disc(x, y, 2, vis_hsv(70, 200, 40 + (int)(level * 130.0f)));
    }
}

/* --- DESERT ROADSIDE --- */
static void vis_render_desert(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    float energy = vis_scene_begin(0.5f);
    int pan = vis_steer_pan;
    vis_scene_gradient(250, 170, 7, 250, 16);
    vis_scene_stars(110, 240, 31337u);
    /* milky-way band */
    for (int i = 0; i < 46; i++) {
        int x = 60 + i * 12 + pan, y = 30 + i * 3;
        vis_disc(x, y, 7, vis_hsv(230, 50, 22));
        vis_disc(x + 5, y + 4, 5, vis_hsv(230, 40, 30));
    }
    /* horizon glow + mesas */
    frect(0, 252, 640, 10, vis_hsv(28, 170, 34 + (int)(energy * 26.0f)));
    frect(0, 262, 640, 218, vis_hsv(28, 130, 13));
    {
        int px[4] = { 20 + pan, 190 + pan, 170 + pan, 50 + pan };
        int py[4] = { 262, 262, 224, 224 };
        vis_polyfill(px, py, 4, vis_hsv(260, 90, 11));
        int qx[4] = { 470 + pan, 630 + pan, 606 + pan, 496 + pan };
        int qy[4] = { 262, 262, 232, 232 };
        vis_polyfill(qx, qy, 4, vis_hsv(260, 90, 10));
    }
    /* one slow blinking light on the horizon */
    if ((vis_dancer_frame / 45) % 2 == 0)
        vis_disc(520 + pan, 256, 3, vis_hsv(0, 230, 200));
    /* road-sign silhouette */
    frect(96 + pan, 316, 4, 66, vis_hsv(0, 0, 30));
    {
        int px[4] = { 76 + pan, 124 + pan, 136 + pan, 88 + pan };
        int py[4] = { 316, 316, 292, 292 };
        vis_polyfill(px, py, 4, vis_hsv(0, 0, 36));
    }
    /* perspective road to the vanishing point */
    {
        int vpx = 320 + pan, vpy = 262;
        int px[4] = { 150, 490, vpx + 14, vpx - 14 };
        int py[4] = { 480, 480, vpy, vpy };
        vis_polyfill(px, py, 4, vis_hsv(250, 40, 20));
        vis_line(150, 480, vpx - 14, vpy, vis_hsv(45, 120, 90));
        vis_line(490, 480, vpx + 14, vpy, vis_hsv(45, 120, 90));
        /* receding centre dashes moving with the beat */
        float frac = (float)(tick % 24u) / 24.0f;
        for (int k = 0; k < 7; k++) {
            float d = ((float)k + frac) / 7.0f;
            int y = vpy + (int)((480 - vpy) * d * d);
            int w = 2 + (int)(22.0f * d);
            frect(vpx - w / 2, y, w, 3 + (int)(6.0f * d), vis_hsv(45, 160, 70 + (int)(d * 110.0f)));
        }
    }
    vis_dancer_stage(env, energy, tick, playing);
    /* dust motes in the headlight-less dark */
    for (int i = 0; i < 16; i++) {
        int x = (int)(((uint32_t)i * 89u + (uint32_t)vis_dancer_frame) % 640u) + pan;
        int y = 280 + (i * 23) % 170;
        fpx(x, y, vis_hsv(35, 90, 46));
    }
}

/* --- LIGHT CATHEDRAL --- */
static void vis_render_cathedral(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    float energy = vis_scene_begin(1.0f);
    int pan = vis_steer_pan;
    vis_scene_gradient(255, 80, 4, 255, 9);
    frect(0, 380, 640, 100, vis_hsv(255, 70, 12));
    for (int r = 0; r < 5; r++) vis_line(0, 388 + r * 20, 640, 388 + r * 20, vis_hsv(255, 60, 18));
    vis_dancer_stage(env, energy, tick, playing);
    /* beams AFTER the stage would wash the actors; the spec's layer
     * order is backdrop -> stage -> light layer, and the beams ARE
     * the light layer: drawn as narrow bright cores + pools. */
    for (int b = 0; b < 6; b++) {
        float sway = sinf((float)vis_dancer_frame * 0.008f + (float)b * 1.1f) * 22.0f;
        int tx = 70 + b * 100 + pan, bx = tx + (int)sway + (320 - tx) / 6;
        int v = 26 + (int)(vis_bar[b * 3] * 150.0f) + (int)(vis_bar[b * 3 + 1] * 60.0f);
        if (v > 235) v = 235;
        int px[4] = { tx - 7, tx + 7, bx + 24, bx - 24 };
        int py[4] = { 0, 0, 384, 384 };
        vis_polyfill(px, py, 4, vis_hsv(45 + b * 8, 90, v / 3));
        vis_line(tx, 0, bx, 384, vis_hsv(45 + b * 8, 70, v));
        vis_scene_ellipse(bx, 392, 30, 6, vis_hsv(45 + b * 8, 90, v / 2));
    }
    /* one slow bright over-pass sweep every few phrases */
    {
        int phrase = (int)((tick / 24u) / 16u);
        if (phrase % 4 == 3) {
            int sx = (int)(((tick / 24u) % 64u) * 10u);
            frect(sx - 30, 0, 60, 480, vis_hsv(45, 40, 18));
            vis_line(sx, 0, sx - 40, 480, vis_hsv(45, 30, 90));
        }
    }
}

/* --- SEAFRONT PIER --- */
static void vis_render_pier(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    float energy = vis_scene_begin(0.35f);
    int pan = vis_steer_pan;
    float level = vis_level();
    /* dusk sky to horizon at ~55% */
    for (int i = 0; i < 9; i++)
        frect(0, i * 30, 640, 30, vis_hsv(268 - i * 4, 150, 34 - i * 2));
    vis_disc(512 + pan, 74, 17, vis_hsv(45, 70, 165));   /* moon */
    frect(0, 264, 640, 100, vis_hsv(230, 120, 20));      /* sea */
    /* moon reflection sparkle dashes, brightness from bands */
    for (int i = 0; i < 42; i++) {
        uint32_t s = 999u + (uint32_t)i * 613u;
        s = s * 1664525u + 1013904223u; int dx = (int)((s >> 8) % 61u) - 30;
        int y = 272 + (i * 7) % 88;
        int v = 34 + (int)(vis_bar[i % 24] * 150.0f);
        frect(512 + pan + dx + (int)(sinf((float)(vis_dancer_frame + i * 9) * 0.06f) * 4.0f), y, 12, 2, vis_hsv(45, 80, v));
    }
    /* lighthouse beam sweeping slowly, far left */
    {
        float a = sinf((float)vis_dancer_frame * 0.006f);
        int ex = 40 + pan + (int)(a * 120.0f) + 120;
        vis_line(40 + pan, 240, ex, 218, vis_hsv(48, 60, 70));
        frect(34 + pan, 238, 12, 26, vis_hsv(0, 0, 44));
    }
    /* plank deck foreground */
    frect(0, 364, 640, 116, vis_hsv(28, 110, 22));
    for (int r = 0; r < 6; r++) {
        int y = 372 + r * 18;
        vis_line(0, y, 640, y, vis_hsv(28, 100, 12));
        for (int j = 0; j < 8; j++) frect(j * 82 + (r & 1) * 30 + pan, y, 3, 14, vis_hsv(28, 100, 14));
    }
    /* railing posts in perspective */
    for (int i = 0; i < 7; i++) {
        int x = 20 + i * 100 + pan;
        frect(x, 306, 5, 62, vis_hsv(28, 90, 30));
    }
    vis_line(0, 312, 640, 312, vis_hsv(28, 90, 34));
    vis_dancer_stage(env, energy, tick, playing);
    /* festoon lights swaying between the posts, bright with level */
    for (int seg = 0; seg < 6; seg++) {
        int x0 = 22 + seg * 100 + pan, x1 = x0 + 100;
        for (int s2 = 0; s2 <= 10; s2++) {
            float tt = (float)s2 / 10.0f;
            int x = x0 + (int)((x1 - x0) * tt);
            int y = 314 + (int)(sinf(tt * 3.14159f) * 16.0f)
                  + (int)(sinf((float)vis_dancer_frame * 0.02f + (float)seg) * 2.0f);
            if (s2 % 2 == 0)
                vis_disc(x, y + 3, 3, vis_hsv(38, 190, 70 + (int)(level * 160.0f)));
            else
                fpx(x, y, vis_hsv(38, 120, 60));
        }
    }
}

/* --- DANCING CATS: their own renderer, two traced cats --- */
static void vis_render_cats(float env, int beat)
{
    (void)beat;
    uint32_t tick = r36s_beat_tick();
    int playing = ps_playing();
    float energy = vis_scene_begin(0.8f);
    int pan = vis_steer_pan;
    float level = vis_level();
    vis_scene_gradient(262, 130, 9, 262, 17);
    vis_scene_stars(36, 150, 2024u);
    frect(0, VIS_DANCER_FLOOR, 640, 480 - VIS_DANCER_FLOOR, vis_hsv(258, 140, 16));
    vis_line(0, VIS_DANCER_FLOOR, 640, VIS_DANCER_FLOOR, vis_hsv(255, 120, 44 + (int)(env * 50.0f)));
    /* string of small lights */
    for (int seg = 0; seg < 8; seg++) {
        int x0 = seg * 80 + pan;
        for (int s2 = 0; s2 <= 8; s2++) {
            float tt = (float)s2 / 8.0f;
            int x = x0 + (int)(80.0f * tt);
            int y = 52 + (int)(sinf(tt * 3.14159f) * 12.0f);
            if (s2 % 2 == 0) vis_disc(x, y + 3, 2, vis_hsv(40, 180, 60 + (int)(level * 150.0f)));
        }
    }
    vis_steer_zoom = idle_active ? (1.0f + 0.18f * (-vis_steer_ly)) : 1.0f;
    {
        int phrase = (int)((tick / 24u) / 16u);
        float bounce = env * (3.0f + 7.0f * energy);
        float S = 0.95f * (idle_active && vis_steer_ly != 0.0f ? vis_steer_zoom : 1.0f);
        const uint8_t *dl = catl_loops[phrase % CATL_NLOOPS].data;
        int nl = catl_loops[phrase % CATL_NLOOPS].frames;
        const uint8_t *dr = catr_loops[phrase % CATR_NLOOPS].data;
        int nr = catr_loops[phrase % CATR_NLOOPS].frames;
        vis_dancer_calc(0, dl, nl, tick, playing, 235.0f + pan, S, bounce, 0.0f, 0);
        vis_dancer_calc(1, dr, nr, tick, playing, 405.0f + pan, S, bounce, 0.0f, 12);
        vis_meld_apply(2, NULL, energy);   /* the cats receive the meld too */
        uint16_t rim = r36s_vis_part_col(vis_dancer_part, 120 + (int)(env * 120.0f));
        vis_dancer_paint(vd_ix[0], vd_iy[0], vis_dancer_trt, env, rim, 235 + pan);
        vis_dancer_paint(vd_ix[1], vd_iy[1], vis_dancer_trt, env, rim, 405 + pan);
        vd_inst_n = 2;
        if (vis_dancer_glitch > 0) vis_dancer_glitch--;
    }
}

/* ================================================================
 * wf11: WARP FACTOR 11 — the recreated visual engine (Ian,
 * 2026-12-17/18). A SECOND, separate instance of the vendored
 * core, at 640x480 internal resolution (Ian's ruling: "this is
 * an audio app, not necessarily a video app"); the present path
 * upscales it to the panel like every frame. The architectural
 * heart: the dancers are drawn INTO the engine's own frame
 * BEFORE the zoom/feedback pass runs — the goom_set_inject_cb
 * hook (patches/wf11-goom-inject.patch) fires inside goom_update
 * on p1, the very buffer the zoom filter is about to read — so
 * the field itself stretches, smears and dissolves the company.
 * This is NOT the GOOMSTAGE composite (field behind, cast in
 * front): here there is no "in front" — the cast is IN the
 * river. The cast picture is the shared stage's own output
 * (vis_dancer_stage, on the GOOMSTAGE scheduler state), captured
 * into a scratch each frame and injected on the next update: a
 * one-frame pipeline, so the company you see in the field is
 * always being pulled apart by the current a frame later.
 * Cost discipline (the Goom law, tightened for 640x480):
 * half-rate updates, an update over 20 ms skips the next, and
 * an EMA cost cap that sheds update rate (/2 -> /4 -> /8)
 * before any frame is dropped; the audio path is never touched.
 * The user-facing name is WARP FACTOR 11 everywhere; the core's
 * own name survives only in its LGPL attribution (goom/COPYING).
 * ================================================================ */
#define VIS_WF11_W 640
#define VIS_WF11_H 480
static PluginInfo *vis_wf11;
static uint32_t vis_wf11_buf[VIS_WF11_W * VIS_WF11_H];
static uint16_t vis_wf11_cast[VIS_WF11_W * VIS_WF11_H];
static int vis_wf11_ready, vis_wf11_skip, vis_wf11_div = 2, vis_wf11_tick;
static uint32_t vis_wf11_us, vis_wf11_overruns;
static float vis_wf11_ema_ms;
static int vis_wf11_hot;   /* consecutive hot updates at this divider */

static void vis_wf11_inject(Pixel *buf, int w, int h, void *data)
{
    (void)data;
    if (w != VIS_WF11_W || h != VIS_WF11_H) return;
    for (int i = 0; i < VIS_WF11_W * VIS_WF11_H; i++) {
        uint16_t c = vis_wf11_cast[i];
        if (!c) continue;
        buf[i].val = (((uint32_t)(c >> 11) & 31u) << 19)
                   | (((uint32_t)(c >> 5) & 63u) << 10)
                   | (((uint32_t)c & 31u) << 3);
    }
}

static void vis_wf11_step(void)
{
    if (!vis_wf11_ready) {
        vis_wf11 = goom_init(VIS_WF11_W, VIS_WF11_H);
        if (vis_wf11) {
            goom_set_screenbuffer(vis_wf11, vis_wf11_buf);
            goom_set_inject_cb(vis_wf11, vis_wf11_inject, NULL);
        }
        vis_wf11_ready = 1;
        logmsg("vis: WARP FACTOR 11 init %s (640x480 internal, dancers in the field)\n",
               vis_wf11 ? "ok" : "FAILED");
    }
    if (!vis_wf11) return;
    vis_wf11_tick++;
    if (vis_wf11_skip) { vis_wf11_skip = 0; return; }
    if (vis_wf11_tick % vis_wf11_div) return;
    gint16 data[2][512];
    for (int i = 0; i < 512; i++) {
        int idx = (vis_wave_wr - 512 + i) & (VIS_WAVE_N - 1);
        data[0][i] = vis_wave_l[idx];
        data[1][i] = vis_wave_r[idx];
    }
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    goom_update(vis_wf11, data, 0, 15.0f);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    vis_wf11_us = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000000u
                             + (uint32_t)((t1.tv_nsec - t0.tv_nsec) / 1000));
    float ms = (float)vis_wf11_us / 1000.0f;
    vis_wf11_ema_ms = vis_wf11_ema_ms > 0.0f
        ? vis_wf11_ema_ms * 0.8f + ms * 0.2f : ms;
    if (vis_wf11_us > 20000u) { vis_wf11_skip = 1; vis_wf11_overruns++; }
    if (vis_wf11_ema_ms > 14.0f && vis_wf11_div < 8) {
        if (++vis_wf11_hot >= 30) {
            vis_wf11_div *= 2;
            vis_wf11_hot = 0;
            logmsg("vis: WF11 cost cap — update rate /%d (ema %.1f ms)\n",
                   vis_wf11_div, vis_wf11_ema_ms);
        }
    } else vis_wf11_hot = 0;
}

static void vis_render_wf11(float env, int beat)
{
    /* the GOOMSTAGE scheduler preamble — the state is shared, so
     * flipping between the stages never restarts the show */
    uint32_t tick = r36s_beat_tick();
    int beatcount = (int)(tick / 24u);
    float level = vis_level();
    int playing = ps_playing();
    vis_dancer_frame++;
    {
        float tgt_e = playing ? level * 1.9f : 0.07f;
        if (tgt_e > 1.0f) tgt_e = 1.0f;
        vis_dancer_energy += (tgt_e - vis_dancer_energy) * 0.05f;
    }
    {
        int chap = -1;
        r36s_expect("chapter", &chap);
        if (vis_dancer_last_chapter < 0) vis_dancer_last_chapter = chap;
        else if (chap != vis_dancer_last_chapter) {
            vis_dancer_last_chapter = chap;
            vis_dancer_glitch_start();
        }
    }
    if (beat && playing) {
        int bar = beatcount / 4;
        if (vis_dancer_last_bar < 0) vis_dancer_last_bar = bar;
        if (bar != vis_dancer_last_bar) {
            vis_dancer_last_bar = bar;
            if (bar % 4 == 0) vis_dancer_phrase_cut();
        }
        if (vis_dancer_energy > 0.8f && (vis_dancer_rand() % 100u) < 6u)
            vis_dancer_glitch_start();
    }

    vis_wf11_step();
    if (!vis_wf11) return;
    /* present the field 1:1 into the frame */
    for (int i = 0; i < VIS_WF11_W * VIS_WF11_H; i++) {
        uint32_t px = vis_wf11_buf[i];
        frame640[i] = (uint16_t)((((px >> 19) & 0x1Fu) << 11)
                               | (((px >> 10) & 0x3Fu) << 5)
                               | ((px >> 3) & 0x1Fu));
    }
    if (!idle_active)
        frect(0, 0, 640, 26, r36s_vis_part_col(1, 14));
    /* capture the company for the next inject: the shared stage
     * drawn alone on black (the house frame_scratch save/restore),
     * so what enters the field is the cast and only the cast */
    memcpy(frame_scratch, frame640, sizeof frame640);
    memset(frame640, 0, sizeof frame640);
    vis_meld_level = 0.8f;
    vis_dancer_stage(env, vis_dancer_energy, tick, playing);
    memcpy(vis_wf11_cast, frame640, sizeof vis_wf11_cast);
    memcpy(frame640, frame_scratch, sizeof frame640);
}
static void render_vis(void)
{
    /* background: the stock darkened part colour, the tint
     * drifting with the music (max2frames: the VIS plate is
     * retired with all the plates — modes that paint their own
     * field cover this fill, as they always did). */
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    uint32_t tick = r36s_beat_tick();
    float env = 0.0f;
    int beat = vis_beat_update(tick, &env);   /* v19: the seven (env, beat) modes take it */
    if (!ps_playing()) env = 0.0f;
    /* FFT first: the bars feed CLUB's lasers (SPECTRUM itself is
     * deleted — the FFT machinery stays for the survivors). */
    if (vis_fft_dirty) {
        float in[VIS_FFT_N], mag[VIS_FFT_N / 2];
        for (int n = 0; n < VIS_FFT_N; n++) {
            int idx = (vis_wave_wr - VIS_FFT_N + n) & (VIS_WAVE_N - 1);
            in[n] = (float)vis_wave[idx];
        }
        vis_fft(in, mag);
        vis_bands_update(mag);
        vis_fft_dirty = 0;
    }
    /* --- the mode's picture (content area y 26..360 — except GOOM,
     * which fills the whole frame and draws its own HUD strips, so
     * the title row below is drawn AFTER the picture, on the strips). */
    switch (vis_mode) {
    case VIS_DANCER: vis_render_dancer(env, beat); break;
    case VIS_CLUB: vis_render_club(env, beat); break;
    case VIS_GOOMSTAGE: vis_render_goomstage(env, beat); break;
    case VIS_DANCEFLOOR: vis_render_dancefloor(env, beat); break;
    case VIS_WAREHOUSE: vis_render_warehouse(env, beat); break;
    case VIS_CAMPFIRE: vis_render_campfire(env, beat); break;
    case VIS_DESERT: vis_render_desert(env, beat); break;
    case VIS_CATHEDRAL: vis_render_cathedral(env, beat); break;
    case VIS_PIER: vis_render_pier(env, beat); break;
    case VIS_CATS: vis_render_cats(env, beat); break;
    case VIS_WF11: vis_render_wf11(env, beat); break;
    }
    /* --- title row: VIS + mode name + the world name in the
     * firmware's rainbow, beat count at the right. Drawn after the
     * picture (v17: GOOM's HUD strips would erase it otherwise).
     * v27: hidden while the idle screensaver is active — the idle
     * VIS is the pure picture, no text at all. */
    if (!idle_active) {
        ftext(8, 6, 2, C_TEXT, "VIS");
        {
            int mx = 8 + ftext_w("VIS", 2) + 8;
            ftext(mx, 6, 2, C_DIMT, page_pos_text());   /* v29d: the page-cycle position (never while idle — this whole row is idle-gated) */
            mx += ftext_w(page_pos_text(), 2) + 8;
            ftext(mx, 6, 2, r36s_vis_part_col(vis_mode % 6, 255), vis_mode_names[vis_mode]);
            const char *w = ps_world_name(ps_world_now());
            int x = mx + ftext_w(vis_mode_names[vis_mode], 2) + 16;
            for (int i = 0; w[i]; i++, x += 8)
                ftext(x, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
        }
        {
            char beat[24];
            snprintf(beat, sizeof beat, "BEAT %u", (unsigned)(tick / 24u));
            ftext(640 - 8 - ftext_w(beat, 2), 6, 2, C_DIMT, beat);
        }
    }
    /* --- beat pulse: the frame border, bright on the beat and
     * falling away through it (u*u, the firmware's own shape). The
     * border is DARK RED (VIS_BEAT_BORDER_COL, 0x8000 = half-bright
     * red) — v18 changed it from the magenta the v14-v17 border used
     * (the KICK part's colour), so the beat flash reads as a deep red
     * glow against the mode pictures. The 4/2/1-px steps and the
     * u*u envelope are unchanged; dim565() takes the faintest step
     * to 0x4000. v27: hidden while the idle screensaver is active —
     * the idle VIS is pure picture, no border either. */
    if (!idle_active) {
        uint16_t rc = VIS_BEAT_BORDER_COL;
        if (env > 0.6f) {
            fborder(4, 4, 632, 472, 4, rc);
        } else if (env > 0.25f) {
            fborder(4, 4, 632, 472, 2, rc);
        } else if (env > 0.05f) {
            fborder(4, 4, 632, 472, 1, dim565(rc));
        }
    }
    /* --- info block: BPM, AUTO PLAY, selected knob (red, as v13).
     * v27: hidden while the idle screensaver is active, like the
     * title row — the idle VIS is the pure picture, no info text. */
    if (!idle_active) {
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
            /* v24: the genre, right of the play indicator. */
            /* v32: the genre follows the indicator's word, which
             * now starts at px + 12*sc (the tiny dancer's slot). */
            genre_status_draw(px + 24 + ftext_w("PLAYING", 2) + 16, 372, 2);
        }
        /* v29e: AUTO PLAY + the hook moved above the BPM line —
         * the unified knob strip owns y 390/418 now (below), and
         * the old KNOB K# line is gone: the strip IS that line,
         * in the frame's own geometry. */
        ftext(8, 352, 2, au_on ? C_LATCH : 0xF800u, au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF");
        /* v26: the selected hook, right of the AUTO PLAY state. v35: size 2, on the line (was size 1 centred on it). */
        hook_status_draw(8 + ftext_w(au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF", 2) + 16, 352, 2, 0);
        /* v35: the hint line doubles — split in two at size 2
         * (the single line is 84 chars, too wide for 2x). */
        ftext(8, 438, 2, C_DIMT, "D-PAD PAGE   L2/R2 KNOB   L-STICK NAV   R-STICK KNOB");   /* v38 (F6): the stick navigates now */
        ftext(8, 456, 2, C_DIMT, "A MODE   B CYCLE   R3 ECHO");
        /* v29e: the frame — the lower knob strip, with CYCLE in
         * its fifth cell (drawn last, over the picture). */
        el_knob_strip();
    }
}
