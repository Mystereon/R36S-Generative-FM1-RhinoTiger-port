/* ------------------------------------------------------- WARP splash (v15) --- */
/* The startup splash — the loader says WARP. The
 * splash is the WARP logo (warp-logo-indy-640x480.png: a glowing
 * cyan wireframe globe, its grid warped like spacetime, orbit
 * rings, bold WARP across the centre, pure black background). v28:
 * two orange taglines — "Open Source evolving sauce" in bold orange
 * under WARP, and "made for free to free you" in orange along the
 * bottom (the wording settled on 2026-12-07). It
 * is converted at build time to generated/warp_splash.h
 * (tools/gen_splash.py; bundled, like the font header) — a flat
 * 640x480 RGB565 array, the framebuffer's own format, so this file
 * just memcpys it into frame640.
 *
 * When it shows: while the firmware's logo is up (boot_hold — the
 * ~2.4 s from app_ui_init until the logo finishes and play begins).
 * render_frame() hands the whole frame to render_warp_splash() in
 * that window (see assemble_host.py), so the WARP globe replaces
 * the firmware's kanji logo (draw_logo) on screen — the firmware
 * still runs its logo timing underneath, untouched, and play begins
 * exactly when it always did. The classic Warp Records globe
 * (warp-logo.png, 222x222) was the fallback if Indy's logo could
 * not be converted cleanly; it converted fine, so it is not used.
 *
 * v32 (theming v2): the splash wears the theme's colours — the
 * bitmap's luminance remapped through the live palette steps
 * (r36s_theme_pal 0..4, then white). NEON (theme 0) keeps the
 * original artwork byte for byte. The remap is built once per
 * theme into a cached copy, so the per-frame cost stays a memcpy;
 * the theme is read live, so a stored non-NEON theme colours the
 * splash from the first frame the settings are in. */
#include "generated/warp_splash.h"

static int warp_splash_on(void)
{
    int held = 0;
    r36s_expect("held", &held);
    return held;
}

static uint16_t splash_duo[640 * 480];
static int splash_duo_theme = -1;

static void splash_duotone_build(int t)
{
    splash_duo_theme = t;
    if (t == 0) {   /* NEON: the original artwork, untouched */
        memcpy(splash_duo, warp_splash, sizeof splash_duo);
        return;
    }
    static const uint8_t pos[6] = { 0, 64, 128, 176, 216, 255 };
    uint16_t stops[6];
    for (int i = 0; i < 5; i++) stops[i] = r36s_theme_pal(i);
    stops[5] = 0xFFFFu;
    uint16_t lut[256];
    for (int v = 0; v < 256; v++) {
        int s = 0;
        while (s < 4 && v > pos[s + 1]) s++;
        int span = pos[s + 1] - pos[s];
        int f = span ? (v - pos[s]) * 256 / span : 0;
        uint16_t a = stops[s], b = stops[s + 1];
        int ar = ((a >> 11) & 31) * 8, ag = ((a >> 5) & 63) * 4, ab = (a & 31) * 8;
        int br = ((b >> 11) & 31) * 8, bg = ((b >> 5) & 63) * 4, bb = (b & 31) * 8;
        int r = ar + (br - ar) * f / 256, g = ag + (bg - ag) * f / 256, bl = ab + (bb - ab) * f / 256;
        lut[v] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (bl >> 3));
    }
    for (int i = 0; i < 640 * 480; i++) {
        uint16_t p = warp_splash[i];
        int r = ((p >> 11) & 31) * 8, g = ((p >> 5) & 63) * 4, b = (p & 31) * 8;
        splash_duo[i] = lut[(r * 77 + g * 150 + b * 29) >> 8];
    }
}

static void render_warp_splash(void)
{
    int t = r36s_theme();
    if (t != splash_duo_theme) splash_duotone_build(t);
    memcpy(frame640, splash_duo, sizeof splash_duo);
}
