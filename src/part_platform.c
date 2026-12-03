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
static uint32_t buttons_held;         /* held: bit B_* */
static uint32_t keys_held;            /* held: bit k = key k (0 = F3) */
static uint8_t key_vel[NKEYS];        /* velocity of each key's last press */
static int32_t enc_acc[NE];           /* detents since plat_enc last drained them */
static int32_t panel_master_v = 4096; /* MASTER 0..4096 (v9: 0..1023; v10 full scale) */

static void panel_press_button(int label)
{
    buttons_held |= 1u << label;
}
static void panel_release_button(int label)
{
    buttons_held &= ~(1u << label);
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
 * object (rhinotiger.store0 = settings, .store1 = panel, unused).
 * The app saves with plat_store_save directly (no periodic flush
 * needed — v9's flash_save existed because the wasm store was
 * in-memory). Writes are atomic (temp file + rename) so a power cut
 * mid-save cannot corrupt the settings. --- */
static char store_dir[512] = ".";
static void store_path(uint32_t obj, char *out, size_t outn)
{
    snprintf(out, outn, "%s/rhinotiger.store%u", store_dir, obj);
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

/* --- v9 flash migration: a v9 rhinotiger.flash (FMB1: magic "FMB1",
 * count, length, per-object (number, length, bytes), CRC-32 — see
 * base/host/rfm1.c rf_store_in) beside the binary has its object 0
 * (OBJ_SETTINGS, the same settings_t the native app reads) copied
 * into rhinotiger.store0 once. After that the .flash is ignored:
 * the native store is the live one. Runs before app_init. --- */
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
static void migrate_v9_flash(void)
{
    char spath[600];
    store_path(OBJ_SETTINGS, spath, sizeof spath);
    if (access(spath, F_OK) == 0) {
        logmsg("store: settings file present, v9 flash ignored\n");
        return;
    }
    char fpath[600];
    snprintf(fpath, sizeof fpath, "%s/rhinotiger.flash", store_dir);
    FILE *f = fopen(fpath, "rb");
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
            if (plat_store_save(OBJ_SETTINGS, buf + pos + 8, l) == 0)
                logmsg("store: migrated v9 flash object 0 (%u bytes) — settings carried over\n", l);
            free(buf);
            return;
        }
        pos += 8u + l;
    }
    logmsg("store: v9 flash has no settings object, fresh settings\n");
    free(buf);
}
