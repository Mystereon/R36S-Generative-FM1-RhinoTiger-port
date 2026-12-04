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
 * All modes share the beat-pulse frame border and the info block
 * (world name, BPM 136, AUTO PLAY state, selected knob in red —
 * v13's knob-select works on VIS too: the left stick drives the
 * selected knob here whatever the GRID/MACRO mode is).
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

/* v18: the beat-pulse frame border is DARK RED, not the magenta the
 * v14-v17 border used (the KICK part's colour). 0x8000 is RGB565
 * half-brightness red: R=16/31, G=0, B=0 — it reads clearly as dark
 * red against the black frame and every mode picture, and it dims
 * sensibly through dim565() (0x8000 -> 0x4000) for the faintest
 * 1-px step. The mode-name colour, the VECTOR magenta lines, the
 * world rainbow and every other part hue are untouched — border
 * only. */
#define VIS_BEAT_BORDER_COL 0x8000u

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
static void vis_warp_step(const uint16_t *src, uint16_t *dst, int w, int h,
                          float zoom, float rot, int decay)
{
    int cx = w / 2, cy = h / 2;
    int icos = (int)(cosf(rot) * 65536.0f);
    int isin = (int)(sinf(rot) * 65536.0f);
    int invz = (int)(65536.0f / zoom);   /* 1/zoom, 16.16 fixed */
    for (int y = 0; y < h; y++) {
        int dy = y - cy;
        for (int x = 0; x < w; x++) {
            int dx = x - cx;
            /* rotated offset, 16.16 fixed (dx,dy are pixels, icos/isin are 16.16) */
            int64_t t1 = (int64_t)dx * icos + (int64_t)dy * isin;
            int64_t t2 = (int64_t)dy * icos - (int64_t)dx * isin;
            /* divide by the zoom: (t * invz) >> 16 stays 16.16 */
            int sx16 = (cx << 16) + (int)((t1 * invz) >> 16);
            int sy16 = (cy << 16) + (int)((t2 * invz) >> 16);
            int sx = sx16 >> 16, sy = sy16 >> 16;
            /* 2x2 average, unpacked to 8-bit via shifts (no divides) */
            int r = 0, g = 0, b = 0;
            for (int oy = 0; oy < 2; oy++) {
                int yy = sy + oy;
                if (yy < 0 || yy >= h) continue;
                for (int ox = 0; ox < 2; ox++) {
                    int xx = sx + ox;
                    if (xx < 0 || xx >= w) continue;
                    uint16_t p = src[yy * w + xx];
                    r += (p >> 8) & 0xF8;
                    g += (p >> 3) & 0xFC;
                    b += (p << 3) & 0xF8;
                }
            }
            r = ((r >> 2) * decay) >> 8;
            g = ((g >> 2) * decay) >> 8;
            b = ((b >> 2) * decay) >> 8;
            dst[y * w + x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
    }
}

/* --- one small additive disc in a low-res buffer --- */
static void vis_warp_disc(uint16_t *buf, int w, int h, int cx, int cy,
                          int rad, uint16_t col, int gain)
{
    int cr = (col >> 8) & 0xF8, cg = (col >> 3) & 0xFC, cb = (col << 3) & 0xF8;
    for (int dy = -rad; dy <= rad; dy++)
        for (int dx = -rad; dx <= rad; dx++) {
            if (dx * dx + dy * dy > rad * rad) continue;
            int xx = cx + dx, yy = cy + dy;
            if (xx < 0 || xx >= w || yy < 0 || yy >= h) continue;
            uint16_t p = buf[yy * w + xx];
            int r = ((p >> 8) & 0xF8) + ((cr * gain) >> 8);
            int g = ((p >> 3) & 0xFC) + ((cg * gain) >> 8);
            int b = ((p << 3) & 0xF8) + ((cb * gain) >> 8);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            buf[yy * w + xx] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
}

/* --- inject the spectrum: one disc per band on a rotating ring --- */
static void vis_warp_inject(uint16_t *buf, int w, int h, float ang, int hue_off)
{
    int cx = w / 2, cy = h / 2;
    for (int b = 0; b < VIS_BARS; b++) {
        float lv = vis_bar[b];
        if (lv < 0.08f) continue;
        float a = ang + (float)b * 2.0f * (float)M_PI / (float)VIS_BARS;
        float rr = (float)(w / 6) + lv * (float)(w / 4);
        int x = cx + (int)(rr * cosf(a));
        int y = cy + (int)(rr * sinf(a) * (float)h / (float)w);
        uint16_t col = r36s_vis_part_col((b + hue_off) % 6, 200);
        int rad = 2 + (int)(lv * 3.0f);
        int gain = 60 + (int)(lv * 195.0f);
        vis_warp_disc(buf, w, h, x, y, rad, col, gain);
    }
}

/* --- upscale a low-res buffer to the full 640x480 frame --- */
static void vis_warp_upscale(const uint16_t *src, int sw, int sh, int scale)
{
    for (int y = 0; y < sh; y++) {
        const uint16_t *row = &src[y * sw];
        for (int sy = 0; sy < scale; sy++) {
            uint16_t *dst = &frame640[(y * scale + sy) * 640];
            for (int x = 0; x < sw; x++) {
                uint16_t p = row[x];
                for (int sx = 0; sx < scale; sx++) dst[x * scale + sx] = p;
            }
        }
    }
}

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

static void vis_ring_draw(int cx, int cy, int r0, int n, float rot,
                          int lobes, float env, int hue_rot)
{
    int px[160], py[160];
    if (n > 160) n = 160;
    for (int i = 0; i < n; i++) {
        int idx = (vis_wave_wr - 1280 + i * 10) & 2047;
        float s = (float)vis_wave[idx] / 32768.0f;
        float th = rot + (float)i * 2.0f * (float)M_PI / (float)n;
        float r = (float)r0 + s * 55.0f
                + 16.0f * sinf(th * (float)lobes) * (0.4f + env * 0.6f);
        px[i] = cx + (int)(r * cosf(th));
        py[i] = cy + (int)(r * sinf(th));
    }
    /* glow: dim discs at each vertex */
    for (int i = 0; i < n; i++) {
        uint16_t c = r36s_vis_part_col((i * 6 / n + hue_rot) % 6, 120);
        vis_disc(px[i], py[i], 2, c);
    }
    /* bright core: segments between the vertices */
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        uint16_t c = r36s_vis_part_col((i * 6 / n + hue_rot) % 6, 255);
        vis_line(px[i], py[i], px[j], py[j], c);
    }
}

/* --- modes: A cycles them while VIS is on (see ev_key); the script
 * "vmode" action does the same for the qemu proof. Persists for the
 * session. --- */
enum { VIS_SPECTRUM, VIS_SCOPE, VIS_PLASMA, VIS_VECTOR, VIS_PLANETS, VIS_ORGANIC,
       VIS_TUNNEL, VIS_STARFIELD, VIS_KALEIDOSCOPE, VIS_FIRE, VIS_RADIAL, VIS_WAVE, VIS_GOOM,
       VIS_SYNTHWAVE, VIS_RADAR, VIS_INVADERS, VIS_MAZE, VIS_VECTCUBE, VIS_HELIX, VIS_VORTEX, VIS_LISSAJOUS,
       VIS_WARP, VIS_WAVEFORM, VIS_MILKDROP, VIS_MATRIX, VIS_CONWAY,
       VIS_FOREST, VIS_LAKE, VIS_SKY, VIS_BEACH, VIS_DESERT, VIS_CLUB, VIS_CAMP, VIS_FARM,
       VIS_CITY, VIS_OCEAN, VIS_MOUNTAINS, VIS_SPACE, VIS_RAIN, VIS_SUNSET, VIS_NMODES };
static int vis_mode;
static const char *vis_mode_names[VIS_NMODES] =
    { "SPECTRUM", "SCOPE", "PLASMA", "VECTOR", "PLANETS", "ORGANIC",
      "TUNNEL", "STARFIELD", "KALEIDOSCOPE", "FIRE", "RADIAL", "WAVE", "GOOM",
      "SYNTHWAVE", "RADAR", "INVADERS", "MAZE", "VECTCUBE", "HELIX", "VORTEX", "LISSAJOUS",
      "WARP", "WAVEFORM", "MILKDROP", "MATRIX", "CONWAY",
      "FOREST", "LAKE", "SKY", "BEACH", "DESERT", "CLUB", "CAMP", "FARM",
      "CITY", "OCEAN", "MOUNTAINS", "SPACE", "RAIN", "SUNSET" };
static const char *vis_mode_name(void) { return vis_mode_names[vis_mode]; }
static void vis_mode_cycle(void)
{
    vis_mode = (vis_mode + 1) % VIS_NMODES;
    live_dirty = 1;
    logmsg("vis: mode %s\n", vis_mode_names[vis_mode]);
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
static void vis_render_spectrum(void)
{
    uint16_t wc = r36s_vis_part_col(3, 255);   /* LINE's acid */
    for (int x = 0; x < 640; x++) {
        int idx = (vis_wave_wr - 1280 + x * 2) & (VIS_WAVE_N - 1);
        int y = 64 + (int)vis_wave[idx] * 38 / 32768;
        if (y < 26) y = 26;
        if (y > 102) y = 102;
        fpx(x, y - 1, wc);
        fpx(x, y, wc);
        fpx(x, y + 1, wc);
    }
    {
        int y0 = 350;   /* baseline */
        frect(8, y0, 624, 2, C_DIMT);
        for (int b = 0; b < VIS_BARS; b++) {
            int h = (int)(vis_bar[b] * 210.0f);
            int x = 8 + b * 26;
            uint16_t c = r36s_vis_part_col(b % 6, 255);
            if (h > 0) {
                frect(x, y0 - h, 20, h, c);
                frect(x, y0 - h, 20, 3, C_TEXT);   /* bright cap */
            }
        }
    }
}
/* SCOPE: the waveform big, across the whole content area. */
static void vis_render_scope(void)
{
    uint16_t wc = r36s_vis_part_col(3, 255);   /* LINE's acid */
    frect(0, 193, 640, 1, C_DIMT);   /* centre line */
    for (int x = 0; x < 640; x++) {
        int idx = (vis_wave_wr - 1280 + x * 2) & (VIS_WAVE_N - 1);
        int y = 193 - (int)vis_wave[idx] * 150 / 32768;
        if (y < 30) y = 30;
        if (y > 356) y = 356;
        fpx(x, y - 1, wc);
        fpx(x, y, wc);
        fpx(x, y + 1, wc);
    }
}
/* PLASMA: classic sine field at 80x42, upscaled 8x. The palette is
 * the firmware's part hues (via part_col, so the hue sway is in
 * it); brightness ramps with the field and pulses with the beat. */
#define VIS_PLASMA_W 80
#define VIS_PLASMA_H 42
#define VIS_PLASMA_Y0 26
static int16_t vis_sin_tab[256];
static uint8_t vis_plasma_dist[VIS_PLASMA_H][VIS_PLASMA_W];
static uint16_t vis_plasma_pal[64];
static int vis_plasma_ready, vis_plasma_t;
static void vis_plasma_init(void)
{
    if (vis_plasma_ready) return;
    for (int i = 0; i < 256; i++)
        vis_sin_tab[i] = (int16_t)(127.0f * sinf(2.0f * (float)M_PI * (float)i / 256.0f));
    for (int y = 0; y < VIS_PLASMA_H; y++)
        for (int x = 0; x < VIS_PLASMA_W; x++) {
            float dx = (float)x - 40.0f, dy = (float)y - 21.0f;
            vis_plasma_dist[y][x] = (uint8_t)(sqrtf(dx * dx + dy * dy) + 0.5f);
        }
    vis_plasma_ready = 1;
}
static void vis_render_plasma(float env)
{
    vis_plasma_init();
    vis_plasma_t += 2;
    /* palette: part hues cycling, brightness ramping, beat lift. */
    for (int i = 0; i < 64; i++) {
        int v = 24 + i * 3 + (int)(env * 40.0f);
        if (v > 255) v = 255;
        vis_plasma_pal[i] = r36s_vis_part_col(i % 6, v);
    }
    int t = vis_plasma_t;
    int t2 = t * 5 / 4;
    for (int cy = 0; cy < VIS_PLASMA_H; cy++) {
        uint16_t *row = frame640 + (VIS_PLASMA_Y0 + cy * 8) * 640;
        for (int cx = 0; cx < VIS_PLASMA_W; cx++) {
            int v = vis_sin_tab[(cx * 3 + t) & 255]
                  + vis_sin_tab[(cy * 3 + t2) & 255]
                  + vis_sin_tab[((cx + cy) * 2 + t) & 255]
                  + vis_sin_tab[(vis_plasma_dist[cy][cx] * 3 - t) & 255];
            int inten = (v + 512) >> 2;   /* 0..255 */
            inten += (int)(env * 48.0f);
            if (inten > 255) inten = 255;
            if (inten < 0) inten = 0;
            uint16_t col = vis_plasma_pal[inten >> 2];
            uint16_t *p = row + cx * 8;
            for (int dy = 0; dy < 8; dy++) {
                for (int dx = 0; dx < 8; dx++) p[dx] = col;
                p += 640;
            }
        }
    }
}
/* VECTOR: a mid/side vectorscope — horizontal is the mono sum,
 * vertical is the stereo difference. The mix is mostly centred
 * (side RMS ~0.015 vs mid ~0.2), so the sum is zoomed x2 and the
 * difference x10; no channel delay — a delayed right channel turns
 * every kick transient into fake side energy and pins the figure
 * to the rails. Crisp lines, no fill. */
static void vis_render_vector(void)
{
    vis_line(40, 193, 600, 193, C_DIMT);   /* crosshair */
    vis_line(320, 40, 320, 350, C_DIMT);
    uint16_t c = r36s_vis_part_col(0, 255);   /* KICK's magenta */
    int px = -1, py = -1;
    for (int i = 0; i < 512; i++) {
        int idx = (vis_wave_wr - VIS_WAVE_N + i * 4) & (VIS_WAVE_N - 1);
        int mid = ((int)vis_wave_l[idx] + (int)vis_wave_r[idx]) >> 1;
        int side = ((int)vis_wave_l[idx] - (int)vis_wave_r[idx]) * 10;
        int x = 320 + mid * 300 / 32768;
        int y = 193 - side * 150 / 32768;
        if (x < 40) x = 40; if (x > 600) x = 600;
        if (y < 40) y = 40; if (y > 350) y = 350;
        if (px >= 0) vis_line(px, py, x, y, c);
        px = x; py = y;
    }
}
/* PLANETS: six bodies (one per part hue) orbiting a pulsing sun.
 * Speed follows the beat, size follows the spectrum bars, trails
 * fade behind them. */
static const int vis_planet_orbit[6] = { 45, 70, 95, 120, 145, 165 };
static const float vis_planet_speed[6] = { 0.030f, 0.024f, 0.019f, 0.015f, 0.012f, 0.010f };
static float vis_planet_ang[6] = { 0.0f, 1.05f, 2.10f, 3.15f, 4.20f, 5.25f };
static int16_t vis_planet_trail[6][10][2];
static int vis_planet_init;
static void vis_render_planets(float env)
{
    int cx = 320, cy = 193;
    for (int b = 0; b < 6; b++)
        vis_circle(cx, cy, vis_planet_orbit[b], dim565(r36s_vis_part_col(b, 120)));
    vis_disc(cx, cy, 22 + (int)(env * 10.0f), dim565(r36s_vis_part_col(0, 255)));   /* halo */
    vis_disc(cx, cy, 16 + (int)(env * 10.0f), r36s_vis_part_col(0, 255));   /* the sun */
    for (int b = 0; b < 6; b++) {
        vis_planet_ang[b] += vis_planet_speed[b] * (0.6f + env * 1.5f);
        int px = cx + (int)(vis_planet_orbit[b] * cosf(vis_planet_ang[b]));
        int py = cy + (int)(vis_planet_orbit[b] * sinf(vis_planet_ang[b]));
        if (!vis_planet_init)
            for (int j = 0; j < 10; j++) {
                vis_planet_trail[b][j][0] = (int16_t)px;
                vis_planet_trail[b][j][1] = (int16_t)py;
            }
        for (int j = 9; j > 0; j--) {
            vis_planet_trail[b][j][0] = vis_planet_trail[b][j - 1][0];
            vis_planet_trail[b][j][1] = vis_planet_trail[b][j - 1][1];
        }
        vis_planet_trail[b][0][0] = (int16_t)px;
        vis_planet_trail[b][0][1] = (int16_t)py;
        int pr = 4 + (int)(vis_bar[b * 4] * 10.0f);
        for (int j = 9; j >= 1; j--) {
            int tr = pr * (10 - j) / 10;
            int v = 40 + (9 - j) * 20;
            vis_disc(vis_planet_trail[b][j][0], vis_planet_trail[b][j][1], tr, r36s_vis_part_col(b, v));
        }
        vis_disc(px, py, pr, r36s_vis_part_col(b, 255));
    }
    vis_planet_init = 1;
}
/* ORGANIC: four slowly drifting wobbly blobs (sine-warped discs,
 * fan-filled). Centres wander, radii pulse with the beat and the
 * level, warp follows the level. */
static float vis_org_t;
static const float vis_org_phi[4] = { 0.0f, 1.7f, 3.4f, 5.1f };
static void vis_render_organic(float env)
{
    vis_org_t += 1.0f;
    for (int b = 0; b < 4; b++) {
        int cx = 320 + (int)(130.0f * sinf(vis_org_t * 0.008f + vis_org_phi[b]));
        int cy = 193 + (int)(85.0f * sinf(vis_org_t * 0.011f + vis_org_phi[b] * 1.7f));
        float R = (55.0f + (float)b * 8.0f) * (1.0f + 0.25f * env + 0.2f * vis_bar[b * 6]);
        float w1 = 0.22f + 0.10f * vis_bar[b * 6];
        float w2 = 0.14f;
        float ph1 = vis_org_t * 0.02f + (float)b;
        float ph2 = -vis_org_t * 0.013f + (float)b * 2.1f;
        uint16_t col = r36s_vis_part_col(b, 200);
        for (int s = 0; s < 128; s++) {
            float th = 2.0f * (float)M_PI * (float)s / 128.0f;
            float r = R * (1.0f + w1 * sinf(3.0f * th + ph1) + w2 * sinf(5.0f * th + ph2));
            int bx = cx + (int)(r * cosf(th));
            int by = cy + (int)(r * sinf(th));
            vis_line(cx, cy, bx, by, col);
        }
    }
}
/* --- v16 modes: six more, same rules —
 * software-rendered, audio-reactive, firmware part hues only,
 * cheap enough to keep drift r > 1. --- */
/* TUNNEL: a 3D wireframe tunnel rushing at the viewer. Ten rings of
 * 12 points; each ring's depth cycles 1..11 (near rings wrap to the
 * back), the rush speed pulses with the beat, and the rings slowly
 * rotate. Nearer rings are brighter; spokes join consecutive rings. */
static float vis_tunnel_z;
static void vis_render_tunnel(float env)
{
    vis_tunnel_z += 0.05f + env * 0.20f;
    const int NR = 10, NP = 12;
    float rot = vis_tunnel_z * 0.15f;
    int px[NR][NP], py[NR][NP];
    for (int r = 0; r < NR; r++) {
        /* depth 1 (at the viewer) .. 11 (far); wraps as it rushes. */
        float d = 1.0f + fmodf((float)r + vis_tunnel_z, 10.0f);
        float rad = 560.0f / d;   /* perspective: near rings fill the screen */
        for (int i = 0; i < NP; i++) {
            float a = 2.0f * (float)M_PI * (float)i / (float)NP + rot;
            px[r][i] = 320 + (int)(rad * cosf(a));
            py[r][i] = 193 + (int)(rad * sinf(a));
        }
    }
    for (int r = 0; r < NR; r++) {
        int v = 255 - r * 18;   /* far rings dimmer */
        uint16_t c = r36s_vis_part_col(r % 6, v);
        for (int i = 0; i < NP; i++) {
            int j = (i + 1) % NP;
            vis_line(px[r][i], py[r][i], px[r][j], py[r][j], c);
            if (r + 1 < NR)
                vis_line(px[r][i], py[r][i], px[r + 1][i], py[r + 1][i],
                         r36s_vis_part_col(r % 6, v > 90 ? v - 90 : 30));
        }
    }
}
/* STARFIELD: stars flying out from the centre. Speed scales with the
 * level and bursts on the beat; a star that passes the viewer
 * respawns at the far end. Positions come from a small LCG so the
 * field is deterministic (the render tests rely on it). */
#define VIS_STARS 240
static float vis_star_x[VIS_STARS], vis_star_y[VIS_STARS], vis_star_z[VIS_STARS];
static uint32_t vis_star_seed = 12345u;
static int vis_star_init;
static uint32_t vis_star_rand(void)
{
    vis_star_seed = vis_star_seed * 1664525u + 1013904223u;
    return vis_star_seed >> 8;
}
static void vis_render_starfield(float env)
{
    float level = 0.0f;
    for (int b = 0; b < VIS_BARS; b++) level += vis_bar[b];
    level /= (float)VIS_BARS;
    float speed = 0.25f + level * 1.5f + env * 1.5f;
    for (int s = 0; s < VIS_STARS; s++) {
        if (!vis_star_init) {
            vis_star_x[s] = (float)(vis_star_rand() % 640) - 320.0f;
            vis_star_y[s] = (float)(vis_star_rand() % 380) - 190.0f;
            /* initial depths biased low (u*u), so the first frame is
             * already spread out instead of a central clump; respawns
             * (below) start far out and fly in. */
            float u = (float)(vis_star_rand() % 1000) / 1000.0f;
            vis_star_z[s] = 0.3f + 5.7f * u * u;
        }
        vis_star_z[s] -= speed * 0.15f;
        if (vis_star_z[s] < 0.2f) {
            vis_star_x[s] = (float)(vis_star_rand() % 640) - 320.0f;
            vis_star_y[s] = (float)(vis_star_rand() % 380) - 190.0f;
            vis_star_z[s] = 5.0f;
        }
        int sx = 320 + (int)(vis_star_x[s] / vis_star_z[s]);
        int sy = 193 + (int)(vis_star_y[s] / vis_star_z[s]);
        int v = 255 - (int)(vis_star_z[s] * 40.0f);
        if (v < 40) v = 40;
        uint16_t c = r36s_vis_part_col(s % 6, v);
        fpx(sx, sy, c);
        if (vis_star_z[s] < 1.0f) fpx(sx + 1, sy, c);   /* near stars streak */
    }
    vis_star_init = 1;
}
/* KALEIDOSCOPE: a low-res sine field (80x42, like PLASMA), mirrored
 * into four quadrants — flip H, flip V, flip both — so the pattern
 * is symmetric about both axes. Hue is fixed by position (a stable
 * mandala); brightness comes from the field + the spectrum bar under
 * the cell + the beat. Palette precomputed per present (6 hues x 16
 * brightness steps), so the per-cell cost is one lookup and four
 * 4x4 block stamps — the same pixel count as PLASMA. */
#define VIS_KAL_W 80
#define VIS_KAL_H 42
static int vis_kal_t;
static void vis_render_kaleidoscope(float env)
{
    vis_kal_t += 2;
    uint16_t pal[6][16];
    for (int h = 0; h < 6; h++)
        for (int i = 0; i < 16; i++) {
            int v = 40 + i * 14 + (int)(env * 30.0f);
            if (v > 255) v = 255;
            pal[h][i] = r36s_vis_part_col(h, v);
        }
    int t = vis_kal_t;
    for (int qy = 0; qy < VIS_KAL_H; qy++) {
        for (int qx = 0; qx < VIS_KAL_W; qx++) {
            int v = vis_sin_tab[(qx * 7 + t) & 255]
                  + vis_sin_tab[(qy * 9 - t) & 255]
                  + vis_sin_tab[((qx + qy) * 5 + t) & 255];
            int inten = (v + 384) >> 2;   /* field in [-381,381] -> [0,191] */
            inten += (int)(vis_bar[qx * VIS_BARS / VIS_KAL_W] * 70.0f);
            inten += (int)(env * 40.0f);
            if (inten > 255) inten = 255;
            if (inten < 0) inten = 0;
            /* hue is a positional mosaic that slowly flows with time
             * (one step every 12 presents); brightness follows the
             * field, so the pattern dances while the colours drift. */
            int hue = (qx / 10 + qy / 6 + t / 24) % 6;
            uint16_t col = pal[hue][inten >> 4];
            /* stamp the 4x4 block into all four quadrants (content
             * area y 26..362: top half 26..194, bottom half 194..362). */
            int xs[4] = { qx * 4, 640 - (qx + 1) * 4, qx * 4, 640 - (qx + 1) * 4 };
            int ys[4] = { 26 + qy * 4, 26 + qy * 4, 194 + (VIS_KAL_H - 1 - qy) * 4, 194 + (VIS_KAL_H - 1 - qy) * 4 };
            for (int q = 0; q < 4; q++) {
                uint16_t *p = frame640 + ys[q] * 640 + xs[q];
                for (int dy = 0; dy < 4; dy++) {
                    for (int dx = 0; dx < 4; dx++) p[dx] = col;
                    p += 640;
                }
            }
        }
    }
}
/* FIRE: a flame field rising from the bottom. Integer heat grid
 * 160x84 (upscaled 4x into the content area); the bottom rows are
 * seeded with noise scaled by the bass level and the beat, heat
 * rises one row per present and cools as it climbs. Palette maps
 * heat to the part hues (magenta base, bright acid tip). */
#define VIS_FIRE_W 160
#define VIS_FIRE_H 84
static uint8_t vis_fire_heat[VIS_FIRE_H][VIS_FIRE_W];
static uint32_t vis_fire_seed = 999u;
static void vis_render_fire(float env)
{
    float bass = (vis_bar[0] + vis_bar[1] + vis_bar[2]) / 3.0f;
    int seed = (int)(140.0f + bass * 115.0f + env * 60.0f);
    if (seed > 255) seed = 255;
    for (int x = 0; x < VIS_FIRE_W; x++) {
        vis_fire_seed = vis_fire_seed * 1664525u + 1013904223u;
        vis_fire_heat[VIS_FIRE_H - 1][x] = (uint8_t)((vis_fire_seed >> 16) % (seed + 1));
        vis_fire_heat[VIS_FIRE_H - 2][x] = (uint8_t)((vis_fire_seed >> 16) % (seed * 3 / 4 + 1));
    }
    for (int y = VIS_FIRE_H - 3; y >= 0; y--) {
        /* bottom-up, so heat cascades: a row reads the row below as
         * just updated this pass, and the flame reaches full height
         * in a couple of presents (in headless runs a PPM capture is
         * the only present, so a top-down pass would show a 4-row
         * strip). */
        for (int x = 0; x < VIS_FIRE_W; x++) {
            int xm1 = x > 0 ? x - 1 : 0, xp1 = x < VIS_FIRE_W - 1 ? x + 1 : VIS_FIRE_W - 1;
            int v = (vis_fire_heat[y + 1][xm1] + vis_fire_heat[y + 1][x]
                   + vis_fire_heat[y + 1][xp1] + vis_fire_heat[y + 2][x]) >> 2;
            v -= 3;   /* cooling as it climbs — the flame tapers out */
            if (v < 0) v = 0;
            vis_fire_heat[y][x] = (uint8_t)v;
        }
    }
    uint16_t pal[64];
    uint16_t bg = r36s_vis_part_col(1, 14);   /* the frame background */
    for (int i = 0; i < 64; i++) {
        int heat = i * 4;
        if (heat < 8) { pal[i] = bg; continue; }   /* no haze: cold = background */
        int hue = heat < 85 ? 0 : heat < 170 ? 4 : 3;
        int v = 60 + heat;
        if (v > 255) v = 255;
        pal[i] = r36s_vis_part_col(hue, v);
    }
    for (int cy = 0; cy < VIS_FIRE_H; cy++) {
        uint16_t *row = frame640 + (26 + cy * 4) * 640;
        for (int cx = 0; cx < VIS_FIRE_W; cx++) {
            uint16_t col = pal[vis_fire_heat[cy][cx] >> 2];
            uint16_t *p = row + cx * 4;
            for (int dy = 0; dy < 4; dy++) {
                for (int dx = 0; dx < 4; dx++) p[dx] = col;
                p += 640;
            }
        }
    }
}
/* RADIAL: the spectrum as 24 circular bars radiating from a pulsing
 * hub — the same 24 bands as SPECTRUM, but polar, so the two modes
 * read completely differently. Bars are 3 lines thick with a bright
 * tip; the hub ring breathes with the beat. */
static void vis_render_radial(float env)
{
    int cx = 320, cy = 193;
    int hub = 42 + (int)(env * 8.0f);
    vis_circle(cx, cy, hub, dim565(r36s_vis_part_col(0, 120)));
    vis_disc(cx, cy, 6, r36s_vis_part_col(0, 255));
    for (int b = 0; b < VIS_BARS; b++) {
        float a = 2.0f * (float)M_PI * (float)b / (float)VIS_BARS - (float)M_PI / 2.0f;
        float ca = cosf(a), sa = sinf(a);
        int len = hub + (int)(vis_bar[b] * 130.0f);
        int x0 = cx + (int)(hub * ca), y0 = cy + (int)(hub * sa);
        int x1 = cx + (int)(len * ca), y1 = cy + (int)(len * sa);
        uint16_t c = r36s_vis_part_col(b % 6, 255);
        int px = (int)(sa * 3.0f), py = (int)(-ca * 3.0f);
        vis_line(x0, y0, x1, y1, c);
        vis_line(x0 + px, y0 + py, x1 + px, y1 + py, c);
        vis_line(x0 - px, y0 - py, x1 - px, y1 - py, c);
        vis_disc(x1, y1, 3, C_TEXT);   /* bright tip */
    }
}
/* WAVE: an undulating 3D wireframe landscape. A 32x16 grid seen from
 * a low viewpoint — far rows (top, near the horizon) are compressed,
 * near rows (bottom) spread wide; height comes from the waveform
 * ring (along a row) plus the FFT band under the column, scaled by
 * the beat. Rows and columns are drawn as lines in the part hues. */
#define VIS_WAVE_COLS 32
#define VIS_WAVE_ROWS 16
static void vis_render_wave(float env)
{
    int px[VIS_WAVE_ROWS][VIS_WAVE_COLS], py[VIS_WAVE_ROWS][VIS_WAVE_COLS];
    float amp = 1.0f + env * 0.3f;
    for (int r = 0; r < VIS_WAVE_ROWS; r++) {
        /* r=0 far (horizon, top) .. r=15 near (bottom). */
        float depth = 14.5f - (float)r * 0.9f;
        float scale = 420.0f / depth;
        int base_y = 60 + (int)(280.0f / depth);
        for (int c = 0; c < VIS_WAVE_COLS; c++) {
            int wi = (vis_wave_wr - VIS_WAVE_N + c * 64 + r * 8) & (VIS_WAVE_N - 1);
            float h = (float)vis_wave[wi] / 32768.0f;
            h += vis_bar[(c * VIS_BARS) / VIS_WAVE_COLS] * 0.6f - 0.3f;
            px[r][c] = 320 + (int)(((float)c - 16.0f) * scale * 0.09f);
            py[r][c] = base_y - (int)(h * 90.0f * amp / depth);
        }
    }
    for (int r = 0; r < VIS_WAVE_ROWS; r++)
        for (int c = 0; c < VIS_WAVE_COLS - 1; c++)
            vis_line(px[r][c], py[r][c], px[r][c + 1], py[r][c + 1],
                     r36s_vis_part_col(r % 6, 220));
    for (int c = 0; c < VIS_WAVE_COLS; c++)
        for (int r = 0; r < VIS_WAVE_ROWS - 1; r++)
            vis_line(px[r][c], py[r][c], px[r + 1][c], py[r + 1][c],
                     r36s_vis_part_col(c % 6, 160));
}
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
static void vis_render_goom(void)
{
    if (!vis_goom_ready) {
        vis_goom = goom_init(VIS_GOOM_W, VIS_GOOM_H);
        if (vis_goom) goom_set_screenbuffer(vis_goom, vis_goom_buf);
        vis_goom_ready = 1;
        logmsg("vis: GOOM init %s (160x120, 15 fps, auto mode)\n", vis_goom ? "ok" : "FAILED");
    }
    /* v22: half rate — update on alternate VIS frames only. The
     * toggle flips every call, so the update runs at 15 fps. The
     * frame still upscales every VIS frame (the last Goom frame
     * is simply shown again on the off frames). */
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
    if (!vis_goom) return;   /* init failed: leave the background */
    /* BGRA (little-endian) -> RGB565, upscaled 4x into the frame
     * (v22: 160x120 -> 640x480, each source pixel becomes a 4x4
     * block). */
    for (int y = 0; y < VIS_GOOM_H; y++) {
        const uint32_t *src = vis_goom_buf + (size_t)y * VIS_GOOM_W;
        for (int x = 0; x < VIS_GOOM_W; x++) {
            uint32_t px = src[x];
            uint16_t c = (uint16_t)((((px >> 19) & 0x1Fu) << 11)
                                  | (((px >> 10) & 0x3Fu) << 5)
                                  | ((px >> 3) & 0x1Fu));
            for (int dy = 0; dy < 4; dy++) {
                uint16_t *row = frame640 + (4 * y + dy) * 640 + 4 * x;
                row[0] = c; row[1] = c; row[2] = c; row[3] = c;
            }
        }
    }
    /* HUD strips: the title row and info block sit on solid
     * background over the full-frame picture (render_vis draws the
     * text after the mode picture). */
    {
        uint16_t bg = r36s_vis_part_col(1, 14);
        frect(0, 0, 640, 26, bg);
        frect(0, 364, 640, 116, bg);
    }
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
static float vis_synth_scroll;
static const int vis_synth_peaks[16] = { 14, 26, 10, 22, 30, 12, 20, 28, 8, 24, 16, 30, 12, 22, 10, 18 };

static void vis_render_synthwave(float env)
{
    const int HY = 200;   /* horizon */
    float level = vis_level();
    /* --- sun: centre (320,148), R 58. Magenta above the centre,
     * gold below; stripe gaps below the centre widen downwards. --- */
    {
        int scx = 320, scy = 148, R = 58 + (int)(env * 4.0f);
        for (int y = scy - R; y <= scy + R; y++) {
            if (y < 26 || y > HY) continue;
            int dy = y - scy;
            int hw = (int)sqrtf((float)(R * R - dy * dy));
            if (hw <= 0) continue;
            if (dy > 0) {
                /* stripe gaps: period grows with depth below centre */
                int per = 8 + dy / 5;
                if ((dy % per) < 3) continue;
            }
            uint16_t c = dy < 0 ? r36s_vis_part_col(0, 255)   /* magenta top */
                                : r36s_vis_part_col(4, 255);  /* gold bottom */
            frect(scx - hw, y, 2 * hw + 1, 1, c);
        }
    }
    /* --- mountains: two ridgelines, filled to the horizon. --- */
    {
        for (int ridge = 0; ridge < 2; ridge++) {
            int base_h = ridge == 0 ? 30 : 16;
            uint16_t c = r36s_vis_part_col(ridge == 0 ? 1 : 5, ridge == 0 ? 110 : 70);
            int prev_x = 0, prev_y = HY;
            for (int x = 0; x <= 640; x += 40) {
                int pk = vis_synth_peaks[(x / 40 + ridge * 5) % 16];
                int h = base_h * pk / 30;
                int y = HY - h;
                /* fill the triangle-ish span between the previous
                 * peak and this one down to the horizon */
                int xs[4] = { prev_x, x, x, prev_x };
                int ys[4] = { prev_y, y, HY, HY };
                vis_polyfill(xs, ys, 4, c);
                prev_x = x; prev_y = y;
            }
        }
        frect(0, HY, 640, 1, dim565(r36s_vis_part_col(2, 160)));
    }
    /* --- road grid: scroll rushes with the beat + level. --- */
    vis_synth_scroll += 0.05f + env * 0.22f + level * 0.06f;
    if (vis_synth_scroll >= 9.0f) vis_synth_scroll -= 9.0f;
    {
        /* depth rows: d in [0,9) wraps as it rushes; y accelerates
         * toward the viewer (perspective). */
        for (int i = 0; i < 9; i++) {
            float d = fmodf((float)i + vis_synth_scroll, 9.0f);
            float f = 1.0f - 1.0f / (d + 1.0f);   /* 0 at horizon .. 0.9 near */
            int y = HY + (int)((360 - HY) * f);
            int v = 60 + (int)(d * 20.0f);
            if (v > 255) v = 255;
            frect(0, y, 640, 1, r36s_vis_part_col(2, v));
        }
        /* vertical lines fanning from the vanishing point */
        for (int k = -6; k <= 6; k++) {
            int xb = 320 + k * 110;
            uint16_t c = (k == -2 || k == 2)
                ? r36s_vis_part_col(3, 255)   /* road edges, acid */
                : r36s_vis_part_col(2, 150);  /* grid, cyan */
            vis_line(320 + k * 6, HY, xb, 360, c);
        }
    }
    /* --- car: rear view, bottom centre, bounces on the beat. --- */
    {
        int bounce = (int)(env * 5.0f);
        int by = 330 - bounce;   /* body top */
        uint16_t edge = C_TEXT, fill = r36s_vis_part_col(5, 40);
        /* body */
        int bx[4] = { 272, 368, 368, 272 };
        int byy[4] = { by, by, by + 22, by + 22 };
        vis_polyfill(bx, byy, 4, fill);
        vis_line(272, by, 368, by, edge);
        vis_line(272, by + 22, 368, by + 22, edge);
        vis_line(272, by, 272, by + 22, edge);
        vis_line(368, by, 368, by + 22, edge);
        /* cabin */
        int cx[4] = { 292, 348, 340, 300 };
        int cy[4] = { by, by, by - 18, by - 18 };
        vis_polyfill(cx, cy, 4, fill);
        vis_line(292, by, 300, by - 18, edge);
        vis_line(348, by, 340, by - 18, edge);
        vis_line(300, by - 18, 340, by - 18, edge);
        /* wheels */
        vis_disc(292, by + 22, 7, r36s_vis_part_col(1, 60));
        vis_disc(348, by + 22, 7, r36s_vis_part_col(1, 60));
        vis_circle(292, by + 22, 7, edge);
        vis_circle(348, by + 22, 7, edge);
        /* tail lights (red, bright on the beat) */
        uint16_t tl = r36s_vis_part_col(0, 150 + (int)(env * 105.0f));
        vis_disc(282, by + 8, 3, tl);
        vis_disc(358, by + 8, 3, tl);
    }
}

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
static float vis_radar_ang;
#define VIS_RADAR_MAXBLIPS 12
static float vis_radar_blip_ang[VIS_RADAR_MAXBLIPS];
static float vis_radar_blip_r[VIS_RADAR_MAXBLIPS];
static float vis_radar_blip_b[VIS_RADAR_MAXBLIPS];
static int vis_radar_nblips;
static uint32_t vis_radar_seed = 777u;
static uint32_t vis_radar_rand(void)
{
    vis_radar_seed = vis_radar_seed * 1664525u + 1013904223u;
    return vis_radar_seed >> 8;
}
/* P1 phosphor green: green with a touch of yellow. v 0..255. */
static uint16_t vis_radar_phos(int v)
{
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    int r = v * 11 / 255, g = v * 63 / 255;
    return (uint16_t)((r << 11) | (g << 5));
}

static void vis_render_radar(float env, int beat)
{
    const int cx = 320, cy = 193, R = 155;
    (void)env;
    /* --- scope furniture: rings, crosshair, bearing ticks. --- */
    vis_circle(cx, cy, R, vis_radar_phos(200));
    vis_circle(cx, cy, R / 3, vis_radar_phos(70));
    vis_circle(cx, cy, 2 * R / 3, vis_radar_phos(70));
    vis_line(cx - R, cy, cx + R, cy, vis_radar_phos(60));
    vis_line(cx, cy - R, cx, cy + R, vis_radar_phos(60));
    for (int i = 0; i < 12; i++) {
        float a = 2.0f * (float)M_PI * (float)i / 12.0f;
        int x0 = cx + (int)((R - 8) * cosf(a)), y0 = cy + (int)((R - 8) * sinf(a));
        int x1 = cx + (int)(R * cosf(a)), y1 = cy + (int)(R * sinf(a));
        vis_line(x0, y0, x1, y1, vis_radar_phos(140));
    }
    /* --- sweep: one rotation per 6 beats (tempo-tied). At 136 BPM
     * a beat is 13.24 frames at 30 fps, so one rotation is ~79
     * frames (~2.6 s). --- */
    vis_radar_ang += 2.0f * (float)M_PI / (6.0f * 30.0f * 60.0f / 136.0f);
    if (vis_radar_ang > 2.0f * (float)M_PI) vis_radar_ang -= 2.0f * (float)M_PI;
    /* afterglow wedge: 5 trailing lines, fading */
    for (int k = 5; k >= 1; k--) {
        float a = vis_radar_ang - k * 0.07f;
        int x1 = cx + (int)(R * cosf(a)), y1 = cy + (int)(R * sinf(a));
        vis_line(cx, cy, x1, y1, vis_radar_phos(30 + (6 - k) * 14));
    }
    {
        int x1 = cx + (int)(R * cosf(vis_radar_ang));
        int y1 = cy + (int)(R * sinf(vis_radar_ang));
        vis_line(cx, cy, x1, y1, vis_radar_phos(255));
    }
    vis_disc(cx, cy, 4, vis_radar_phos(255));
    /* --- blips: spawn on the beat, decay with phosphor
     * persistence; the sweep repaints a blip when it passes it. --- */
    if (beat) {
        for (int s = 0; s < 2; s++) {
            if (vis_radar_nblips < VIS_RADAR_MAXBLIPS) {
                int i = vis_radar_nblips++;
                vis_radar_blip_ang[i] = (float)(vis_radar_rand() % 6283) / 1000.0f;
                vis_radar_blip_r[i] = 20.0f + (float)(vis_radar_rand() % 130);
                vis_radar_blip_b[i] = 255.0f;
            }
        }
    }
    for (int i = 0; i < vis_radar_nblips; i++) {
        /* sweep repaint: angular difference to the sweep line */
        float d = vis_radar_ang - vis_radar_blip_ang[i];
        while (d > (float)M_PI) d -= 2.0f * (float)M_PI;
        while (d < -(float)M_PI) d += 2.0f * (float)M_PI;
        if (d > 0.0f && d < 0.12f) vis_radar_blip_b[i] = 255.0f;
        vis_radar_blip_b[i] *= 0.982f;   /* phosphor decay (~2-3 s) */
        int bx = cx + (int)(vis_radar_blip_r[i] * cosf(vis_radar_blip_ang[i]));
        int by = cy + (int)(vis_radar_blip_r[i] * sinf(vis_radar_blip_ang[i]));
        int b = (int)vis_radar_blip_b[i];
        if (b > 8) {
            vis_disc(bx, by, 5, vis_radar_phos(b / 4));   /* halo */
            vis_disc(bx, by, 3, vis_radar_phos(b));
        }
    }
    /* drop dead blips */
    int w = 0;
    for (int i = 0; i < vis_radar_nblips; i++) {
        if (vis_radar_blip_b[i] > 8.0f) {
            vis_radar_blip_ang[w] = vis_radar_blip_ang[i];
            vis_radar_blip_r[w] = vis_radar_blip_r[i];
            vis_radar_blip_b[w] = vis_radar_blip_b[i];
            w++;
        }
    }
    vis_radar_nblips = w;
}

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
static const char *vis_inv_squid_a[8] = {
    "...XX...", "..XXXX..", ".XXXXXX.", "XX.XX.XX",
    "XXXXXXXX", "..X..X..", ".X.XX.X.", "X.X..X.X" };
static const char *vis_inv_squid_b[8] = {
    "...XX...", "..XXXX..", ".XXXXXX.", "XX.XX.XX",
    "XXXXXXXX", "..X..X..", "X.XX.XX.", ".X....X." };
static const char *vis_inv_crab_a[8] = {
    "..X.....X..", "...X...X...", "..XXXXXXX..", ".XX.XXX.XX.",
    "XXXXXXXXXXX", "X.XXXXXXX.X", "X.X.....X.X", "...XX.XX..." };
static const char *vis_inv_crab_b[8] = {
    "..X.....X..", "X..X...X..X", "X.XXXXXXX.X", ".XX.XXX.XX.",
    "XXXXXXXXXXX", ".XXXXXXX.X.", "..X.....X..", ".X.......X." };
static const char *vis_inv_oct_a[8] = {
    "....XXXX....", ".XXXXXXXXXX.", "XXXXXXXXXXXX", "XXX..XX..XXX",
    "XXXXXXXXXXXX", "...X.XX.X...", "..X..XX..X..", ".X...XX...X." };
static const char *vis_inv_oct_b[8] = {
    "....XXXX....", ".XXXXXXXXXX.", "XXXXXXXXXXXX", "XXX..XX..XXX",
    "XXXXXXXXXXXX", "....X..X....", "...X.XX.X...", "..X......X.." };

static int vis_inv_fx = 158;   /* formation left edge */
static int vis_inv_fy = 60;    /* formation top edge */
static int vis_inv_dir = 1;
static int vis_inv_frame;      /* leg animation frame, toggles per beat */
static int vis_inv_beat_n;
static int vis_inv_hit_r = -1, vis_inv_hit_c = -1, vis_inv_hit_ttl;
static int vis_inv_bolt_y = -1;   /* -1 = no bolt in flight */

static void vis_inv_draw_sprite(const char **bmp, int w, int x, int y, uint16_t c)
{
    for (int r = 0; r < 8; r++)
        for (int col = 0; col < w; col++)
            if (bmp[r][col] == 'X')
                frect(x + col * 2, y + r * 2, 2, 2, c);
}

static void vis_render_invaders(float env, int beat)
{
    const int PITCH_X = 30, PITCH_Y = 26;
    const int FORM_W = 10 * PITCH_X + 24;   /* 324 */
    /* --- march: one step per beat; reverse + descend at the edge. --- */
    if (beat) {
        vis_inv_beat_n++;
        vis_inv_frame ^= 1;
        int nx = vis_inv_fx + vis_inv_dir * 10;
        if (nx < 36 || nx + FORM_W > 604) {
            vis_inv_dir = -vis_inv_dir;
            vis_inv_fy += 18;
            if (vis_inv_fy > 260) vis_inv_fy = 60;   /* reached the bottom: reset */
        } else {
            vis_inv_fx = nx;
        }
        if (vis_inv_beat_n % 4 == 0 && vis_inv_bolt_y < 0)
            vis_inv_bolt_y = 336;   /* fire the laser from the ship */
    }
    int v = 190 + (int)(env * 65.0f);
    for (int r = 0; r < 5; r++) {
        const char **bmp;
        int w;
        if (r == 0) { bmp = vis_inv_frame ? vis_inv_squid_b : vis_inv_squid_a; w = 8; }
        else if (r < 3) { bmp = vis_inv_frame ? vis_inv_crab_b : vis_inv_crab_a; w = 11; }
        else { bmp = vis_inv_frame ? vis_inv_oct_b : vis_inv_oct_a; w = 12; }
        uint16_t c = r36s_vis_part_col(r, v);
        for (int col = 0; col < 11; col++) {
            int x = vis_inv_fx + col * PITCH_X + (24 - w * 2) / 2;
            int y = vis_inv_fy + r * PITCH_Y;
            if (r == vis_inv_hit_r && col == vis_inv_hit_c && vis_inv_hit_ttl > 0)
                vis_inv_draw_sprite(bmp, w, x, y, C_TEXT);   /* hit: flash white */
            else
                vis_inv_draw_sprite(bmp, w, x, y, c);
        }
    }
    if (vis_inv_hit_ttl > 0) {
        vis_inv_hit_ttl--;
        if (vis_inv_hit_r >= 0 && vis_inv_hit_c >= 0) {
            int ex = vis_inv_fx + vis_inv_hit_c * PITCH_X + 12;
            int ey = vis_inv_fy + vis_inv_hit_r * PITCH_Y + 8;
            vis_disc(ex, ey, 7, r36s_vis_part_col(4, 255));
            vis_disc(ex, ey, 3, C_TEXT);
        }
        if (vis_inv_hit_ttl == 0) { vis_inv_hit_r = -1; vis_inv_hit_c = -1; }
    }
    /* --- player ship: sways with the bass. --- */
    {
        int sx = 320 + (int)((vis_bar[0] - 0.5f) * 30.0f);
        int sy = 345;
        int px[6] = { sx - 18, sx + 18, sx + 18, sx + 8, sx - 8, sx - 18 };
        int py[6] = { sy, sy, sy - 8, sy - 8, sy - 16, sy - 8 };
        /* (a simple ship: base bar + cabin) */
        frect(sx - 18, sy - 8, 36, 8, C_TEXT);
        vis_line(sx - 8, sy - 8, sx, sy - 16, C_TEXT);
        vis_line(sx + 8, sy - 8, sx, sy - 16, C_TEXT);
        vis_line(sx - 8, sy - 16, sx + 8, sy - 16, C_TEXT);
        (void)px; (void)py;
    }
    /* --- laser bolt: flies up, hits the lowest invader in its column. --- */
    if (vis_inv_bolt_y >= 0) {
        int bx = 320 + (int)((vis_bar[0] - 0.5f) * 30.0f);
        vis_inv_bolt_y -= 14;
        frect(bx - 1, vis_inv_bolt_y, 2, 14, r36s_vis_part_col(3, 255));
        if (vis_inv_bolt_y <= vis_inv_fy + 4 * PITCH_Y + 16) {
            int col = (bx - vis_inv_fx) / PITCH_X;
            if (col >= 0 && col < 11) {
                int r = (vis_inv_bolt_y - vis_inv_fy) / PITCH_Y;
                if (r < 0) r = 0;
                if (r > 4) r = 4;
                vis_inv_hit_r = r; vis_inv_hit_c = col; vis_inv_hit_ttl = 8;
            }
            vis_inv_bolt_y = -1;
        }
        if (vis_inv_bolt_y < 26) vis_inv_bolt_y = -1;
    }
}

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
#define VIS_MAZE_N 16
static const char *vis_maze_map[VIS_MAZE_N] = {
    "1111111111111111",
    "1000001000000001",
    "1011101011111101",
    "1010001000000101",
    "1010111110100101",
    "1000100000100001",
    "1110101110111101",
    "1000101000000101",
    "1011101011100101",
    "1010000010100001",
    "1010111010111101",
    "1000100000100001",
    "1110101110101111",
    "1000001000000001",
    "1011111111111101",
    "1111111111111111",
};
static float vis_maze_px = 1.5f, vis_maze_py = 1.5f;   /* player, cell units */
static float vis_maze_ang;        /* heading, radians */
static float vis_maze_tang;       /* target heading (turns smoothly) */
static float vis_maze_rex = 6.0f; /* Rex distance ahead, cells */
static uint32_t vis_maze_seed = 4242u;
static uint32_t vis_maze_rand(void)
{
    vis_maze_seed = vis_maze_seed * 1664525u + 1013904223u;
    return vis_maze_seed >> 8;
}
static int vis_maze_wall(int cx, int cy)
{
    if (cx < 0 || cy < 0 || cx >= VIS_MAZE_N || cy >= VIS_MAZE_N) return 1;
    return vis_maze_map[cy][cx] == '1';
}
/* T-Rex silhouette, facing left, in a 100x100 box. Classic Monster
 * Maze Rex: big head with an open jaw, body, two legs, tail. */
static const int vis_maze_rex_px[18] = { 4, 14, 26, 34, 30, 44, 58, 74, 96, 82, 66, 60, 54, 50, 38, 30, 16, 8 };
static const int vis_maze_rex_py[18] = { 22, 10, 8, 16, 26, 30, 18, 12, 4, 22, 34, 52, 96, 96, 96, 78, 60, 40 };

static void vis_render_maze(float env, int beat)
{
    /* --- auto-walk: forward, faster on the beat; turn at walls. --- */
    float speed = 0.030f + env * 0.045f;
    /* ease the heading toward the target */
    float da = vis_maze_tang - vis_maze_ang;
    while (da > (float)M_PI) da -= 2.0f * (float)M_PI;
    while (da < -(float)M_PI) da += 2.0f * (float)M_PI;
    vis_maze_ang += da * 0.12f;
    float nx = vis_maze_px + cosf(vis_maze_ang) * speed;
    float ny = vis_maze_py + sinf(vis_maze_ang) * speed;
    if (!vis_maze_wall((int)nx, (int)vis_maze_py)) vis_maze_px = nx;
    if (!vis_maze_wall((int)vis_maze_px, (int)ny)) vis_maze_py = ny;
    /* if the cell ahead is a wall, pick a random open direction */
    {
        int ax = (int)(vis_maze_px + cosf(vis_maze_ang) * 0.6f);
        int ay = (int)(vis_maze_py + sinf(vis_maze_ang) * 0.6f);
        if (vis_maze_wall(ax, ay)) {
            /* try left, right, back — in a random order */
            float opts[3] = { vis_maze_ang + (float)M_PI / 2.0f,
                              vis_maze_ang - (float)M_PI / 2.0f,
                              vis_maze_ang + (float)M_PI };
            int start = vis_maze_rand() % 3;
            for (int k = 0; k < 3; k++) {
                float a = opts[(start + k) % 3];
                int tx = (int)(vis_maze_px + cosf(a) * 0.6f);
                int ty = (int)(vis_maze_py + sinf(a) * 0.6f);
                if (!vis_maze_wall(tx, ty)) { vis_maze_tang = a; break; }
            }
        }
    }
    /* --- the Rex stalks closer on every beat. --- */
    if (beat) vis_maze_rex -= 0.15f;
    if (vis_maze_rex < 0.8f) vis_maze_rex = 0.8f;
    /* --- raycast: 160 columns, FOV 60 deg. --- */
    int rex_screen_x = -1, rex_h = 0;
    for (int col = 0; col < 160; col++) {
        float ca = vis_maze_ang + ((float)col / 159.0f - 0.5f) * (float)M_PI / 3.0f;
        float dx = cosf(ca), dy = sinf(ca);
        /* DDA */
        int mapx = (int)vis_maze_px, mapy = (int)vis_maze_py;
        float ddx = dx == 0.0f ? 1e9f : fabsf(1.0f / dx);
        float ddy = dy == 0.0f ? 1e9f : fabsf(1.0f / dy);
        int stepx = dx < 0 ? -1 : 1, stepy = dy < 0 ? -1 : 1;
        float sdx = dx < 0 ? (vis_maze_px - mapx) * ddx : (mapx + 1.0f - vis_maze_px) * ddx;
        float sdy = dy < 0 ? (vis_maze_py - mapy) * ddy : (mapy + 1.0f - vis_maze_py) * ddy;
        int side = 0, hit = 0;
        float dist = 0.0f;
        for (int i = 0; i < 32 && !hit; i++) {
            if (sdx < sdy) { sdx += ddx; mapx += stepx; side = 0; dist = sdx - ddx; }
            else { sdy += ddy; mapy += stepy; side = 1; dist = sdy - ddy; }
            if (vis_maze_wall(mapx, mapy)) hit = 1;
        }
        if (!hit) dist = 32.0f;
        dist *= cosf(ca - vis_maze_ang);   /* fish-eye correction */
        if (dist < 0.05f) dist = 0.05f;
        int h = (int)(240.0f / dist);
        if (h > 334) h = 334;
        int y0 = 193 - h / 2, y1 = 193 + h / 2;
        if (y0 < 26) y0 = 26;
        if (y1 > 360) y1 = 360;
        int v = 255 - (int)(dist * 16.0f);
        if (v < 40) v = 40;
        uint16_t c = r36s_vis_part_col((mapx + mapy) % 6, v);
        if (side) c = dim565(c);   /* E/W walls darker than N/S */
        frect(col * 4, y0, 4, y1 - y0 + 1, c);
        /* the centre column is the corridor ahead — the Rex stands there */
        if (col == 80) {
            rex_screen_x = col * 4 + 2;
            rex_h = h;
            /* the Rex's distance is the centre-ray distance, clamped
             * by how close it has stalked */
            if (dist < vis_maze_rex) vis_maze_rex = dist;
        }
    }
    /* --- the Rex: silhouette at the end of the corridor ahead,
     * scaled by its stalked distance; red + swollen when close. --- */
    {
        float d = vis_maze_rex;
        int h = (int)(170.0f / d);
        if (h > 300) h = 300;
        int w = h * 100 / 100;
        int cx = rex_screen_x >= 0 ? rex_screen_x : 320;
        int top = 193 + 60 - h;   /* feet near the bottom of the view */
        if (top < 26) top = 26;
        int px[18], py[18];
        for (int i = 0; i < 18; i++) {
            px[i] = cx - w / 2 + vis_maze_rex_px[i] * w / 100;
            py[i] = top + vis_maze_rex_py[i] * h / 100;
        }
        int close = d < 1.5f;
        uint16_t rc = close ? r36s_vis_part_col(0, 255)   /* warning red */
                            : r36s_vis_part_col(1, 90);   /* dim violet silhouette */
        /* a dark body with a bright rim reads better than a flat fill */
        vis_polyfill(px, py, 18, r36s_vis_part_col(1, 30));
        for (int i = 0; i < 18; i++) {
            int j = (i + 1) % 18;
            vis_line(px[i], py[i], px[j], py[j], rc);
        }
        /* glowing eyes */
        int ex = cx - w / 2 + (int)(18.0f * w / 100.0f);
        int ey = top + (int)(16.0f * h / 100.0f);
        vis_disc(ex, ey, 2, close ? C_TEXT : r36s_vis_part_col(4, 255));
        if (close) {
            /* warning flash: a red bar across the top of the picture */
            frect(0, 26, 640, 3, r36s_vis_part_col(0, 255));
            frect(0, 357, 640, 3, r36s_vis_part_col(0, 255));
        }
        (void)rex_h;
    }
}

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

static float vis_vc_ax, vis_vc_ay, vis_vc_az;
/* the 8 vertices, half-size 1 */
static const float vis_vc_v[8][3] = {
    { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 },
    { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 },
};
/* the 12 edges, as vertex pairs */
static const int vis_vc_e[12][2] = {
    { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
    { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
    { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
};

static void vis_render_vectcube(float env)
{
    vis_vc_ax += 0.011f + env * 0.020f;
    vis_vc_ay += 0.017f + env * 0.020f;
    vis_vc_az += 0.006f;
    float cx = cosf(vis_vc_ax), sx = sinf(vis_vc_ax);
    float cy = cosf(vis_vc_ay), sy = sinf(vis_vc_ay);
    float cz = cosf(vis_vc_az), sz = sinf(vis_vc_az);
    float breath = 1.0f + env * 0.12f;   /* the cube breathes on the beat */
    /* rotate + project each vertex once, then sample the edges */
    float pv[8][3];
    for (int i = 0; i < 8; i++) {
        float x = vis_vc_v[i][0], y = vis_vc_v[i][1], z = vis_vc_v[i][2];
        /* rotY, rotX, rotZ (same order as the cube's rotateForward) */
        float x1 = x * cy - z * sy, z1 = x * sy + z * cy;
        float y2 = y * cx - z1 * sx, z2 = y * sx + z1 * cx;
        float x3 = x1 * cz - y2 * sz, y3 = x1 * sz + y2 * cz;
        pv[i][0] = x3; pv[i][1] = y3; pv[i][2] = z2;
    }
    int gain = 170 + (int)(env * 85.0f);
    for (int e = 0; e < 12; e++) {
        uint16_t col = r36s_vis_part_col(e % 6, 255);
        /* 13 samples per edge: the front-face edges are ~260 px, so
         * samples sit ~22 px apart — the large sprite (radius 20)
         * overlaps them into a continuous glowing tube. */
        for (int s = 0; s <= 12; s++) {
            float t = (float)s / 12.0f;
            float x = pv[vis_vc_e[e][0]][0] + (pv[vis_vc_e[e][1]][0] - pv[vis_vc_e[e][0]][0]) * t;
            float y = pv[vis_vc_e[e][0]][1] + (pv[vis_vc_e[e][1]][1] - pv[vis_vc_e[e][0]][1]) * t;
            float z = pv[vis_vc_e[e][0]][2] + (pv[vis_vc_e[e][1]][2] - pv[vis_vc_e[e][0]][2]) * t;
            float sc = 380.0f / (4.2f + z) * breath;
            int sxp = 320 + (int)(x * sc);
            int syp = 193 + (int)(y * sc);
            /* near balls are bigger and brighter */
            int size = (z < 0.0f) ? 2 : 0;
            vis_pball_stamp(sxp, syp, col, gain, size);
        }
    }
}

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

static float vis_helix_phase;
static const float vis_helix_tilt = 0.35f;   /* radians, about the X axis */

static void vis_render_helix(float env)
{
    vis_helix_phase += 0.030f + env * 0.060f;
    float ct = cosf(vis_helix_tilt), st = sinf(vis_helix_tilt);
    int gain = 170 + (int)(env * 85.0f);
    /* 50 levels: adjacent strand samples sit ~20 px apart on screen,
     * so the large sprite (radius 20) merges them into continuous
     * ribbons instead of separate dots. */
    for (int z = 0; z < 50; z++) {
        float a = vis_helix_phase + (float)z * 0.275f;
        float zz = ((float)z - 24.5f) * 0.175f;   /* height along the axis, -4.3..4.3 */
        for (int s = 0; s < 2; s++) {
            float aa = a + (float)s * (float)M_PI;
            float x = cosf(aa), y = sinf(aa);
            /* tilt about X so the helix reads in 3D, not side-on */
            float z1 = y * st + zz * ct;
            int sxp = 320 + (int)(x * 130.0f);
            int syp = 193 - (int)(z1 * 30.0f);
            uint16_t col = s == 0 ? r36s_vis_part_col(2, 255)   /* cyan strand */
                                 : r36s_vis_part_col(0, 255);  /* magenta strand */
            vis_pball_stamp(sxp, syp, col, gain, 2);
        }
        /* rungs: dim violet balls on the axis, every 2nd level */
        if ((z & 1) == 0) {
            float z1 = zz * ct;
            int sxp = 320;
            int syp = 193 - (int)(z1 * 30.0f);
            vis_pball_stamp(sxp, syp, r36s_vis_part_col(1, 140), gain / 2, 1);
        }
    }
}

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

#define VIS_VORTEX_ARMS 3
#define VIS_VORTEX_PER 24
static float vis_vortex_r[VIS_VORTEX_ARMS][VIS_VORTEX_PER];
static float vis_vortex_a0;
static int vis_vortex_init;

static void vis_render_vortex(float env)
{
    if (!vis_vortex_init) {
        for (int a = 0; a < VIS_VORTEX_ARMS; a++)
            for (int i = 0; i < VIS_VORTEX_PER; i++)
                vis_vortex_r[a][i] = 0.2f + 0.8f * (float)i / (float)(VIS_VORTEX_PER - 1);
        vis_vortex_init = 1;
    }
    vis_vortex_a0 += 0.020f + env * 0.050f;
    float in_speed = 0.0016f + env * 0.004f;   /* inward spiral per frame */
    /* dark hole at the centre */
    vis_disc(320, 193, 20, 0x0000u);
    vis_circle(320, 193, 20, r36s_vis_part_col(0, 150 + (int)(env * 105.0f)));
    for (int a = 0; a < VIS_VORTEX_ARMS; a++) {
        for (int i = 0; i < VIS_VORTEX_PER; i++) {
            float r = vis_vortex_r[a][i];
            /* spiral: angle winds tighter toward the centre */
            float ang = vis_vortex_a0 + (float)a * 2.0f * (float)M_PI / (float)VIS_VORTEX_ARMS
                      + (1.0f - r) * 5.0f;
            float x = r * cosf(ang), y = r * sinf(ang);
            int sxp = 320 + (int)(x * 150.0f);
            int syp = 193 + (int)(y * 150.0f * 0.62f);   /* squashed: a disc seen at an angle */
            /* colour heats up toward the centre */
            int part = r > 0.66f ? 4 : r > 0.33f ? 3 : 0;   /* gold -> acid -> magenta */
            int gain = 150 + (int)(env * 90.0f) + (int)((1.0f - r) * 40.0f);
            if (gain > 255) gain = 255;
            /* outer balls are large (their spacing is widest), inner
             * balls small — the disc merges at every radius */
            int size = r > 0.66f ? 2 : r < 0.4f ? 1 : 0;
            vis_pball_stamp(sxp, syp, r36s_vis_part_col(part, 255), gain, size);
            /* spiral inward; respawn at the rim */
            r -= in_speed;
            if (r < 0.18f) r = 1.0f;
            vis_vortex_r[a][i] = r;
        }
    }
}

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

static float vis_lis_t;
static const float vis_lis_tilt = 0.5f;   /* radians, about the X axis */

static void vis_render_lissajous(float env)
{
    vis_lis_t += 0.020f + env * 0.050f;
    float ct = cosf(vis_lis_tilt), st = sinf(vis_lis_tilt);
    int gain = 170 + (int)(env * 85.0f);
    /* 48 samples: the loop is ~900 px, so samples sit ~19 px apart
     * — the large sprite (radius 20) merges them into a continuous
     * glowing ring. */
    for (int i = 0; i < 48; i++) {
        float a = 2.0f * (float)M_PI * (float)i / 48.0f + vis_lis_t * 0.82f;
        float x = sinf(3.0f * a);
        float y = sinf(2.0f * a + 1.05f);
        /* travelling ripple: lifts the point toward the viewer on crests */
        float rip = sinf(2.0f * a - vis_lis_t * 3.6f);
        float z = rip * 0.55f;
        /* tilt about X for a 3D read */
        float y1 = y * ct - z * st;
        int sxp = 320 + (int)(x * 150.0f);
        int syp = 193 - (int)(y1 * 120.0f);
        int part = i % 6;
        /* crests are bigger and brighter */
        int g = gain + (int)(rip * 50.0f);
        if (g > 255) g = 255;
        if (g < 40) g = 40;
        vis_pball_stamp(sxp, syp, r36s_vis_part_col(part, 255), g, 2);
    }
}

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

#define VIS_WARP_W 160
#define VIS_WARP_H 120
static uint16_t vis_warp_a[VIS_WARP_W * VIS_WARP_H];
static uint16_t vis_warp_b[VIS_WARP_W * VIS_WARP_H];
static uint16_t *vis_warp_src = vis_warp_a;
static uint16_t *vis_warp_dst = vis_warp_b;
static float vis_warp_rot;
static float vis_warp_inj_ang;

static void vis_render_warp(float env)
{
    float level = vis_level();
    float zoom = 1.012f + level * 0.020f + env * 0.030f;
    vis_warp_rot += 0.006f + env * 0.018f;
    vis_warp_inj_ang += 0.010f;
    /* warp the previous frame into dst, fading it (decay 242) */
    vis_warp_step(vis_warp_src, vis_warp_dst, VIS_WARP_W, VIS_WARP_H,
                  zoom, vis_warp_rot, 242);
    /* spectrum blobs into the warped buffer, so they flow outward */
    vis_warp_inject(vis_warp_dst, VIS_WARP_W, VIS_WARP_H, vis_warp_inj_ang, 0);
    /* centre glow, brighter on the beat */
    vis_warp_disc(vis_warp_dst, VIS_WARP_W, VIS_WARP_H,
                  VIS_WARP_W / 2, VIS_WARP_H / 2, 3 + (int)(env * 4.0f),
                  r36s_vis_part_col(0, 255), 100 + (int)(env * 155.0f));
    /* ping-pong: the frame just rendered becomes next frame's source */
    {
        uint16_t *tmp = vis_warp_src;
        vis_warp_src = vis_warp_dst;
        vis_warp_dst = tmp;
    }
    vis_warp_upscale(vis_warp_src, VIS_WARP_W, VIS_WARP_H, 4);
}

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

static float vis_waveform_rot;
static int vis_waveform_lobes = 3;
static int vis_waveform_hue;

static void vis_render_waveform(float env, int beat)
{
    float bass = (vis_bar[0] + vis_bar[1] + vis_bar[2]) / 3.0f;
    if (beat) {
        /* the star shape steps on the beat: 3..8 lobes from the bass */
        vis_waveform_lobes = 3 + (int)(bass * 5.99f);
        vis_waveform_hue = (vis_waveform_hue + 1) % 6;
    }
    vis_waveform_rot += 0.004f + env * 0.012f;
    /* the heart of the ring, pulsing with the beat */
    vis_disc(320, 193, 4 + (int)(env * 6.0f),
             r36s_vis_part_col(vis_waveform_hue, 150));
    vis_ring_draw(320, 193, 100 + (int)(env * 28.0f), 128,
                  vis_waveform_rot, vis_waveform_lobes, env, vis_waveform_hue);
}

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

#define VIS_MILK_W 80
#define VIS_MILK_H 60
static uint16_t vis_milk_a[VIS_MILK_W * VIS_MILK_H];
static uint16_t vis_milk_b[VIS_MILK_W * VIS_MILK_H];
static uint16_t *vis_milk_src = vis_milk_a;
static uint16_t *vis_milk_dst = vis_milk_b;
static float vis_milk_rot;
static float vis_milk_inj_ang;
static float vis_milk_ring_rot;
static float vis_milk_tri;
static int vis_milk_hue;
static int vis_milk_frame;

static void vis_render_milkdrop(float env, int beat)
{
    float level = vis_level();
    float zoom = 1.020f + level * 0.030f + env * 0.040f;
    vis_milk_rot += 0.010f + env * 0.025f;
    vis_milk_inj_ang += 0.012f;
    if ((++vis_milk_frame & 3) == 0) vis_milk_hue = (vis_milk_hue + 1) % 6;
    /* layer 1: the warp background, softer than WARP's (80x60) */
    vis_warp_step(vis_milk_src, vis_milk_dst, VIS_MILK_W, VIS_MILK_H,
                  zoom, vis_milk_rot, 238);
    vis_warp_inject(vis_milk_dst, VIS_MILK_W, VIS_MILK_H,
                    vis_milk_inj_ang, vis_milk_hue);
    {
        uint16_t *tmp = vis_milk_src;
        vis_milk_src = vis_milk_dst;
        vis_milk_dst = tmp;
    }
    vis_warp_upscale(vis_milk_src, VIS_MILK_W, VIS_MILK_H, 8);
    /* layer 2: the waveform ring on top */
    vis_milk_ring_rot += 0.006f + env * 0.014f;
    vis_ring_draw(320, 193, 72 + (int)(env * 20.0f), 96,
                  vis_milk_ring_rot, 5, env, vis_milk_hue);
    /* layer 3: the rotating triangle (+ inner inverted triangle) */
    vis_milk_tri += 0.020f + env * 0.050f;
    if (beat) vis_milk_tri += 0.05f;
    {
        int px[3], py[3], qx[3], qy[3];
        for (int k = 0; k < 3; k++) {
            float a = vis_milk_tri + (float)k * 2.0f * (float)M_PI / 3.0f;
            px[k] = 320 + (int)(55.0f * cosf(a));
            py[k] = 193 + (int)(55.0f * sinf(a));
            float b = a + (float)M_PI;
            qx[k] = 320 + (int)(30.0f * cosf(b));
            qy[k] = 193 + (int)(30.0f * sinf(b));
        }
        for (int k = 0; k < 3; k++) {
            int j = (k + 1) % 3;
            vis_line(px[k], py[k], px[j], py[j], C_TEXT);
            vis_line(qx[k], qy[k], qx[j], qy[j],
                     r36s_vis_part_col(vis_milk_hue, 255));
        }
    }
}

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
static struct vis_mat_stream vis_mat_s[VIS_MAT_STREAMS];
static int vis_mat_init;
static float vis_mat_yaw, vis_mat_pitch, vis_mat_roll;
static uint32_t vis_mat_seed = 31337u;
static uint32_t vis_mat_rand(void)
{
    vis_mat_seed = vis_mat_seed * 1664525u + 1013904223u;
    return vis_mat_seed >> 8;
}

static void vis_mat_respawn(int i)
{
    vis_mat_s[i].x = (float)(vis_mat_rand() % 3200) / 1000.0f - 1.6f;
    vis_mat_s[i].z = (float)(vis_mat_rand() % 2400) / 1000.0f - 1.2f;
    vis_mat_s[i].y = 1.2f;
    vis_mat_s[i].speed = 0.015f + (float)(vis_mat_rand() % 1000) / 1000.0f * 0.030f;
    vis_mat_s[i].band = (int)(vis_mat_rand() % VIS_BARS);
    vis_mat_s[i].len = 4 + (int)(vis_mat_rand() % 5);
}
/* Matrix green from a brightness 0..255 (pure green, a touch of
 * blue for depth). */
static uint16_t vis_mat_green(int v)
{
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return (uint16_t)(((v * 63 / 255) << 5) | (v * 8 / 255));
}
/* bright head: near-white green, the cube's (140,255,160). */
static uint16_t vis_mat_head(int v)
{
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    int r = v * 140 / 255, g = v, b = v * 160 / 255;
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static void vis_render_matrix(float env, int beat)
{
    int i, k;
    float level, cy, sy, cp, sp, cr, sr;
    /* fall direction (0,-1,0) rotated once per frame (shared by
     * all streams — the trail runs along it, behind the head). */
    float dxr, dyr, dzr;

    if (!vis_mat_init) {
        for (i = 0; i < VIS_MAT_STREAMS; i++) {
            vis_mat_respawn(i);
            /* spread the heads through the volume at first sight,
             * so the rain is already falling on frame 0 */
            vis_mat_s[i].y = 1.2f - (float)(vis_mat_rand() % 2400) / 1000.0f;
        }
        vis_mat_init = 1;
    }
    level = vis_level();
    /* --- tumble: slow continuous turn, stepping on the beat.
     * In 6 s the yaw turns ~1 rad (~60 deg) — clearly visible
     * in the PPMs — while staying a gentle tumble, not a spin. --- */
    vis_mat_yaw += 0.0020f + env * 0.005f;
    vis_mat_pitch += 0.0015f + env * 0.004f;
    vis_mat_roll += 0.0012f + env * 0.003f;
    if (beat) {
        vis_mat_yaw += 0.030f;
        vis_mat_pitch += 0.020f;
        vis_mat_roll += 0.015f;
    }
    cy = cosf(vis_mat_yaw); sy = sinf(vis_mat_yaw);
    cp = cosf(vis_mat_pitch); sp = sinf(vis_mat_pitch);
    cr = cosf(vis_mat_roll); sr = sinf(vis_mat_roll);
    /* (0,-1,0) through yaw (unchanged), pitch, roll */
    dxr = cp * sr;
    dyr = -cp * cr;
    dzr = -sp;

    /* a burst on the beat: three streams respawn at the top */
    if (beat)
        for (i = 0; i < 3; i++)
            vis_mat_respawn((int)(vis_mat_rand() % VIS_MAT_STREAMS));

    for (i = 0; i < VIS_MAT_STREAMS; i++) {
        struct vis_mat_stream *s = &vis_mat_s[i];
        float bl = vis_bar[s->band];
        float bright, fall_mul;
        /* the band drives this stream: quiet band -> dormant */
        if (bl < 0.12f) { bright = 0.25f; fall_mul = 0.3f; }
        else { bright = 0.35f + bl; fall_mul = 1.0f; }
        /* fall, faster when loud (x0.45 quiet to x2.3 loud) */
        s->y -= s->speed * (0.45f + level * 1.6f + env * 0.5f) * fall_mul;
        if (s->y < -1.2f) vis_mat_respawn(i);
        /* rotate the head: yaw (Y), then pitch (X), then roll (Z) */
        {
            float x1 = s->x * cy + s->z * sy;
            float z1 = -s->x * sy + s->z * cy;
            float y2 = s->y * cp - z1 * sp;
            float z2 = s->y * sp + z1 * cp;
            float x3 = x1 * cr - y2 * sr;
            float y3 = x1 * sr + y2 * cr;
            float z3 = z2;
            /* trail: head - dir * k * 0.09 (behind the head, up
             * the fall direction), projected per glyph */
            for (k = 0; k < s->len; k++) {
                float gx = x3 - dxr * (float)k * 0.09f;
                float gy = y3 - dyr * (float)k * 0.09f;
                float gz = z3 - dzr * (float)k * 0.09f + VIS_MAT_CAM;
                int sx, sy2, size, v;
                if (gz < 0.4f) continue;
                sx = 320 + (int)(gx * VIS_MAT_FOCAL / gz);
                sy2 = 193 + (int)(gy * VIS_MAT_FOCAL / gz);
                /* depth drives size and brightness: near is big
                 * and bright, far is small and dim */
                size = (int)(42.0f / gz);
                if (size < 3) size = 3;
                if (size > 14) size = 14;
                v = (int)(bright * (2.2f / gz) * 255.0f);
                if (beat && k == 0) v = v * 3 / 2;   /* head flash */
                if (v < 8) continue;
                if (k == 0) {
                    frect(sx - size / 2, sy2 - size / 2, size, size,
                          vis_mat_head(v));
                } else {
                    /* the cube's trail levels: 150, 72, 26, then faint */
                    int tv = k == 1 ? v * 150 / 255 : k == 2 ? v * 72 / 255
                             : k == 3 ? v * 26 / 255 : v * 12 / 255;
                    if (tv < 6) continue;
                    frect(sx - size / 2, sy2 - size / 2, size, size,
                          vis_mat_green(tv));
                }
            }
        }
    }
}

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
#define VIS_CON_W 80
#define VIS_CON_H 60
static uint8_t vis_con_a[VIS_CON_W * VIS_CON_H];
static uint8_t vis_con_b[VIS_CON_W * VIS_CON_H];
static uint8_t vis_con_age[VIS_CON_W * VIS_CON_H];
static uint8_t *vis_con_cur = vis_con_a;
static uint8_t *vis_con_nxt = vis_con_b;
static float vis_con_acc;
static int vis_con_gen, vis_con_live, vis_con_prev_live, vis_con_same;
static int vis_con_init;
static uint32_t vis_con_seed = 999331u;
static uint32_t vis_con_rand(void)
{
    vis_con_seed = vis_con_seed * 1664525u + 1013904223u;
    return vis_con_seed >> 8;
}

static void vis_con_glider(int x, int y, int mirror)
{
    /* the classic 5-cell glider, placed (wrapping) at (x,y) */
    static const int8_t cells[5][2] = { {1,0}, {2,1}, {0,2}, {1,2}, {2,2} };
    int i;
    for (i = 0; i < 5; i++) {
        int cx = x + (mirror ? 2 - cells[i][0] : cells[i][0]);
        int cy = y + cells[i][1];
        cx %= VIS_CON_W; if (cx < 0) cx += VIS_CON_W;
        cy %= VIS_CON_H; if (cy < 0) cy += VIS_CON_H;
        vis_con_cur[cy * VIS_CON_W + cx] = 1;
        vis_con_age[cy * VIS_CON_W + cx] = 0;
    }
}

static void vis_con_seed_soup(void)
{
    int i;
    for (i = 0; i < VIS_CON_W * VIS_CON_H; i++) {
        vis_con_cur[i] = (vis_con_rand() % 100) < 28 ? 1 : 0;
        vis_con_age[i] = 0;
    }
    vis_con_glider((int)(vis_con_rand() % 70) + 5, (int)(vis_con_rand() % 50) + 5, 0);
    vis_con_glider((int)(vis_con_rand() % 70) + 5, (int)(vis_con_rand() % 50) + 5, 1);
    vis_con_live = 0;
    for (i = 0; i < VIS_CON_W * VIS_CON_H; i++) vis_con_live += vis_con_cur[i];
    vis_con_prev_live = vis_con_live;
    vis_con_same = 0;
    vis_con_gen = 0;
}

static void vis_con_generation(void)
{
    int x, y, live = 0;
    for (y = 0; y < VIS_CON_H; y++) {
        for (x = 0; x < VIS_CON_W; x++) {
            int n = 0, dx, dy;
            for (dy = -1; dy <= 1; dy++)
                for (dx = -1; dx <= 1; dx++) {
                    if (!dx && !dy) continue;
                    int xx = x + dx;
                    int yy = y + dy;
                    if (xx < 0) xx += VIS_CON_W;
                    else if (xx >= VIS_CON_W) xx -= VIS_CON_W;
                    if (yy < 0) yy += VIS_CON_H;
                    else if (yy >= VIS_CON_H) yy -= VIS_CON_H;
                    n += vis_con_cur[yy * VIS_CON_W + xx];
                }
            {
                int idx = y * VIS_CON_W + x;
                int alive = vis_con_cur[idx];
                int next = alive ? (n == 2 || n == 3) : (n == 3);
                vis_con_nxt[idx] = (uint8_t)next;
                if (next) {
                    live++;
                    if (alive) {
                        if (vis_con_age[idx] < 250) vis_con_age[idx]++;
                    } else {
                        vis_con_age[idx] = 0;
                    }
                }
            }
        }
    }
    {
        uint8_t *t = vis_con_cur;
        vis_con_cur = vis_con_nxt;
        vis_con_nxt = t;
    }
    vis_con_prev_live = vis_con_live;
    vis_con_live = live;
    vis_con_gen++;
    if (live == vis_con_prev_live) vis_con_same++;
    else vis_con_same = 0;
}

static void vis_render_conway(float env, int beat)
{
    int x, y;
    float level = vis_level();

    if (!vis_con_init) {
        vis_con_seed_soup();
        vis_con_init = 1;
    }
    /* --- audio births: a burst on the beat, in the columns
     * whose spectrum band is loud (band -> x range) --- */
    if (beat) {
        int n = 4 + (int)(level * 36.0f), i;
        for (i = 0; i < n; i++) {
            int b = (int)(vis_con_rand() % VIS_BARS);
            /* accept the band only if it is loud, else any band */
            if ((int)(vis_con_rand() % 256) > (int)(vis_bar[b] * 255.0f))
                b = (int)(vis_con_rand() % VIS_BARS);
            int x0 = b * VIS_CON_W / VIS_BARS;
            int xx = x0 + (int)(vis_con_rand() % (VIS_CON_W / VIS_BARS + 1));
            int yy = (int)(vis_con_rand() % VIS_CON_H);
            if (xx < VIS_CON_W) {
                vis_con_cur[yy * VIS_CON_W + xx] = 1;
                vis_con_age[yy * VIS_CON_W + xx] = 0;
            }
        }
    }
    /* a few random births every frame, more when loud */
    {
        int drip = (int)(level * 3.0f), i;
        for (i = 0; i < drip; i++) {
            int idx = (int)(vis_con_rand() % (VIS_CON_W * VIS_CON_H));
            vis_con_cur[idx] = 1;
            vis_con_age[idx] = 0;
        }
    }
    /* --- evolution rate driven by the level: 0.25 generations
     * per frame quiet, ~1.5 loud --- */
    vis_con_acc += 0.25f + level * 1.25f;
    while (vis_con_acc >= 1.0f) {
        vis_con_generation();
        vis_con_acc -= 1.0f;
    }
    /* --- never dead, never static: reseed if the board dies
     * out, overcrowds, or sits unchanged for 40 generations --- */
    if (vis_con_live < 24 || vis_con_live > 4200 || vis_con_same > 40)
        vis_con_seed_soup();
    /* --- draw: one 8x8 block per live cell, colour by age and
     * generation (newborn white, then through the part hues),
     * brightness following the level --- */
    for (y = 0; y < VIS_CON_H; y++) {
        for (x = 0; x < VIS_CON_W; x++) {
            int idx = y * VIS_CON_W + x;
            int age, part, v;
            if (!vis_con_cur[idx]) continue;
            age = vis_con_age[idx];
            part = (vis_con_gen / 16 + age / 32) % 6;
            v = age < 4 ? 255 : age < 16 ? 200 : 150;
            v = (int)(v * (0.55f + level * 0.45f) * (0.85f + env * 0.15f));
            frect(x * 8, y * 8, 8, 8, r36s_vis_part_col(part, v));
        }
    }
}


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
static uint32_t vis_forest_seed = 4101u;
static uint32_t vis_forest_rand(void)
{
    vis_forest_seed = vis_forest_seed * 1664525u + 1013904223u;
    return vis_forest_seed >> 8;
}
#define VIS_FOREST_FLIES 16
static float vis_forest_fly_bx[VIS_FOREST_FLIES];
static float vis_forest_fly_by[VIS_FOREST_FLIES];
static float vis_forest_fly_ph[VIS_FOREST_FLIES];
static int vis_forest_init;
static int vis_forest_frame;

static void vis_forest_tree(int x, int base, int h, int w, uint16_t col)
{
    int top = base - h;
    int px[3], py[3];
    /* lower tier */
    px[0] = x;            py[0] = top + h * 45 / 100;
    px[1] = x - w / 2;    py[1] = base;
    px[2] = x + w / 2;    py[2] = base;
    vis_polyfill(px, py, 3, col);
    /* upper tier */
    px[0] = x;            py[0] = top;
    px[1] = x - w * 32 / 200; py[1] = top + h * 55 / 100;
    px[2] = x + w * 32 / 200; py[2] = top + h * 55 / 100;
    vis_polyfill(px, py, 3, col);
    frect(x - 2, base - 10, 4, 10, vis_hsv(30, 160, 26));
}

static void vis_render_forest(float env, int beat)
{
    (void)beat;
    int b, i, row;
    float level = vis_level();
    if (!vis_forest_init) {
        vis_forest_init = 1;
        for (i = 0; i < VIS_FOREST_FLIES; i++) {
            vis_forest_fly_bx[i] = 30.0f + (float)(vis_forest_rand() % 580);
            vis_forest_fly_by[i] = 330.0f + (float)(vis_forest_rand() % 120);
            vis_forest_fly_ph[i] = (float)(vis_forest_rand() % 6283) / 1000.0f;
        }
    }
    vis_forest_frame++;

    /* --- sky: dusk green-blue gradient, 0..300 (15 bands). --- */
    for (b = 0; b < 15; b++) {
        float t = (float)b / 14.0f;
        int h = 175 - (int)(80.0f * t);
        int s = 190 - (int)(70.0f * t);
        int v = 42 + (int)(52.0f * t);
        frect(0, b * 20, 640, 20, vis_hsv(h, s, v));
    }
    /* stars */
    for (i = 0; i < 22; i++) {
        int sx = (i * 173) % 640, sy = (i * 97) % 200;
        int sv = 90 + (i % 4) * 35;
        frect(sx, sy, 2, 2, vis_hsv(60, 30, sv));
    }
    /* moon + glow (glow follows the level): a single pale halo
     * hugging the moon, brighter than the sky so it reads as
     * light, not a solid disc. */
    vis_disc(505, 78, 34, vis_hsv(55, 35, 105 + (int)(level * 55.0f)));
    vis_disc(505, 78, 24, vis_hsv(50, 35, 235));
    vis_disc(498, 72, 5, vis_hsv(50, 30, 190));   /* crater shade */
    vis_disc(512, 84, 4, vis_hsv(50, 30, 190));

    /* --- forest floor: dark, 300..480 (9 bands). --- */
    for (b = 0; b < 9; b++) {
        float t = (float)b / 8.0f;
        int v = 34 - (int)(12.0f * t);
        frect(0, 300 + b * 20, 640, 20, vis_hsv(95, 170, v));
    }

    /* --- trees: one per band, 24 across the width, in three
     * depth rows (far first so the near rows overlap them).
     * Height and brightness follow the band. --- */
    {
        static const int tbase[3] = { 308, 326, 352 };
        static const int th[3] = { 60, 95, 140 };
        static const int tv[3] = { 78, 58, 42 };
        for (row = 0; row < 3; row++) {
            for (i = row; i < 24; i += 3) {
                float band = vis_bar[i];
                int x = 13 + i * 26 + ((i * 53) % 17) - 8;
                int h = (int)(th[row] * (0.55f + 0.9f * band));
                int w = h * 45 / 100;
                int v = (int)(tv[row] * (0.45f + 0.8f * band));
                if (v > 255) v = 255;
                vis_forest_tree(x, tbase[row], h, w, vis_hsv(140, 190, v));
            }
        }
    }

    /* --- mist: short broken strips, brightness follows the level,
     * so it reads as fog between the trunks, not solid bars. Each
     * segment sits at a slightly different height so the strip
     * has no straight edge. --- */
    {
        int mv = 13 + (int)(level * 34.0f);
        int my[3] = { 332, 354, 374 };
        int mh[3] = { 6, 5, 6 };
        int s;
        for (b = 0; b < 3; b++) {
            for (s = 0; s < 7; s++) {
                int sx = (s * 97 + b * 53) % 640;
                int sw = 40 + ((s * 41 + b * 29) % 60);
                int sy = my[b] + ((s * 37 + b * 17) % 9) - 4;
                frect(sx, sy, sw, mh[b], vis_hsv(150, 70, mv));
            }
        }
    }

    /* --- fireflies: flash on the beat (env), each with its own
     * phase; they wander slowly around a home point. --- */
    for (i = 0; i < VIS_FOREST_FLIES; i++) {
        float fx = vis_forest_fly_bx[i]
                 + 12.0f * sinf(vis_forest_frame * 0.021f + vis_forest_fly_ph[i]);
        float fy = vis_forest_fly_by[i]
                 + 8.0f * cosf(vis_forest_frame * 0.017f + vis_forest_fly_ph[i] * 2.0f);
        float fl = (0.35f + 0.65f * env)
                 * (0.55f + 0.45f * sinf(vis_forest_frame * 0.09f
                                        + vis_forest_fly_ph[i] * 3.1f));
        int fv = 90 + (int)(fl * 165.0f);
        vis_disc((int)fx, (int)fy, 4, vis_hsv(75, 190, fv / 3));
        vis_disc((int)fx, (int)fy, 2, vis_hsv(75, 190, fv));
    }
}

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
#define VIS_LAKE_RINGS 4
static float vis_lake_ring_r[VIS_LAKE_RINGS];
static float vis_lake_ring_b[VIS_LAKE_RINGS];
static int vis_lake_nrings;

static void vis_render_lake(float env, int beat)
{
    int b, i, k;
    float level = vis_level();
    (void)env;

    /* --- sky: sunset gradient, 0..200 (10 bands). The hue runs
     * 300 -> 380 (purple, magenta, pink, red, orange) so it never
     * crosses green. --- */
    for (b = 0; b < 10; b++) {
        float t = (float)b / 9.0f;
        int h = 300 + (int)(80.0f * t);
        int s = 180 + (int)(40.0f * t);
        int v = 70 + (int)(130.0f * t);
        frect(0, b * 20, 640, 20, vis_hsv(h, s, v));
    }
    /* low sun + glow (glow follows the level) */
    vis_disc(320, 165, 44, vis_hsv(38, 200, 120 + (int)(level * 90.0f)));
    vis_disc(320, 165, 28, vis_hsv(40, 200, 255));

    /* --- far shore: two mountain ridgelines. --- */
    {
        int px[15], py[15];
        for (i = 0; i < 13; i++) {
            px[i] = i * 53;
            py[i] = 200 - (18 + (i * 41) % 38);
        }
        px[13] = 640; py[13] = 200;
        px[14] = 0;   py[14] = 200;
        vis_polyfill(px, py, 15, vis_hsv(275, 140, 55));
        for (i = 0; i < 13; i++) {
            px[i] = i * 53;
            py[i] = 200 - (10 + (i * 29) % 22);
        }
        vis_polyfill(px, py, 15, vis_hsv(280, 150, 36));
    }

    /* --- water: gradient, 200..480 (14 bands). The hue runs
     * 30 -> -60 (orange, red, pink, purple) so it never crosses
     * green; vis_hsv wraps the negative hues. --- */
    for (b = 0; b < 14; b++) {
        float t = (float)b / 13.0f;
        int h = 30 - (int)(90.0f * t);
        int s = 180 - (int)(20.0f * t);
        int v = 120 - (int)(80.0f * t);
        frect(0, 200 + b * 20, 640, 20, vis_hsv(h, s, v));
    }

    /* --- sun reflection shimmer: short dashes down the column,
     * brightness follows the level. --- */
    {
        int sv = 70 + (int)(level * 185.0f);
        for (k = 0; k < 24; k++) {
            int w = 18 + (k * 37) % 30;
            int x0 = 320 - w / 2 + (k * 29) % 11 - 5;
            frect(x0, 212 + k * 11, w, 3, vis_hsv(40, 200, sv));
        }
    }

    /* --- beat ripple: a ring spawns at the centre on the beat,
     * expands and fades. --- */
    if (beat && vis_lake_nrings < VIS_LAKE_RINGS) {
        vis_lake_ring_r[vis_lake_nrings] = 6.0f;
        vis_lake_ring_b[vis_lake_nrings] = 230.0f;
        vis_lake_nrings++;
    }
    {
        int w = 0;
        for (i = 0; i < vis_lake_nrings; i++) {
            vis_lake_ring_r[i] += 3.2f;
            vis_lake_ring_b[i] *= 0.965f;
            if (vis_lake_ring_b[i] > 10.0f && vis_lake_ring_r[i] < 130.0f) {
                vis_circle(320, 335, (int)vis_lake_ring_r[i],
                           vis_hsv(35, 90, (int)vis_lake_ring_b[i]));
                vis_lake_ring_r[w] = vis_lake_ring_r[i];
                vis_lake_ring_b[w] = vis_lake_ring_b[i];
                w++;
            }
        }
        vis_lake_nrings = w;
    }

    /* --- spectrum ripples: one ring per band across the water;
     * radius and brightness follow the band. --- */
    for (i = 0; i < 24; i++) {
        float band = vis_bar[i];
        int rx = 22 + i * 26;
        int ry = 228 + (i * 53) % 210;
        int rr = 3 + (int)(band * 26.0f);
        int rv = 40 + (int)(band * 200.0f);
        vis_circle(rx, ry, rr, vis_hsv(35, 110, rv));
    }

    /* --- reeds framing the near shore, both edges. --- */
    for (k = 0; k < 8; k++) {
        int lean = (k % 3) - 1;
        int hh = 60 + (k * 31) % 50;
        int x0 = 10 + k * 5;
        vis_line(x0, 470, x0 + lean * 4, 470 - hh, vis_hsv(120, 200, 62));
        vis_disc(x0 + lean * 4, 470 - hh, 3, vis_hsv(60, 150, 110));
        x0 = 630 - k * 5;
        vis_line(x0, 470, x0 + lean * 4, 470 - hh, vis_hsv(120, 200, 62));
        vis_disc(x0 + lean * 4, 470 - hh, 3, vis_hsv(60, 150, 110));
    }

    /* --- small sailboat on the right. --- */
    {
        int px[4] = { 435, 475, 468, 442 };
        int py[4] = { 305, 305, 318, 318 };
        vis_polyfill(px, py, 4, vis_hsv(25, 150, 70));
        vis_line(455, 305, 455, 272, vis_hsv(25, 120, 90));
        {
            int sx[3] = { 455, 455, 478 };
            int sy[3] = { 272, 300, 300 };
            vis_polyfill(sx, sy, 3, vis_hsv(40, 40, 220));
        }
    }
}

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
static float vis_sky_drift;
static int vis_sky_frame;

static void vis_render_sky(float env, int beat)
{
    int b, i, k;
    float level = vis_level();
    (void)beat;
    vis_sky_frame++;
    vis_sky_drift += 0.15f + level * 1.3f;
    if (vis_sky_drift > 700.0f) vis_sky_drift -= 700.0f;

    /* --- sky: blue gradient to a pale horizon, 0..480 (20 bands). --- */
    for (b = 0; b < 20; b++) {
        float t = (float)b / 19.0f;
        int h = 212 - (int)(12.0f * t);
        int s = 200 - (int)(140.0f * t);
        int v = 225 + (int)(25.0f * t);
        frect(0, b * 24, 640, 24, vis_hsv(h, s, v));
    }

    /* --- sun with rays: the rays extend on the beat (env). --- */
    {
        int raylen = 30 + (int)(env * 26.0f);
        int rayv = 200 + (int)(env * 55.0f);
        vis_disc(505, 88, 46, vis_hsv(48, 70, 200));
        vis_disc(505, 88, 30, vis_hsv(48, 200, 255));
        for (k = 0; k < 12; k++) {
            float a = 2.0f * (float)M_PI * (float)k / 12.0f;
            int x0 = 505 + (int)(36.0f * cosf(a));
            int y0 = 88 + (int)(36.0f * sinf(a));
            int x1 = 505 + (int)((36.0f + raylen) * cosf(a));
            int y1 = 88 + (int)((36.0f + raylen) * sinf(a));
            vis_line(x0, y0, x1, y1, vis_hsv(48, 160, rayv));
        }
    }

    /* --- clouds: one per band; size and brightness follow the
     * band, drift speed follows the level. --- */
    for (i = 0; i < 24; i++) {
        float band = vis_bar[i];
        int base_x = (i * 167) % 640;
        int cx = ((int)(base_x + vis_sky_drift)) % 700 - 30;
        int cy = 60 + (i * 97) % 300;
        int r = 10 + (int)(band * 14.0f);
        int cv = 185 + (int)(band * 70.0f);
        uint16_t col = vis_hsv(210, 25, cv);
        vis_disc(cx, cy, r, col);
        vis_disc(cx - r * 65 / 100, cy + r / 4, r * 7 / 10, col);
        vis_disc(cx + r * 65 / 100, cy + r / 4, r * 7 / 10, col);
    }

    /* --- birds: more of them fly, faster, when the level is up;
     * wings flap, faster when loud. --- */
    for (i = 0; i < 8; i++) {
        float speed = 0.4f + level * 1.6f;
        int bx = ((int)(i * 89 + vis_sky_frame * speed)) % 700 - 30;
        int by = 90 + (i * 53) % 180
               + (int)(10.0f * sinf(vis_sky_frame * 0.03f + (float)i * 1.7f));
        float flap = sinf(vis_sky_frame * 0.15f * (0.5f + level) + (float)i);
        int dy = 3 + (int)(4.0f * flap);
        uint16_t bc = vis_hsv(220, 80, 70);
        if (level > 0.12f + (float)i * 0.04f) {
            vis_line(bx - 11, by - dy, bx, by, bc);
            vis_line(bx, by, bx + 11, by - dy, bc);
        }
    }
}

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
static float vis_beach_crest_y;   /* 0 = no crest running */
static float vis_beach_crest_a;
static float vis_beach_phase;
static int vis_beach_frame;

static void vis_beach_palm(int bx, int tx, int topy, int scale)
{
    int s, k;
    /* trunk: curved segments from the sand up to the crown */
    int px0 = bx, py0 = 470;
    for (s = 1; s <= 5; s++) {
        float t = (float)s / 5.0f;
        int px1 = bx + (int)((tx - bx) * t);
        int py1 = 470 + (int)((topy - 470) * t);
        vis_line(px0, py0, px1, py1, vis_hsv(30, 180, 95));
        vis_line(px0 + 2, py0, px1 + 2, py1, vis_hsv(30, 180, 80));
        px0 = px1; py0 = py1;
    }
    /* fronds: radiating lines from the crown, drooping at the ends */
    for (k = 0; k < 7; k++) {
        float a = -2.6f + (float)k * 0.62f;   /* fan across the top */
        int len = (45 + (k * 13) % 18) * scale / 100;
        int ex = tx + (int)(len * cosf(a));
        int ey = topy + (int)(len * 0.6f * sinf(a)) + 14 * scale / 100;
        vis_line(tx, topy, ex, ey, vis_hsv(110, 200, 140));
        vis_line(tx, topy + 2, ex, ey + 2, vis_hsv(110, 200, 115));
    }
}

static void vis_render_beach(float env, int beat)
{
    int b, i, x, k;
    float level = vis_level();
    (void)env;
    vis_beach_frame++;
    vis_beach_phase += 0.06f + level * 0.10f;

    /* --- sky: blue gradient, 0..140 (7 bands). --- */
    for (b = 0; b < 7; b++) {
        float t = (float)b / 6.0f;
        int h = 212 - (int)(10.0f * t);
        int s = 190 - (int)(90.0f * t);
        int v = 225 + (int)(20.0f * t);
        frect(0, b * 20, 640, 20, vis_hsv(h, s, v));
    }
    /* sun + glare (glare follows the level): pale glow, not a
     * solid disc, so it reads as glare against the sky. */
    vis_disc(95, 62, 40 + (int)(level * 20.0f),
             vis_hsv(48, 70, 200));
    vis_disc(95, 62, 26, vis_hsv(48, 180, 255));

    /* --- sea: gradient, 140..280 (7 bands). --- */
    for (b = 0; b < 7; b++) {
        float t = (float)b / 6.0f;
        int h = 198 - (int)(22.0f * t);
        int s = 185 - (int)(25.0f * t);
        int v = 185 - (int)(35.0f * t);
        frect(0, 140 + b * 20, 640, 20, vis_hsv(h, s, v));
    }

    /* --- waves: one per band; each wave's height and foam
     * brightness follow its band. --- */
    for (i = 0; i < 24; i++) {
        float band = vis_bar[i];
        int y0 = 148 + i * 54 / 10;
        int amp = 1 + (int)(band * 4.5f);
        int fv = 150 + (int)(band * 105.0f);
        uint16_t fc = vis_hsv(190, 40, fv);
        for (x = 0; x < 640; x += 6) {
            int y = y0 + (int)(amp * sinf(x * 0.045f + (float)i * 1.3f
                                          + vis_beach_phase));
            frect(x, y, 6, 2, fc);
        }
    }

    /* --- beat crest: a foam line rolls in on the beat, from the
     * far sea to the shoreline, then fades. --- */
    if (beat) {
        vis_beach_crest_y = 150.0f;
        vis_beach_crest_a = 255.0f;
    }
    if (vis_beach_crest_y > 0.0f) {
        vis_beach_crest_y += 2.2f;
        vis_beach_crest_a *= 0.97f;
        if (vis_beach_crest_y > 278.0f || vis_beach_crest_a < 12.0f) {
            vis_beach_crest_y = 0.0f;
        } else {
            int cv = (int)vis_beach_crest_a;
            for (x = 0; x < 640; x += 8) {
                int y = (int)vis_beach_crest_y
                      + (int)(5.0f * sinf(x * 0.03f));
                frect(x, y, 8, 4, vis_hsv(190, 30, cv));
            }
        }
    }

    /* --- sand: warm yellow gradient, 280..480 (10 bands). --- */
    for (b = 0; b < 10; b++) {
        float t = (float)b / 9.0f;
        int h = 45 - (int)(5.0f * t);
        int s = 165 - (int)(25.0f * t);
        int v = 205 - (int)(35.0f * t);
        frect(0, 280 + b * 20, 640, 20, vis_hsv(h, s, v));
    }

    /* --- palms. --- */
    vis_beach_palm(85, 68, 305, 100);
    vis_beach_palm(560, 578, 315, 85);

    /* --- striped umbrella: pole + half-disc canopy, alternating
     * wedges; the red stripe brightness follows the level. --- */
    vis_line(430, 392, 430, 330, vis_hsv(30, 150, 90));
    {
        int ax[9], ay[9];
        int redv = 170 + (int)(level * 85.0f);
        uint16_t red = vis_hsv(0, 230, redv);
        uint16_t white = vis_hsv(45, 20, 245);
        for (k = 0; k <= 8; k++) {
            float a = (float)M_PI + (float)k * (float)M_PI / 8.0f;
            ax[k] = 430 + (int)(55.0f * cosf(a));
            ay[k] = 338 + (int)(55.0f * sinf(a));
        }
        /* base canopy in white */
        vis_polyfill(ax, ay, 9, white);
        /* red wedges: triangles from the canopy centre */
        for (k = 0; k < 8; k += 2) {
            int px[3] = { 430, ax[k], ax[k + 1] };
            int py[3] = { 338, ay[k], ay[k + 1] };
            vis_polyfill(px, py, 3, red);
        }
    }

    /* --- beach ball: wedges around a white centre. --- */
    {
        static const int ballcol[3] = { 0, 220, 45 };
        int cx = 250, cy = 425, r = 24;
        vis_disc(cx, cy, r, vis_hsv(45, 15, 245));
        for (k = 0; k < 6; k++) {
            float a0 = 2.0f * (float)M_PI * (float)k / 6.0f;
            float a1 = 2.0f * (float)M_PI * (float)(k + 1) / 6.0f;
            int px[3] = { cx, cx + (int)(r * cosf(a0)),
                          cx + (int)(r * cosf(a1)) };
            int py[3] = { cy, cy + (int)(r * sinf(a0)),
                          cy + (int)(r * sinf(a1)) };
            vis_polyfill(px, py, 3, vis_hsv(ballcol[k % 3], 220, 215));
        }
        vis_disc(cx, cy, 5, vis_hsv(45, 15, 245));
        vis_circle(cx, cy, r, vis_hsv(0, 0, 255));
    }
}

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
static uint32_t vis_desert_seed = 6103u;
static uint32_t vis_desert_rand(void)
{
    vis_desert_seed = vis_desert_seed * 1664525u + 1013904223u;
    return vis_desert_seed >> 8;
}
#define VIS_DESERT_DUST 28
static float vis_desert_dust_x[VIS_DESERT_DUST];
static float vis_desert_dust_y[VIS_DESERT_DUST];
static int vis_desert_init;

static void vis_desert_ridge(int basey, int npeaks, int hmin, int hstep,
                             uint16_t col)
{
    int px[26], py[26], i;
    for (i = 0; i < npeaks; i++) {
        px[i] = i * 640 / (npeaks - 1);
        py[i] = basey - (hmin + (int)(vis_bar[i % 24] * (float)hstep));
    }
    px[npeaks] = 640; py[npeaks] = 480;
    px[npeaks + 1] = 0; py[npeaks + 1] = 480;
    vis_polyfill(px, py, npeaks + 2, col);
}

static void vis_desert_cactus(int x, int base, int h)
{
    int w = 10;
    uint16_t col = vis_hsv(130, 180, 70);
    frect(x - w / 2, base - h, w, h, col);
    /* left arm */
    frect(x - w / 2 - 14, base - h * 55 / 100, 14, 6, col);
    frect(x - w / 2 - 14, base - h * 75 / 100, 6, h * 20 / 100 + 6, col);
    /* right arm */
    frect(x + w / 2, base - h * 40 / 100, 14, 6, col);
    frect(x + w / 2 + 8, base - h * 62 / 100, 6, h * 22 / 100 + 6, col);
}

static void vis_render_desert(float env, int beat)
{
    int b, i;
    float level = vis_level();
    (void)beat;
    if (!vis_desert_init) {
        vis_desert_init = 1;
        for (i = 0; i < VIS_DESERT_DUST; i++) {
            vis_desert_dust_x[i] = (float)(vis_desert_rand() % 640);
            vis_desert_dust_y[i] = 240.0f + (float)(vis_desert_rand() % 220);
        }
    }

    /* --- sky: orange/pink gradient, 0..220 (11 bands). --- */
    for (b = 0; b < 11; b++) {
        float t = (float)b / 10.0f;
        int h = 15 + (int)(25.0f * t);
        int s = 200 - (int)(20.0f * t);
        int v = 180 + (int)(40.0f * t);
        frect(0, b * 20, 640, 20, vis_hsv(h, s, v));
    }

    /* --- big sun: halo pulses on the beat, disc brightness
     * follows the level. The halo floor stays bright so the dim
     * phase never reads as a muddy disc. --- */
    vis_disc(320, 105, 66 + (int)(env * 18.0f),
             vis_hsv(45, 170, 95 + (int)(env * 90.0f)
                                + (int)(level * 30.0f)));
    vis_disc(320, 105, 42, vis_hsv(45, 180, 210 + (int)(level * 45.0f)));

    /* --- distant mesas on the horizon. --- */
    {
        int px[6] = { 60, 60, 90, 150, 180, 180 };
        int py[6] = { 220, 196, 196, 192, 192, 220 };
        vis_polyfill(px, py, 6, vis_hsv(10, 150, 95));
        {
            int qx[6] = { 470, 470, 495, 545, 570, 570 };
            int qy[6] = { 220, 200, 200, 196, 196, 220 };
            vis_polyfill(qx, qy, 6, vis_hsv(12, 150, 85));
        }
    }

    /* --- dunes: three layered ridges, far to near. Each ridge's
     * 24 peaks follow the spectrum bands. --- */
    vis_desert_ridge(235, 12, 12, 20, vis_hsv(35, 170, 130));
    vis_desert_ridge(300, 24, 18, 30, vis_hsv(38, 180, 160));
    vis_desert_ridge(380, 24, 26, 45, vis_hsv(42, 170, 190));

    /* --- cacti on the mid dune. --- */
    vis_desert_cactus(120, 300, 62);
    vis_desert_cactus(300, 292, 74);
    vis_desert_cactus(520, 306, 55);

    /* --- camel silhouette crossing the near dune, facing right:
     * rear, back, hump, neck up to the head, chest, belly. --- */
    {
        int px[13] = { 150, 150, 168, 184, 198, 208, 214, 224, 231, 224, 216, 216, 212 };
        int py[13] = { 414, 388, 384, 372, 380, 382, 362, 356, 362, 370, 384, 400, 414 };
        vis_polyfill(px, py, 13, vis_hsv(25, 150, 55));
        /* legs */
        frect(158, 412, 5, 26, vis_hsv(25, 150, 55));
        frect(172, 412, 5, 26, vis_hsv(25, 150, 55));
        frect(192, 412, 5, 26, vis_hsv(25, 150, 55));
        frect(204, 412, 5, 26, vis_hsv(25, 150, 55));
        /* tail */
        vis_line(150, 392, 142, 412, vis_hsv(25, 150, 55));
    }

    /* --- drifting dust: speed follows the level. --- */
    {
        float speed = 0.3f + level * 2.0f;
        for (i = 0; i < VIS_DESERT_DUST; i++) {
            vis_desert_dust_x[i] += speed + (float)(i % 3) * 0.2f;
            if (vis_desert_dust_x[i] > 640.0f) vis_desert_dust_x[i] -= 640.0f;
            frect((int)vis_desert_dust_x[i], (int)vis_desert_dust_y[i],
                  3, 2, vis_hsv(40, 120, 200));
        }
    }
}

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

/* one dancing silhouette: dark body, arms raised, on a glow pool */
static void vis_club_dancer(int x, int base_y, int yoff, int part)
{
    int y = base_y + yoff;
    uint16_t body = vis_hsv(270, 220, 70);
    uint16_t glow = r36s_vis_part_col(part, 35);
    vis_disc(x, base_y + 6, 18, glow);
    vis_disc(x, y - 46, 9, body);                       /* head */
    {
        int bx[4] = { x - 12, x + 12, x + 8, x - 8 };   /* torso */
        int by[4] = { y - 36, y - 36, y - 8, y - 8 };
        vis_polyfill(bx, by, 4, body);
    }
    vis_line(x - 10, y - 32, x - 22, y - 54, body);     /* arms up */
    vis_line(x + 10, y - 32, x + 22, y - 54, body);
    vis_line(x - 5, y - 8, x - 12, y + 2, body);        /* legs */
    vis_line(x + 5, y - 8, x + 12, y + 2, body);
}

/* one speaker stack: 3 boxes, cone radius rides the bass */
static void vis_club_stack(int x0)
{
    int s;
    for (s = 0; s < 3; s++) {
        int y0 = 130 + s * 58;
        float bass = vis_bar[s & 1];
        int r = 11 + (int)(bass * 8.0f);
        frect(x0, y0, 64, 52, vis_hsv(260, 160, 40));
        fborder(x0, y0, 64, 52, 2, vis_hsv(260, 160, 90));
        vis_disc(x0 + 32, y0 + 26, r, vis_hsv(0, 0, 60 + (int)(bass * 120)));
        vis_disc(x0 + 32, y0 + 26, r / 2, vis_hsv(0, 0, 30));
    }
}

static void vis_render_club(float env, int beat)
{
    float level = vis_level();
    int i;
    (void)beat;
    vis_club_frame++;
    vis_club_spin += 0.03f + env * 0.08f;
    vis_club_sweep += 0.05f + env * 0.12f;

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

    /* --- speaker stacks --- */
    vis_club_stack(24);
    vis_club_stack(552);

    /* --- disco ball: halo flash, silver disc, rotating facets --- */
    if (env > 0.4f)
        vis_disc(320, 96, 52, vis_hsv(280, 140, (int)(env * level * 120)));
    vis_line(320, 0, 320, 58, C_DIMT);
    vis_disc(320, 96, 38, vis_hsv(0, 0, 90));
    {
        float cs = cosf(vis_club_spin), sn = sinf(vis_club_spin);
        int fr, fc;
        for (fr = -3; fr <= 3; fr++) {
            for (fc = -3; fc <= 3; fc++) {
                int rx = (int)(fc * 10 * cs - fr * 10 * sn);
                int ry = (int)(fc * 10 * sn + fr * 10 * cs);
                int hue;
                if (rx * rx + ry * ry > 34 * 34) continue;
                hue = (fc * 53 + fr * 31 + (int)(vis_club_spin * 57.0f)) % 360;
                if (hue < 0) hue += 360;
                frect(320 + rx - 4, 96 + ry - 4, 8, 8,
                      vis_hsv(hue, 160, 130 + (int)(env * 125)));
            }
        }
    }

    /* --- lasers: one beam per band, fanning down from the ball.
     * Beam length and brightness follow the band; the whole fan
     * sweeps, kicking on the beat. --- */
    {
        float sweep = 0.25f * sinf(vis_club_sweep) + env * 0.15f;
        for (i = 0; i < 24; i++) {
            float band = vis_bar[i];
            float a = -1.2f + (float)i * (2.4f / 23.0f) + sweep;
            float len = 140.0f + band * 280.0f;
            int ex = 320 + (int)(sinf(a) * len);
            int ey = 118 + (int)(cosf(a) * len);
            vis_line(320, 118, ex, ey,
                     r36s_vis_part_col(i % 6, 110 + (int)(band * 145)));
        }
    }

    /* --- strobe bar: fires when the beat and the level are high --- */
    if (env > 0.7f) {
        int v = (int)(env * level * 255.0f);
        frect(0, 0, 640, 3, vis_hsv(0, 0, v));
        vis_disc(60, 40, 7, vis_hsv(0, 0, v));
        vis_disc(580, 40, 7, vis_hsv(0, 0, v));
    }

    /* --- dancers: bounce height follows the level (and the beat) --- */
    {
        static const int dx[4] = { 170, 270, 370, 470 };
        for (i = 0; i < 4; i++) {
            float ph = 0.5f + 0.5f * sinf(vis_club_frame * 0.22f + (float)i * 1.7f);
            int yoff = -(int)((level * 14.0f + env * 8.0f) * ph);
            vis_club_dancer(dx[i], 440, yoff, i % 6);
        }
    }
}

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
static uint32_t vis_camp_rand(void)
{
    vis_camp_seed = vis_camp_seed * 1664525u + 1013904223u;
    return vis_camp_seed >> 8;
}
static int vis_camp_frame;
static int vis_camp_init;
static int vis_camp_star_x[60], vis_camp_star_y[60], vis_camp_star_p[60];
static int vis_camp_fly_x[10], vis_camp_fly_y[10];

static void vis_camp_init_once(void)
{
    int i;
    if (vis_camp_init) return;
    vis_camp_init = 1;
    for (i = 0; i < 60; i++) {
        vis_camp_star_x[i] = (int)(vis_camp_rand() % 640);
        vis_camp_star_y[i] = (int)(vis_camp_rand() % 250);
        vis_camp_star_p[i] = (int)(vis_camp_rand() % 628);
    }
    for (i = 0; i < 10; i++) {
        vis_camp_fly_x[i] = 60 + (int)(vis_camp_rand() % 520);
        vis_camp_fly_y[i] = 300 + (int)(vis_camp_rand() % 140);
    }
}

/* one pine silhouette: trunk + three stacked triangles */
static void vis_camp_pine(int x, int base_y, int h)
{
    int w = h / 3;
    int px[3], py[3];
    frect(x - 3, base_y - h / 5, 6, h / 5, vis_hsv(25, 200, 40));
    px[0] = x - w;     py[0] = base_y - h / 5;
    px[1] = x + w;     py[1] = base_y - h / 5;
    px[2] = x;         py[2] = base_y - h;
    vis_polyfill(px, py, 3, vis_hsv(130, 200, 18));
    px[0] = x - w * 4 / 5; py[0] = base_y - h * 2 / 5;
    px[1] = x + w * 4 / 5; py[1] = base_y - h * 2 / 5;
    px[2] = x;             py[2] = base_y - h * 4 / 5;
    vis_polyfill(px, py, 3, vis_hsv(130, 200, 22));
    px[0] = x - w * 3 / 5; py[0] = base_y - h * 3 / 5;
    px[1] = x + w * 3 / 5; py[1] = base_y - h * 3 / 5;
    px[2] = x;             py[2] = base_y - h;
    vis_polyfill(px, py, 3, vis_hsv(130, 200, 26));
}

static void vis_render_camp(float env, int beat)
{
    float level = vis_level();
    int i;
    (void)beat;
    vis_camp_frame++;
    vis_camp_init_once();

    /* --- sky: dark blue, twinkling stars, moon --- */
    frect(0, 0, 640, 280, vis_hsv(232, 210, 16));
    for (i = 0; i < 60; i++) {
        float tw = 0.5f + 0.5f * sinf(vis_camp_frame * 0.05f + vis_camp_star_p[i] * 0.01f);
        vis_disc(vis_camp_star_x[i], vis_camp_star_y[i], 1,
                 vis_hsv(0, 0, 90 + (int)(tw * 165)));
    }
    vis_disc(525, 68, 27, vis_hsv(50, 35, 225));
    vis_disc(516, 60, 6, vis_hsv(50, 30, 180));
    vis_disc(534, 76, 4, vis_hsv(50, 30, 180));
    vis_disc(528, 56, 3, vis_hsv(50, 30, 180));

    /* --- ground: dark grass --- */
    frect(0, 280, 640, 200, vis_hsv(115, 190, 26));
    frect(0, 280, 640, 10, vis_hsv(110, 180, 45));

    /* --- pine silhouettes at the edges --- */
    vis_camp_pine(52, 330, 190);
    vis_camp_pine(96, 340, 140);
    vis_camp_pine(588, 330, 200);
    vis_camp_pine(540, 340, 130);

    /* --- tent: soft warm glow halo hugging the tent, canvas
     * triangle, glowing door --- */
    vis_disc(200, 300, 62 + (int)(level * 20), vis_hsv(30, 255, 26 + (int)(level * 18)));
    vis_disc(200, 300, 42 + (int)(level * 15), vis_hsv(30, 255, 38 + (int)(level * 30)));
    {
        int tx[3] = { 200, 105, 295 };
        int ty[3] = { 175, 335, 335 };
        vis_polyfill(tx, ty, 3, vis_hsv(28, 190, 70));
    }
    {
        int dx[3] = { 200, 170, 230 };
        int dy[3] = { 235, 335, 335 };
        vis_polyfill(dx, dy, 3, vis_hsv(35, 255, 130 + (int)(level * 125)));
    }
    vis_line(200, 175, 90, 340, C_DIMT);   /* guy lines */
    vis_line(200, 175, 310, 340, C_DIMT);

    /* --- campfire: halo, stone ring, crossed logs, flame tongues --- */
    vis_disc(430, 360, 40 + (int)(level * 20), vis_hsv(25, 255, 26 + (int)(level * 22)));
    {
        static const int sx[5] = { 398, 414, 432, 450, 462 };
        for (i = 0; i < 5; i++)
            vis_disc(sx[i], 388, 6, vis_hsv(0, 0, 90));
    }
    {
        int l1x[4] = { 398, 462, 462, 398 };
        int l1y[4] = { 370, 376, 386, 380 };
        int l2x[4] = { 462, 398, 398, 462 };
        int l2y[4] = { 370, 376, 386, 380 };
        vis_polyfill(l1x, l1y, 4, vis_hsv(25, 200, 80));
        vis_polyfill(l2x, l2y, 4, vis_hsv(25, 200, 60));
    }
    for (i = 0; i < 6; i++) {
        int x = 408 + i * 9;
        float band = vis_bar[i];
        int h = 14 + (int)(band * 50.0f) + (int)(env * 22.0f);
        int lean = (int)(sinf(vis_camp_frame * 0.25f + (float)i * 1.3f) * 5.0f);
        int ox[3] = { x - 8, x + 8, x + lean };
        int oy[3] = { 382, 382, 382 - h };
        int ix[3] = { x - 4, x + 4, x + lean / 2 };
        int iy[3] = { 382, 382, 382 - h * 55 / 100 };
        vis_polyfill(ox, oy, 3, vis_hsv(22, 255, 210));
        vis_polyfill(ix, iy, 3, vis_hsv(48, 255, 235));
    }

    /* --- stump in the foreground --- */
    frect(88, 395, 34, 22, vis_hsv(25, 200, 70));
    vis_disc(105, 395, 17, vis_hsv(30, 180, 110));
    vis_disc(105, 395, 9, vis_hsv(30, 180, 80));

    /* --- fireflies: drift and twinkle, brightness follows level --- */
    for (i = 0; i < 10; i++) {
        int x = vis_camp_fly_x[i] + (int)(25.0f * sinf(vis_camp_frame * 0.011f + (float)i * 2.1f));
        int y = vis_camp_fly_y[i] + (int)(14.0f * sinf(vis_camp_frame * 0.017f + (float)i * 1.3f));
        float tw = 0.5f + 0.5f * sinf(vis_camp_frame * 0.06f + (float)i * 2.7f);
        int v = (int)((50.0f + level * 200.0f) * tw);
        if (v > 40) vis_disc(x, y, 2, vis_hsv(75, 220, v));
    }
}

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
static float vis_farm_blade;   /* windmill blade angle */
static int vis_farm_frame;

/* one sheep: white wool body, dark head, legs */
static void vis_farm_sheep(int x, int y)
{
    vis_disc(x, y, 13, vis_hsv(0, 0, 240));
    vis_disc(x + 14, y - 4, 6, vis_hsv(0, 0, 40));
    vis_line(x - 8, y + 10, x - 8, y + 18, vis_hsv(0, 0, 40));
    vis_line(x + 8, y + 10, x + 8, y + 18, vis_hsv(0, 0, 40));
}

static void vis_render_farm(float env, int beat)
{
    float level = vis_level();
    int i;
    (void)env;
    vis_farm_frame++;
    vis_farm_blade += 0.015f + level * 0.06f;
    if (beat) vis_farm_blade += 0.30f;

    /* --- sky: blue, sun, drifting clouds --- */
    frect(0, 0, 640, 250, vis_hsv(205, 150, 232));
    {
        int k;
        int v = 205 + (int)(level * 50.0f);
        vis_disc(545, 58, 30, vis_hsv(45, 230, v));
        for (k = 0; k < 8; k++) {
            float a = vis_farm_frame * 0.002f + (float)k * (float)M_PI / 4.0f;
            int x0 = 545 + (int)(36.0f * cosf(a)), y0 = 58 + (int)(36.0f * sinf(a));
            int x1 = 545 + (int)(48.0f * cosf(a)), y1 = 58 + (int)(48.0f * sinf(a));
            vis_line(x0, y0, x1, y1, vis_hsv(45, 200, v));
        }
        for (k = 0; k < 3; k++) {
            int cx = (120 + (int)(vis_farm_frame * 0.12f) + k * 220) % 720 - 40;
            int cy = 50 + k * 35;
            vis_disc(cx, cy, 16, vis_hsv(0, 0, 245));
            vis_disc(cx + 18, cy + 4, 13, vis_hsv(0, 0, 245));
            vis_disc(cx - 18, cy + 5, 12, vis_hsv(0, 0, 245));
        }
    }

    /* --- fields: patchwork bands, then the dirt road --- */
    frect(0, 250, 640, 50, vis_hsv(105, 170, 130));
    frect(0, 300, 640, 50, vis_hsv(95, 180, 105));
    frect(0, 350, 640, 55, vis_hsv(125, 160, 120));
    frect(0, 405, 640, 75, vis_hsv(100, 175, 90));
    {
        int rx[4] = { 312, 328, 430, 250 };
        int ry[4] = { 250, 250, 480, 480 };
        vis_polyfill(rx, ry, 4, vis_hsv(28, 190, 125));
    }

    /* --- barn (right) with white door, and the silo --- */
    frect(440, 165, 140, 85, vis_hsv(0, 225, 175));
    {
        int fx[3] = { 430, 590, 510 };
        int fy[3] = { 165, 165, 112 };
        vis_polyfill(fx, fy, 3, vis_hsv(0, 230, 140));
    }
    frect(495, 205, 30, 45, vis_hsv(0, 0, 240));
    vis_line(495, 205, 525, 250, vis_hsv(0, 0, 120));
    vis_line(525, 205, 495, 250, vis_hsv(0, 0, 120));
    frect(500, 175, 20, 14, vis_hsv(0, 0, 240));
    frect(592, 175, 24, 75, vis_hsv(0, 0, 150));
    vis_disc(604, 175, 12, vis_hsv(0, 0, 170));

    /* --- windmill (left): tower, hub, four blades --- */
    {
        int tx[4] = { 92, 128, 120, 100 };
        int ty[4] = { 250, 250, 140, 140 };
        int k;
        vis_polyfill(tx, ty, 4, vis_hsv(30, 120, 120));
        {
            int rx[3] = { 96, 124, 110 };
            int ry[3] = { 140, 140, 122 };
            vis_polyfill(rx, ry, 3, vis_hsv(0, 200, 160));
        }
        frect(104, 220, 12, 30, vis_hsv(30, 120, 80));
        vis_disc(110, 132, 6, vis_hsv(0, 0, 60));
        for (k = 0; k < 4; k++) {
            float a = vis_farm_blade + (float)k * (float)M_PI / 2.0f;
            int x1 = 110 + (int)(52.0f * cosf(a));
            int y1 = 132 + (int)(52.0f * sinf(a));
            /* blade: a line plus a parallel offset line for width */
            int px = (int)(3.0f * sinf(a)), py = -(int)(3.0f * cosf(a));
            vis_line(110, 132, x1, y1, vis_hsv(0, 0, 230));
            vis_line(110 + px, 132 + py, x1 + px, y1 + py, vis_hsv(0, 0, 200));
        }
    }

    /* --- fence: rails first, then one post per band. The dirt road
     * crosses the fence line around x 290..360, so no posts there. --- */
    vis_line(30, 302, 610, 302, vis_hsv(28, 200, 100));
    vis_line(30, 316, 610, 316, vis_hsv(28, 200, 100));
    for (i = 0; i < 24; i++) {
        int x = 30 + i * 25;
        int h;
        if (x > 285 && x < 365) continue;
        h = 10 + (int)(vis_bar[i] * 26.0f);
        frect(x, 316 - h, 5, h, vis_hsv(28, 200, 115));
    }

    /* --- animals: three sheep and a cow --- */
    vis_farm_sheep(210, 392);
    vis_farm_sheep(335, 418);
    vis_farm_sheep(475, 398);
    frect(130, 420, 40, 18, vis_hsv(0, 0, 30));
    frect(142, 420, 12, 10, vis_hsv(0, 0, 240));
    vis_disc(172, 424, 8, vis_hsv(0, 0, 30));
    vis_line(130, 438, 130, 448, vis_hsv(0, 0, 30));
    vis_line(166, 438, 166, 448, vis_hsv(0, 0, 30));

    /* --- hay bales --- */
    vis_disc(575, 425, 16, vis_hsv(45, 210, 185));
    vis_disc(575, 425, 8, vis_hsv(45, 210, 140));
    vis_disc(95, 448, 13, vis_hsv(45, 210, 185));
    vis_disc(95, 448, 6, vis_hsv(45, 210, 140));
}

/* vis_city.c — CITY mode (v22 feed).
 * A dusk city skyline.
 *
 * Picture: a purple-to-orange dusk sky (12 gradient bands) with a
 * moon, over a row of 24 buildings along a dark street (horizon
 * at y=345). One tall tower with an antenna and a blinking red
 * light rises in the middle. The street is wet: each building
 * throws a reflection streak down the road, and three streetlights
 * glow over pools of light.
 *
 * Music mapping:
 *   BEAT (env/beat) — the lit windows flash (brightness follows
 *     env) and the lit-window pattern steps on every beat.
 *   SPECTRUM (vis_bar[24]) — one building per band (band i ->
 *     building i): building height follows its band.
 *   LEVEL (vis_level) — streetlight glow radius/brightness
 *     and skyline brightness follow the level.
 *
 * Cost: 24 building rects, ~300 small window rects, 24
 * reflection streaks, 3 streetlights — all cheap primitives.
 *
 * Port integration (v22 builder): function signature
 *   static void vis_render_city(float env, int beat)
 * env is the port's beat envelope; beat is 1 on the frame the beat
 * index advances. Slots into the A-cycle after the v19 modes.
 * Uses only names already in part_vis.c.
 */
static int vis_city_frame;
static int vis_city_winphase;  /* lit-window pattern, steps on beat */

static void vis_render_city(float env, int beat)
{
    float level = vis_level();
    int i;
    vis_city_frame++;
    if (beat) vis_city_winphase++;

    /* --- dusk sky: purple at the top, through magenta and red to
     * orange at the horizon --- */
    {
        static const int hues[12] = { 275, 290, 305, 320, 335, 350,
                                      5, 15, 20, 25, 28, 30 };
        for (i = 0; i < 12; i++)
            frect(0, i * 25, 640, 25, vis_hsv(hues[i], 215, 55 + i * 5));
    }
    vis_disc(105, 62, 20, vis_hsv(50, 25, 235));
    vis_disc(98, 56, 5, vis_hsv(50, 20, 200));
    vis_disc(112, 68, 4, vis_hsv(50, 20, 200));

    /* --- buildings: one per band, height follows the band --- */
    for (i = 0; i < 24; i++) {
        float band = vis_bar[i];
        int x = i * 26 + 1;
        int h = 45 + (int)(band * 185.0f);
        int top = 345 - h;
        int ry, c;
        uint16_t col = vis_hsv(245, 140, 26 + (int)(level * 22.0f));
        if (i == 12) { h += 65; top = 345 - h; }   /* the tall tower */
        frect(x, top, 24, h, col);
        frect(x, top, 24, 3, vis_hsv(245, 140, 60 + (int)(level * 22.0f)));
        /* lit windows: 2 columns, pattern steps on the beat */
        for (ry = top + 10; ry < 338; ry += 18) {
            int lit = ((i * 7 + (ry / 18) * 3 + vis_city_winphase) % 3) != 0;
            uint16_t wcol;
            if (!lit) continue;
            wcol = vis_hsv(45, 220, 140 + (int)(env * 115.0f));
            for (c = 0; c < 2; c++)
                frect(x + 5 + c * 10, ry, 5, 7, wcol);
        }
        /* tower antenna + blinking red light */
        if (i == 12) {
            vis_line(x + 12, top, x + 12, top - 32, C_DIMT);
            if ((vis_city_frame / 15) % 2 == 0)
                vis_disc(x + 12, top - 34, 3, vis_hsv(0, 255, 255));
        }
    }

    /* --- street: sidewalk, road, wet reflections, dashes --- */
    frect(0, 345, 640, 135, vis_hsv(250, 45, 26));
    frect(0, 345, 640, 14, vis_hsv(250, 40, 40));
    frect(0, 385, 640, 60, vis_hsv(250, 35, 20));
    for (i = 0; i < 24; i++) {
        float band = vis_bar[i];
        int x = i * 26 + 1;
        int rh = 10 + (int)(band * 24.0f);
        frect(x + 4, 388, 16, rh, vis_hsv(45, 200, 40 + (int)(band * 50.0f)));
    }
    for (i = 0; i < 16; i++)
        frect(i * 40, 412, 22, 3, vis_hsv(45, 60, 120));

    /* --- streetlights: glow follows the level --- */
    {
        static const int sx[3] = { 90, 320, 550 };
        for (i = 0; i < 3; i++) {
            int x = sx[i];
            vis_disc(x, 305, 10 + (int)(level * 12.0f),
                     vis_hsv(45, 200, 35 + (int)(level * 55.0f)));
            vis_line(x, 345, x, 305, C_DIMT);
            vis_line(x, 305, x + 14, 305, C_DIMT);
            vis_disc(x + 16, 307, 4, vis_hsv(45, 220, 255));
            vis_disc(x + 16, 352, 10, vis_hsv(45, 180, 25 + (int)(level * 35.0f)));
        }
    }
}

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
static int vis_ocean_frame;
/* sine lookup, sin(2*pi*k/256)*1024 — the wave loop reads the
 * table instead of calling sinf 792 times a frame (qemu's
 * softfloat sinf is the expensive part of this mode). Hardcoded
 * integers, so the waves are bit-identical on x86 and aarch64. */
static const int16_t vis_ocean_sin[256] = {
        0,    25,    50,    75,   100,   125,   150,   175,
      200,   224,   249,   273,   297,   321,   345,   369,
      392,   415,   438,   460,   483,   505,   526,   548,
      569,   590,   610,   630,   650,   669,   688,   706,
      724,   742,   759,   775,   792,   807,   822,   837,
      851,   865,   878,   891,   903,   915,   926,   936,
      946,   955,   964,   972,   980,   987,   993,   999,
     1004,  1009,  1013,  1016,  1019,  1021,  1023,  1024,
     1024,  1024,  1023,  1021,  1019,  1016,  1013,  1009,
     1004,   999,   993,   987,   980,   972,   964,   955,
      946,   936,   926,   915,   903,   891,   878,   865,
      851,   837,   822,   807,   792,   775,   759,   742,
      724,   706,   688,   669,   650,   630,   610,   590,
      569,   548,   526,   505,   483,   460,   438,   415,
      392,   369,   345,   321,   297,   273,   249,   224,
      200,   175,   150,   125,   100,    75,    50,    25,
        0,   -25,   -50,   -75,  -100,  -125,  -150,  -175,
     -200,  -224,  -249,  -273,  -297,  -321,  -345,  -369,
     -392,  -415,  -438,  -460,  -483,  -505,  -526,  -548,
     -569,  -590,  -610,  -630,  -650,  -669,  -688,  -706,
     -724,  -742,  -759,  -775,  -792,  -807,  -822,  -837,
     -851,  -865,  -878,  -891,  -903,  -915,  -926,  -936,
     -946,  -955,  -964,  -972,  -980,  -987,  -993,  -999,
    -1004, -1009, -1013, -1016, -1019, -1021, -1023, -1024,
    -1024, -1024, -1023, -1021, -1019, -1016, -1013, -1009,
    -1004,  -999,  -993,  -987,  -980,  -972,  -964,  -955,
     -946,  -936,  -926,  -915,  -903,  -891,  -878,  -865,
     -851,  -837,  -822,  -807,  -792,  -775,  -759,  -742,
     -724,  -706,  -688,  -669,  -650,  -630,  -610,  -590,
     -569,  -548,  -526,  -505,  -483,  -460,  -438,  -415,
     -392,  -369,  -345,  -321,  -297,  -273,  -249,  -224,
     -200,  -175,  -150,  -125,  -100,   -75,   -50,   -25,
};

static void vis_render_ocean(float env, int beat)
{
    float level = vis_level();
    int i;
    (void)beat;
    vis_ocean_frame++;

    /* --- sky: blue, sun, drifting clouds --- */
    frect(0, 0, 640, 150, vis_hsv(200, 150, 235));
    {
        int k;
        int v = 200 + (int)(level * 55.0f);
        vis_disc(95, 55, 26, vis_hsv(45, 220, v));
        for (k = 0; k < 8; k++) {
            float a = vis_ocean_frame * 0.002f + (float)k * (float)M_PI / 4.0f;
            int x0 = 95 + (int)(32.0f * cosf(a)), y0 = 55 + (int)(32.0f * sinf(a));
            int x1 = 95 + (int)(43.0f * cosf(a)), y1 = 55 + (int)(43.0f * sinf(a));
            vis_line(x0, y0, x1, y1, vis_hsv(45, 200, v));
        }
        for (k = 0; k < 3; k++) {
            int cx = (300 + (int)(vis_ocean_frame * 0.1f) + k * 230) % 720 - 40;
            int cy = 40 + k * 32;
            vis_disc(cx, cy, 15, vis_hsv(0, 0, 245));
            vis_disc(cx + 17, cy + 4, 12, vis_hsv(0, 0, 245));
            vis_disc(cx - 17, cy + 5, 11, vis_hsv(0, 0, 245));
        }
    }

    /* --- water: deepening blue bands --- */
    for (i = 0; i < 8; i++)
        frect(0, 150 + i * 42, 640, 42, vis_hsv(208, 220, 100 - i * 6));

    /* --- sun glitter on the water: brightness follows level --- */
    for (i = 0; i < 12; i++) {
        int gx = 70 + (i * 7) % 60;
        int gy = 165 + i * 27;
        float tw = 0.5f + 0.5f * sinf(vis_ocean_frame * 0.07f + (float)i * 1.9f);
        int v = (int)(level * 255.0f * tw);
        if (v > 30) vis_disc(gx, gy, 2 + (i % 2), vis_hsv(45, 150, 90 + v));
    }

    /* --- waves: one per band, height and brightness follow it.
     * Phase in table units (256 steps = 2*pi); x steps 20 px, so
     * the table index steps by 20*0.07*256/(2*pi) = 57. --- */
    for (i = 0; i < 24; i++) {
        float band = vis_bar[i];
        int y0 = 165 + i * 13;
        float a = 2.0f + band * 9.0f;
        float ph = vis_ocean_frame * 0.03f + (float)i * 0.9f;
        uint16_t col = vis_hsv(195, 150, 130 + (int)(band * 80.0f));
        int idx = (int)(ph * 40.743f) & 255;
        int px = 0, py = y0 + (int)(a * vis_ocean_sin[idx]) / 1024;
        int x;
        for (x = 20; x <= 640; x += 20) {
            int y;
            idx = (idx + 57) & 255;
            y = y0 + (int)(a * vis_ocean_sin[idx]) / 1024;
            vis_line(px, py, x, y, col);
            px = x; py = y;
        }
    }

    /* --- whale tail: rises and falls, spouts on the beat --- */
    {
        int ty = 215 + (int)(sinf(vis_ocean_frame * 0.02f) * 5.0f);
        uint16_t whale = vis_hsv(220, 120, 70);
        int lx[3] = { 190, 148, 186 };
        int ly[3] = { ty, ty - 28, ty - 12 };
        int rx[3] = { 190, 232, 194 };
        int ry[3] = { ty, ty - 28, ty - 12 };
        vis_line(190, ty + 30, 190, ty, whale);
        vis_polyfill(lx, ly, 3, whale);
        vis_polyfill(rx, ry, 3, whale);
        if (env > 0.35f) {
            int k;
            for (k = 0; k < 3; k++) {
                int sx = 190 + (k - 1) * 10;
                int sy = ty - 30 - (int)(env * 30.0f) - k * 6;
                vis_disc(sx, sy, 3 + (int)(env * 3.0f), vis_hsv(0, 0, 240));
            }
            vis_line(190, ty - 28, 190, ty - 28 - (int)(env * 34.0f), vis_hsv(0, 0, 220));
        }
    }

    /* --- sailboat: bobbing follows the level --- */
    {
        int bob = (int)(sinf(vis_ocean_frame * 0.045f) * 3.0f
                        + level * 6.0f * sinf(vis_ocean_frame * 0.09f));
        int hx[4] = { 360, 420, 406, 374 };
        int hy[4] = { 215 + bob, 215 + bob, 232 + bob, 232 + bob };
        int mx[3] = { 393, 393, 430 };
        int my[3] = { 152 + bob, 212 + bob, 212 + bob };
        int jx[3] = { 387, 387, 356 };
        int jy[3] = { 156 + bob, 212 + bob, 212 + bob };
        int fx[3] = { 390, 404, 390 };
        int fy[3] = { 148 + bob, 152 + bob, 156 + bob };
        vis_polyfill(hx, hy, 4, vis_hsv(0, 200, 200));
        vis_line(390, 215 + bob, 390, 148 + bob, vis_hsv(25, 200, 80));
        vis_polyfill(mx, my, 3, vis_hsv(0, 0, 245));
        vis_polyfill(jx, jy, 3, vis_hsv(200, 40, 240));
        vis_polyfill(fx, fy, 3, vis_hsv(0, 230, 210));
    }

    /* --- seagulls: drifting Vs, wings flapping --- */
    for (i = 0; i < 3; i++) {
        int gx = (120 + i * 180 + (int)(vis_ocean_frame * 0.25f)) % 640;
        int gy = 70 + i * 22 + (int)(sinf(vis_ocean_frame * 0.03f + (float)i) * 6.0f);
        int flap = (int)(sinf(vis_ocean_frame * 0.3f + (float)i * 2.0f) * 4.0f);
        vis_line(gx - 10, gy, gx, gy - 4 - flap, vis_hsv(0, 0, 240));
        vis_line(gx, gy - 4 - flap, gx + 10, gy, vis_hsv(0, 0, 240));
    }

    /* --- lighthouse on a rock, beam sweeping --- */
    {
        float th = vis_ocean_frame * 0.02f;
        int ex = 576 + (int)(cosf(th) * 190.0f);
        int ey = 72 + (int)(sinf(th) * 60.0f);
        uint16_t beam = vis_hsv(45, 170, 80 + (int)(level * 110.0f));
        int kx[4] = { 548, 604, 592, 562 };
        int ky[4] = { 150, 150, 118, 124 };
        vis_polyfill(kx, ky, 4, vis_hsv(0, 0, 60));
        frect(568, 78, 16, 44, vis_hsv(0, 0, 245));
        frect(568, 92, 16, 10, vis_hsv(0, 230, 200));
        frect(566, 66, 20, 12, vis_hsv(0, 0, 40));
        vis_disc(576, 72, 4, vis_hsv(45, 255, 255));
        vis_line(576, 70, ex, ey - 2, beam);
        vis_line(576, 72, ex, ey, beam);
        vis_line(576, 74, ex, ey + 2, beam);
    }
}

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

static int vis_mountains_frame;
static int vis_mountains_init;
static float vis_mountains_cloud_x[4];
static const int vis_mountains_cloud_y[4] = { 52, 96, 68, 128 };
static const int vis_mountains_cloud_r[4] = { 20, 15, 24, 13 };
static float vis_mountains_eagle_x = -40.0f;
/* peak tables, recomputed each frame from the spectrum bands */
static int vis_mountains_px[3][8];
static int vis_mountains_py[3][8];
static const int vis_mountains_base_y[3] = { 300, 345, 395 };
static const int vis_mountains_base_h[3] = { 75, 95, 115 };
static const int vis_mountains_off[3] = { 0, 27, 53 };
/* pine positions along the near ridge (x only; y from the ridge) */
static const int vis_mountains_pines[10] =
    { 30, 95, 160, 230, 300, 370, 440, 500, 560, 615 };

static void vis_mountains_init_once(void)
{
    if (vis_mountains_init) return;
    vis_mountains_init = 1;
    for (int i = 0; i < 4; i++)
        vis_mountains_cloud_x[i] = (float)(vis_mountains_rand() % 640);
}

/* near-ridge surface height at x (linear interp between peaks) */
static int vis_mountains_ridge_y(int x)
{
    int r = 2;
    if (x <= vis_mountains_px[r][0]) return vis_mountains_py[r][0];
    for (int i = 0; i < 7; i++) {
        int x0 = vis_mountains_px[r][i], x1 = vis_mountains_px[r][i + 1];
        if (x >= x0 && x <= x1) {
            int y0 = vis_mountains_py[r][i], y1 = vis_mountains_py[r][i + 1];
            return y0 + (x - x0) * (y1 - y0) / (x1 - x0);
        }
    }
    return vis_mountains_py[r][7];
}

static void vis_render_mountains(float env, int beat)
{
    (void)beat;
    float level = vis_level();
    vis_mountains_init_once();
    vis_mountains_frame++;

    /* --- peak heights: one peak per band (24 peaks, 8 per ridge) --- */
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 8; i++) {
            float band = vis_bar[(r * 8 + i) % 24];
            int h = (int)(vis_mountains_base_h[r] * (0.5f + 0.9f * band));
            vis_mountains_px[r][i] = i * 80 + 40 + vis_mountains_off[r];
            if (vis_mountains_px[r][i] > 640) vis_mountains_px[r][i] = 640;
            vis_mountains_py[r][i] = vis_mountains_base_y[r] - h;
        }
    }

    /* --- sky: blue at the top, pale lavender at the horizon --- */
    for (int y0 = 0; y0 < 300; y0 += 8) {
        float t = (float)y0 / 300.0f;
        int h = (int)(215.0f + 55.0f * t);       /* 215 -> 270 */
        int s = (int)(190.0f - 130.0f * t);      /* 190 -> 60 */
        int v = (int)(170.0f + 60.0f * t);       /* 170 -> 230 */
        frect(0, y0, 640, 8, vis_hsv(h, s, v));
    }
    /* --- sun: warm disc + pale glow, top right --- */
    vis_disc(520, 72, 42, vis_hsv(45, 110, 150));
    vis_disc(520, 72, 26, vis_hsv(45, 120, 255));

    /* --- clouds: drift speed follows the level --- */
    for (int i = 0; i < 4; i++) {
        vis_mountains_cloud_x[i] += 0.15f + level * 0.9f;
        if (vis_mountains_cloud_x[i] > 700.0f) vis_mountains_cloud_x[i] = -70.0f;
        int cx = (int)vis_mountains_cloud_x[i], cy = vis_mountains_cloud_y[i];
        int r = vis_mountains_cloud_r[i];
        uint16_t cc = vis_hsv(220, 30, 205);
        vis_disc(cx - r, cy + 4, r * 3 / 4, cc);
        vis_disc(cx, cy, r, cc);
        vis_disc(cx + r, cy + 5, r * 2 / 3, cc);
    }

    /* --- ridges: far pale, mid violet, near dark --- */
    {
        static const int hue[3] = { 265, 250, 245 };
        static const int sat[3] = { 90, 140, 160 };
        static const int val[3] = { 120, 80, 48 };
        for (int r = 0; r < 3; r++) {
            uint16_t c = vis_hsv(hue[r], sat[r], val[r]);
            int base_y = vis_mountains_base_y[r];
            int prev_x = 0, prev_y = base_y;
            for (int i = 0; i < 8; i++) {
                int x = vis_mountains_px[r][i], y = vis_mountains_py[r][i];
                int xs[4] = { prev_x, x, x, prev_x };
                int ys[4] = { prev_y, y, base_y, base_y };
                vis_polyfill(xs, ys, 4, c);
                prev_x = x; prev_y = y;
            }
            /* last span out to the right edge */
            {
                int xs[4] = { prev_x, 640, 640, prev_x };
                int ys[4] = { prev_y, base_y, base_y, base_y };
                vis_polyfill(xs, ys, 4, c);
            }
        }
    }

    /* --- snowcaps: white caps on the tallest far/mid peaks,
     * glinting on the beat --- */
    {
        int cap_v = 190 + (int)(env * 65.0f);
        uint16_t cap = vis_hsv(0, 0, cap_v);
        int tallest_y = 480, tallest_x = 320;
        for (int r = 0; r < 2; r++) {
            for (int i = 0; i < 8; i++) {
                int px = vis_mountains_px[r][i], py = vis_mountains_py[r][i];
                int h = vis_mountains_base_y[r] - py;
                if (py < tallest_y) { tallest_y = py; tallest_x = px; }
                if (h < (int)(vis_mountains_base_h[r] * 0.95f)) continue;
                int xs[3] = { px - 11, px + 11, px };
                int ys[3] = { py + 13, py + 13, py - 2 };
                vis_polyfill(xs, ys, 3, cap);
            }
        }
        /* glint sparkle on the tallest peak while env is high */
        if (env > 0.6f)
            vis_disc(tallest_x, tallest_y, 3, vis_hsv(0, 0, 255));
    }

    /* --- meadow strip, then the valley lake --- */
    frect(0, 395, 640, 30, vis_hsv(130, 150, 38));
    frect(0, 425, 640, 55, vis_hsv(215, 170, 45));
    /* lake shimmer: drifting bright streaks, brighter when loud */
    {
        static const int shim_y[3] = { 435, 450, 465 };
        uint16_t sh = vis_hsv(210, 60, 70 + (int)(level * 130.0f));
        for (int s = 0; s < 6; s++) {
            int x = (s * 113 + (int)(vis_mountains_frame * (1.0f + level * 2.0f))) % 640;
            frect(x, shim_y[s % 3], 40, 2, sh);
        }
    }

    /* --- pines on the lower slopes of the near ridge --- */
    for (int i = 0; i < 10; i++) {
        int x = vis_mountains_pines[i];
        int y = vis_mountains_ridge_y(x) + 6;
        uint16_t tr = vis_hsv(140, 200, 55);
        vis_line(x, y, x, y - 8, vis_hsv(140, 200, 30));
        int xs[3] = { x - 7, x + 7, x };
        int ys[3] = { y - 4, y - 4, y - 24 };
        vis_polyfill(xs, ys, 3, tr);
    }

    /* --- eagle: soar height follows the level --- */
    {
        vis_mountains_eagle_x += 0.5f + level * 0.8f;
        if (vis_mountains_eagle_x > 680.0f) vis_mountains_eagle_x = -40.0f;
        int ex = (int)vis_mountains_eagle_x;
        int ey = 100 + (int)(sinf(vis_mountains_frame * 0.05f) * 18.0f)
                     - (int)(level * 45.0f);
        uint16_t ek = vis_hsv(0, 0, 20);
        vis_line(ex - 14, ey - 6, ex - 7, ey - 2, ek);
        vis_line(ex - 7, ey - 2, ex, ey, ek);
        vis_line(ex, ey, ex + 7, ey - 2, ek);
        vis_line(ex + 7, ey - 2, ex + 14, ey - 6, ek);
        vis_disc(ex, ey, 2, ek);
    }
}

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

static int vis_space_frame;
static int vis_space_init;
/* 24 star clusters, one per spectrum band */
static int vis_space_cl_cx[24], vis_space_cl_cy[24];
static int vis_space_star_dx[24][5], vis_space_star_dy[24][5];
static int vis_space_star_ph[24][5];
/* faint background stars */
static int vis_space_bg_x[40], vis_space_bg_y[40], vis_space_bg_ph[40];
/* rocket flight */
static float vis_space_rocket_t;
/* shooting star state */
static int vis_space_shoot_active;
static float vis_space_shoot_x, vis_space_shoot_y;
static float vis_space_shoot_vx, vis_space_shoot_vy;
static int vis_space_shoot_life;

static void vis_space_init_once(void)
{
    if (vis_space_init) return;
    vis_space_init = 1;
    for (int c = 0; c < 24; c++) {
        vis_space_cl_cx[c] = 20 + (int)(vis_space_rand() % 600);
        vis_space_cl_cy[c] = 20 + (int)(vis_space_rand() % 440);
        for (int s = 0; s < 5; s++) {
            vis_space_star_dx[c][s] = (int)(vis_space_rand() % 25) - 12;
            vis_space_star_dy[c][s] = (int)(vis_space_rand() % 25) - 12;
            vis_space_star_ph[c][s] = (int)(vis_space_rand() % 628);
        }
    }
    for (int i = 0; i < 40; i++) {
        vis_space_bg_x[i] = (int)(vis_space_rand() % 640);
        vis_space_bg_y[i] = (int)(vis_space_rand() % 480);
        vis_space_bg_ph[i] = (int)(vis_space_rand() % 628);
    }
}

/* one half of the tilted ring ellipse (a0..a1 radians); the back
 * half (sin < 0, above the planet centre) is drawn before the
 * planet, the front half after it. */
static void vis_space_ring_half(int cx, int cy, int rx, int ry,
                                float a0, float a1, uint16_t c)
{
    int prev_x = cx + (int)(rx * cosf(a0));
    int prev_y = cy + (int)(ry * sinf(a0));
    for (int k = 1; k <= 32; k++) {
        float a = a0 + (a1 - a0) * (float)k / 32.0f;
        int x = cx + (int)(rx * cosf(a));
        int y = cy + (int)(ry * sinf(a));
        vis_line(prev_x, prev_y, x, y, c);
        prev_x = x; prev_y = y;
    }
}

static void vis_render_space(float env, int beat)
{
    float level = vis_level();
    vis_space_init_once();
    vis_space_frame++;

    /* --- near-black field --- */
    frect(0, 0, 640, 480, vis_hsv(250, 200, 8));

    /* --- faint background stars, gently twinkling --- */
    for (int i = 0; i < 40; i++) {
        float tw = 0.7f + 0.3f * sinf(vis_space_frame * 0.07f
                                      + vis_space_bg_ph[i] * 0.01f);
        vis_disc(vis_space_bg_x[i], vis_space_bg_y[i], 1,
                 vis_hsv(0, 0, (int)(42.0f * tw)));
    }

    /* --- star clusters: one per band, brightness follows its band --- */
    for (int c = 0; c < 24; c++) {
        float band = vis_bar[c];
        int v = 70 + (int)(band * 185.0f);
        for (int s = 0; s < 5; s++) {
            float tw = 0.75f + 0.25f * sinf(vis_space_frame * 0.11f
                                           + vis_space_star_ph[c][s] * 0.01f);
            int vv = (int)(v * tw);
            if (vv > 255) vv = 255;
            vis_disc(vis_space_cl_cx[c] + vis_space_star_dx[c][s],
                     vis_space_cl_cy[c] + vis_space_star_dy[c][s],
                     s == 0 ? 2 : 1, vis_hsv(0, 0, vv));
        }
    }

    /* --- nebula: overlapping coloured discs, brightness follows
     * the level --- */
    {
        static const int neb_x[6] = { 470, 520, 430, 500, 560, 450 };
        static const int neb_y[6] = { 330, 350, 360, 300, 330, 310 };
        static const int neb_r[6] = { 55, 45, 40, 35, 30, 28 };
        static const int neb_h[6] = { 300, 270, 180, 300, 270, 200 };
        int nv = 30 + (int)(level * 90.0f);
        for (int i = 0; i < 6; i++)
            vis_disc(neb_x[i], neb_y[i], neb_r[i],
                     vis_hsv(neb_h[i], 200, nv));
    }

    /* --- ringed planet, lower left: centre (210,230), R 64 --- */
    {
        const int pcx = 210, pcy = 230, R = 64;
        int ring_v = 90 + (int)(level * 120.0f);
        uint16_t ring = vis_hsv(35, 160, ring_v);
        /* back half of the ring (behind the planet) */
        vis_space_ring_half(pcx, pcy, 112, 26, (float)M_PI, 2.0f * (float)M_PI, ring);
        /* planet disc: horizontal bands, hue by row */
        static const int band_h[3] = { 25, 280, 200 };
        static const int band_v[3] = { 200, 170, 190 };
        for (int y = pcy - R; y <= pcy + R; y++) {
            int dy = y - pcy;
            int hw = (int)sqrtf((float)(R * R - dy * dy));
            if (hw <= 0) continue;
            int bi = ((y / 9) % 3 + 3) % 3;
            frect(pcx - hw, y, 2 * hw + 1, 1,
                  vis_hsv(band_h[bi], 160, band_v[bi]));
        }
        /* front half of the ring, three passes for thickness;
         * glow follows the level */
        int front_v = 110 + (int)(level * 145.0f);
        uint16_t fring = vis_hsv(35, 140, front_v);
        vis_space_ring_half(pcx, pcy, 112, 24, 0.0f, (float)M_PI, fring);
        vis_space_ring_half(pcx, pcy, 112, 26, 0.0f, (float)M_PI, fring);
        vis_space_ring_half(pcx, pcy, 112, 28, 0.0f, (float)M_PI, fring);
    }

    /* --- moon, top right, with craters --- */
    vis_disc(505, 105, 22, vis_hsv(0, 10, 210));
    vis_disc(498, 98, 4, vis_hsv(0, 10, 120));
    vis_disc(512, 112, 5, vis_hsv(0, 10, 120));
    vis_disc(505, 116, 3, vis_hsv(0, 10, 120));

    /* --- rocket: flies diagonally up to the right, flame
     * flickers with the beat --- */
    {
        vis_space_rocket_t += 1.0f;
        int rx = (int)(vis_space_rocket_t * 1.4f) % 760 - 60;
        int ry = 430 - (int)((float)(rx + 60) * 0.55f);
        if (rx > -20 && rx < 660) {
            /* body: three parallel lines nose-ward (up-right) */
            uint16_t body = vis_hsv(0, 0, 230);
            vis_line(rx, ry, rx + 12, ry - 12, body);
            vis_line(rx - 2, ry + 2, rx + 10, ry - 10, body);
            vis_line(rx + 2, ry - 2, rx + 14, ry - 14, body);
            /* window */
            vis_disc(rx + 7, ry - 7, 2, vis_hsv(180, 200, 255));
            /* flame: flickers with env, trailing down-left */
            int fl = 4 + (int)(env * 7.0f);
            int fx[3] = { rx - 1, rx + 3, rx - fl };
            int fy[3] = { ry + 1, ry - 3, ry + fl };
            vis_polyfill(fx, fy, 3, vis_hsv(40, 230, 255));
        }
    }

    /* --- shooting star: spawns on the beat, streaks ~12 frames --- */
    if (beat && !vis_space_shoot_active) {
        vis_space_shoot_x = 80.0f + (float)(vis_space_rand() % 480);
        vis_space_shoot_y = 20.0f + (float)(vis_space_rand() % 120);
        vis_space_shoot_vx = (vis_space_rand() % 2) ? 13.0f : -13.0f;
        vis_space_shoot_vy = 6.0f + (float)(vis_space_rand() % 4);
        vis_space_shoot_life = 12;
        vis_space_shoot_active = 1;
    }
    if (vis_space_shoot_active) {
        float hx = vis_space_shoot_x, hy = vis_space_shoot_y;
        /* head + two fading trail segments */
        vis_line((int)hx, (int)hy, (int)(hx - vis_space_shoot_vx * 0.5f),
                 (int)(hy - vis_space_shoot_vy * 0.5f), vis_hsv(0, 0, 255));
        vis_line((int)(hx - vis_space_shoot_vx * 0.5f),
                 (int)(hy - vis_space_shoot_vy * 0.5f),
                 (int)(hx - vis_space_shoot_vx * 1.4f),
                 (int)(hy - vis_space_shoot_vy * 1.4f), vis_hsv(0, 0, 160));
        vis_line((int)(hx - vis_space_shoot_vx * 1.4f),
                 (int)(hy - vis_space_shoot_vy * 1.4f),
                 (int)(hx - vis_space_shoot_vx * 2.6f),
                 (int)(hy - vis_space_shoot_vy * 2.6f), vis_hsv(0, 0, 80));
        vis_space_shoot_x += vis_space_shoot_vx;
        vis_space_shoot_y += vis_space_shoot_vy;
        if (--vis_space_shoot_life <= 0
            || vis_space_shoot_x < -60.0f || vis_space_shoot_x > 700.0f
            || vis_space_shoot_y > 500.0f)
            vis_space_shoot_active = 0;
    }
}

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
static uint32_t vis_rain_rand(void)
{
    vis_rain_seed = vis_rain_seed * 1664525u + 1013904223u;
    return vis_rain_seed >> 8;
}

static int vis_rain_frame;
static int vis_rain_init;
/* drifting storm clouds */
static float vis_rain_cloud_x[5];
static const int vis_rain_cloud_y[5] = { 60, 110, 45, 140, 85 };
static const int vis_rain_cloud_r[5] = { 70, 55, 85, 48, 62 };
/* skyline buildings: x, width, height above the horizon */
static const int vis_rain_bldg[8][3] = {
    { 0, 70, 60 }, { 80, 55, 90 }, { 145, 80, 45 }, { 235, 60, 110 },
    { 305, 90, 70 }, { 405, 65, 95 }, { 480, 75, 55 }, { 565, 75, 85 }
};
/* lit windows: building index, offset x, offset y (from horizon) */
static int vis_rain_win_b[24], vis_rain_win_x[24], vis_rain_win_y[24];
/* puddles: centre x, centre y, radius x, radius y */
static const int vis_rain_puddle[3][4] = {
    { 150, 380, 110, 14 }, { 420, 430, 140, 16 }, { 560, 365, 80, 11 }
};
/* splashes: expanding rings in the puddles */
#define VIS_RAIN_MAXSPLASH 16
static int vis_rain_splash_x[VIS_RAIN_MAXSPLASH];
static int vis_rain_splash_y[VIS_RAIN_MAXSPLASH];
static int vis_rain_splash_r[VIS_RAIN_MAXSPLASH];
static int vis_rain_splash_life[VIS_RAIN_MAXSPLASH];
/* lightning */
static int vis_rain_flash;      /* frames left of the sky brightening */
static int vis_rain_bolt_n;     /* beats since start (bolt every 3rd) */
static int vis_rain_bolt_x;
static int vis_rain_bolt_px[7], vis_rain_bolt_py[7];

/* flat ellipse (a puddle, a cloud) via per-row spans */
static void vis_rain_ellipse(int cx, int cy, int rx, int ry, uint16_t c)
{
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (int dy = -ry; dy <= ry; dy++) {
        float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
        if (f < 0.0f) continue;
        int hw = (int)(rx * sqrtf(f));
        frect(cx - hw, cy + dy, 2 * hw + 1, 1, c);
    }
}

static void vis_rain_init_once(void)
{
    if (vis_rain_init) return;
    vis_rain_init = 1;
    for (int i = 0; i < 5; i++)
        vis_rain_cloud_x[i] = (float)(vis_rain_rand() % 640);
    for (int i = 0; i < 24; i++) {
        int b = (int)(vis_rain_rand() % 8);
        vis_rain_win_b[i] = b;
        vis_rain_win_x[i] = 6 + (int)(vis_rain_rand() % (vis_rain_bldg[b][1] - 12));
        vis_rain_win_y[i] = 10 + (int)(vis_rain_rand() % (vis_rain_bldg[b][2] - 16));
    }
    for (int i = 0; i < VIS_RAIN_MAXSPLASH; i++)
        vis_rain_splash_life[i] = 0;
}

static void vis_rain_spawn_splash(void)
{
    for (int i = 0; i < VIS_RAIN_MAXSPLASH; i++) {
        if (vis_rain_splash_life[i] > 0) continue;
        int p = (int)(vis_rain_rand() % 3);
        int cx = vis_rain_puddle[p][0], cy = vis_rain_puddle[p][1];
        int rx = vis_rain_puddle[p][2], ry = vis_rain_puddle[p][3];
        vis_rain_splash_x[i] = cx - rx + (int)(vis_rain_rand() % (2 * rx));
        vis_rain_splash_y[i] = cy - ry / 2 + (int)(vis_rain_rand() % ry);
        vis_rain_splash_r[i] = 1;
        vis_rain_splash_life[i] = 14;
        return;
    }
}

static void vis_render_rain(float env, int beat)
{
    (void)env;
    float level = vis_level();
    vis_rain_init_once();
    vis_rain_frame++;

    /* --- lightning: on the beat the sky brightens for ~4 frames;
     * every third beat throws a bolt --- */
    if (beat) {
        vis_rain_flash = 4;
        vis_rain_bolt_n++;
        if (vis_rain_bolt_n % 3 == 0) {
            vis_rain_bolt_x = 60 + (int)(vis_rain_rand() % 520);
            vis_rain_bolt_px[0] = vis_rain_bolt_x;
            vis_rain_bolt_py[0] = 40;
            int bx = vis_rain_bolt_x;
            for (int k = 1; k < 7; k++) {
                bx += (int)(vis_rain_rand() % 41) - 20;
                vis_rain_bolt_px[k] = bx;
                vis_rain_bolt_py[k] = 40 + k * 43;
            }
        }
    }
    int flash_v = vis_rain_flash > 0 ? vis_rain_flash * 28 : 0;
    if (vis_rain_flash > 0) vis_rain_flash--;

    /* --- sky: dark grey storm gradient, brighter while flashing --- */
    for (int y0 = 0; y0 < 300; y0 += 6) {
        float t = (float)y0 / 300.0f;
        int v = (int)(28.0f + 34.0f * t) + flash_v;
        if (v > 255) v = 255;
        frect(0, y0, 640, 6, vis_hsv(220, 25, v));
    }
    /* --- storm clouds: slow dark blobs --- */
    for (int i = 0; i < 5; i++) {
        vis_rain_cloud_x[i] += 0.12f + level * 0.25f;
        if (vis_rain_cloud_x[i] > 720.0f) vis_rain_cloud_x[i] = -80.0f;
        int v = 16 + flash_v / 2;
        if (v > 255) v = 255;
        vis_rain_ellipse((int)vis_rain_cloud_x[i], vis_rain_cloud_y[i],
                         vis_rain_cloud_r[i], vis_rain_cloud_r[i] / 3,
                         vis_hsv(220, 20, v));
    }
    /* --- skyline silhouette + lit windows --- */
    for (int b = 0; b < 8; b++) {
        int x = vis_rain_bldg[b][0], w = vis_rain_bldg[b][1];
        int h = vis_rain_bldg[b][2];
        frect(x, 300 - h, w, h, vis_hsv(230, 60, 22 + flash_v / 3));
    }
    for (int i = 0; i < 24; i++) {
        int b = vis_rain_win_b[i];
        int x = vis_rain_bldg[b][0] + vis_rain_win_x[i];
        int y = 300 - vis_rain_win_y[i];
        frect(x, y, 3, 4, vis_hsv(45, 200, 190));
    }

    /* --- wet pavement: darker toward the viewer --- */
    for (int y0 = 300; y0 < 480; y0 += 6) {
        float t = (float)(y0 - 300) / 180.0f;
        int v = (int)(48.0f - 20.0f * t) + flash_v / 4;
        if (v > 255) v = 255;
        frect(0, y0, 640, 6, vis_hsv(220, 40, v));
    }
    /* --- puddles + faint reflection streaks --- */
    for (int p = 0; p < 3; p++) {
        int cx = vis_rain_puddle[p][0], cy = vis_rain_puddle[p][1];
        int rx = vis_rain_puddle[p][2], ry = vis_rain_puddle[p][3];
        vis_rain_ellipse(cx, cy, rx, ry, vis_hsv(210, 120, 70 + flash_v / 3));
        frect(cx - rx / 2, cy - 1, rx, 2,
              vis_hsv(210, 60, 100 + (int)(level * 100.0f)));
    }

    /* --- streetlight: glow, cone, pole, lamp head --- */
    {
        int glow_v = 110 + (int)(level * 60.0f);
        vis_disc(162, 152, 46, vis_hsv(45, 160, glow_v));
        int cx[4] = { 150, 174, 210, 90 };
        int cy[4] = { 158, 158, 300, 300 };
        vis_polyfill(cx, cy, 4, vis_hsv(45, 120, 120));
        frect(128, 150, 4, 150, vis_hsv(220, 20, 60));
        vis_line(130, 150, 160, 150, vis_hsv(220, 20, 60));
        vis_disc(162, 152, 6, vis_hsv(45, 150, 255));
    }
    /* --- streetlight reflection in the puddle below it:
     * brightness follows the level --- */
    {
        int rv = 90 + (int)(level * 165.0f);
        frect(146, 372, 8, 16, vis_hsv(45, 180, rv / 2));
        frect(149, 372, 3, 16, vis_hsv(45, 180, rv));
    }

    /* --- rain: one column per band, density + speed follow it --- */
    for (int c = 0; c < 24; c++) {
        float band = vis_bar[c];
        int n = 2 + (int)(band * 6.0f);
        int speed = 10 + (int)(band * 9.0f);
        uint16_t rc = vis_hsv(210, 60, 130 + (int)(band * 100.0f));
        for (int k = 0; k < n; k++) {
            unsigned seed = (unsigned)(c * 131 + k * 7919);
            int x = c * 26 + (int)(seed % 22) + 2;
            int y = (int)((seed * 13u + (unsigned)(vis_rain_frame * speed)) % 470u) + 5;
            vis_line(x, y, x - 3, y + 10, rc);
        }
    }

    /* --- splashes: spawn on the beat and more when loud --- */
    if (beat) {
        vis_rain_spawn_splash();
        vis_rain_spawn_splash();
    }
    if ((vis_rain_rand() % 100) < (unsigned)(level * 30.0f))
        vis_rain_spawn_splash();
    {
        int maxr = 3 + (int)(level * 7.0f);
        for (int i = 0; i < VIS_RAIN_MAXSPLASH; i++) {
            if (vis_rain_splash_life[i] <= 0) continue;
            vis_rain_splash_r[i] += 1;
            if (vis_rain_splash_r[i] >= maxr || --vis_rain_splash_life[i] <= 0) {
                vis_rain_splash_life[i] = 0;
                continue;
            }
            vis_circle(vis_rain_splash_x[i], vis_rain_splash_y[i],
                       vis_rain_splash_r[i], vis_hsv(210, 40, 150));
        }
    }

    /* --- lightning bolt, drawn over everything while flashing --- */
    if (vis_rain_flash >= 2 && vis_rain_bolt_n % 3 == 0) {
        for (int k = 0; k < 6; k++)
            vis_line(vis_rain_bolt_px[k], vis_rain_bolt_py[k],
                     vis_rain_bolt_px[k + 1], vis_rain_bolt_py[k + 1],
                     vis_hsv(0, 0, 255));
    }
}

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
static int vis_sunset_init;
/* clouds: one per band */
static float vis_sunset_cloud_x[24];
static int vis_sunset_cloud_y[24];
static int vis_sunset_cloud_rx[24];
/* hill peaks (fixed tables) */
static const int vis_sunset_far_pk[8] = { 40, 70, 35, 80, 45, 65, 30, 75 };
static const int vis_sunset_near_pk[8] = { 60, 95, 50, 110, 70, 100, 55, 85 };
/* birds */
#define VIS_SUNSET_MAXBIRDS 10
static int vis_sunset_bird_x[VIS_SUNSET_MAXBIRDS];
static int vis_sunset_bird_y[VIS_SUNSET_MAXBIRDS];
static int vis_sunset_bird_sp[VIS_SUNSET_MAXBIRDS];
static int vis_sunset_bird_ph[VIS_SUNSET_MAXBIRDS];

/* flat ellipse via per-row spans */
static void vis_sunset_ellipse(int cx, int cy, int rx, int ry, uint16_t c)
{
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (int dy = -ry; dy <= ry; dy++) {
        float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
        if (f < 0.0f) continue;
        int hw = (int)(rx * sqrtf(f));
        frect(cx - hw, cy + dy, 2 * hw + 1, 1, c);
    }
}

static void vis_sunset_init_once(void)
{
    if (vis_sunset_init) return;
    vis_sunset_init = 1;
    for (int i = 0; i < 24; i++) {
        vis_sunset_cloud_x[i] = (float)(vis_sunset_rand() % 640);
        vis_sunset_cloud_y[i] = 30 + (i % 6) * 42 + (int)(vis_sunset_rand() % 15);
        vis_sunset_cloud_rx[i] = 26 + (int)(vis_sunset_rand() % 20);
    }
    for (int i = 0; i < VIS_SUNSET_MAXBIRDS; i++) {
        vis_sunset_bird_x[i] = (int)(vis_sunset_rand() % 640);
        vis_sunset_bird_y[i] = 40 + (int)(vis_sunset_rand() % 180);
        vis_sunset_bird_sp[i] = 1 + (int)(vis_sunset_rand() % 2);
        vis_sunset_bird_ph[i] = (int)(vis_sunset_rand() % 628);
    }
}

/* near-hill surface height at x (linear interp between peaks) */
static int vis_sunset_hill_y(int x)
{
    int base_y = 480, base_h = 130;
    int prev_x = 0, prev_y = base_y;
    for (int i = 0; i < 8; i++) {
        int px = i * 80 + 40;
        int py = base_y - base_h * vis_sunset_near_pk[i] / 110;
        if (x >= prev_x && x <= px)
            return prev_y + (x - prev_x) * (py - prev_y) / (px - prev_x);
        prev_x = px; prev_y = py;
    }
    return prev_y;
}

static void vis_render_sunset(float env, int beat)
{
    (void)beat;
    float level = vis_level();
    vis_sunset_init_once();
    vis_sunset_frame++;

    /* --- sky: purple top -> pink mid -> orange horizon --- */
    for (int y0 = 0; y0 < 300; y0 += 6) {
        float t = (float)y0 / 300.0f;
        int h, v;
        if (t < 0.5f) {
            h = (int)(275.0f + 110.0f * t);       /* 275 -> 330 */
            v = (int)(70.0f + 160.0f * t);        /* 70 -> 150 */
        } else {
            h = (int)(330.0f + 120.0f * (t - 0.5f)); /* 330 -> 390 (=30) */
            v = (int)(150.0f + 210.0f * (t - 0.5f)); /* 150 -> 255 */
        }
        int s = (int)(180.0f - 60.0f * t);        /* 180 -> 120 */
        frect(0, y0, 640, 6, vis_hsv(h, s, v));
    }
    /* --- horizon band under the hills (bright orange, so the
     * silhouette ridges read against it) --- */
    frect(0, 300, 640, 180, vis_hsv(30, 120, 255));

    /* --- sun: low on the horizon, size/glow follow the level --- */
    {
        int R = 50 + (int)(level * 16.0f);
        int scx = 300, scy = 290;
        vis_disc(scx, scy, R + 34, vis_hsv(30, 100, 170 + (int)(level * 60.0f)));
        vis_disc(scx, scy, R, vis_hsv(38, 200, 255));
        /* rays: extend and brighten on the beat */
        int ray_v = 200 + (int)(env * 55.0f);
        int r1 = R + 16 + (int)(env * 30.0f);
        for (int k = 0; k < 12; k++) {
            float a = 2.0f * (float)M_PI * (float)k / 12.0f
                    + vis_sunset_frame * 0.002f;
            int x0 = scx + (int)((R + 6) * cosf(a));
            int y0 = scy + (int)((R + 6) * sinf(a));
            int x1 = scx + (int)(r1 * cosf(a));
            int y1 = scy + (int)(r1 * sinf(a));
            vis_line(x0, y0, x1, y1, vis_hsv(40, 200, ray_v));
        }
    }

    /* --- clouds: one per band, glow + width follow its band --- */
    for (int i = 0; i < 24; i++) {
        float band = vis_bar[i];
        vis_sunset_cloud_x[i] += 0.10f + level * 0.35f;
        if (vis_sunset_cloud_x[i] > 700.0f) vis_sunset_cloud_x[i] = -70.0f;
        int cx = (int)vis_sunset_cloud_x[i], cy = vis_sunset_cloud_y[i];
        int rx = (int)(vis_sunset_cloud_rx[i] * (0.7f + 0.5f * band));
        int gv = 80 + (int)(band * 175.0f);
        /* purple underside first (a thin sliver at the bottom),
         * then the warm lit belly over it */
        vis_sunset_ellipse(cx, cy + 5, rx * 4 / 5, 4,
                           vis_hsv(280, 120, 90 + (int)(band * 60.0f)));
        vis_sunset_ellipse(cx, cy, rx, 8, vis_hsv(20, 150, gv));
    }

    /* --- hill ridges: dark silhouettes --- */
    {
        for (int ridge = 0; ridge < 2; ridge++) {
            int base_h = ridge == 0 ? 90 : 130;
            const int *pk = ridge == 0 ? vis_sunset_far_pk : vis_sunset_near_pk;
            uint16_t c = vis_hsv(ridge == 0 ? 280 : 285, ridge == 0 ? 150 : 170,
                                 ridge == 0 ? 32 : 18);
            int prev_x = 0, prev_y = 480;
            for (int i = 0; i < 8; i++) {
                int x = i * 80 + 40;
                int y = 480 - base_h * pk[i] / 110;
                int xs[4] = { prev_x, x, x, prev_x };
                int ys[4] = { prev_y, y, 480, 480 };
                vis_polyfill(xs, ys, 4, c);
                prev_x = x; prev_y = y;
            }
            int xs[4] = { prev_x, 640, 640, prev_x };
            int ys[4] = { prev_y, 480, 480, 480 };
            vis_polyfill(xs, ys, 4, c);
        }
    }

    /* --- lone tree on the near hill --- */
    {
        int tx = 480, ty = vis_sunset_hill_y(tx);
        uint16_t dk = vis_hsv(280, 150, 12);
        vis_line(tx, ty, tx, ty - 26, dk);
        vis_line(tx - 8, ty - 18, tx + 6, ty - 30, dk);
        vis_disc(tx - 2, ty - 34, 12, dk);
        vis_disc(tx + 8, ty - 28, 9, dk);
        vis_disc(tx - 10, ty - 26, 8, dk);
    }

    /* --- birds: activity follows the level --- */
    {
        int nbirds = 2 + (int)(level * 8.0f);
        if (nbirds > VIS_SUNSET_MAXBIRDS) nbirds = VIS_SUNSET_MAXBIRDS;
        uint16_t bk = vis_hsv(280, 150, 15);
        for (int i = 0; i < nbirds; i++) {
            vis_sunset_bird_x[i] += vis_sunset_bird_sp[i] + (int)(level * 2.0f);
            if (vis_sunset_bird_x[i] > 660) {
                vis_sunset_bird_x[i] = -20;
                vis_sunset_bird_y[i] = 40 + (int)(vis_sunset_rand() % 180);
            }
            int bx = vis_sunset_bird_x[i], by = vis_sunset_bird_y[i];
            int w = (int)(sinf(vis_sunset_frame * 0.25f
                               + vis_sunset_bird_ph[i] * 0.01f) * 4.0f);
            vis_line(bx - 8, by - w, bx, by, bk);
            vis_line(bx, by, bx + 8, by - w, bk);
        }
    }
}

static void render_vis(void)
{
    /* background: a darkened part colour — the tint drifts with the
     * music, like the firmware screen. */
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    uint32_t tick = r36s_beat_tick();
    float env = 0.0f;
    int beat = vis_beat_update(tick, &env);   /* v19: the seven (env, beat) modes take it */
    if (!ps_playing()) env = 0.0f;
    /* FFT first: the bars feed SPECTRUM and also PLANETS/ORGANIC. */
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
    case VIS_SPECTRUM: vis_render_spectrum(); break;
    case VIS_SCOPE: vis_render_scope(); break;
    case VIS_PLASMA: vis_render_plasma(env); break;
    case VIS_VECTOR: vis_render_vector(); break;
    case VIS_PLANETS: vis_render_planets(env); break;
    case VIS_ORGANIC: vis_render_organic(env); break;
    case VIS_TUNNEL: vis_render_tunnel(env); break;
    case VIS_STARFIELD: vis_render_starfield(env); break;
    case VIS_KALEIDOSCOPE: vis_render_kaleidoscope(env); break;
    case VIS_FIRE: vis_render_fire(env); break;
    case VIS_RADIAL: vis_render_radial(env); break;
    case VIS_WAVE: vis_render_wave(env); break;
    case VIS_GOOM: vis_render_goom(); break;
    case VIS_SYNTHWAVE: vis_render_synthwave(env); break;
    case VIS_RADAR: vis_render_radar(env, beat); break;
    case VIS_INVADERS: vis_render_invaders(env, beat); break;
    case VIS_MAZE: vis_render_maze(env, beat); break;
    case VIS_VECTCUBE: vis_render_vectcube(env); break;
    case VIS_HELIX: vis_render_helix(env); break;
    case VIS_VORTEX: vis_render_vortex(env); break;
    case VIS_LISSAJOUS: vis_render_lissajous(env); break;
    case VIS_WARP: vis_render_warp(env); break;
    case VIS_WAVEFORM: vis_render_waveform(env, beat); break;
    case VIS_MILKDROP: vis_render_milkdrop(env, beat); break;
    case VIS_MATRIX: vis_render_matrix(env, beat); break;
    case VIS_CONWAY: vis_render_conway(env, beat); break;
    case VIS_FOREST: vis_render_forest(env, beat); break;
    case VIS_LAKE: vis_render_lake(env, beat); break;
    case VIS_SKY: vis_render_sky(env, beat); break;
    case VIS_BEACH: vis_render_beach(env, beat); break;
    case VIS_DESERT: vis_render_desert(env, beat); break;
    case VIS_CLUB: vis_render_club(env, beat); break;
    case VIS_CAMP: vis_render_camp(env, beat); break;
    case VIS_FARM: vis_render_farm(env, beat); break;
    case VIS_CITY: vis_render_city(env, beat); break;
    case VIS_OCEAN: vis_render_ocean(env, beat); break;
    case VIS_MOUNTAINS: vis_render_mountains(env, beat); break;
    case VIS_SPACE: vis_render_space(env, beat); break;
    case VIS_RAIN: vis_render_rain(env, beat); break;
    case VIS_SUNSET: vis_render_sunset(env, beat); break;
    }
    /* --- title row: VIS + mode name + the world name in the
     * firmware's rainbow, beat count at the right. Drawn after the
     * picture (v17: GOOM's HUD strips would erase it otherwise). */
    ftext(8, 6, 2, C_TEXT, "VIS");
    {
        int mx = 8 + ftext_w("VIS", 2) + 8;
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
    /* --- beat pulse: the frame border, bright on the beat and
     * falling away through it (u*u, the firmware's own shape). The
     * border is DARK RED (VIS_BEAT_BORDER_COL, 0x8000 = half-bright
     * red) — v18 changed it from the magenta the v14-v17 border used
     * (the KICK part's colour), so the beat flash reads as a deep red
     * glow against the mode pictures. The 4/2/1-px steps and the
     * u*u envelope are unchanged; dim565() takes the faintest step
     * to 0x4000. */
    {
        uint16_t rc = VIS_BEAT_BORDER_COL;
        if (env > 0.6f) {
            fborder(4, 4, 632, 472, 4, rc);
        } else if (env > 0.25f) {
            fborder(4, 4, 632, 472, 2, rc);
        } else if (env > 0.05f) {
            fborder(4, 4, 632, 472, 1, dim565(rc));
        }
    }
    /* --- info block: BPM, AUTO PLAY, selected knob (red, as v13). */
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
        ftext(8, 448, 1, C_DIMT, "D-PAD PAGE   L2/R2 KNOB   L-STICK PUNCH   R-STICK KNOB   A MODE   R3 ECHO");
    }
}
