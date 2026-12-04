/* ------------------------------------------------------- calib (v19) --- */
/* The button calibration / diagnostic page: what the device actually
 * sends. Asked for 2026-12-03 ("maybe a button calib would be
 * useful") — this is how the PLAY problem gets diagnosed (part 4):
 * if START emits something other than BTN_START, the log shows it
 * here instead of a silent nothing.
 *
 * Reach: the page cycle, one SELECT step past HOOKS (GLOBAL -> VIS
 * -> HOOKS -> CALIB); D-pad left from CALIB goes back to HOOKS, and
 * any firmware page change closes it (calib_poll, after every
 * app_frame — the same host-page pattern as VIS/HOOKS). It never
 * interferes with normal play: the recorders only watch (they log,
 * they never consume an event), and the page only opens when the
 * user steps to it.
 *
 * What it shows: every evdev event, live on screen and in the host
 * log (fsynced, like every log line since v12) — key name + evdev
 * code + PRESS/RELEASE, and axis name + raw value + min/max/centre
 * + the normalised state (+/-/REST). Keys are recorded on every
 * press/release; axes only when their normalised state changes
 * (rest / pushed one way / pushed the other), so a held stick does
 * not flood the list — but the live axis readout at the bottom is
 * updated on every axis event, so the current value is always shown.
 * A clears the event list. The log lines are the same text, so a
 * device log alone diagnoses a button even without the screen. */
#include <linux/input-event-codes.h>

#define CALIB_NEV 18
static int calib_active = 0;   /* also tentatively declared before render_frame() */
static int calib_enter_page;
struct calib_ev { uint32_t ms; int code; int value; int state; int mn, mx, flat, have; int is_abs; };
static struct calib_ev calib_evs[CALIB_NEV];
static int calib_nev;
static int calib_last_state[6] = { -1, -1, -1, -1, -1, -1 };   /* per raw ABS code (ABS_X..ABS_RZ), -1 = unseen */
static int calib_ax_val[6], calib_ax_mn[6], calib_ax_mx[6], calib_ax_flat[6], calib_ax_have[6], calib_ax_state[6];
static int calib_held_code[8];
static int calib_nheld;

static const char *calib_key_name(int code)
{
    switch (code) {
    case BTN_SOUTH: return "A";
    case BTN_EAST: return "B";
    case BTN_NORTH: return "X";
    case BTN_WEST: return "Y";
    case BTN_TL: return "L1";
    case BTN_TR: return "R1";
    case BTN_TL2: return "L2";
    case BTN_TR2: return "R2";
    case BTN_START: return "START";
    case BTN_SELECT: return "SELECT";
    case BTN_MODE: return "MENU";
    case BTN_THUMBL: return "L3";
    case BTN_THUMBR: return "R3";
    /* v21: the GO-Super Gamepad's system buttons (0x2c0..0x2c4) — named
     * here so CALIB shows START/SELECT/MENU/L3/R3 instead of bare codes. */
    case BTN_TRIGGER_HAPPY1: return "SELECT";
    case BTN_TRIGGER_HAPPY2: return "START";
    case BTN_TRIGGER_HAPPY3: return "L3";
    case BTN_TRIGGER_HAPPY4: return "R3";
    case BTN_TRIGGER_HAPPY5: return "MENU";
    case BTN_DPAD_UP: return "D-UP";
    case BTN_DPAD_DOWN: return "D-DOWN";
    case BTN_DPAD_LEFT: return "D-LEFT";
    case BTN_DPAD_RIGHT: return "D-RIGHT";
    case KEY_UP: return "K-UP";
    case KEY_DOWN: return "K-DOWN";
    case KEY_LEFT: return "K-LEFT";
    case KEY_RIGHT: return "K-RIGHT";
    case KEY_ENTER: return "ENTER";
    case KEY_ESC: return "ESC";
    case KEY_VOLUMEUP: return "VOL+";
    case KEY_VOLUMEDOWN: return "VOL-";
    case KEY_PLAYPAUSE: return "PLAYPAUSE";
    case KEY_PLAY: return "PLAY";
    case KEY_POWER: return "POWER";
    default: return NULL;
    }
}
static const char *calib_axis_name(int code)
{
    switch (code) {
    case ABS_X: return "LX";
    case ABS_Y: return "LY";
    case ABS_Z: return "Z";
    case ABS_RX: return "RX";
    case ABS_RY: return "RY";
    case ABS_RZ: return "RZ";
    default: return NULL;
    }
}
static void calib_push(struct calib_ev *e)
{
    if (calib_nev < CALIB_NEV) {
        calib_evs[calib_nev++] = *e;
    } else {
        memmove(calib_evs, calib_evs + 1, sizeof(struct calib_ev) * (CALIB_NEV - 1));
        calib_evs[CALIB_NEV - 1] = *e;
    }
    live_dirty = 1;
}
/* Called from ev_key for every press/release (before the idle check,
 * so even an idle-swallowed input is recorded). */
