/* unity_r36s.c — the native app, compiled verbatim from the repo.
 *
 * Mirrors fm1-base's device/unity.c order, minus everything that is
 * the FM-1 hardware: no felucca-bsp headers, no libc.c (glibc), no
 * lcd.c (the LCD below), no storage.c / panel.c / plat_fm1.c / cpu2.c /
 * touch.c (the platform layer in host.c provides plat_* / touch_* and the
 * store), no main_fm1.c (host.c is the main loop). What is compiled:
 *
 *   gfx.c       the cv_* canvas renderer + palettes (needs lcd_* + the
 *               generated felucca_font.h on the include path)
 *   announce.c  the screen-reader protocol (ann_wire_send returns "not
 *               sent": no reader ever connects on the R36S, so ann_on()
 *               stays 0 and ann_say() is a no-op)
 *   app.c       RhinoTiger itself (unity build, as the repo builds it)
 *
 * The app is NOT compiled with PLAT_HOST: it takes its device code path
 * (render time from plat_ticks24, MIDI clock from plat_midi_in_t24,
 * speed-based knob steps). psy.c is a separate -O2 unit (fm1.toml o2).
 *
 * The LCD below is the app's 240x240 screen as TRUE RGB565. gfx.c's
 * canvas is byte-swapped (swap16), so lcd_blit swaps each pixel back.
 */
#include <stdint.h>
#include <string.h>
#include "plat.h"
#include "app.h"
#include "touch.h"
#include "r36s.h"

/* ------------------------------------------------------------ the LCD --- */
uint16_t r36s_lcd[240 * 240];
uint32_t r36s_lcd_writes;
static inline uint16_t r36s_swap16(uint32_t c)
{
    return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8));
}
void lcd_fill(int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 240) w = 240 - x;
    if (y + h > 240) h = 240 - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        uint16_t *row = r36s_lcd + (y + j) * 240 + x;
        for (int i = 0; i < w; i++) row[i] = c;
    }
    r36s_lcd_writes++;
}
void lcd_blit(int x, int y, int w, int h, const uint16_t *px)
{
    /* px is gfx.c's canvas: byte-swapped RGB565. Swap back to true
     * RGB565 while copying, clipped to the 240x240 screen. */
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        if (sy < 0 || sy >= 240) continue;
        for (int i = 0; i < w; i++) {
            int sx = x + i;
            if (sx < 0 || sx >= 240) continue;
            r36s_lcd[sy * 240 + sx] = r36s_swap16(px[j * w + i]);
        }
    }
    r36s_lcd_writes++;
}
void lcd_sync(void) { }   /* no DMA: blits land at once */

/* ------------------------------------------------------- the platform --- */
#include "gfx.c"          /* cv_*, RGB, C_*, PALETTES (needs felucca_font.h) */
#include "fm1b_config.h" /* APP_GAIN etc., after gfx.c (RGB) */

/* announce.c: the includer supplies ann_wire_send (0 = sent). No
 * reader exists on the R36S, so this always reports "not sent" and
 * the announce layer stays silent. */
#define ANN_NAME "RHINOTIGER"
static int ann_wire_send(const uint8_t *p, uint32_t n)
{
    (void)p; (void)n;
    return 1;
}
#include "announce.c"

#include "app.c"          /* RhinoTiger, verbatim */

/* ------------------------------------------------- app-state accessors --- */
/* The live layer (host.c) needs two facts the app already knows. These
 * read the app's own statics — same translation unit, so no header
 * change and no app change. PG_ECHO is the app's page enum (app.c). */
int r36s_page_is_echo(void)
{
    return ui.page == PG_ECHO;
}
/* v19: the left stick on LINE_SEQ drives the line's STYLE (the
 * pattern slot — the ALGO encoder), and the MIDI clock needs the
 * transport state. Same pattern as r36s_page_is_echo. */
int r36s_page_is_line_seq(void)
{
    return ui.page == PG_LINE_SEQ;
}
int r36s_playing(void)
{
    return ps_playing();
}
/* v13: AUTO PLAY on by default + the knob-select red label. Same
 * pattern — the host drives these, the app itself is untouched.
 * au_start() is the firmware's own AUTO PLAY start (the K1-up turn on
 * the AUTO page does exactly this); knob_name() is the firmware's own
 * knob label for the current page; au.ch[] is the set's planned
 * chapters (au_plan), each with its BPM. */
/* v13: the host's own expect — the firmware's app_expect() lives
 * behind #ifdef PLAT_HOST, which the native build deliberately does
 * NOT define (it gates host_jitter/host_skew and other host-only code
 * we have not audited). Same TU as app.c, so it reads the statics
 * directly; only the keys the host needs. */
int r36s_expect(const char *what, int *got)
{
    int v = 0;
    if (!strcmp(what, "held")) v = boot_hold;
    else if (!strcmp(what, "autoplay")) v = au.on;
    else if (!strcmp(what, "chapter")) v = au.cur;
    else if (!strcmp(what, "auto_len")) v = set.auto_len;
    if (got) *got = v;
    return 0;
}
void r36s_autoplay_start(void)
{
    if (!au.on)
        au_start();
}
int r36s_autoplay_on(void)
{
    return au.on;
}
/* v18: PLAY (START) stops the music and turns AUTO PLAY off, so it stays
 * stopped — au_stop(1) is the firmware's own K1-off-while-playing
 * (app.c): keep the knobs where the set left them. */
void r36s_autoplay_stop(void)
{
    if (au.on)
        au_stop(1);
}
const char *r36s_knob_name(int k)
{
    return knob_name(ui.page, k);
}
int r36s_au_nch(void)
{
    return au.nch;
}
int r36s_au_chapter_bpm(int i)
{
    return (i >= 0 && (unsigned)i < au.nch) ? (int)(au.ch[i].bpm + 0.5f) : -1;
}
/* v14: VIS page (host-owned visualisation). Same pattern — the host
 * reads the app's own statics, the app itself is untouched.
 * r36s_page_now/count: the SELECT cycle's end (GLOBAL, the last page)
 * is where VIS sits — one more SELECT right past it opens VIS.
 * r36s_beat_tick: the engine's tick (24 per beat, ps_ui.tick) — the
 * beat pulse fires exactly when tick/24 changes, no audio analysis.
 * r36s_vis_part_col / r36s_vis_hue: the firmware's own colours —
 * part_col() is the part's hue (PART_HUE) drifted by hue.shift, the
 * same sway/jolt/drop movement the firmware screen shows; hsv() is
 * the raw hue -> RGB565 conversion. The VIS reuses them; it invents
 * no palette of its own. */
int r36s_page_now(void)
{
    return ui.page;
}
int r36s_page_count(void)
{
    return NPAGE;
}
const char *r36s_page_name(void)
{
    return PAGE_NAME[clamp(ui.page, 0, NPAGE - 1)];
}
uint32_t r36s_beat_tick(void)
{
    return ps_ui.tick;
}
uint16_t r36s_vis_part_col(int part, int v)
{
    if (part < 0 || part >= NPART) part = 0;
    return part_col(PART_HUE[part], v);
}
uint16_t r36s_vis_hue(int32_t h, int32_t sat, int32_t v)
{
    return hsv(h, sat, v);
}
/* the world name's rainbow, exactly as the firmware draws it
 * (app.c text_rainbow at the top of the screen: HUE_MAGENTA + the
 * hue drift, -70 per character, lifted so it reads on black). */
uint16_t r36s_vis_world_col(int i)
{
    return hsv_lift(HUE_MAGENTA + hue.shift - i * 70, 150, 255, 255 * 110 / 255);
}
