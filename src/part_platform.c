/* ------------------------------------------------------- platform (v10) --- */
/* The R36S platform layer: the ~15 plat_* functions the app calls, the
 * touch shims over evdev state, and the file-backed settings store.
 * Nothing here touches the app's sources: the app reads this state
 * through plat.h only. The panel state is plain host variables now
 * (v9 kept it in the wasm module's memory); the function names are
 * v9's so the live layer / evdev / script code below is unchanged. */

/* v9's panel enum names (the spliced evdev/script code below uses
 * them); plat.h spells them B_OCTDN/B_OCTUP and EN_* — same values,
 * same order (B_FX..B_REC are spelled the same in both). */
#define B_OCTM B_OCTDN
#define B_OCTP B_OCTUP
#define E_SELECT EN_SELECT
#define E_ALGO EN_ALGO
#define E_PRESET EN_PRESET
#define E_K1 EN_K1
#define E_K2 EN_K2
#define E_K3 EN_K3
#define E_K4 EN_K4
#define NBTN NB
#define NENC NE

static uint32_t now_ms;               /* wall ms (interactive) or rendered ms (headless) */

/* --- the panel: buttons, keys, encoders, MASTER (plat.h B_* / EN_*) --- */
static uint32_t buttons_held;         /* held: bit B_* (what the firmware sees) */
static uint32_t buttons_want;         /* v18: the true pressed state (hardware/script) */
static uint32_t keys_held;            /* held: bit k = key k (0 = F3) */
static uint8_t key_vel[NKEYS];        /* velocity of each key's last press */
static int32_t enc_acc[NE];           /* detents since plat_enc last drained them */
static int32_t panel_master_v = 4096; /* MASTER 0..4096 (v9: 0..1023; v10 full scale) */

static void panel_press_button(int label)
{
    /* v18: PLAY (START) stops the music AND turns AUTO PLAY off, so it
     * stays stopped. AUTO PLAY re-stages the set at its beginning the
     * moment the music stops (au_tick: !ps_playing() -> au_top()), and
     * the user could not stop the music. Only when the music is playing
     * (a stop); starting the music leaves AUTO PLAY alone. au_stop(1)
     * is the firmware's own K1-off-while-playing (app.c: keep the knobs
     * where the set left them); the B_PLAY down-edge input() sees next
     * is what stops the music. */
    if (label == B_PLAY && ps_playing() && r36s_autoplay_on()) {
        r36s_autoplay_stop();
        logmsg("autoplay: PLAY pressed while playing — AUTO PLAY off, music stays stopped\n");
    }
    buttons_held |= 1u << label;
    buttons_want |= 1u << label;
}
static void panel_release_button(int label)
{
    /* v18: latch — do NOT clear buttons_held yet. The firmware only sees
     * a button if input() samples it while held, and a quick tap can
     * press+release between two input() calls: the interactive loop skips
     * input() while the renderer runs ahead and catches up (the sleep
     * branch), so a tap inside that window was invisible to the firmware
     * and PLAY looked dead. buttons_held stays set until the next input()
     * sample, then plat_buttons_sync() (called after app_frame /
     * app_input_only in both main loops) copies the true state in — so
     * the firmware always sees the down-edge, and the release follows on
     * the next sample. */
    buttons_want &= ~(1u << label);
}
/* v18: after input() has sampled the buttons (called after every
 * app_frame / app_input_only in both main loops), apply the true state. */
static void plat_buttons_sync(void)
{
    buttons_held = buttons_want;
}
static void panel_press_key(int k, int vel)
{
    if (k < 0 || k >= NKEYS) return;
    keys_held |= 1u << k;
    key_vel[k] = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel);
}
static void panel_release_key(int k)
{
    if (k < 0 || k >= NKEYS) return;
    keys_held &= ~(1u << k);
}
static void panel_enc(int role, int32_t detents)
{
    if (role < 0 || role >= NE) return;
    enc_acc[role] += detents;
}
static void panel_master(int32_t v)
{
    if (v < 0) v = 0;
    if (v > 4096) v = 4096;
    panel_master_v = v;
}
static int32_t panel_master_get(void)
{
    return panel_master_v;
}

