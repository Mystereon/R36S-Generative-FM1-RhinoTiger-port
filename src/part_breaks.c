/* ================================================================
 * wf13: the BREAKS page and the seventh track (Ian, 2026-12-20:
 * "an extra breakbeat track for the breaks", on a lineup of
 * "kick, perc, bass, events, atmos and hook.. plus breaks").
 *
 * BREAKS is a HOST track on the HOOK/MACRO precedent: it is not
 * a firmware part. Its engine is real — bank engine 46, BREAKS
 * (DSP 44 in part_macro.cpp, a clean-room live-chop instrument
 * designed from the study notes in amenity-reference/NOTES.md;
 * techniques only, no Amenity code, that project is GPL-3) —
 * running on a dedicated macro voice the host owns here. Its
 * MIX citizenship is the ps_breaks_* state in psy.c (level /
 * mute / meter, the HOOK pattern), drawn as the MIX page's
 * eighth strip and as a row in the brutalist MIX field.
 *
 * The page sits in the SELECT cycle after OSCILLOSCOPE and
 * before CONTROLS (the loop is 26 now). Its knobs ride the
 * unified strip like MACRO's do: K1 VARIATION, K2 WARP,
 * K3 FEEDBACK (the root-tuned comb), K4 FILTER (the DJ filter);
 * RY turns the selected one, L2/R2 select, as everywhere.
 *
 * Page controls (the brief's map, the delegated choices named
 * in RELEASE-wf13.md): left stick moves the slice cursor (X a
 * slice at a time, Y a bar at a time; pushing past slice 1 or
 * slice 32 leaves the page, the scope's edge-exit in stick
 * form), A fires the cursor's slice as a one-shot on the next
 * 32nd, X holds REPEAT, Y holds BUILD, B holds STRETCH, L1
 * holds ECHO, R1 steps LO-FI, FN toggles FREEZE, D-pad U/D
 * steps the ROLL RATE, D-pad L/R the REPEAT flavour, and
 * right-stick X steps the loop file (the vstep hook, on this
 * page only). Holds start on the next 16th; a release resolves
 * at the pattern's next hit — never a gap.
 * ================================================================ */

static int breaks_active = 0;   /* also tentatively declared before render_frame() */
static int breaks_enter_page;
static macro_voice_t *breaks_voice;
static int breaks_file = -1;         /* the bound breaks-bank index */
static int brk_var, brk_warp, brk_fb, brk_filter;   /* the page knobs: 0..127, 0..127, 0..127, -64..64 */
static int brk_lofi, brk_freeze, brk_cursor;
static int brk_rate = 2, brk_flavour;               /* ROLL RATE index (1/16), REPEAT flavour */
static long brk_var_hold_bar = -1;                  /* AUTO DJ: the hand's VARIATION holds to this bar */
static const char *const brk_rate_names[4] = { "1/4", "1/8", "1/16", "1/32" };
static const char *const brk_flavour_names[4] = { "PLAIN", "UP", "DOWN", "SHRINK" };
static const char *const brk_lofi_names[5] = { "OFF", "22K 13B", "14K 11B", "8K 8B", "6K 6B" };
static const char *const brk_fx_names[4] = { "REPEAT", "BUILD", "STRETCH", "ECHO" };
#define BRK_GREEN C565(0x3F, 0xE6, 0x55)

static macro_voice_t *breaks_ensure_voice(void)
{
    if (!breaks_voice) {
        breaks_voice = macro_voice_new();
        if (!breaks_voice) return NULL;
        macro_voice_engine_raw(breaks_voice, 44);
        macro_voice_part_hint(breaks_voice, -1);
        logmsg("breaks: dedicated voice up (engine BREAKS, dsp 44)\n");
    }
    if (breaks_file < 0 && samples_breaks() > 0) {
        breaks_file = 0;
        warp_breaks_set_file(breaks_voice, 0);
        logmsg("breaks: bound '%s' (1 of %d)\n", samples_break_name(0), samples_breaks());
    }
    return breaks_voice;
}

