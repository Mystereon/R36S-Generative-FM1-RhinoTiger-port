/* ------------------------------------------------------------- idle (v18) --- */
/* The idle screensaver: 60 s with no input (no button, stick, or
 * D-pad activity) jumps to the VIS page and auto-cycles the
 * visualisation mode every 30 s (through all 44 modes, wrapping).
 * Any input exits idle immediately and returns to the page the user
 * was on (restoring the previous page/mode); while idle-cycling,
 * pressing A still cycles manually (and resets the 30 s cycle
 * timer); any other input also exits idle. The idle timer resets on
 * any input. Idle cycling does not interfere with the hook rotation
 * (rotation is driven by AUTO PLAY chapters, independent of idle)
 * or with AUTO PLAY.
 *
 * How it hooks in: ev_key/ev_abs (the evdev path) and script_apply
 * (the script path) call idle_on_input() on every input, and
 * idle_poll() is called once per main-loop iteration, next to
 * vis_poll()/hooks_poll(). The firmware page is never changed by
 * idle — idle only switches the host overlay to VIS — so restoring
 * the previous page is just restoring the host overlay state
 * (vis_active/hooks_active/calib_active/macro_active/dice_active/
 * vis_mode/hook_sel). The hook keeps playing while idle (v26: it is
 * a track now, not a page effect — like the MACRO track, idle only
 * parks its overlay and restores it, and rotation keeps picking a
 * new hook at each chapter change). The waking input is swallowed
 * (a screensaver wake, not an action); the next input acts
 * normally.
 *
 * v27: the time-to-idle is a knob now (CALIB page, D-pad U/D):
 * OFF (the screensaver never kicks in), 30 s, 60 s, 2 min, 5 min,
 * 10 min. Default 60 s — a fresh v27 behaves exactly like v26.
 * The choice persists in warp.store2 (OBJ_TIMEOUT, app.h) and is
 * re-applied at boot before AUTO PLAY starts (idle_timeout_boot,
 * from main()). The 30 s auto-cycle while idle (IDLE_CYCLE_MS) is
 * untouched — the knob only sets the time-to-idle. While idle the
 * VIS is the pure picture: no title row, no info block, no beat
 * border (render_vis gates all three on !idle_active).
 * v28: the knob moved to the GLOBAL page, K1 (the LIGHTS knob,
 * dead on the R36S — no per-key LEDs — made way for it). The
 * store object, the boot re-apply and the step order are
 * unchanged; only the control moved. The three helpers the
 * firmware's knob_turn needs (name/idx/step) are non-static now
 * so app.c can call them (extern, like genre_lock_on).
 *
 * v29e: CYCLE — a toggle on the VIS page (B there; its state
 * shows in the VIS page's lower strip). CYCLE on (the default)
 * is exactly the behaviour above; CYCLE off, the screensaver
 * never auto-cycles: it stays on the picture it entered with
 * until input wakes it. B joins A as an in-saver stepper (step
 * by hand, stay in the picture) whether CYCLE is on or off.
 * The flag persists in the same store record as the timeout
 * (see the persistence block below). The saver itself stays
 * FRAMELESS — pure picture, no strip, no text (the v27 rule);
 * the frame Ian asked for in v29e is on the pages, not here. */
#define IDLE_CYCLE_MS 30000u
/* v27: the idle timeout steps (v28: the GLOBAL page K1 knob). The index
 * is the persisted value; the ms table is the screensaver's. */
#define IDLE_TIMEOUT_NSTEPS 6
static const uint32_t idle_timeout_ms_tab[IDLE_TIMEOUT_NSTEPS] = { 0u, 30000u, 60000u, 120000u, 300000u, 600000u };
static const char *const idle_timeout_name_tab[IDLE_TIMEOUT_NSTEPS] = { "OFF", "30s", "60s", "2min", "5min", "10min" };
static int idle_timeout_idx = 2;   /* default 60 s (v26 behaviour) */
static uint32_t idle_timeout_ms_now(void) { return idle_timeout_ms_tab[idle_timeout_idx]; }
/* v28: non-static — the firmware's GLOBAL K1 knob_turn calls these. */
const char *idle_timeout_name_now(void) { return idle_timeout_name_tab[idle_timeout_idx]; }
int idle_timeout_idx_now(void) { return idle_timeout_idx; }
/* --- persistence: warp.store2 (OBJ_TIMEOUT, app.h — added by the
 * v27 idle-timeout patch, so the object number follows the enum,
 * not a literal) — the timeout step index.
 * v29e: the record's first reserved byte now carries the VIS
 * CYCLE flag (cycle_off): whether the idle screensaver may
 * auto-cycle the picture. It is stored INVERTED (0 = cycle on)
 * so a v29d record — which wrote zeros there — loads with CYCLE
 * ON, exactly the v29d behaviour; the timeout index is untouched
 * by the change, so migration is free in both directions. --- */