/* --- clocks: plat_ms is the real wall clock (no sim clock in v10),
 * except in headless runs, where the virtual clock below makes it
 * read the rendered ms instead — v9's sim clock. Without it the logo
 * (timed by plat_ms) would never finish in a headless run that renders
 * 5 s of audio in 0.02 s of wall time, and boot_hold would silence
 * everything. The headless loop sets it each rendered ms; interactive
 * leaves it off (wall clock). --- */
static uint32_t virt_ms;
static int virt_clock_on;
static void plat_set_virt_clock(int on, uint32_t ms)
{
    virt_clock_on = on;
    virt_ms = ms;
}
static uint64_t plat_now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
uint32_t plat_ms(void)
{
    return virt_clock_on ? virt_ms : (uint32_t)(plat_now_ns() / 1000000ull);
}
uint32_t plat_ticks24(void)            /* 24 MHz ticks (PLAT_TICKS_PER_US = 24) */
{
    if (virt_clock_on) return virt_ms * 24000u;
    return (uint32_t)((plat_now_ns() * 24ull) / 1000ull);
}
uint32_t plat_buttons(void) { return buttons_held; }
uint32_t plat_keys(void) { return keys_held; }
int32_t plat_enc(int role)
{
    if (role < 0 || role >= NE) return 0;
    int32_t d = enc_acc[role];
    enc_acc[role] = 0;
    return d;
}
uint32_t plat_master(void) { return (uint32_t)panel_master_v; }
int plat_battery(void) { return -1; }           /* not read on the R36S */
int32_t plat_battery_raw(void) { return 0; }
int plat_headphones(void) { return -1; }        /* not read on the R36S */
/* Lights: the R36S has no per-key LEDs. The app calls plat_lights every
 * input pass; it is a no-op here (the live panel on the screen shows
 * the ECHO grid state instead). The rest are never called by the app. */
void plat_lights(uint32_t buttons, uint32_t keys, uint32_t dim_buttons, uint32_t dim_keys, int glow)
{
    (void)buttons; (void)keys; (void)dim_buttons; (void)dim_keys; (void)glow;
}
void plat_lights_mid(uint32_t buttons, uint32_t keys) { (void)buttons; (void)keys; }
void plat_dim_ns(uint32_t ns) { (void)ns; }
void plat_leds(uint32_t buttons, uint32_t keys) { (void)buttons; (void)keys; }
void plat_glow(int on) { (void)on; }
void plat_play_red(int red) { (void)red; }

/* --- MIDI: none on the R36S (no USB-MIDI host in this harness) --- */
int plat_midi_in(uint32_t *pkt, int *port) { (void)pkt; (void)port; return 0; }
uint32_t plat_midi_in_t24(void) { return plat_ticks24(); }
uint32_t plat_midi_in_from(void) { return 0; }
void plat_midi_send(uint32_t pkt, uint32_t to) { (void)pkt; (void)to; }
void plat_midi_out(uint32_t pkt) { (void)pkt; }
uint32_t plat_midi_out_room(uint32_t to) { (void)to; return 0; }
uint32_t plat_midi_out_link(void) { return 0; }
uint32_t plat_midi_count(int port, int out) { (void)port; (void)out; return 0; }
uint32_t plat_midi_ago(int port, int out) { (void)port; (void)out; return 0xFFFFFFFFu; }

/* --- second core: one core on the R36S (v10). plat_cpu2_set returns -1
 * so app_init skips ps_cores() and psy.c runs its single-core inline
 * fallback. A second core (atmos on a thread) is a v10.x optimisation,
 * not needed to prove the native port: the engine already runs full
 * speed on the FM-1's 320 MHz chip. --- */
