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
 *     320x240 and upscaled 2x into the frame, the same pattern as
 *     PLASMA. Goom analyses the PCM itself (its own FFT and beat
 *     detection) and picks its own zoom-filter modes on its beat
 *     events (forceMode 0 = auto — the authentic behaviour); the
 *     tentacles, flying stars and fractals are layered by Goom's
 *     own state machine, not selectable. Goom makes its own colours
 *     — the picture is Goom's, the chrome (title, beat border, info
 *     block) stays ours. Cost ~5-6 ms per 30 fps frame under qemu
 *     (15-18% of one core); a drop-frame rule skips one Goom update
 *     after an overrun so a spike frame cannot starve the engine.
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
       VIS_WARP, VIS_WAVEFORM, VIS_MILKDROP, VIS_MATRIX, VIS_CONWAY, VIS_NMODES };
static int vis_mode;
static const char *vis_mode_names[VIS_NMODES] =
    { "SPECTRUM", "SCOPE", "PLASMA", "VECTOR", "PLANETS", "ORGANIC",
      "TUNNEL", "STARFIELD", "KALEIDOSCOPE", "FIRE", "RADIAL", "WAVE", "GOOM",
      "SYNTHWAVE", "RADAR", "INVADERS", "MAZE", "VECTCUBE", "HELIX", "VORTEX", "LISSAJOUS",
      "WARP", "WAVEFORM", "MILKDROP", "MATRIX", "CONWAY" };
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
 * goom_init(320, 240) once, lazily, on the first GOOM present (so
 * the other twelve modes never pay for it), kept for the session;
 * one goom_update per VIS frame at 30 fps with forceMode 0 (auto —
 * Goom changes its own zoom-filter modes on its beat events, which
 * is the authentic behaviour). The audio feed is the latest 512
 * stereo samples from the PCM rings (the host renders 256-frame
 * blocks, so two blocks per Goom frame). Output is 32-bit BGRA on
 * little-endian; it is converted to RGB565 and upscaled 2x into
 * the whole frame, and the title/info HUD strips are drawn solid
 * over it (render_vis draws the text after the mode picture).
 * Drop-frame rule: a Goom state switch can spike to 50+ ms; one
 * such stall is absorbed by the ALSA buffer, but if they clustered
 * the buffer would drain — so an update over 20 ms skips the next
 * one (the last frame is simply shown again). --- */
#include "goom/goom.h"
#define VIS_GOOM_W 320
#define VIS_GOOM_H 240
static PluginInfo *vis_goom;      /* kept for the session once inited */
static uint32_t vis_goom_buf[VIS_GOOM_W * VIS_GOOM_H];   /* Goom renders here */
static int vis_goom_ready;
static int vis_goom_skip;         /* drop-frame: skip one update after an overrun */
static uint32_t vis_goom_us;      /* last goom_update cost, us */
static uint32_t vis_goom_overruns;   /* overruns this session */
static void vis_render_goom(void)
{
    if (!vis_goom_ready) {
        vis_goom = goom_init(VIS_GOOM_W, VIS_GOOM_H);
        if (vis_goom) goom_set_screenbuffer(vis_goom, vis_goom_buf);
        vis_goom_ready = 1;
        logmsg("vis: GOOM init %s (320x240, auto mode)\n", vis_goom ? "ok" : "FAILED");
    }
    if (vis_goom && !vis_goom_skip) {
        gint16 data[2][512];
        for (int i = 0; i < 512; i++) {
            int idx = (vis_wave_wr - 512 + i) & (VIS_WAVE_N - 1);
            data[0][i] = vis_wave_l[idx];
            data[1][i] = vis_wave_r[idx];
        }
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        goom_update(vis_goom, data, 0, 30.0f);   /* forceMode 0 = auto */
        clock_gettime(CLOCK_MONOTONIC, &t1);
        vis_goom_us = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000000u
                                 + (uint32_t)((t1.tv_nsec - t0.tv_nsec) / 1000));
        if (vis_goom_us > 20000u) { vis_goom_skip = 1; vis_goom_overruns++; }
    } else if (vis_goom_skip) {
        vis_goom_skip = 0;
    }
    if (!vis_goom) return;   /* init failed: leave the background */
    /* BGRA (little-endian) -> RGB565, upscaled 2x into the frame. */
    for (int y = 0; y < VIS_GOOM_H; y++) {
        uint16_t *row0 = frame640 + (2 * y) * 640;
        uint16_t *row1 = row0 + 640;
        const uint32_t *src = vis_goom_buf + (size_t)y * VIS_GOOM_W;
        for (int x = 0; x < VIS_GOOM_W; x++) {
            uint32_t px = src[x];
            uint16_t c = (uint16_t)((((px >> 19) & 0x1Fu) << 11)
                                  | (((px >> 10) & 0x3Fu) << 5)
                                  | ((px >> 3) & 0x1Fu));
            row0[2 * x] = c; row0[2 * x + 1] = c;
            row1[2 * x] = c; row1[2 * x + 1] = c;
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