#define IDLE_TIMEOUT_STORE_OBJ OBJ_TIMEOUT
typedef struct { uint8_t idx, cycle_off, reserved[2]; } idle_timeout_store_t;
static int vis_cycle = 1;   /* v29e: CYCLE on at boot (v29d behaviour) unless the store says off */
static int idle_timeout_store_pack(uint8_t idx, uint8_t cycle_off, idle_timeout_store_t *st)
{
    if (!st || idx >= IDLE_TIMEOUT_NSTEPS) return -1;
    st->idx = idx;
    st->cycle_off = cycle_off ? 1 : 0;
    st->reserved[0] = st->reserved[1] = 0;
    return 0;
}
static int idle_timeout_store_unpack(const idle_timeout_store_t *st, size_t n, int *idx, int *cycle_off)
{
    if (!st || n != sizeof(idle_timeout_store_t) || st->idx >= IDLE_TIMEOUT_NSTEPS) return -1;
    if (idx) *idx = st->idx;
    if (cycle_off) *cycle_off = st->cycle_off ? 1 : 0;
    return 0;
}
static void idle_timeout_save(void)
{
    idle_timeout_store_t st;
    if (idle_timeout_store_pack((uint8_t)idle_timeout_idx, (uint8_t)!vis_cycle, &st) != 0) return;
    if (plat_store_save(IDLE_TIMEOUT_STORE_OBJ, &st, sizeof st) == 0)
        logmsg("idle: saved timeout %s, cycle %s\n", idle_timeout_name_now(),
               vis_cycle ? "on" : "off");
}
static int idle_timeout_load_saved(int *idx, int *cycle_off)
{
    idle_timeout_store_t st;
    int n = plat_store_load(IDLE_TIMEOUT_STORE_OBJ, &st, sizeof st);
    if (n != (int)sizeof st) return -1;
    return idle_timeout_store_unpack(&st, (size_t)n, idx, cycle_off);
}
/* Boot: re-apply the stored timeout (and the CYCLE flag), if any
 * (called from main(), after app_init, so it lands before AUTO
 * PLAY's default start). */
static void idle_timeout_boot(void)
{
    int idx = 2, cycle_off = 0;
    if (idle_timeout_load_saved(&idx, &cycle_off) != 0) return;
    idle_timeout_idx = idx;
    vis_cycle = !cycle_off;
    logmsg("idle: restored timeout %s, cycle %s\n", idle_timeout_name_now(),
           vis_cycle ? "on" : "off");
}
/* v29e: the VIS CYCLE toggle (B on the VIS page; the state shows
 * in the VIS page's lower strip). CYCLE on = v29d behaviour (the
 * screensaver auto-cycles every 30 s); off = the screensaver
 * stays on the picture it entered with, indefinitely. Stepping by
 * hand (A or B in the saver) works either way. */
static int vis_cycle_on(void) { return vis_cycle; }
static void vis_cycle_toggle(void)
{
    vis_cycle = !vis_cycle;
    idle_timeout_save();
    logmsg("vis: CYCLE %s (the screensaver %s)\n", vis_cycle ? "ON" : "OFF",
           vis_cycle ? "auto-cycles every 30 s" : "holds one picture");
}
/* Set by index (clamped — the script "timeout:N" path); a change
 * saves at once, so it survives the next boot. */
static void idle_timeout_set_idx(int i)
{
    if (i < 0) i = 0;
    if (i >= IDLE_TIMEOUT_NSTEPS) i = IDLE_TIMEOUT_NSTEPS - 1;
    if (i == idle_timeout_idx) return;
    idle_timeout_idx = i;
    idle_timeout_save();
    logmsg("idle: timeout set to %s\n", idle_timeout_name_now());
}
/* Step the knob (wrapping, like the HOOKS/GENRE lists) — the GLOBAL
 * page's K1 path (v27: CALIB D-pad U/D; v28: the knob moved). */