int plat_cpu2_set(int on) { (void)on; return -1; }
int plat_cpu2_on(void) { return 0; }
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg) { (void)fn; (void)arg; return 0; }
int plat_cpu2_wait(void) { return 0; }
void plat_cpu2_sync(void) { }
int plat_cpu2_busy(void) { return 0; }
int plat_cpu2_gave_up(void) { return 0; }
uint32_t plat_cpu2_bad(void) { return 0; }
int plat_cpu2_barred(void) { return 0; }
uint32_t plat_cpu2_stack(void) { return 0; }

/* --- CPU load: smoothed like main_fm1.c's cpu_q12 (a 256-frame block's
 * budget is 256*1e6/44100 = 5805 us). native_render() (below) feeds
 * each block's render time in; plat_cpu_pct() is what the app's GLOBAL
 * page shows. --- */
static uint32_t cpu_q12;             /* load, 1/4096 of the block budget */
static void cpu_note_render_us(uint64_t us)
{
    uint32_t budget = APP_BLOCK * 1000000u / 44100u;
    cpu_q12 = (cpu_q12 * 15u + (uint32_t)(us * 4096u / budget) + 8u) / 16u;
}
uint32_t plat_cpu_pct(void)
{
    return (cpu_q12 * 100u + 2048u) >> 12;
}

/* --- touch: the keys' velocity/pressure, over the evdev key state.
 * evdev updates keys_held directly, so touch_poll has nothing to do;
 * the app calls it every input pass and then reads touch_keys(). --- */
void touch_poll(void) { }
uint32_t touch_keys(void) { return keys_held; }
uint8_t touch_vel(uint32_t key) { return key < NKEYS ? (key_vel[key] ? key_vel[key] : 100) : 100; }
uint8_t touch_pressure(uint32_t key)
{
    return key < NKEYS && ((keys_held >> key) & 1u) ? 64 : 0;
}

/* --- settings store: plain files beside the binary. One file per
 * object (warp.store0 = settings, .store1 = panel, unused).
 * The app saves with plat_store_save directly (no periodic flush
 * needed — v9's flash_save existed because the wasm store was
 * in-memory). Writes are atomic (temp file + rename) so a power cut
 * mid-save cannot corrupt the settings. --- */