static void breaks_open(void)
{
    breaks_ensure_voice();
    breaks_active = 1;
    breaks_enter_page = r36s_page_now();
    live_dirty = 1;
    logmsg("breaks: BREAKS page on (%s)\n",
           breaks_file >= 0 ? samples_break_name(breaks_file) : "no loop");
}
static void breaks_close(void)
{
    if (breaks_active) logmsg("breaks: BREAKS page off\n");
    breaks_active = 0;
    live_dirty = 1;
}
static int breaks_select_enc(int d)
{
    if (d < 0) {
        breaks_close();
        scope_open();
        logmsg("breaks: BREAKS page off (back to OSCILLOSCOPE)\n");
        return 1;
    }
    if (d > 0) {
        breaks_close();
        controls_open();
        logmsg("breaks: BREAKS page off (on to CONTROLS)\n");
        return 1;
    }
    return 1;
}
static void breaks_poll(void)
{
    if (!breaks_active) return;
    live_dirty = 1;   /* the playhead moves: the present keeps cadence */
    if (r36s_page_now() != breaks_enter_page) {
        breaks_close();
        logmsg("breaks: BREAKS page off (firmware page changed to %s)\n",
               r36s_page_name());
    }
}

/* --- the page's actions (the suite drives these through the
 * real evdev path; the names say what the hand does) --- */
static void breaks_fire_cursor(void)
{
    macro_voice_t *v = breaks_ensure_voice();
    char b[8];
    if (!v) return;
    warp_breaks_oneshot(v, brk_cursor);
    snprintf(b, sizeof b, "%d", brk_cursor + 1);
    app_say("SLICE", b);
    logmsg("breaks: one-shot slice %d\n", brk_cursor + 1);
}
static void breaks_hold_btn(int fx, int down)
{
    macro_voice_t *v = breaks_ensure_voice();
    if (!v) return;
    warp_breaks_hold(v, fx, down);
    if (down) {
        app_say(brk_fx_names[fx], "HELD");
        logmsg("breaks: %s held\n", brk_fx_names[fx]);
    }
}
static void breaks_lofi_step(void)
{
    macro_voice_t *v = breaks_ensure_voice();
    if (!v) return;
    brk_lofi = (brk_lofi + 1) % 5;
    warp_breaks_set_lofi(v, brk_lofi);
    app_say("LO-FI", brk_lofi_names[brk_lofi]);
    logmsg("breaks: lo-fi %s\n", brk_lofi_names[brk_lofi]);
}
static void breaks_freeze_toggle(void)
{
    macro_voice_t *v = breaks_ensure_voice();
    if (!v) return;
    brk_freeze = !brk_freeze;
    warp_breaks_set_freeze(v, brk_freeze);
    app_say("FREEZE", brk_freeze ? "ON" : "OFF");
    logmsg("breaks: freeze %s\n", brk_freeze ? "on" : "off");
}
static void breaks_rate_step(int d)
{
    brk_rate += d;
    if (brk_rate < 0) brk_rate = 0;
    if (brk_rate > 3) brk_rate = 3;
    app_say("ROLL", brk_rate_names[brk_rate]);
    logmsg("breaks: roll rate %s\n", brk_rate_names[brk_rate]);
}
static void breaks_flavour_step(int d)
{
    brk_flavour = (brk_flavour + d) % 4;
    if (brk_flavour < 0) brk_flavour += 4;
    app_say("REPEAT", brk_flavour_names[brk_flavour]);
    logmsg("breaks: repeat flavour %s\n", brk_flavour_names[brk_flavour]);
}
/* right-stick X on this page steps the loop file (vstep_flick's
 * head calls this; the announcement mirrors engine 28's) */
