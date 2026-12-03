/* ------------------------------------------------------------- VIS page (v14) --- */
/* The visualisation page — Ian's request (v13: "loving it .. Can we
 * get a Visualisation page?"). A HOST-owned page, like the ECHO live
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
 * SIX MODES (Ian, 2026-12-03 04:39 — the single spectrum design was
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
/* --- modes: A cycles them while VIS is on (see ev_key); the script
 * "vmode" action does the same for the qemu proof. Persists for the
 * session. --- */
enum { VIS_SPECTRUM, VIS_SCOPE, VIS_PLASMA, VIS_VECTOR, VIS_PLANETS, VIS_ORGANIC, VIS_NMODES };
static int vis_mode;
static const char *vis_mode_names[VIS_NMODES] =
    { "SPECTRUM", "SCOPE", "PLASMA", "VECTOR", "PLANETS", "ORGANIC" };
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
/* --- the frame: 640x480, drawn with the live panel's helpers. --- */
static void render_vis(void)
{
    /* background: a darkened part colour — the tint drifts with the
     * music, like the firmware screen. */
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    uint32_t tick = r36s_beat_tick();
    float env = 0.0f;
    vis_beat_update(tick, &env);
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
    /* --- title row: VIS + mode name + the world name in the
     * firmware's rainbow, beat count at the right. */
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
    /* --- the mode's picture (content area y 26..360). */
    switch (vis_mode) {
    case VIS_SPECTRUM: vis_render_spectrum(); break;
    case VIS_SCOPE: vis_render_scope(); break;
    case VIS_PLASMA: vis_render_plasma(env); break;
    case VIS_VECTOR: vis_render_vector(); break;
    case VIS_PLANETS: vis_render_planets(env); break;
    case VIS_ORGANIC: vis_render_organic(env); break;
    }
    /* --- beat pulse: the frame border, bright on the beat and
     * falling away through it (u*u, the firmware's own shape). */
    {
        uint16_t rc = r36s_vis_part_col(0, 255);   /* KICK's magenta */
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
        ftext(8, 392, 2, au_on ? C_LATCH : 0xF800u, au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF");
        {
            const char *kname = r36s_knob_name(knob_sel);
            char kb[16];
            snprintf(kb, sizeof kb, "KNOB K%d ", knob_sel + 1);
            ftext(8, 412, 2, C_DIMT, kb);
            if (kname && kname[0])
                ftext(8 + ftext_w(kb, 2), 412, 2, 0xF800u, kname);
        }
        ftext(8, 448, 1, C_DIMT, "D-PAD PAGE   L2/R2 KNOB   L-STICK ADJUST   A MODE   R3 ECHO");
    }
}