void idle_timeout_step(int d)
{
    int i = idle_timeout_idx + d;
    if (i < 0) i += IDLE_TIMEOUT_NSTEPS;
    if (i >= IDLE_TIMEOUT_NSTEPS) i -= IDLE_TIMEOUT_NSTEPS;
    idle_timeout_set_idx(i);
}
static int idle_active;
static uint32_t idle_last_input_ms;
static uint32_t idle_next_cycle_ms;
static int idle_prev_vis, idle_prev_hooks, idle_prev_calib, idle_prev_macro, idle_prev_dice, idle_prev_mode;
static void idle_note_input(void) { idle_last_input_ms = now_ms; }
static void idle_enter(void)
{
    idle_prev_vis = vis_active;
    idle_prev_hooks = hooks_active;
    idle_prev_calib = calib_active;
    idle_prev_macro = macro_active;   /* v24-p1: park the MACRO overlay (the track keeps playing) */
    idle_prev_dice = dice_active;
    idle_prev_mode = vis_mode;
    hooks_active = 0;
    calib_active = 0;
    macro_active = 0;
    dice_active = 0;
    vis_active = 1;
    /* v28: anchor the VIS to the page it entered from. vis_poll
     * closes VIS when the firmware page differs from
     * vis_enter_page, and only vis_open sets that — without this
     * the idle VIS is closed on the next frame whenever idle
     * enters from any page but MAIN or VIS (the v28 proof caught
     * it: entering idle from GLOBAL logged the screensaver on,
     * then "VIS page off" one line later, and the end-of-run PPM
     * showed GLOBAL instead of the VIS). */
    vis_enter_page = r36s_page_now();
    idle_active = 1;
    idle_next_cycle_ms = now_ms + IDLE_CYCLE_MS;
    live_dirty = 1;
    logmsg("idle: %u s no input — screensaver on (VIS, cycling every 30 s)\n",
           (unsigned)(idle_timeout_ms_now() / 1000u));
}
static void idle_exit(void)
{
    vis_steer_lx = vis_steer_ly = vis_steer_rx = vis_steer_ry = 0.0f;   /* VIS rollout: steering dies with idle */
    vis_active = idle_prev_vis;
    hooks_active = idle_prev_hooks;
    calib_active = idle_prev_calib;
    macro_active = idle_prev_macro;   /* v24-p1: restore the MACRO overlay */
    dice_active = idle_prev_dice;
    vis_mode = idle_prev_mode;
    idle_active = 0;
    live_dirty = 1;
    logmsg("idle: input — screensaver off, back to %s\n",
           idle_prev_calib ? "CALIB" : idle_prev_macro ? "MACRO" : idle_prev_dice ? "DICE" : idle_prev_hooks ? "HOOKS" : idle_prev_vis ? "VIS" : r36s_page_name());
}
static void idle_poll(uint32_t now)
{
    if (!idle_active) {
        uint32_t to = idle_timeout_ms_now();
        if (to && (int32_t)(now - idle_last_input_ms) >= (int32_t)to)
            idle_enter();
    } else if ((int32_t)(now - idle_next_cycle_ms) >= 0) {
        /* v29e: CYCLE off — the picture holds indefinitely; keep
         * pushing the deadline forward so turning CYCLE back on
         * resumes with a fresh 30 s, never an instant jump. */
        if (!vis_cycle) {
            idle_next_cycle_ms = now + IDLE_CYCLE_MS;
            return;
        }
        vis_mode_cycle();
        idle_next_cycle_ms = now + IDLE_CYCLE_MS;
        logmsg("idle: auto-cycle to %s\n", vis_mode_names[vis_mode]);
    }
}
/* Called from the input paths (ev_key/ev_abs/script_apply) when a
 * key/button/stick event arrives. Returns 1 if the event was
 * consumed (idle handled it — the caller must not act on it). */
static int idle_on_input(int code, int press)
{
    if (!idle_active) { idle_note_input(); return 0; }
    if (code == BTN_SOUTH) {
        /* wf12 s8: A while idle fires a MELD PULSE on demand (the
         * same trigger path as a phrase cut — vis_meld_probe_fire
         * wraps vis_meld_trigger) and stays in the picture; the
         * mode does NOT change (mode stepping is D-pad L/R and B
         * now). Resets the 30 s cycle timer. The release is
         * ignored. (Pre-WF12, A cycled the mode; that job moved.) */
        if (press) {
            vis_meld_probe_fire(0.55f);
            idle_next_cycle_ms = now_ms + IDLE_CYCLE_MS;
            logmsg("idle: A — meld pulse (mode %s held)\n", vis_mode_names[vis_mode]);
        }
        return 1;
    }
    if (code == BTN_DPAD_LEFT || code == BTN_DPAD_RIGHT) {
        /* wf12 s8: D-pad L/R steps the VIS mode (prev/next of the
         * 11) WITHOUT leaving fullscreen VIS. U/D keep exiting,
         * as before — they fall through to the wake below. */
        if (press) {
            vis_mode_step(code == BTN_DPAD_RIGHT ? +1 : -1);
            idle_next_cycle_ms = now_ms + IDLE_CYCLE_MS;
            logmsg("idle: D-pad — step to %s, staying in VIS\n", vis_mode_names[vis_mode]);
        }
        return 1;
    }
    if (code == BTN_EAST) {
        /* v29e: B while idle: step to the next VIS mode by hand
         * and stay in the picture — the second input that never
         * wakes the saver. Works whether CYCLE is on or off
         * (stepping by hand is always allowed); like A, it resets
         * the 30 s cycle timer. The release is ignored. */
        if (press) {
            vis_mode_cycle();
            idle_next_cycle_ms = now_ms + IDLE_CYCLE_MS;
            logmsg("idle: B — manual step to %s\n", vis_mode_names[vis_mode]);
        }
        return 1;
    }
    /* any other input: exit idle and swallow the waking input. */
    idle_exit();
    idle_note_input();
    return 1;
}
