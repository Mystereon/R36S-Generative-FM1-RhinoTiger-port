/* r36s.h — shared between host.c (the harness) and unity_r36s.c (the
 * app + gfx + announce, compiled verbatim from the repo).
 *
 * The LCD: a 240x240 buffer of TRUE RGB565 (not byte-swapped). gfx.c
 * stores its canvas pixels byte-swapped (the FM-1 panel takes RGB565
 * big-endian), so lcd_blit swaps each pixel back while copying; lcd_fill
 * stores the colour as given. The harness's render_frame() copies this
 * buffer with no further swap — v9's R/B-swapped colours are fixed by
 * construction. r36s_lcd_writes counts blits+fills (the present logic's
 * "is the screen changing" check).
 */
#pragma once
#include <stdint.h>

extern uint16_t r36s_lcd[240 * 240];
extern uint32_t r36s_lcd_writes;
void lcd_fill(int x, int y, int w, int h, uint16_t c);
void lcd_blit(int x, int y, int w, int h, const uint16_t *px);
void lcd_sync(void);

/* The live layer's view of the app's state (unity_r36s.c reads the
 * app's own statics — same translation unit, the app itself untouched):
 * is the app on the ECHO page, i.e. is the FX grid live? */
int r36s_page_is_echo(void);
/* v19: LINE_SEQ (the left stick drives the line's STYLE there) and
 * the transport state (the MIDI clock's start/stop). */
int r36s_page_is_line_seq(void);
int r36s_playing(void);
/* v13: AUTO PLAY on by default (r36s_autoplay_start is the firmware's
 * own au_start, the K1-up turn on the AUTO page) and the knob-select
 * red label (the firmware's own knob name for the current page, and
 * the set's planned chapter BPMs, for the startup log). r36s_expect
 * is the host's own app_expect (the firmware's is behind PLAT_HOST). */
void r36s_autoplay_start(void);
int r36s_autoplay_on(void);
/* v18: PLAY (START) stops the music and turns AUTO PLAY off, so it stays
 * stopped — the firmware's au_stop(1), the K1-off-while-playing. */
void r36s_autoplay_stop(void);
const char *r36s_knob_name(int k);
int r36s_expect(const char *what, int *got);
int r36s_au_nch(void);
int r36s_au_chapter_bpm(int i);
/* v14: VIS page — the host-owned visualisation. Same pattern as the
 * accessors above: the host reads the app's own statics, the app
 * itself is untouched. Page now/count/name locate VIS in the SELECT
 * cycle (it sits past GLOBAL, the last firmware page); the beat tick
 * is the engine's tick (24 per beat); the colours are the firmware's
 * own drifting part hues (part_col) and hue conversion (hsv). */
int r36s_page_now(void);
int r36s_page_count(void);
const char *r36s_page_name(void);
uint32_t r36s_beat_tick(void);
uint16_t r36s_vis_part_col(int part, int v);
uint16_t r36s_vis_hue(int32_t h, int32_t sat, int32_t v);
uint16_t r36s_vis_world_col(int i);