static char store_dir[512] = ".";
static void store_path(uint32_t obj, char *out, size_t outn)
{
    snprintf(out, outn, "%s/warp.store%u", store_dir, obj);
}
int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    if (obj >= OBJ_NOBJ) return -1;
    char path[600];
    store_path(obj, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > (long)max) { fclose(f); return -1; }
    if (fread(dst, 1, (size_t)n, f) != (size_t)n) { fclose(f); return -1; }
    fclose(f);
    return (int)n;
}
int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    if (obj >= OBJ_NOBJ) return -1;
    if (len > PLAT_STORE_MAX) return -8;
    char path[600], tmp[620];
    store_path(obj, path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { logmsg("store: cannot write %s: %s\n", tmp, strerror(errno)); return -1; }
    if (len && fwrite(src, 1, len, f) != len) {
        logmsg("store: short write on %s\n", tmp);
        fclose(f);
        return -1;
    }
    fclose(f);
    if (rename(tmp, path) != 0) {
        logmsg("store: cannot rename %s -> %s: %s\n", tmp, path, strerror(errno));
        return -1;
    }
    logmsg("store: saved object %u (%u bytes)\n", obj, len);
    return 0;
}
int plat_store_head(uint32_t obj, void *dst, uint32_t n)
{
    if (obj >= OBJ_NOBJ) return -1;
    char path[600];
    store_path(obj, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t got = fread(dst, 1, n, f);
    fclose(f);
    return got ? (int)got : -1;
}
int plat_store_size(uint32_t obj)
{
    if (obj >= OBJ_NOBJ) return -1;
    char path[600];
    store_path(obj, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n < 0 ? -1 : (int)n;
}
int plat_store_room(void) { return (int)PLAT_STORE_MAX; }

/* --- v9 flash migration + v23 legacy-store migration: the live
 * store is warp.store0/1 beside the binary. A v9 warp.flash (FMB1:
 * magic "FMB1", count, length, per-object (number, length, bytes),
 * CRC-32 — see base/host/rfm1.c rf_store_in) beside the binary has
 * its object 0 (OBJ_SETTINGS, the same settings_t the native app
 * reads) copied into warp.store0 once. After that the .flash is
 * ignored: the native store is the live one.
 * v23: the install was renamed from RhinoTiger to Warp, so the
 * migration also accepts the old names. If warp.store0 is absent
 * and a legacy rhinotiger.store0 is beside the binary, it is copied
 * to warp.store0 (and rhinotiger.store1 to warp.store1) — a v22
 * install keeps its settings with no user action. Failing that, a
 * legacy rhinotiger.flash is read the same way as warp.flash, and
 * on a successful migration it is copied to warp.flash so the
 * folder is self-consistent afterwards. Runs before app_init. --- */
static uint32_t store_crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = ~0u;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++)
            c = c & 1u ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return ~c;
}
static uint32_t store_get32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static int copy_file(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    if (!in) return -1;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return -1; }
    uint8_t buf[4096];
    size_t n;
    int ok = 0;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { ok = -1; break; }
    }
    if (ferror(in)) ok = -1;
    fclose(in);
    if (fclose(out) != 0) ok = -1;
    if (ok != 0) remove(dst);
    return ok;
}
static void migrate_v9_flash(void)
{
    char spath[600];
    store_path(OBJ_SETTINGS, spath, sizeof spath);
    if (access(spath, F_OK) == 0) {
        logmsg("store: settings file present, v9 flash ignored\n");
        return;
    }
    /* v23: legacy store — a v22 install's rhinotiger.store0/1 carry
     * over to warp.store0/1, so the settings survive the rename
     * with no user action. */
    char legacy[600];
    snprintf(legacy, sizeof legacy, "%s/rhinotiger.store0", store_dir);
    if (access(legacy, F_OK) == 0) {
        if (copy_file(legacy, spath) == 0) {
            logmsg("store: migrated legacy rhinotiger.store0 -> warp.store0\n");
            char legacy1[600], spath1[600];
            snprintf(legacy1, sizeof legacy1, "%s/rhinotiger.store1", store_dir);
            snprintf(spath1, sizeof spath1, "%s/warp.store1", store_dir);
            if (access(legacy1, F_OK) == 0 && copy_file(legacy1, spath1) == 0)
                logmsg("store: migrated legacy rhinotiger.store1 -> warp.store1\n");
            return;
        }
        logmsg("store: could not copy legacy rhinotiger.store0, continuing\n");
    }
    /* v9 flash: warp.flash first, then the legacy rhinotiger.flash. */
    char fpath[600];
    snprintf(fpath, sizeof fpath, "%s/warp.flash", store_dir);
    int legacy_flash = 0;
    FILE *f = fopen(fpath, "rb");
    if (!f) {
        snprintf(fpath, sizeof fpath, "%s/rhinotiger.flash", store_dir);
        f = fopen(fpath, "rb");
        legacy_flash = 1;
    }
    if (!f) {
        logmsg("store: no v9 flash file, fresh settings\n");
        return;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 16 || n > 0x100000L) {
        logmsg("store: v9 flash %s is %ld bytes, ignoring\n", fpath, n);
        fclose(f);
        return;
    }
    uint8_t *buf = malloc((size_t)n);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
        logmsg("store: short read on %s\n", fpath);
        free(buf);
        fclose(f);
        return;
    }
    fclose(f);
    uint32_t count = store_get32(buf + 4), len = store_get32(buf + 8);
    if (store_get32(buf) != 0x31424D46u || len > (uint32_t)n - 16u ||
        store_get32(buf + 12 + len) != store_crc32(buf, 12 + len)) {
        logmsg("store: v9 flash %s is not a valid FMB1 image (bad magic/length/CRC), ignoring\n", fpath);
        free(buf);
        return;
    }
    uint32_t pos = 12;
    for (uint32_t i = 0; i < count && pos + 8u <= 12u + len; i++) {
        uint32_t obj = store_get32(buf + pos), l = store_get32(buf + pos + 4);
        if (obj >= OBJ_NOBJ || l > PLAT_STORE_MAX || pos + 8u + l > 12u + len) break;
        if (obj == OBJ_SETTINGS) {
            if (plat_store_save(OBJ_SETTINGS, buf + pos + 8, l) == 0) {
                logmsg("store: migrated v9 flash object 0 (%u bytes) — settings carried over\n", l);
                /* v23: a legacy rhinotiger.flash that migrated is
                 * copied to warp.flash, so the folder is
                 * self-consistent afterwards. */
                if (legacy_flash) {
                    char wpath[600];
                    snprintf(wpath, sizeof wpath, "%s/warp.flash", store_dir);
                    if (copy_file(fpath, wpath) == 0)
                        logmsg("store: legacy rhinotiger.flash copied to warp.flash\n");
                }
            }
            free(buf);
            return;
        }
        pos += 8u + l;
    }
    logmsg("store: v9 flash has no settings object, fresh settings\n");
    free(buf);
}