static void calib_note_key(int code, int press)
{
    char name[16];
    const char *n = calib_key_name(code);
    if (n) snprintf(name, sizeof name, "%s", n);
    else snprintf(name, sizeof name, "0x%03x", code);
    logmsg("calib: key %-10s 0x%03x %s\n", name, code, press ? "PRESS" : "RELEASE");
    if (press) {
        int found = 0;
        for (int i = 0; i < calib_nheld; i++) if (calib_held_code[i] == code) found = 1;
        if (!found && calib_nheld < 8) calib_held_code[calib_nheld++] = code;
    } else {
        for (int i = 0; i < calib_nheld; i++)
            if (calib_held_code[i] == code) { calib_held_code[i] = calib_held_code[--calib_nheld]; break; }
    }
    struct calib_ev e = { now_ms, code, press, 0, 0, 0, 0, 0, 0 };
    calib_push(&e);
}
/* Called from ev_abs after the state is computed, with the range the
 * handler read at open time. Records only state changes; the live
 * readout is updated on every call. */
static void calib_note_abs(int code, int value, int state, int mn, int mx, int flat, int have)
{
    if (code < ABS_X || code > ABS_RZ) return;
    int i = code - ABS_X;
    calib_ax_val[i] = value; calib_ax_mn[i] = mn; calib_ax_mx[i] = mx;
    calib_ax_flat[i] = flat; calib_ax_have[i] = have; calib_ax_state[i] = state;
    if (calib_last_state[i] == state) return;
    calib_last_state[i] = state;
    const char *n = calib_axis_name(code);
    int centre = have ? (mn + mx) / 2 : 0;
    logmsg("calib: axis %-3s %5d (%d..%d c%d flat %d) %s\n", n ? n : "ABS",
           value, mn, mx, centre, flat, state == 0 ? "REST" : state == 1 ? "+" : "-");
    struct calib_ev e = { now_ms, code, value, state, mn, mx, flat, have, 1 };
    calib_push(&e);
}
static void calib_open(void)
{
    calib_active = 1;
    calib_enter_page = r36s_page_now();
    live_dirty = 1;
    logmsg("calib: CALIB page on (SELECT right past HOOKS)\n");
}
static void calib_close(void)
{
    calib_active = 0;
    live_dirty = 1;
    logmsg("calib: CALIB page off\n");
}
static void calib_poll(void)
{
    if (!calib_active) return;
    if (r36s_page_now() != calib_enter_page) {
        calib_close();
        logmsg("calib: CALIB page off (firmware page changed to %s)\n", r36s_page_name());
    }
}
static void calib_clear(void)
{
    calib_nev = 0;
    live_dirty = 1;
    logmsg("calib: event list cleared\n");
}
static void render_calib(void)
{
    frect(0, 0, 640, 480, 0x0000);
    /* title row: CALIB + the world name in the firmware's rainbow,
     * beat count at the right (the VIS/HOOKS chrome). */
    ftext(8, 6, 2, C_TEXT, "CALIB");
    {
        int mx = 8 + ftext_w("CALIB", 2) + 8;
        const char *w = ps_world_name(ps_world_now());
        for (int i = 0; w[i]; i++, mx += 8)
            ftext(mx, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
    }
    {
        char beat[24];
        snprintf(beat, sizeof beat, "BEAT %u", (unsigned)(r36s_beat_tick() / 24u));
        ftext(640 - 8 - ftext_w(beat, 2), 6, 2, C_DIMT, beat);
    }
    ftext(8, 44, 1, C_DIMT, "BUTTON / AXIS DIAGNOSTIC - EVERY EVENT IS LOGGED (fsync)");
    /* the event list, oldest at the top. */
    for (int i = 0; i < calib_nev; i++) {
        char buf[96];
        struct calib_ev *e = &calib_evs[i];
        if (!e->is_abs) {
            /* a key event */
            const char *n = calib_key_name(e->code);
            if (n) snprintf(buf, sizeof buf, "%6u  %-10s %s", (unsigned)e->ms, n, e->value ? "PRESS" : "RELEASE");
            else snprintf(buf, sizeof buf, "%6u  0x%03x      %s", (unsigned)e->ms, e->code, e->value ? "PRESS" : "RELEASE");
        } else {
            const char *n = calib_axis_name(e->code);
            int centre = e->have ? (e->mn + e->mx) / 2 : 0;
            snprintf(buf, sizeof buf, "%6u  %-3s %5d  (%d..%d c%d) %s", (unsigned)e->ms,
                     n ? n : "ABS", e->value, e->mn, e->mx, centre,
                     e->state == 0 ? "REST" : e->state == 1 ? "+" : "-");
        }
        ftext(8, 64 + i * 12, 1, C_TEXT, buf);
    }
    /* held keys, then the live axis readout (LX/LY/RX/RY; Z/RZ are
     * the fallback when a layout reports the right stick there). */
    {
        char buf[96];
        int x = 8;
        ftext(8, 292, 1, C_DIMT, "HELD:");
        if (!calib_nheld) {
            ftext(8 + ftext_w("HELD: ", 1), 292, 1, C_TEXT, "(none)");
        } else {
            for (int i = 0; i < calib_nheld; i++) {
                const char *n = calib_key_name(calib_held_code[i]);
                if (n) snprintf(buf, sizeof buf, "%s ", n);
                else snprintf(buf, sizeof buf, "0x%03x ", calib_held_code[i]);
                ftext(x + ftext_w("HELD: ", 1), 292, 1, C_TEXT, buf);
                x += ftext_w(buf, 1);
            }
        }
    }
    {
        static const int ax_code[4] = { ABS_X, ABS_Y, ABS_RX, ABS_RY };
        static const int ax_fallback[4] = { -1, -1, ABS_Z, ABS_RZ };
        static const char *ax_name[4] = { "LX", "LY", "RX", "RY" };
        for (int a = 0; a < 4; a++) {
            int i = ax_code[a] - ABS_X;
            if (!calib_ax_have[i] && ax_fallback[a] >= 0) i = ax_fallback[a] - ABS_X;
            char buf[96];
            if (calib_ax_have[i])
                snprintf(buf, sizeof buf, "%s %5d  (%d..%d c%d flat %d) %s", ax_name[a],
                         calib_ax_val[i], calib_ax_mn[i], calib_ax_mx[i],
                         (calib_ax_mn[i] + calib_ax_mx[i]) / 2, calib_ax_flat[i],
                         calib_ax_state[i] == 0 ? "REST" : calib_ax_state[i] == 1 ? "+" : "-");
            else
                snprintf(buf, sizeof buf, "%s -----  (no events yet)", ax_name[a]);
            ftext(8, 308 + a * 12, 1, C_TEXT, buf);
        }
    }
    /* v20: play/pause state indicator, above the footer. */
    play_ind_draw(8, 432, 1);
    ftext(8, 448, 1, C_DIMT, "D-PAD L/R PAGE   A CLEAR   START+SEL 2x QUIT");   /* v20: two-step quit — press twice */
    /* v23: credit line — the CALIB page has the room. Deliberate:
     * do not remove in the name scrub (see RELEASE-v23.md). */
     * (The 3x5 font has no '&', so this reads "and".) */
    ftext(8, 464, 1, C_HELD, "WARP - built by Ian and Indigo");
}