static void breaks_file_step(int dir)
{
    macro_voice_t *v = breaks_ensure_voice();
    int count = samples_breaks();
    char a[48], b[48];
    if (count <= 0) {
        app_say("BREAKS", "NO BREAKS IN BANK");
        logmsg("breaks: file step with an empty bank\n");
        return;
    }
    if (!v) return;
    breaks_file = (breaks_file + dir) % count;
    if (breaks_file < 0) breaks_file += count;
    warp_breaks_set_file(v, breaks_file);
    vstep_bed_label_generic(samples_break_name(breaks_file), a, sizeof a);
    snprintf(b, sizeof b, "BREAK %d OF %d", breaks_file + 1, count);
    app_say(a, b);
    logmsg("breaks: file %d/%d '%s'\n", breaks_file + 1, count, samples_break_name(breaks_file));
}
/* the left stick: the slice cursor (page-local; X steps a
 * slice, Y a bar; pushing past either end leaves the page) */
static int breaks_stick(int code, float snorm)
{
    static int latch_x, latch_y;
    if (!breaks_active) return 0;
    if (code == 0) {   /* X */
        if (snorm > 0.3f) {
            if (!latch_x) {
                latch_x = 1;
                if (brk_cursor >= 31) { breaks_select_enc(1); return 1; }
                brk_cursor++;
                live_dirty = 1;
            }
        } else if (snorm < -0.3f) {
            if (!latch_x) {
                latch_x = 1;
                if (brk_cursor <= 0) { breaks_select_enc(-1); return 1; }
                brk_cursor--;
                live_dirty = 1;
            }
        } else latch_x = 0;
        return 1;
    }
    if (code == 1) {   /* Y: a bar at a time (the strip is 4 rows of 8) */
        if (snorm > 0.3f) {
            if (!latch_y) {
                latch_y = 1;
                brk_cursor += 8;
                if (brk_cursor > 31) brk_cursor = 31;
                live_dirty = 1;
            }
        } else if (snorm < -0.3f) {
            if (!latch_y) {
                latch_y = 1;
                brk_cursor -= 8;
                if (brk_cursor < 0) brk_cursor = 0;
                live_dirty = 1;
            }
        } else latch_y = 0;
        return 1;
    }
    return 1;   /* the page consumes its stick */
}
/* every face/D-pad/FN event on the page (ev_key's head calls
 * this first): 1 = the page took it */
static int breaks_btn(int code, int val)
{
    if (!breaks_active) return 0;
    int down = val != 0;
    switch (code) {
    case BTN_SOUTH: if (down) breaks_fire_cursor(); return 1;      /* A: fire the cursor's slice */
    case BTN_NORTH: breaks_hold_btn(0, down); return 1;            /* X: REPEAT */
    case BTN_WEST:  breaks_hold_btn(1, down); return 1;            /* Y: BUILD */
    case BTN_EAST:  breaks_hold_btn(2, down); return 1;            /* B: STRETCH */
    case BTN_TL:    breaks_hold_btn(3, down); return 1;            /* L1: ECHO */
    case BTN_TR:    if (down) breaks_lofi_step(); return 1;        /* R1: LO-FI step */
    case BTN_MODE:  if (down) breaks_freeze_toggle(); return 1;    /* FN: FREEZE (this page only) */
    case BTN_DPAD_UP:    case KEY_UP:    if (down) breaks_rate_step(1); return 1;
    case BTN_DPAD_DOWN:  case KEY_DOWN:  if (down) breaks_rate_step(-1); return 1;
    case BTN_DPAD_LEFT:  case KEY_LEFT:  if (down) breaks_flavour_step(-1); return 1;
    case BTN_DPAD_RIGHT: case KEY_RIGHT: if (down) breaks_flavour_step(1); return 1;
    }
    return 0;
}
/* RY on the page turns the selected page knob (the strip's
 * cells are VARIATION / WARP / FEEDBACK / FILTER) */
