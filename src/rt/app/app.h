/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The app: its half of the contract with fm1-base (device/unity.c, host/plat_host.c). Its shape follows
 * fm1-base's template and PaperLagoon's app.h. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "WARP"
#define APP_SPLASH_RGB RGB(230, 150, 40)
#define APP_PALETTE 1u                   /* gfx.c PALETTES: amber */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_SPLASH                       /* app_splash: the logo (犀虎) at boot */
#define APP_OVERLOAD                     /* app_overload: the render over 90 % of its time: lighter for a while */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h): an event's bite */

/* the store: the settings, and the panel calibration (the platform's) */
/* v24: OBJ_GENRE — the genre system's settings object (warp.store2:
 * the genre index + the GENRE-LOCK state, part_genre.c). Added at
 * the end so the existing objects keep their numbers. */
/* v27: OBJ_TIMEOUT — the idle screensaver timeout (warp.store2:
 * the timeout step index, part_idle.c). Added at the end so the
 * existing objects keep their numbers. */
/* v29e: OBJ_DICE — the DICE page's SIDES setting (warp.store4:
 * the sides index, part_macro.c). Added at the end so the
 * existing objects keep their numbers. */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_GENRE, OBJ_TIMEOUT, OBJ_DICE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved settings (or defaults) */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen and to a screen reader */
void app_engine_changed(int part);            /* bigtext-save: a hand engine step outside app.c (MACRO APPLY): mirror the pick into the settings, light SAVE */
void app_voice_changed(int part, int voice);  /* bigtext-save: a hand voice step (the right-stick stepper): the same for the voice pick */

/* the host simulator's checks: world, page, bar, playing, dirty, section, drops, colour, auto, lines, muted, fx, lights, bpm, events, thrown, take, rec, paramN, engineN */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
/* the host simulator's commands: "knobs live" (the wide knobs faster as they turn faster, as on the device) or
 * "knobs fixed" (the scripts' default: two a detent on the 0..100 ones, one on the rest, however fast) */
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
