/* ------------------------------------------------------- WARP splash (v15) --- */
/* The startup splash — Ian's direction (2026-12-03 04:39): the loader
 * says WARP, not Rhino Tiger. The splash is Indy's own WARP logo
 * (warp-logo-indy-640x480.png: a glowing cyan wireframe globe, its
 * grid warped like spacetime, orbit rings, bold WARP across the
 * centre, pure black background) — Ian approved it as the splash
 * (04:49). It is converted at build time to generated/warp_splash.h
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
 */
#include "generated/warp_splash.h"

static int warp_splash_on(void)
{
    int held = 0;
    r36s_expect("held", &held);
    return held;
}
static void render_warp_splash(void)
{
    memcpy(frame640, warp_splash, sizeof warp_splash);
}