static int breaks_param_adjust(int dir, int step)
{
    char b[24];
    if (!breaks_active) return 0;
    int k = knob_sel & 3;
    if (k == 0) {
        int nv = brk_var + dir * step;
        brk_var = nv < 0 ? 0 : nv > 127 ? 127 : nv;
        brk_var_hold_bar = (long)(r36s_beat_tick() / 96u) + 32;   /* the hand holds VARIATION for 32 bars */
        snprintf(b, sizeof b, "%d", brk_var);
        app_say("VARIATION", b);
    } else if (k == 1) {
        int nv = brk_warp + dir * step;
        brk_warp = nv < 0 ? 0 : nv > 127 ? 127 : nv;
        snprintf(b, sizeof b, "%d", brk_warp);
        app_say("WARP", b);
    } else if (k == 2) {
        int nv = brk_fb + dir * step;
        brk_fb = nv < 0 ? 0 : nv > 127 ? 127 : nv;
        snprintf(b, sizeof b, "%d", brk_fb);
        app_say("FEEDBACK", b);
    } else {
        int nv = brk_filter + dir * (step > 2 ? 2 : 1);
        brk_filter = nv < -64 ? -64 : nv > 64 ? 64 : nv;
        if (brk_filter == 0) snprintf(b, sizeof b, "OFF");
        else snprintf(b, sizeof b, "%s %d", brk_filter < 0 ? "LP" : "HP", brk_filter < 0 ? -brk_filter : brk_filter);
        app_say("FILTER", b);
    }
    live_dirty = 1;
    return 1;
}
/* AUTO DJ steering: with AUTO PLAY on and the hand off
 * VARIATION for 32 bars, the variation cycles by phrase —
 * the AU doctrine (the hand's turn holds, then the set steers) */
static int breaks_eff_variation(void)
{
    if (r36s_autoplay_on() && (long)(r36s_beat_tick() / 96u) >= brk_var_hold_bar) {
        int phrase = (int)(r36s_beat_tick() / 384u);
        return 32 + (phrase % 4) * 32;   /* 32, 64, 96, 127, ... */
    }
    return brk_var;
}

/* the track in the mix: called from both render loops after
 * macro_mix. No loop bound: the PCM is not touched at all (the
 * audio identity gate's silence is this early return). Muted or
 * at level 0 the engine is not rendered either — the pattern
 * pauses, as a muted track should. */
static void breaks_mix(int16_t *pcm, int frames)
{
    macro_voice_t *v = breaks_ensure_voice();
    if (!v || breaks_file < 0) { ps_breaks_meter(0.0f); return; }
    if (ps_breaks_mute_now() || ps_breaks_level_now() <= 0) { ps_breaks_meter(0.0f); return; }
    float out[256], aux[256];
    float gain = ps_breaks_level_now() / 100.0f;
    float peak = 0.0f;
    macro_voice_params(v, brk_warp / 127.0f, breaks_eff_variation() / 127.0f,
                       brk_fb / 127.0f, (brk_filter + 64) / 128.0f);
    warp_breaks_set_roll(v, brk_rate, brk_flavour);
    for (int off = 0; off < frames; off += 256) {
        int chunk = frames - off > 256 ? 256 : frames - off;
        macro_voice_render(v, out, aux, (uint32_t)chunk);
        for (int i = 0; i < chunk; i++) {
            float s = out[i] * gain;
            float a = s < 0 ? -s : s;
            if (a > peak) peak = a;
            int32_t m = (int32_t)(s * 32767.0f);
            int32_t l = pcm[(off + i) * 2] + m, r = pcm[(off + i) * 2 + 1] + m;
            pcm[(off + i) * 2] = (int16_t)(l < -32768 ? -32768 : l > 32767 ? 32767 : l);
            pcm[(off + i) * 2 + 1] = (int16_t)(r < -32768 ? -32768 : r > 32767 ? 32767 : r);
        }
    }
    ps_breaks_meter(peak);
}