/* ------------------------------------------------- battery (v18) --- */
/* The battery monitor: reads /sys/class/power_supply/ (the battery
 * node: capacity %, status, voltage_now) and shows it in the info
 * block ("BAT 78%"). The reader takes the sysfs root as a parameter
 * so the unit test can point it at a fake tree; the cached accessor
 * below refreshes every 5 s of wall time (now_ms) and is what the
 * pages call. Absent (qemu, or a device with no battery node) reads
 * as -1 and the pages show nothing — no crash, no on-screen error. */
static int battery_read_file(const char *path, char *buf, size_t n)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    if (!fgets(buf, (int)n, f)) { fclose(f); return -1; }
    fclose(f);
    size_t L = strlen(buf);
    while (L && (buf[L - 1] == '\n' || buf[L - 1] == '\r' || buf[L - 1] == ' ')) buf[--L] = 0;
    return 0;
}
static int battery_read_at(const char *root, int *pct_out, char *status_out, size_t status_n, long *volt_uv_out)
{
    DIR *d = opendir(root);
    if (!d) return -1;
    char node[640];
    int found = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char tpath[640];
        snprintf(tpath, sizeof tpath, "%s/%s/type", root, e->d_name);
        char type[32];
        if (battery_read_file(tpath, type, sizeof type) == 0 && !strcmp(type, "Battery")) {
            snprintf(node, sizeof node, "%s/%s", root, e->d_name);
            found = 1;
            break;
        }
    }
    closedir(d);
    if (!found) return -1;
    char path[700], buf[64];
    snprintf(path, sizeof path, "%s/capacity", node);
    if (battery_read_file(path, buf, sizeof buf) != 0) return -1;
    int pct = atoi(buf);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    if (pct_out) *pct_out = pct;
    if (status_out && status_n) {
        snprintf(path, sizeof path, "%s/status", node);
        if (battery_read_file(path, status_out, status_n) != 0) status_out[0] = 0;
    }
    if (volt_uv_out) {
        snprintf(path, sizeof path, "%s/voltage_now", node);
        *volt_uv_out = (battery_read_file(path, buf, sizeof buf) == 0) ? atol(buf) : -1;
    }
    return 0;
}
#define BATTERY_REFRESH_MS 5000u
static int battery_pct_cached = -2;   /* -2 = never read */
static uint32_t battery_last_ms;
static char battery_status_cached[16];
static long battery_volt_cached = -1;
static int battery_poll(void)   /* refresh if stale; returns the cached % (-1 = none) */
{
    if (battery_pct_cached != -2 && (uint32_t)(now_ms - battery_last_ms) < BATTERY_REFRESH_MS)
        return battery_pct_cached;
    battery_last_ms = now_ms;
    int pct = -1;
    char st[16] = "";
    long v = -1;
    if (battery_read_at("/sys/class/power_supply", &pct, st, sizeof st, &v) == 0) {
        battery_pct_cached = pct;
        snprintf(battery_status_cached, sizeof battery_status_cached, "%s", st);
        battery_volt_cached = v;
    } else {
        battery_pct_cached = -1;
        battery_status_cached[0] = 0;
        battery_volt_cached = -1;
    }
    return battery_pct_cached;
}
static void battery_text(char *buf, size_t n)   /* "BAT 78%" / "BAT 78% CHG" / "" */
{
    int pct = battery_poll();
    if (pct < 0) { buf[0] = 0; return; }
    if (!strcmp(battery_status_cached, "Charging"))
        snprintf(buf, n, "BAT %d%% CHG", pct);
    else if (!strcmp(battery_status_cached, "Full"))
        snprintf(buf, n, "BAT %d%% FULL", pct);
    else
        snprintf(buf, n, "BAT %d%%", pct);
}

