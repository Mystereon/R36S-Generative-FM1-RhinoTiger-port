/* ------------------------------------------------------------- idle (v18) --- */
/* The idle screensaver: 60 s with no input (no button, stick, or
 * D-pad activity) jumps to the VIS page and auto-cycles the
 * visualisation mode every 30 s (through all 26 modes, wrapping).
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
 * (vis_active/hooks_active/calib_active/vis_mode/hook_sel). If the user was on
 * HOOKS with a hook playing, the hook is stopped when idle fires
 * (hook_select(OFF), as when leaving the page) and resumed on exit.
 * The waking input is swallowed (a screensaver wake, not an action);
 * the next input acts normally. */
#define IDLE_TIMEOUT_MS 60000u
#define IDLE_CYCLE_MS 30000u
static int idle_active;
static uint32_t idle_last_input_ms;
static uint32_t idle_next_cycle_ms;
static int idle_prev_vis, idle_prev_hooks, idle_prev_calib, idle_prev_mode, idle_prev_hook;
static void idle_note_input(void) { idle_last_input_ms = now_ms; }
static void idle_enter(void)
{
    idle_prev_vis = vis_active;
    idle_prev_hooks = hooks_active;
    idle_prev_calib = calib_active;
    idle_prev_mode = vis_mode;
    idle_prev_hook = hook_sel;
    if (hooks_active) hook_select(HOOK_OFF);   /* stops the hook, as leaving the page does */
    hooks_active = 0;
    calib_active = 0;
    vis_active = 1;
    idle_active = 1;
    idle_next_cycle_ms = now_ms + IDLE_CYCLE_MS;
    live_dirty = 1;
    logmsg("idle: 60 s no input — screensaver on (VIS, cycling every 30 s)\n");
}
static void idle_exit(void)
{
    vis_active = idle_prev_vis;
    hooks_active = idle_prev_hooks;
    calib_active = idle_prev_calib;
    vis_mode = idle_prev_mode;
    idle_active = 0;
    if (idle_prev_hooks && idle_prev_hook != HOOK_OFF)
        hook_select(idle_prev_hook);   /* resume the hook that was playing */
    live_dirty = 1;
    logmsg("idle: input — screensaver off, back to %s\n",
           idle_prev_calib ? "CALIB" : idle_prev_hooks ? "HOOKS" : idle_prev_vis ? "VIS" : r36s_page_name());
}
static void idle_poll(uint32_t now)
{
    if (!idle_active) {
        if ((int32_t)(now - idle_last_input_ms) >= (int32_t)IDLE_TIMEOUT_MS)
            idle_enter();
    } else if ((int32_t)(now - idle_next_cycle_ms) >= 0) {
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
        /* A while idle: cycle the VIS mode manually and reset the
         * 30 s cycle timer; stay idle. The release is ignored. */
        if (press) {
            vis_mode_cycle();
            idle_next_cycle_ms = now_ms + IDLE_CYCLE_MS;
            logmsg("idle: A — manual cycle to %s\n", vis_mode_names[vis_mode]);
        }
        return 1;
    }
    /* any other input: exit idle and swallow the waking input. */
    idle_exit();
    idle_note_input();
    return 1;
}