/* --- the page --- */
static void render_breaks(void)
{
    warp_breaks_read_t rd;
    macro_voice_t *v = breaks_ensure_voice();
    if (v) warp_breaks_read(v, &rd); else memset(&rd, 0, sizeof rd);

    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));
    hostpage_frame();
    frm_push_clip(4, 4, 632, 54);
    ftext(8, 6, 2, C_TEXT, "BREAKS");
    {
        int x = 8 + ftext_w("BREAKS", 2) + 8;
        ftext(x, 6, 2, C_DIMT, page_pos_text());
    }
    ftext(8, 44, 2, C_DIMT, "THE LOOP, CHOPPED LIVE - 32 SLICES, TWO VOICES");
    frm_pop();

    if (!rd.has_loop) {
        frm_push_clip(4, 200, 632, 120);
        ftext(8, 210, 2, BRK_GREEN, "NO BREAK");
        ftext(8, 240, 2, C_TEXT, "LOOPS IN Warp/samples/breaks/");
        ftext(8, 276, 1, C_DIMT, "FOUR BARS OF 4/4 EACH - THEY ARE STRETCHED TO THE SET TEMPO");
        frm_pop();
        el_knob_strip();
        return;
    }

    /* the loop's name and number */
    frm_push_clip(4, 58, 632, 26);
    {
        char b[96], lbl[48];
        vstep_bed_label_generic(samples_break_name(breaks_file), lbl, sizeof lbl);
        snprintf(b, sizeof b, "%s  -  BREAK %d OF %d", lbl, breaks_file + 1, samples_breaks());
        ftext(8, 62, 2, C_TEXT, b);
    }
    frm_pop();

    /* the 32-slice strip: four rows of eight (the four bars).
     * The playhead's cell is lit green, the cursor's is framed
     * amber; a warped eighth carries its letter (S stretch,
     * H half-speed) and every cell names the slice it sounds. */
    for (int e = 0; e < 32; e++) {
        int cx = 10 + (e % 8) * 78, cy = 92 + (e / 8) * 40;
        int playing = (e == rd.play_eighth), cursor = (e == brk_cursor);
        if (playing) frect(cx, cy, 74, 34, BRK_GREEN);
        fborder(cx, cy, 74, 34, cursor ? 2 : 1, cursor ? BR_AMBER : BR_RULE);
        {
            char n[8], s[8];
            snprintf(n, sizeof n, "%d", e + 1);
            ftext(cx + 4, cy + 4, 1, playing ? BR_FIELD : C_DIMT, n);
            snprintf(s, sizeof s, "%d", (int)rd.slice_of[e] + 1);
            ftext(cx + 4, cy + 20, 1, playing ? BR_FIELD : C_TEXT, s);
            if (rd.warp_of[e])
                ftext(cx + 58, cy + 20, 1, playing ? BR_FIELD : BR_AMBER,
                      rd.warp_of[e] == 1 ? "S" : "H");
        }
    }

    /* the state rows */
    frm_push_clip(4, 256, 632, 118);
    {
        char b[128];
        snprintf(b, sizeof b, "PATTERN VAR %d WARP %d%s", rd.gen_var, rd.gen_warp,
                 rd.frozen ? "  -  FREEZE ON" : "");
        ftext(8, 260, 2, C_TEXT, b);
        if (rd.roll_fx >= 0)
            snprintf(b, sizeof b, "%s x%d  -  ROLL %s %s", brk_fx_names[rd.roll_fx],
                     rd.roll_count, brk_rate_names[brk_rate], brk_flavour_names[brk_flavour]);
        else if (rd.held_fx >= 0)
            snprintf(b, sizeof b, "HOLDING %s  -  ROLL %s %s", brk_fx_names[rd.held_fx],
                     brk_rate_names[brk_rate], brk_flavour_names[brk_flavour]);
        else
            snprintf(b, sizeof b, "ROLL %s  -  REPEAT %s", brk_rate_names[brk_rate],
                     brk_flavour_names[brk_flavour]);
        ftext(8, 288, 2, C_TEXT, b);
        snprintf(b, sizeof b, "LO-FI %s", brk_lofi_names[brk_lofi]);
        ftext(8, 316, 2, C_TEXT, b);
        ftext(8, 348, 1, C_DIMT, "STICK CURSOR - A FIRE - X REPEAT Y BUILD B STRETCH L1 ECHO");
        ftext(8, 362, 1, C_DIMT, "R1 LO-FI - FN FREEZE - DPAD RATE + FLAVOUR - RS-X FILE - STICK PAST THE END LEAVES");
    }
    frm_pop();
    el_knob_strip();   /* the frame (the page's knobs ride the strip) */
}