/* --------------------------------------------- sleep inhibit (v18) --- */
/* Keep the device awake while the port runs. KNULLI puts the display/
 * device to sleep after a period of no input even while a port holds
 * DRM master (the port is not under EmulationStation while it runs,
 * so ES's screensaver is not the mechanism — the mechanisms a port
 * can control are the kernel console blanking and the kernel
 * autosleep). At startup, save the current values and disable both
 * (consoleblank=0, autosleep=off); on clean exit, restore them. All
 * best-effort: if a sysfs node is absent or read-only (qemu, or a
 * kernel without it), log it and carry on — the port still runs.
 * Restored on the clean exit paths (START+SELECT quit and SIGTERM,
 * which both end the main loop normally). A crash or SIGKILL cannot
 * restore — the device stays awake until the next boot or relaunch. */
static int sleep_saved_blank = -1;
static char sleep_saved_autosleep[16] = "";
static int sleep_write_str(const char *path, const char *val)
{
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    if (fputs(val, f) == EOF) { fclose(f); return -1; }
    if (fclose(f) != 0) return -1;
    return 0;
}
static void sleep_inhibit(void)
{
    char buf[32];
    if (battery_read_file("/sys/module/kernel/parameters/consoleblank", buf, sizeof buf) == 0) {
        sleep_saved_blank = atoi(buf);
        if (sleep_write_str("/sys/module/kernel/parameters/consoleblank", "0") == 0)
            logmsg("sleep: consoleblank was %d, set to 0 (device stays awake while the port runs)\n", sleep_saved_blank);
        else
            logmsg("sleep: consoleblank is %d but not writable, leaving it\n", sleep_saved_blank);
    } else {
        logmsg("sleep: consoleblank not present (not a kernel console), nothing to inhibit there\n");
    }
    if (battery_read_file("/sys/power/autosleep", buf, sizeof buf) == 0) {
        snprintf(sleep_saved_autosleep, sizeof sleep_saved_autosleep, "%s", buf);
        if (sleep_write_str("/sys/power/autosleep", "off") == 0)
            logmsg("sleep: autosleep was '%s', set to off\n", sleep_saved_autosleep);
        else
            logmsg("sleep: autosleep is '%s' but not writable, leaving it\n", sleep_saved_autosleep);
    } else {
        logmsg("sleep: autosleep not present, nothing to inhibit there\n");
    }
}
static void sleep_restore(void)
{
    if (sleep_saved_blank >= 0) {
        char buf[16];
        snprintf(buf, sizeof buf, "%d", sleep_saved_blank);
        if (sleep_write_str("/sys/module/kernel/parameters/consoleblank", buf) == 0)
            logmsg("sleep: consoleblank restored to %d\n", sleep_saved_blank);
        else
            logmsg("sleep: consoleblank restore to %d FAILED (left at 0)\n", sleep_saved_blank);
        sleep_saved_blank = -1;
    }
    if (sleep_saved_autosleep[0]) {
        if (sleep_write_str("/sys/power/autosleep", sleep_saved_autosleep) == 0)
            logmsg("sleep: autosleep restored to '%s'\n", sleep_saved_autosleep);
        else
            logmsg("sleep: autosleep restore to '%s' FAILED (left off)\n", sleep_saved_autosleep);
        sleep_saved_autosleep[0] = 0;
    }
}
