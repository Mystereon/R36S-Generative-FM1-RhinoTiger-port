/* test_evdev.c — v10 regression tests. Compiles host.c into the test
 * (host main renamed away) so the tests exercise the real
 * ev_classify(), ev_bit(), alsa_build_hw_params(),
 * alsa_is_playback_node(), alsa_scan_nodes_dir(), alsa_retry_busy(),
 * gain_apply(), tape_feed() and tempo_update() — plus the v10-only
 * pieces: the virtual headless clock, the live-layer latch/momentary
 * logic and the script quirk fix, the FMB1 migration, and the v10
 * defaults (gain 1.0, master 0..4096). Native build only; no hardware
 * needed. The app itself is NOT linked — the app functions host.c
 * calls are stubbed below (the real app is proven by the headless
 * runs instead):
 *   ./build.sh test
 */
#define main host_main_unused
#include "host.c"
#undef main

#include <stdio.h>

/* --- v10 stubs for the app (unity_r36s.c in the real build) --- */
uint16_t r36s_lcd[240 * 240];
uint32_t r36s_lcd_writes;
static int stub_echo = 0;
int r36s_page_is_echo(void) { return stub_echo; }
static int stub_line_seq = 0;   /* v19: the stick remap reads the LINE_SEQ page */
int r36s_page_is_line_seq(void) { return stub_line_seq; }
void lcd_fill(int x, int y, int w, int h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void lcd_blit(int x, int y, int w, int h, const uint16_t *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
void lcd_sync(void) {}
void app_init(void) {}
void app_splash(void) {}
void app_ui_init(void) {}
void app_frame(void) {}
void app_input_only(void) {}
void app_panic(void) {}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    (void)master_q12;
    for (uint32_t i = 0; i < n * 2; i++) lr[i] = 0;
}
static int stub_playing = 1;   /* v18: the PLAY test sets the transport state */
int ps_playing(void) { return stub_playing; }
int r36s_playing(void) { return stub_playing; }   /* v19: the MIDI clock reads the transport through this */
int ps_world_now(void) { return 2; }
const char *ps_world_name(int w) { (void)w; return "COLD SIGNAL"; }
const char *ps_fx_name(int id)
{
    static const char *const names[16] = { "1/4", "1/4T", "1/8", "1/8T",
        "LOW", "HIGH", "FLANGE", "BAND", "WASH", "DUB", "FREEZE", "REVERSE",
        "TAPE", "RISER", "STAIRS", "GATE" };
    return names[id & 15];
}
/* v13 stubs for the host's new unity accessors + the r36s_expect/ps_bpm
 * calls part_main.c makes (the real app is proven by the headless runs
 * instead). r36s_expect's stub always says 0 (logo still up) — the
 * tests never need the real boot_hold/autoplay state. The knob names are the MAIN page's macros, as the firmware
 * would return for them. */
int ps_bpm(void) { return 136; }
int ps_world_bpm(int w) { (void)w; return 136; }
static int stub_expect_held;   /* v15: the splash test sets the logo state */
static int stub_autoplay;      /* v18: the rotation test sets AUTO PLAY on/off */
static int stub_chapter;       /* v18: the rotation test sets the chapter */
int r36s_expect(const char *what, int *got)
{
    if (!strcmp(what, "held")) {
        if (got) *got = stub_expect_held;
        return 0;
    }
    if (!strcmp(what, "autoplay")) {
        if (got) *got = stub_autoplay;
        return 0;
    }
    if (!strcmp(what, "chapter")) {
        if (got) *got = stub_chapter;
        return 0;
    }
    if (got) *got = 0;
    return 0;
}
static int stub_autoplay_start_calls;   /* v20: the quit-cancel test counts the restore */
void r36s_autoplay_start(void) { stub_autoplay_start_calls++; }
static int stub_autoplay_on;   /* v18: the PLAY test sets AUTO PLAY on/off */
static int stub_autoplay_stop_calls;   /* v18: counts r36s_autoplay_stop() calls */
int r36s_autoplay_on(void) { return stub_autoplay_on; }
void r36s_autoplay_stop(void) { stub_autoplay_stop_calls++; }
static const char *stub_knob_names[4] = { "ENERGY", "DETAIL", "DARK", "DRIFT" };
const char *r36s_knob_name(int k) { return (k >= 0 && k < 4) ? stub_knob_names[k] : ""; }
int r36s_au_nch(void) { return 0; }
int r36s_au_chapter_bpm(int i) { (void)i; return -1; }
/* v14 stubs for the VIS accessors. stub_page is the firmware page the
 * host sees (default GLOBAL = 16, the last page); stub_tick is the
 * engine tick (24 per beat). Part colours return distinct values per
 * part so the render test can tell the bars apart; the world-name
 * colours differ per character index. */
static int stub_page = 16;
static uint32_t stub_tick;
int r36s_page_now(void) { return stub_page; }
int r36s_page_count(void) { return 17; }
const char *r36s_page_name(void) { return stub_page == 16 ? "GLOBAL" : stub_page == 0 ? "MAIN" : "OTHER"; }
uint32_t r36s_beat_tick(void) { return stub_tick; }
uint16_t r36s_vis_part_col(int part, int v) { (void)v; return (uint16_t)(0x1000 + (part & 7) * 0x100); }
uint16_t r36s_vis_hue(int32_t h, int32_t sat, int32_t v) { (void)h; (void)sat; (void)v; return 0xFFFF; }
uint16_t r36s_vis_world_col(int i) { return (uint16_t)(0x2000 + (i & 15) * 0x100); }

/* small CRC-32 (IEEE) for building synthetic FMB1 files */
static uint32_t test_crc32(const uint8_t *p, size_t n)
{
    static uint32_t tab[256];
    static int made = 0;
    if (!made) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            tab[i] = c;
        }
        made = 1;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = tab[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

/* Build a synthetic FMB1 image (valid RHTD settings record, 148 bytes,
 * world byte as given) into out; returns the image length (184).
 * Shared by the v10 migration test and the v23 legacy-name tests. */
static size_t make_fmb1(uint8_t *out, uint8_t world)
{
    uint8_t rec[148];
    memset(rec, 0, sizeof rec);
    rec[0] = 'R'; rec[1] = 'H'; rec[2] = 'T'; rec[3] = 'D';
    rec[4] = world;  /* world */
    rec[5] = 1;      /* lights */
    rec[142] = 1;    /* auto_len */
    rec[144] = 50;   /* auto_perf */
    uint8_t *w = out;
    memcpy(w, "FMB1", 4); w += 4;
    uint32_t cnt = 2, len = 8 + 148 + 8 + 4;
    memcpy(w, &cnt, 4); w += 4;
    memcpy(w, &len, 4); w += 4;
    uint32_t on = 0, ol = 148;
    memcpy(w, &on, 4); w += 4;
    memcpy(w, &ol, 4); w += 4;
    memcpy(w, rec, 148); w += 148;
    on = 1; ol = 4;
    memcpy(w, &on, 4); w += 4;
    memcpy(w, &ol, 4); w += 4;
    memcpy(w, "PNL!", 4); w += 4;
    uint32_t crc = test_crc32(out, (size_t)(w - out));
    memcpy(w, &crc, 4); w += 4;
    return (size_t)(w - out);
}

/* Write n bytes to a file; 0 on success. */
static int write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t w = fwrite(data, 1, n, f);
    fclose(f);
    return w == n ? 0 : -1;
}

/* The world byte (record offset 4) of a store0 file, or -1. */
static int read_world(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint8_t rec[148];
    size_t n = fread(rec, 1, sizeof rec, f);
    fclose(f);
    return n == 148 ? (int)rec[4] : -1;
}

static int failures;
#define CHECK(cond, ...) do { \
    if (cond) { printf("ok: "); printf(__VA_ARGS__); printf("\n"); } \
    else { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static void set_bit(unsigned long *bits, int code)
{
    bits[code / 64] |= 1UL << (code % 64);
}

/* v7: mocks for alsa_retry_busy(). */
static int mock_calls, mock_busy_left;
static int mock_busy_then_ok(void *ctx)
{
    (void)ctx;
    mock_calls++;
    if (mock_busy_left > 0) { mock_busy_left--; return -EBUSY; }
    return 0;
}
static int mock_always_busy(void *ctx)
{
    (void)ctx;
    mock_calls++;
    return -EBUSY;
}
static int mock_fail_fast(void *ctx)
{
    (void)ctx;
    mock_calls++;
    return -EIO;
}

int main(void)
{
    /* v10 default: gain 1.0x (MASTER is full now — v9's 2.0x boost is
     * gone). Check before the gain tests below mutate audio_gain. */
    CHECK(audio_gain == 1.0, "v10 default gain is 1.0x (was 2.0x in v9)");
    /* --- the v5 bug, exactly: BTN_SOUTH (0x130) and BTN_DPAD_UP (0x220)
     * in a 12-long array must classify as a gamepad. In v5 the array
     * was 4 longs, so both reads were out of bounds (indices 4 and 8)
     * and returned 0 from unpopulated stack. --- */
    unsigned long kb[EV_KEY_LONGS] = {0};
    unsigned long ab[EV_ABS_LONGS] = {0};
    int gamepad, keyboard, anykey, hasabs;
    set_bit(kb, BTN_SOUTH);
    set_bit(kb, BTN_DPAD_UP);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(gamepad == 1, "BTN_SOUTH+BTN_DPAD_UP -> gamepad (v5 bug)");
    CHECK(keyboard == 0, "BTN_SOUTH+BTN_DPAD_UP -> not keyboard");
    CHECK(anykey == 1, "BTN_SOUTH+BTN_DPAD_UP -> anykey");
    CHECK(0x130 / 64 >= 4, "BTN_SOUTH index %d is out of range for v5's 4-long array", 0x130 / 64);
    CHECK(0x220 / 64 >= 4, "BTN_DPAD_UP index %d is out of range for v5's 4-long array", 0x220 / 64);
    CHECK(EV_KEY_LONGS == 12, "EV_KEY_LONGS is 12 (KEY_MAX 0x2ff)");

    /* every other gamepad button also classifies */
    memset(kb, 0, sizeof kb);
    set_bit(kb, BTN_START);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(gamepad == 1, "BTN_START -> gamepad");
    memset(kb, 0, sizeof kb);
    set_bit(kb, BTN_THUMBL);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(gamepad == 1, "BTN_THUMBL (L3) -> gamepad");

    /* keyboard: KEY_A only */
    memset(kb, 0, sizeof kb);
    set_bit(kb, KEY_A);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(keyboard == 1 && gamepad == 0, "KEY_A -> keyboard only");

    /* axes-only device (sticks, no buttons) is accepted via hasabs */
    memset(kb, 0, sizeof kb);
    memset(ab, 0, sizeof ab);
    set_bit(ab, ABS_X);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(hasabs == 1 && anykey == 0, "ABS_X only -> hasabs, not anykey");

    /* empty device is rejected by the caller (anykey==0 && hasabs==0) */
    memset(kb, 0, sizeof kb);
    memset(ab, 0, sizeof ab);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(anykey == 0 && hasabs == 0 && gamepad == 0 && keyboard == 0,
          "empty bits -> nothing set");

    /* top bit: KEY_MAX (0x2ff) fits inside the 12-long array */
    memset(kb, 0, sizeof kb);
    set_bit(kb, KEY_MAX);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(anykey == 1, "KEY_MAX bit fits (no overflow past 12 longs)");

    /* power key: any EV_KEY bit counts for acceptance (rk8xx_pwrkey) */
    memset(kb, 0, sizeof kb);
    set_bit(kb, KEY_POWER);
    ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
    CHECK(anykey == 1 && gamepad == 0, "KEY_POWER -> anykey, not gamepad");

    /* --- ALSA hw_params construction --- */
    struct snd_pcm_hw_params hp;
    alsa_build_hw_params(&hp);
    CHECK(hp.masks[SNDRV_PCM_HW_PARAM_ACCESS].bits[0] == (1u << SNDRV_PCM_ACCESS_RW_INTERLEAVED),
          "access mask = RW_INTERLEAVED (%d)", SNDRV_PCM_ACCESS_RW_INTERLEAVED);
    CHECK(hp.masks[SNDRV_PCM_HW_PARAM_FORMAT].bits[0] == (1u << SNDRV_PCM_FORMAT_S16_LE),
          "format mask = S16_LE (%d)", SNDRV_PCM_FORMAT_S16_LE);
    CHECK(hp.masks[SNDRV_PCM_HW_PARAM_SUBFORMAT].bits[0] == (1u << SNDRV_PCM_SUBFORMAT_STD),
          "subformat mask = STD");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 2 &&
          hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].max == 2,
          "channels = 2");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_RATE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 44100 &&
          hp.intervals[SNDRV_PCM_HW_PARAM_RATE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].max == 44100,
          "rate = 44100");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 1024,
          "period = 1024");
    CHECK(hp.intervals[SNDRV_PCM_HW_PARAM_BUFFER_SIZE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min == 8192,
          "buffer = 8192");
    CHECK(hp.rmask == ~0u, "rmask = all params");

    /* interval helpers */
    struct snd_interval iv = { .min = 512, .max = 2048, .integer = 1 };
    CHECK(pcm_iv_pick(&iv, 1024) == 1024, "pick inside range");
    CHECK(pcm_iv_pick(&iv, 100) == 512, "pick clamps to min");
    CHECK(pcm_iv_pick(&iv, 9999) == 2048, "pick clamps to max");
    CHECK(pcm_iv_contains(&iv, 1024) && !pcm_iv_contains(&iv, 100),
          "contains() works");

    /* UAPI struct sizes (the _Static_asserts in host.c already check
     * these at compile time; repeat here so the test output shows them) */
    CHECK(sizeof(struct snd_pcm_hw_params) == 608, "hw_params is 608 bytes");
    CHECK(sizeof(struct snd_pcm_sw_params) == 136, "sw_params is 136 bytes");

    /* --- v7: playback-node matcher (the double-probe bug) ---
     * sscanf("pcmC0D0c", "pcmC%uD%up") returns 2 — both %u convert
     * before the trailing literal 'p' fails — so v6 collected the
     * CAPTURE node as a playback candidate and probed pcmC0D0p twice.
     * The matcher must require the trailing 'p' and full consumption. */
    CHECK(alsa_is_playback_node("pcmC0D0p") == 1, "pcmC0D0p is a playback node");
    CHECK(alsa_is_playback_node("pcmC0D0c") == 0, "pcmC0D0c is NOT a playback node (v6 bug)");
    CHECK(alsa_is_playback_node("pcmC10D2p") == 1, "pcmC10D2p is a playback node");
    CHECK(alsa_is_playback_node("pcmC1D0c") == 0, "pcmC1D0c is NOT a playback node");
    CHECK(alsa_is_playback_node("controlC0") == 0, "controlC0 is not a node");
    CHECK(alsa_is_playback_node("pcmC0D0") == 0, "pcmC0D0 (no suffix) is not a node");
    CHECK(alsa_is_playback_node("pcmC0D0pp") == 0, "pcmC0D0pp is not a node");
    CHECK(alsa_is_playback_node("timer") == 0, "timer is not a node");
    CHECK(alsa_is_playback_node("") == 0, "empty name is not a node");

    /* --- v7: scan a fake /dev/snd (the R36S's exact listing) --- */
    {
        char dir[] = "/tmp/v7fakesndXXXXXX";
        CHECK(mkdtemp(dir) != NULL, "mkdtemp for fake /dev/snd");
        const char *entries[] = { "by-path", "pcmC0D0c", "pcmC0D0p", "controlC0", "seq", "timer" };
        for (size_t k = 0; k < sizeof entries / sizeof *entries; k++) {
            char p[128];
            snprintf(p, sizeof p, "%s/%s", dir, entries[k]);
            if (!strcmp(entries[k], "by-path")) mkdir(p, 0755);
            else { int fd = open(p, O_CREAT | O_WRONLY, 0644); if (fd >= 0) close(fd); }
        }
        char nodes[8][64];
        int n = alsa_scan_nodes_dir(dir, nodes, 8);
        CHECK(n == 1, "fake R36S /dev/snd yields exactly 1 candidate (was 2 in v6)");
        if (n == 1) {
            char want[128];
            snprintf(want, sizeof want, "%s/pcmC0D0p", dir);
            CHECK(strcmp(nodes[0], want) == 0, "the 1 candidate is pcmC0D0p");
        }
        /* several cards/devices: sorted, capture nodes ignored */
        char dir2[] = "/tmp/v7fakesndXXXXXX";
        CHECK(mkdtemp(dir2) != NULL, "mkdtemp for second fake /dev/snd");
        const char *e2[] = { "pcmC1D0p", "pcmC0D1p", "pcmC0D0p", "pcmC0D0c", "controlC1" };
        for (size_t k = 0; k < sizeof e2 / sizeof *e2; k++) {
            char p[128];
            snprintf(p, sizeof p, "%s/%s", dir2, e2[k]);
            int fd = open(p, O_CREAT | O_WRONLY, 0644); if (fd >= 0) close(fd);
        }
        n = alsa_scan_nodes_dir(dir2, nodes, 8);
        CHECK(n == 3, "3 playback nodes found, capture ignored");
        if (n == 3) {
            char w0[128], w1[128], w2[128];
            snprintf(w0, sizeof w0, "%s/pcmC0D0p", dir2);
            snprintf(w1, sizeof w1, "%s/pcmC0D1p", dir2);
            snprintf(w2, sizeof w2, "%s/pcmC1D0p", dir2);
            CHECK(strcmp(nodes[0], w0) == 0 && strcmp(nodes[1], w1) == 0 &&
                  strcmp(nodes[2], w2) == 0, "candidates sorted C0D0, C0D1, C1D0");
        }
    }

    /* --- v7: EBUSY retry helper with mocks --- */
    {
        mock_calls = 0; mock_busy_left = 2;
        int rc = alsa_retry_busy(mock_busy_then_ok, NULL, mono_ms() + 10000, "mock-node");
        CHECK(rc == 0 && mock_calls == 3, "EBUSY twice then ok -> success in 3 attempts");
    }
    {
        mock_calls = 0;
        int rc = alsa_retry_busy(mock_always_busy, NULL, mono_ms() + 1200, "mock-node");
        CHECK(rc == -EBUSY && mock_calls >= 3 && mock_calls <= 5,
              "always busy -> -EBUSY at deadline (%d attempts)", mock_calls);
    }
    {
        mock_calls = 0;
        int rc = alsa_retry_busy(mock_fail_fast, NULL, mono_ms() + 10000, "mock-node");
        CHECK(rc == -EIO && mock_calls == 1, "non-EBUSY error -> no retry, 1 attempt");
    }

    /* --- v9: software gain stage ---
     * gain 1.0 must be a bit-identical no-op (the headless
     * regression mode); 2.0 doubles and clamps at full scale. */
    {
        int16_t buf[8] = { 100, -100, 16000, -16000, 20000, -20000, 32767, -32768 };
        int16_t orig[8];
        memcpy(orig, buf, sizeof buf);
        audio_gain = 1.0; gain_clips = 0; gain_peak = 0; gain_sum_sq = 0; gain_frames = 0;
        gain_apply(buf, 4);
        CHECK(memcmp(buf, orig, sizeof buf) == 0, "gain 1.0 leaves samples bit-identical");
        CHECK(gain_clips == 0, "gain 1.0 clips nothing");
        CHECK(gain_peak > 0.999 && gain_peak <= 1.0, "gain 1.0 measures peak %.3f", gain_peak);
        CHECK(gain_frames == 4, "gain 1.0 counts 4 frames");
        memcpy(buf, orig, sizeof buf);
        audio_gain = 2.0; gain_clips = 0; gain_peak = 0; gain_sum_sq = 0; gain_frames = 0;
        gain_apply(buf, 4);
        CHECK(buf[0] == 200 && buf[1] == -200, "gain 2.0 doubles small samples");
        CHECK(buf[2] == 32000 && buf[3] == -32000, "gain 2.0 doubles 16000 -> 32000");
        CHECK(buf[4] == 32767 && buf[5] == -32768, "gain 2.0 clamps 20000 -> full scale");
        CHECK(buf[6] == 32767 && buf[7] == -32768, "gain 2.0 keeps full scale clamped");
        CHECK(gain_clips == 4, "gain 2.0 counts 4 clipped samples (got %llu)",
              (unsigned long long)gain_clips);
        CHECK(gain_peak > 0.999 && gain_peak <= 1.0, "gain 2.0 peak is full scale (%.5f)", gain_peak);
    }

    /* --- v9: slow-tape resampler ---
     * Ramp input (L = i*100, R = -i*100), 128 frames per block. */
    {
        int16_t in[128 * 2], out[TAPE_OUT_FRAMES * 2];
        for (int i = 0; i < 128; i++) { in[i * 2] = i * 100; in[i * 2 + 1] = -i * 100; }
        /* ratio 1.0: identity except the last frame, which is held
         * for the next block (it needs the next frame to interpolate). */
        tape_ratio = 1.0; tape_target = 1.0; tape_active = 0;
        tape_pos = 0.0; tape_base = 0; tape_prev[0] = tape_prev[1] = 0;
        uint32_t n = tape_feed(in, 128, out, TAPE_OUT_FRAMES);
        CHECK(n == 127, "tape ratio 1.0 yields 127 of 128 frames (last held)");
        int ident = 1;
        for (uint32_t i = 0; i < n; i++)
            if (out[i * 2] != in[i * 2] || out[i * 2 + 1] != in[i * 2 + 1]) ident = 0;
        CHECK(ident, "tape ratio 1.0 output == input (identity)");
        /* ratio 2.0: 254 frames, interpolated halfway values. */
        tape_ratio = 2.0; tape_target = 2.0; tape_active = 1;
        tape_pos = 0.0; tape_base = 0; tape_prev[0] = tape_prev[1] = 0;
        n = tape_feed(in, 128, out, TAPE_OUT_FRAMES);
        CHECK(n == 254, "tape ratio 2.0 yields 254 frames from 128 (got %u)", n);
        CHECK(out[0] == 0 && out[1] == 0, "tape 2.0 first frame is in[0]");
        CHECK(out[2] == 50 && out[3] == -50, "tape 2.0 second frame is the 0.5 interpolation");
        CHECK(out[4] == 100 && out[5] == -100, "tape 2.0 third frame is in[1]");
        CHECK(out[2 * 253] == 12650 && out[2 * 253 + 1] == -12650,
              "tape 2.0 last frame is the 126.5 interpolation");
        /* cross-block continuity: the next block continues from the
         * held position, interpolating across the block boundary. */
        int16_t in2[128 * 2];
        for (int i = 0; i < 128; i++) { in2[i * 2] = (128 + i) * 100; in2[i * 2 + 1] = -(128 + i) * 100; }
        n = tape_feed(in2, 128, out, TAPE_OUT_FRAMES);
        CHECK(n == 256, "tape 2.0 second block yields 256 frames (got %u)", n);
        /* After block 1 the stream sits exactly at position 127.0
         * (in[127] = 12700, held for this block), so the first
         * outputs are 12700, 12750 (the -0.5 interpolation across
         * the boundary), 12800 (in2[0]). */
        CHECK(out[0] == 12700 && out[1] == -12700,
              "tape 2.0 first frame of block 2 is the held in[127]");
        CHECK(out[2] == 12750 && out[3] == -12750,
              "tape 2.0 second frame of block 2 interpolates across the boundary (12700/12800)");
        CHECK(out[4] == 12800 && out[5] == -12800,
              "tape 2.0 third frame of block 2 is in2[0]");
    }

    /* --- v9: tempo mode selection (logmsg noise on mode change is
     * expected — it goes to stderr in the test). --- */
    {
        tempo_opt = 0; tape_active = 0; tape_ratio = 1.0; tape_target = 1.0;
        tempo_update(0.5);
        CHECK(tape_active == 1 && tape_target == 2.0, "auto r=0.5 -> tape, ratio 2.0");
        tempo_update(1.0);
        CHECK(tape_active == 0 && tape_target == 1.0, "auto r=1.0 -> full");
        tempo_update(0.85);
        CHECK(tape_active == 1, "auto r=0.85 -> tape (threshold 0.9)");
        tempo_update(0.95);
        CHECK(tape_active == 0, "auto r=0.95 -> full");
        tempo_opt = 1; /* --tempo full */
        tempo_update(0.5);
        CHECK(tape_active == 0 && tape_target == 1.0, "--tempo full never stretches, even at r=0.5");
        tempo_opt = 2; /* --tempo tape */
        tempo_update(1.0);
        CHECK(tape_active == 0 && tape_target == 1.0, "--tempo tape at r=1.0 -> ratio 1 (no stretch needed)");
        tempo_update(0.4);
        CHECK(tape_active == 1 && tape_target == 2.5, "--tempo tape r=0.4 -> ratio 2.5");
        tempo_update(0.1);
        CHECK(tape_target == 4.0, "ratio clamped to 4.0 at r=0.1");
        tempo_opt = 0;
        tempo_update(1.0);
        CHECK(tape_active == 0, "back to auto r=1.0 -> full");
    }

    /* --- v10: virtual headless clock ---
     * plat_ms()/plat_ticks24() read the rendered ms when the virtual
     * clock is on (headless), the wall clock when it is off. Without
     * it the logo (timed by plat_ms) never finished in a headless run
     * and boot_hold silenced everything. */
    {
        plat_set_virt_clock(1, 5000);
        CHECK(plat_ms() == 5000, "virtual clock: plat_ms() == 5000");
        CHECK(plat_ticks24() == 5000u * 24000u, "virtual clock: plat_ticks24() == 5000ms * 24 ticks/us");
        plat_set_virt_clock(1, 0);
        CHECK(plat_ms() == 0 && plat_ticks24() == 0, "virtual clock at 0 reads 0");
        plat_set_virt_clock(0, 0);
        CHECK(plat_ms() > 1000, "virtual clock off: plat_ms() is the wall clock (%u)", plat_ms());
    }

    /* --- v10: live layer latch / momentary ---
     * Quick click (< 350 ms) toggles the latch; long press (>= 350 ms)
     * is momentary and ends off. The boundary is exactly 350 ms. */
    {
        memset(live_latched, 0, sizeof live_latched);
        memset(live_src_active, 0, sizeof live_src_active);
        memset(live_key_down, 0, sizeof live_key_down);
        live_cursor = 0;
        now_ms = 1000; live_press(0, 3);
        now_ms = 1100; live_release(0);
        CHECK(live_latched[3] == 1, "quick click (100 ms) latches cell 3");
        now_ms = 1200; live_press(0, 3);
        now_ms = 1300; live_release(0);
        CHECK(live_latched[3] == 0, "second quick click un-latches cell 3");
        now_ms = 1400; live_press(0, 3);
        now_ms = 2000; live_release(0);
        CHECK(live_latched[3] == 0, "600 ms hold is momentary, ends off");
        now_ms = 2100; live_press(0, 3);
        now_ms = 2449; live_release(0);
        CHECK(live_latched[3] == 1, "349 ms hold still counts as a click (boundary)");
        now_ms = 2500; live_press(0, 3);
        now_ms = 2850; live_release(0);
        CHECK(live_latched[3] == 0, "350 ms hold is momentary (boundary)");
        stub_echo = 1;
        CHECK(live_grid_active() == 1, "grid active when the app is on the ECHO page");
        stub_echo = 0;
        CHECK(live_grid_active() == 0, "grid inactive off the ECHO page");
        CHECK(live_playing() == 1, "live_playing() reads ps_playing()");
    }

    /* --- v10: script punches match the real buttons ---
     * The evdev path is: A punches the cell under the cursor, B/X/Y
     * punch fixed cells 1/2/3 (the G3/A3/B3 white keys). The script
     * models exactly that (kind 6 passes the cursor for A, the
     * button index for B/X/Y). This script moves the cursor to 2
     * then clicks A, B, X, Y in turn: A latches cell 2, B latches
     * cell 1, X un-latches cell 2, Y latches cell 3 — final mask
     * 0x000A. (An earlier draft of this test "fixed" the script to
     * punch the cursor for all four — that was wrong: it diverged
     * from the hardware. Reverted; the v9 script was faithful.) */
    {
        memset(live_latched, 0, sizeof live_latched);
        memset(live_src_active, 0, sizeof live_src_active);
        memset(live_key_down, 0, sizeof live_key_down);
        live_cursor = 0;
        n_script_evs = 0;
        script_parse("100:cur:2:0,200:aclick,300:bclick,400:xclick,500:yclick");
        for (uint32_t ms = 100; ms <= 600; ms++) {
            now_ms = ms;
            script_apply(ms);
        }
        uint32_t mask = 0;
        for (int i = 0; i < 16; i++) if (live_latched[i]) mask |= 1u << i;
        CHECK(mask == 0x000a, "script: A->cursor, B/X/Y->cells 1/2/3 (mask 0x%04x, expected 0x000a)", mask);
        CHECK(live_cursor == 2, "script: cursor is 2 after cur:2:0");
    }

    /* --- v10: FMB1 migration ---
     * A v9 warp.flash (FMB1: magic, count, length, per-object
     * number/length/bytes, CRC-32) beside the binary is copied once
     * into warp.store0. The record here is a valid RHTD
     * settings record (148 bytes incl. struct padding, world 5,
     * all-zero params — 0 is in range for every parameter). */
    {
        char dir[] = "/tmp/v10migtestXXXXXX";
        CHECK(mkdtemp(dir) != NULL, "mkdtemp for migration test");
        snprintf(store_dir, sizeof store_dir, "%s", dir);
        migrate_v9_flash();
        char p0[600];
        snprintf(p0, sizeof p0, "%s/warp.store0", dir);
        CHECK(access(p0, F_OK) != 0, "no flash file -> no store0, no crash");
        uint8_t flash[184];
        size_t flen = make_fmb1(flash, 5);
        CHECK(flen == sizeof flash, "synthetic FMB1 is %zu bytes", flen);
        char fp[600];
        snprintf(fp, sizeof fp, "%s/warp.flash", dir);
        CHECK(write_file(fp, flash, flen) == 0, "synthetic flash written");
        migrate_v9_flash();
        CHECK(access(p0, F_OK) == 0, "valid flash -> store0 created");
        CHECK(read_world(p0) == 5, "store0 is the 148-byte record, world byte 5");
        /* a corrupted flash (one record byte flipped) must not migrate */
        remove(p0);
        FILE *f = fopen(fp, "r+b");
        if (f) { fseek(f, 20, SEEK_SET); uint8_t b = 0xFF; fwrite(&b, 1, 1, f); fclose(f); }
        migrate_v9_flash();
        CHECK(access(p0, F_OK) != 0, "bad CRC -> no store0, no crash");
    }

    /* --- v23: legacy-name migration (the RhinoTiger -> Warp rename) ---
     * A v22 install's rhinotiger.store0/1 carry over to warp.store0/1,
     * and a legacy rhinotiger.flash is read the same way as warp.flash
     * (and copied to warp.flash on success). warp.* names win over the
     * legacy ones, and once warp.store0 exists the old files are never
     * re-read. */
    {
        uint8_t flash[184];
        char dir[] = "/tmp/v23migtestXXXXXX";
        CHECK(mkdtemp(dir) != NULL, "mkdtemp for v23 migration test");
        snprintf(store_dir, sizeof store_dir, "%s", dir);
        char p0[600], p1[600], lp0[600], lp1[600], fp[600], wfp[600];
        snprintf(p0, sizeof p0, "%s/warp.store0", dir);
        snprintf(p1, sizeof p1, "%s/warp.store1", dir);
        snprintf(lp0, sizeof lp0, "%s/rhinotiger.store0", dir);
        snprintf(lp1, sizeof lp1, "%s/rhinotiger.store1", dir);
        snprintf(fp, sizeof fp, "%s/rhinotiger.flash", dir);
        snprintf(wfp, sizeof wfp, "%s/warp.flash", dir);
        /* (a) legacy store0/1 migrate, world byte preserved, legacy
         * files left in place (copy, not move). */
        uint8_t rec[148];
        memset(rec, 0, sizeof rec);
        rec[0] = 'R'; rec[1] = 'H'; rec[2] = 'T'; rec[3] = 'D';
        rec[4] = 5;
        CHECK(write_file(lp0, rec, sizeof rec) == 0, "legacy store0 written");
        CHECK(write_file(lp1, "PNL!", 4) == 0, "legacy store1 written");
        migrate_v9_flash();
        CHECK(access(p0, F_OK) == 0, "legacy store0 -> warp.store0 created");
        CHECK(read_world(p0) == 5, "migrated store0 keeps world byte 5");
        CHECK(access(p1, F_OK) == 0, "legacy store1 -> warp.store1 created");
        CHECK(access(lp0, F_OK) == 0, "legacy store0 left in place");
        /* (b) once warp.store0 exists the legacy files are not
         * re-read: a different legacy record changes nothing. */
        rec[4] = 7;
        CHECK(write_file(lp0, rec, sizeof rec) == 0, "legacy store0 rewritten, world 7");
        migrate_v9_flash();
        CHECK(read_world(p0) == 5, "second migrate leaves warp.store0 alone (world 5)");
        remove(p0); remove(p1); remove(lp0); remove(lp1);
        /* (c) legacy flash migrates and is copied to warp.flash. */
        size_t flen = make_fmb1(flash, 5);
        CHECK(write_file(fp, flash, flen) == 0, "legacy flash written");
        migrate_v9_flash();
        CHECK(access(p0, F_OK) == 0, "legacy flash -> warp.store0 created");
        CHECK(read_world(p0) == 5, "legacy flash store0 is world 5");
        CHECK(access(wfp, F_OK) == 0, "legacy flash copied to warp.flash");
        CHECK(access(fp, F_OK) == 0, "legacy flash left in place");
        remove(p0); remove(wfp);
        /* (d) warp.flash wins over a legacy rhinotiger.flash. */
        CHECK(write_file(wfp, flash, flen) == 0, "warp.flash written, world 5");
        flen = make_fmb1(flash, 7);
        CHECK(write_file(fp, flash, flen) == 0, "legacy flash rewritten, world 7");
        migrate_v9_flash();
        CHECK(read_world(p0) == 5, "warp.flash wins over legacy flash (world 5, not 7)");
    }

    /* --- v13: knob select (L2/R2) + left stick X drives the selected knob --- */
    knob_sel = 0;
    knob_select_next();
    CHECK(knob_sel == 1, "knob next: K1 -> K2");
    knob_select_next();
    CHECK(knob_sel == 2, "knob next: K2 -> K3");
    knob_select_next();
    CHECK(knob_sel == 3, "knob next: K3 -> K4");
    knob_select_next();
    CHECK(knob_sel == 0, "knob next: K4 wraps to K1");
    knob_select_prev();
    CHECK(knob_sel == 3, "knob prev: K1 wraps to K4");
    knob_select_prev();
    CHECK(knob_sel == 2, "knob prev: K4 -> K3");
    /* L2/R2 buttons do the same, and octave is gone: no OCT button held */
    knob_sel = 0;
    buttons_held = 0;
    ev_key(BTN_TR2, 1);
    CHECK(knob_sel == 1, "R2 press selects next knob");
    CHECK((buttons_held & (1u << B_OCTP)) == 0, "R2 no longer presses OCT+");
    ev_key(BTN_TR2, 0);
    ev_key(BTN_TL2, 1);
    CHECK(knob_sel == 0, "L2 press selects previous knob");
    CHECK((buttons_held & (1u << B_OCTM)) == 0, "L2 no longer presses OCT-");
    ev_key(BTN_TL2, 0);
    /* --- v19: the stick remap (page-dependent left stick, right
     * stick Y drives the selected knob). The old roles are gone: the
     * left stick no longer drives knobs, and the right stick X does
     * nothing. On MAIN (neither ECHO nor LINE_SEQ) the left stick
     * punches: UP glitch stutter (STAIRS), DOWN reverse (REVERSE),
     * LEFT sweep down (TAPE), RIGHT sweep up (RISER) — sources 4..7,
     * quick flick latches, hold is momentary. --- */
    idle_active = 0;
    vis_active = 0; hooks_active = 0; calib_active = 0;
    stub_echo = 0; stub_line_seq = 0;   /* on MAIN */
    live_mode = LIVE_MACRO;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    memset(live_latched, 0, sizeof live_latched);
    memset(live_key_down, 0, sizeof live_key_down);
    knob_sel = 1;                       /* K2 */
    now_ms = 1000; ev_abs(ABS_Y, -25000);
    CHECK(live_key_down[14] && live_src_active[4], "v19 sticks: left stick UP punches STAIRS (cell 14, src 4)");
    now_ms = 1100; ev_abs(ABS_Y, 0);
    CHECK(live_latched[14] == 1, "v19 sticks: quick UP flick latches STAIRS");
    now_ms = 1200; ev_abs(ABS_Y, 25000);
    CHECK(live_key_down[11] && live_src_active[5], "v19 sticks: left stick DOWN punches REVERSE (cell 11, src 5)");
    now_ms = 1300; ev_abs(ABS_Y, 0);
    CHECK(live_latched[11] == 1, "v19 sticks: quick DOWN flick latches REVERSE");
    now_ms = 1400; ev_abs(ABS_X, -25000);
    CHECK(live_key_down[12] && live_src_active[6], "v19 sticks: left stick LEFT punches TAPE (cell 12, src 6)");
    now_ms = 1500; ev_abs(ABS_X, 0);
    CHECK(live_latched[12] == 1, "v19 sticks: quick LEFT flick latches TAPE");
    now_ms = 1600; ev_abs(ABS_X, 25000);
    CHECK(live_key_down[13] && live_src_active[7], "v19 sticks: left stick RIGHT punches RISER (cell 13, src 7)");
    now_ms = 1700; ev_abs(ABS_X, 0);
    CHECK(live_latched[13] == 1, "v19 sticks: quick RIGHT flick latches RISER");
    /* a 600 ms hold is momentary (ends off), like the face buttons. */
    now_ms = 2000; ev_abs(ABS_Y, -25000);
    now_ms = 2600; ev_abs(ABS_Y, 0);
    CHECK(live_latched[14] == 0, "v19 sticks: 600 ms UP hold is momentary, STAIRS ends off");
    /* the left stick drives no knob any more, on any page. */
    CHECK(enc_acc[E_K1] == 0 && enc_acc[E_K2] == 0, "v19 sticks: left stick punches drive no knob");
    /* right stick Y drives the selected knob; right stick X is unused. */
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    now_ms = 3000; ev_abs(ABS_RY, 25000);
    CHECK(enc_acc[E_K1 + knob_sel] == 1, "v19 sticks: right stick Y drives the selected knob (K2)");
    now_ms = 3100; ev_abs(ABS_RY, 0);
    now_ms = 3200; ev_abs(ABS_RY, -25000);
    CHECK(enc_acc[E_K1 + knob_sel] == 0, "v19 sticks: right stick Y the other way drives the knob back");
    now_ms = 3300; ev_abs(ABS_RY, 0);
    memset(enc_acc, 0, sizeof enc_acc);
    ev_abs(ABS_RX, 25000);
    CHECK(enc_acc[E_K3] == 0 && enc_acc[E_K4] == 0, "v19 sticks: right stick X does nothing");
    ev_abs(ABS_RX, 0);
    /* ECHO in GRID mode: the left stick is still the grid cursor (the
     * 19:47 refinement keeps the cursor's home on the ECHO page). */
    stub_echo = 1; live_mode = LIVE_GRID; live_cursor = 0;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    memset(live_latched, 0, sizeof live_latched);
    ev_abs(ABS_X, 25000);
    CHECK(live_cursor == 1 && enc_acc[E_K1] == 0 && enc_acc[E_K2] == 0 && live_src_active[7] == 0,
          "v19 sticks: left stick X on ECHO/GRID moves the cursor, punches nothing");
    ev_abs(ABS_X, 0);
    /* ECHO in MACRO mode: the stick punches (the cursor is a GRID-mode
     * thing, and the old MACRO knob role is gone). */
    live_mode = LIVE_MACRO;
    memset(stick_state, 0, sizeof stick_state);
    now_ms = 4000; ev_abs(ABS_X, 25000);
    CHECK(live_key_down[13] && live_cursor == 1, "v19 sticks: left stick X on ECHO/MACRO punches RISER, cursor stays");
    now_ms = 4100; ev_abs(ABS_X, 0);
    CHECK(live_latched[13] == 1, "v19 sticks: ECHO/MACRO RISER flick latches");
    /* LINE_SEQ: the left stick steps the line's STYLE (the pattern
     * slot) through the ALGO encoder. */
    stub_echo = 0; stub_line_seq = 1;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    ev_abs(ABS_X, 25000);
    CHECK(enc_acc[E_ALGO] == 1 && live_src_active[7] == 0, "v19 sticks: left stick RIGHT on LINE_SEQ steps STYLE +1, punches nothing");
    ev_abs(ABS_X, 0);
    ev_abs(ABS_Y, -25000);
    CHECK(enc_acc[E_ALGO] == 0, "v19 sticks: left stick UP on LINE_SEQ steps STYLE -1");
    ev_abs(ABS_Y, 0);
    stub_line_seq = 0;
    /* --- v18 ADC range / deadzone, re-asserted under the v19 remap:
     * the normalisation is unchanged (the old ±20000 threshold never
     * saw a 0..4095 stick), only the ACTION changed — the left stick
     * punches now, the right stick Y drives the selected knob. Each
     * flick is a 600 ms hold so it ends momentary (latch off) and the
     * sub-tests stay independent. --- */
    {
        /* a fake ADC range on device 0: 0..4095, centre ~2047, flat 0. */
        for (int a = 0; a < 4; a++) {
            ev_abs_have[0][a] = 1;
            ev_abs_min[0][a] = 0;
            ev_abs_max[0][a] = 4095;
            ev_abs_flat[0][a] = 0;
        }
        live_mode = LIVE_MACRO;
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        memset(live_latched, 0, sizeof live_latched);
        memset(live_key_down, 0, sizeof live_key_down);
        knob_sel = 1;   /* K2 */
        now_ms = 5000; ev_abs(ABS_X, 2047);
        CHECK(!live_key_down[13] && !live_key_down[12], "v19 sticks: ADC centre (2047) is rest");
        /* full deflection on an ADC stick acts — the old ±20000
         * threshold never saw it (4095 < 20000). */
        now_ms = 5100; ev_abs(ABS_X, 4095);
        CHECK(live_key_down[13] && live_src_active[7], "v19 sticks: ADC full deflection (4095) punches RISER");
        now_ms = 5700; ev_abs(ABS_X, 2047);
        CHECK(live_latched[13] == 0, "v19 sticks: 600 ms RISER hold is momentary");
        now_ms = 5800; ev_abs(ABS_X, 0);
        CHECK(live_key_down[12] && live_src_active[6], "v19 sticks: ADC full deflection the other way (0) punches TAPE");
        now_ms = 6400; ev_abs(ABS_X, 2047);
        CHECK(live_latched[12] == 0, "v19 sticks: 600 ms TAPE hold is momentary");
        /* deadzone ~0.3: 2600 is 27% deflection (no movement), 2700
         * is 32% (movement). */
        now_ms = 6500; ev_abs(ABS_X, 2600);
        CHECK(!live_key_down[13] && !live_key_down[12], "v19 sticks: ADC 2600 (27%) is inside the deadzone");
        now_ms = 6600; ev_abs(ABS_X, 2700);
        CHECK(live_key_down[13], "v19 sticks: ADC 2700 (32%) is past the deadzone");
        now_ms = 7200; ev_abs(ABS_X, 2047);
        /* ABS_Z is the right stick X now: no knob, no punch. ABS_RZ
         * is the right stick Y: the selected knob (K2 here, not the
         * old fixed K4). */
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        ev_abs(ABS_Z, 3000);
        CHECK(enc_acc[E_K3] == 0 && enc_acc[E_K2] == 0, "v19 sticks: ABS_Z (right stick X) drives nothing");
        ev_abs(ABS_Z, 2047);
        ev_abs(ABS_RZ, 3000);
        CHECK(enc_acc[E_K2] == 1, "v19 sticks: ABS_RZ drives the selected knob (K2)");
        ev_abs(ABS_RZ, 2047);
        ev_abs(ABS_RZ, 1000);
        CHECK(enc_acc[E_K2] == 0, "v19 sticks: ABS_RZ the other way drives the knob back");
        ev_abs(ABS_RZ, 2047);
        /* the hardware flat widens the deadzone when it is larger
         * than 0.3: flat 1000 on a 0..4095 axis is a 49% deadzone. */
        for (int a = 0; a < 4; a++) ev_abs_flat[0][a] = 1000;
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        memset(live_latched, 0, sizeof live_latched);
        memset(live_key_down, 0, sizeof live_key_down);
        now_ms = 8000; ev_abs(ABS_X, 3000);   /* 46% deflection, inside the 49% flat */
        CHECK(!live_key_down[13], "v19 sticks: flat 1000 holds 3000 (46%) inside the deadzone");
        now_ms = 8100; ev_abs(ABS_X, 3100);   /* 51% deflection, past the 49% flat */
        CHECK(live_key_down[13], "v19 sticks: flat 1000 lets 3100 (51%) through");
        now_ms = 8700; ev_abs(ABS_X, 2047);
        for (int a = 0; a < 4; a++) ev_abs_flat[0][a] = 0;
        /* the signed range still works, with the new 30% deadzone:
         * 12000 (37%) acts where the old ±20000 did not, 9000 (27%)
         * does not. */
        for (int a = 0; a < 4; a++) {
            ev_abs_min[0][a] = -32768;
            ev_abs_max[0][a] = 32767;
        }
        memset(enc_acc, 0, sizeof enc_acc);
        memset(stick_state, 0, sizeof stick_state);
        memset(live_latched, 0, sizeof live_latched);
        memset(live_key_down, 0, sizeof live_key_down);
        now_ms = 9000; ev_abs(ABS_X, 12000);
        CHECK(live_key_down[13], "v19 sticks: signed 12000 (37%) punches RISER (old threshold needed 20000)");
        now_ms = 9600; ev_abs(ABS_X, 0);
        CHECK(!live_key_down[13] && !live_key_down[12], "v19 sticks: signed 0 is rest after the release");
        now_ms = 9700; ev_abs(ABS_X, 9000);
        CHECK(!live_key_down[13], "v19 sticks: signed 9000 (27%) is inside the deadzone");
        now_ms = 9800; ev_abs(ABS_X, -12000);
        CHECK(live_key_down[12], "v19 sticks: signed -12000 punches TAPE");
        now_ms = 10400; ev_abs(ABS_X, 0);
        /* no range at all: the old signed assumption (the v19 remap
         * tests above already cover it — ±25000 punches, 0 rests). */
        for (int a = 0; a < 4; a++) ev_abs_have[0][a] = 0;
    }
    /* script l2/r2 */
    n_script_evs = 0;
    knob_sel = 0;
    script_parse("0:l2,100:r2,200:r2");
    CHECK(n_script_evs == 3, "script l2/r2 parse to 3 events");
    script_apply(0);
    CHECK(knob_sel == 3, "script l2 selects previous knob");
    script_apply(100);
    CHECK(knob_sel == 0, "script r2 selects next knob (wrap)");
    script_apply(200);
    CHECK(knob_sel == 1, "script r2 selects next knob");
    /* the red label: render the live panel with K2 selected and check
     * the knob row band — red pixels in K2's column, none in K1's/K3's */
    {
        int red_k2 = 0, red_k1 = 0, red_k3 = 0;
        knob_sel = 1;
        memset(frame640, 0, sizeof frame640);
        render_live();
        for (int y = 388; y < 414; y++)
            for (int x = 0; x < 480; x++) {
                uint16_t px = frame640[y * 640 + x];
                if (px == 0xF800u) {
                    if (x >= 130 && x < 248) red_k2++;
                    else if (x >= 12 && x < 130) red_k1++;
                    else if (x >= 248 && x < 366) red_k3++;
                }
            }
        CHECK(red_k2 > 0, "red label: red pixels in the selected K2 column (got %d)", red_k2);
        CHECK(red_k1 == 0, "red label: no red pixels in the K1 column (got %d)", red_k1);
        CHECK(red_k3 == 0, "red label: no red pixels in the K3 column (got %d)", red_k3);
    }

    /* --- v14: VIS page — FFT, beat pulse, navigation, render --- */
    /* FFT: a sine at exactly bin 8 (8 cycles per 256 samples) peaks
     * in bin 8; silence is ~0 everywhere; an impulse at the window
     * peak is flat across bins. */
    {
        float in[256], mag[128];
        int argmax = -1;
        float mmax = -1.0f;
        for (int n = 0; n < 256; n++)
            in[n] = 16000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)n / 256.0f);
        vis_fft(in, mag);
        for (int k = 0; k < 128; k++)
            if (mag[k] > mmax) { mmax = mag[k]; argmax = k; }
        CHECK(argmax == 8, "FFT: sine at bin 8 peaks in bin 8 (got %d)", argmax);
        CHECK(mag[8] > 4.0f * mag[4], "FFT: bin 8 dominates bin 4 (%.0f vs %.0f)", mag[8], mag[4]);
        for (int n = 0; n < 256; n++) in[n] = 0.0f;
        vis_fft(in, mag);
        CHECK(mag[0] < 1.0f && mag[64] < 1.0f, "FFT: silence is ~0 (bin0 %.2f bin64 %.2f)", mag[0], mag[64]);
        for (int n = 0; n < 256; n++) in[n] = 0.0f;
        in[128] = 32767.0f;
        vis_fft(in, mag);
        {
            float mn = 1e30f, mx = 0.0f;
            for (int k = 0; k < 128; k++) { if (mag[k] < mn) mn = mag[k]; if (mag[k] > mx) mx = mag[k]; }
            CHECK(mx > 0.0f && mx / mn < 1.5f, "FFT: impulse is flat (max/min %.2f)", mx / mn);
        }
        /* bands: the bin-8 sine lights the band that holds bin 8, and
         * leaves the top band dark. */
        for (int n = 0; n < 256; n++)
            in[n] = 16000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)n / 256.0f);
        vis_fft(in, mag);
        memset(vis_bar, 0, sizeof vis_bar);
        vis_bands_update(mag);
        {
            int lit = -1;
            for (int b = 0; b < VIS_BARS; b++)
                if (vis_band_lo[b] <= 8 && 8 < vis_band_hi[b]) lit = b;
            CHECK(lit >= 0 && vis_bar[lit] > 0.5f, "bands: bin 8 lights its band (band %d height %.2f)", lit, lit >= 0 ? vis_bar[lit] : -1.0f);
            CHECK(vis_bar[VIS_BARS - 1] < 0.1f, "bands: top band stays dark (%.2f)", vis_bar[VIS_BARS - 1]);
        }
    }
    /* beat: the pulse fires exactly when tick/24 advances, and the
     * envelope is 1 just after the beat, 0.25 half a beat later. */
    {
        float env = -1.0f;
        vis_beat_seen = 0;
        CHECK(vis_beat_update(0, &env) == 0 && env > 0.99f, "beat: first call at tick 0, env 1.0 (got %.2f)", env);
        CHECK(vis_beat_update(12, &env) == 0 && env > 0.2f && env < 0.3f, "beat: tick 12, no new beat, env 0.25 (got %.2f)", env);
        CHECK(vis_beat_update(24, &env) == 1 && env > 0.99f, "beat: tick 24 advances the beat, env back to 1.0");
        CHECK(vis_beat_update(25, &env) == 0, "beat: tick 25, same beat");
        CHECK(vis_beat_update(48, &env) == 1, "beat: tick 48 advances the beat again");
    }
    /* navigation: VIS sits one SELECT right past GLOBAL (16, the last
     * page); SELECT left from VIS closes it; anywhere else the turn
     * passes through; a firmware page change closes it too. */
    vis_active = 0;
    stub_page = 16;
    CHECK(vis_select_enc(+1) == 1 && vis_active == 1, "VIS: SELECT right past GLOBAL opens VIS");
    CHECK(vis_select_enc(+1) == 1 && vis_active == 1, "VIS: SELECT right while on VIS stays on VIS");
    CHECK(vis_select_enc(-1) == 1 && vis_active == 0, "VIS: SELECT left from VIS closes it");
    stub_page = 0;
    CHECK(vis_select_enc(+1) == 0 && vis_active == 0, "VIS: SELECT right from MAIN passes through (no VIS)");
    vis_active = 0;
    stub_page = 16;
    vis_select_enc(+1);
    CHECK(vis_active == 1, "VIS: open again for the poll test");
    stub_page = 15;
    vis_poll();
    CHECK(vis_active == 0, "VIS: firmware page change (GLOBAL->ECHO) closes VIS");
    stub_page = 16;
    vis_select_enc(+1);
    vis_poll();
    CHECK(vis_active == 1, "VIS: poll with the page unchanged keeps VIS");
    /* D-pad and script go through the same gate */
    vis_active = 0;
    stub_page = 16;
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(vis_active == 1, "VIS: D-pad right past GLOBAL opens VIS");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(vis_active == 0, "VIS: D-pad left closes VIS");
    ev_key(BTN_DPAD_LEFT, 0);
    n_script_evs = 0;
    stub_page = 16;
    script_parse("0:enc:select:1,100:enc:select:-1");
    CHECK(n_script_evs == 2, "VIS: script enc:select parses to 2 events");
    script_apply(0);
    CHECK(vis_active == 1, "VIS: script enc:select:1 opens VIS");
    script_apply(100);
    CHECK(vis_active == 0, "VIS: script enc:select:-1 closes VIS");
    /* a SELECT turn that VIS does not consume must still reach the
     * firmware (regression: the first draft swallowed it and the page
     * never moved). */
    vis_active = 0;
    stub_page = 0;
    memset(enc_acc, 0, sizeof enc_acc);
    n_script_evs = 0;
    script_parse("0:enc:select:1");
    script_apply(0);
    CHECK(enc_acc[E_SELECT] == 1, "VIS: script enc:select:1 from MAIN reaches the firmware (not swallowed)");
    /* script "ppm" writes a numbered PPM of the current frame */
    n_script_evs = 0;
    vis_ppm_n = 0;
    script_parse("0:ppm");
    CHECK(n_script_evs == 1, "VIS: script ppm parses to 1 event");
    script_apply(0);
    {
        FILE *pf = fopen("out-1.ppm", "rb");
        char hdr[4] = {0};
        size_t hn = pf ? fread(hdr, 1, 2, pf) : 0;
        if (pf) fclose(pf);
        CHECK(hn == 2 && hdr[0] == 'P' && hdr[1] == '6', "VIS: script ppm wrote out-1.ppm (P6)");
        remove("out-1.ppm");
    }
    /* v19: on VIS the left stick punches (in GRID mode it would
     * otherwise move the cursor); the knob is the right stick Y now. */
    vis_active = 1;
    live_mode = LIVE_GRID;
    live_cursor = 0;
    knob_sel = 1;                       /* K2 */
    stub_echo = 0;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    memset(live_latched, 0, sizeof live_latched);
    memset(live_key_down, 0, sizeof live_key_down);
    ev_abs(ABS_X, 25000);
    CHECK(live_key_down[13] && live_src_active[7] && live_cursor == 0 && enc_acc[E_K2] == 0,
          "VIS: left stick X on VIS punches RISER, cursor unmoved, knob untouched");
    ev_abs(ABS_X, 0);
    vis_active = 0;
    /* render: feed a sine, draw VIS, and check the frame actually
     * shows the waveform, the spectrum (in the right band), and the
     * beat ring — then feed a different sine and check the spectrum
     * moves with it. */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            int16_t s = (int16_t)(12000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i] = s; pcm[2 * i + 1] = s;
        }
        vis_feed(pcm, 256);
        stub_tick = 0;                  /* on the beat: ring at full strength */
        vis_active = 1;
        memset(vis_bar, 0, sizeof vis_bar);
        memset(frame640, 0, sizeof frame640);
        render_vis();
        /* waveform pixels (LINE's acid = stub part 3 -> 0x1300) in the top band */
        int wave_px = 0, bar_px = 0, ring_px = 0;
        for (int y = 26; y < 103; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == 0x1300u) wave_px++;
        /* spectrum pixels in the band that holds bin 8 (any part colour) */
        int lit = -1;
        for (int b = 0; b < VIS_BARS; b++)
            if (vis_band_lo[b] <= 8 && 8 < vis_band_hi[b]) lit = b;
        int bx0 = 8 + lit * 26;
        for (int y = 140; y < 350; y++)
            for (int x = bx0; x < bx0 + 20; x++)
                if (frame640[y * 640 + x] != 0x1100u && frame640[y * 640 + x] != 0) bar_px++;
        /* v18: beat ring — DARK RED (VIS_BEAT_BORDER_COL, 0x8000) at
         * the frame edge on the beat, dimmed to 0x4000 late in the
         * beat, and absent off-beat. (v14-v17 drew it in the KICK
         * part's magenta, stub part 0 -> 0x1000; the VECTOR mode's
         * magenta Lissajous lines are unchanged.) */
        for (int y = 4; y < 476; y++)
            if (frame640[y * 640 + 5] == VIS_BEAT_BORDER_COL) ring_px++;
        CHECK(wave_px > 100, "VIS render: waveform drawn (got %d px)", wave_px);
        CHECK(bar_px > 100, "VIS render: spectrum bar drawn in the bin-8 band (got %d px)", bar_px);
        CHECK(ring_px > 100, "VIS render: beat ring drawn on the beat in dark red (got %d px)", ring_px);
        stub_tick = 18;   /* env = (1-18/24)^2 = 0.0625: the 1-px dimmed step */
        memset(frame640, 0, sizeof frame640);
        render_vis();
        int dim_px = 0;
        for (int y = 4; y < 476; y++)
            if (frame640[y * 640 + 4] == dim565(VIS_BEAT_BORDER_COL)) dim_px++;   /* 1 px wide: x=4, not x=5 */
        CHECK(dim_px > 100, "VIS render: beat ring dimmed late in the beat (got %d px)", dim_px);
        stub_tick = 20;   /* env = (1-20/24)^2 = 0.028 < 0.05: no ring at all */
        memset(frame640, 0, sizeof frame640);
        render_vis();
        int off_px = 0;
        for (int y = 4; y < 476; y++) {
            uint16_t px = frame640[y * 640 + 4];
            if (px == VIS_BEAT_BORDER_COL || px == dim565(VIS_BEAT_BORDER_COL)) off_px++;
        }
        CHECK(off_px == 0, "VIS render: no beat ring off-beat (got %d px)", off_px);
        stub_tick = 0;   /* back on the beat for the spectrum-move check below */
        /* a different sine moves the spectrum: bin 60 lights a high
         * band and leaves the bin-8 band dark. */
        for (int i = 0; i < 256; i++) {
            int16_t s = (int16_t)(12000.0f * sinf(2.0f * (float)M_PI * 60.0f * (float)i / 256.0f));
            pcm[2 * i] = s; pcm[2 * i + 1] = s;
        }
        vis_feed(pcm, 256);
        memset(vis_bar, 0, sizeof vis_bar);
        memset(frame640, 0, sizeof frame640);
        render_vis();
        int hi = -1;
        for (int b = 0; b < VIS_BARS; b++)
            if (vis_band_lo[b] <= 60 && 60 < vis_band_hi[b]) hi = b;
        int bar_hi = 0, bar_lo = 0;
        int hx0 = 8 + hi * 26;
        for (int y = 140; y < 350; y++) {
            for (int x = hx0; x < hx0 + 20; x++)
                if (frame640[y * 640 + x] != 0x1100u && frame640[y * 640 + x] != 0) bar_hi++;
            for (int x = bx0; x < bx0 + 20; x++)
                if (frame640[y * 640 + x] != 0x1100u && frame640[y * 640 + x] != 0) bar_lo++;
        }
        CHECK(bar_hi > 100 && bar_lo < 20, "VIS render: bin-60 sine moves the spectrum to the high band (high %d px, low %d px)", bar_hi, bar_lo);
        vis_active = 0;
    }

    /* --- v14 modes: cycling, the A button, script "vmode", renders --- */
    vis_mode = 0;
    CHECK(strcmp(vis_mode_name(), "SPECTRUM") == 0, "modes: mode 0 is SPECTRUM");
    vis_mode_cycle();
    CHECK(vis_mode == 1 && strcmp(vis_mode_name(), "SCOPE") == 0, "modes: cycle 0->1 SCOPE");
    vis_mode_cycle();
    CHECK(vis_mode == 2 && strcmp(vis_mode_name(), "PLASMA") == 0, "modes: cycle 1->2 PLASMA");
    vis_mode_cycle();
    CHECK(vis_mode == 3 && strcmp(vis_mode_name(), "VECTOR") == 0, "modes: cycle 2->3 VECTOR");
    vis_mode_cycle();
    CHECK(vis_mode == 4 && strcmp(vis_mode_name(), "PLANETS") == 0, "modes: cycle 3->4 PLANETS");
    vis_mode_cycle();
    CHECK(vis_mode == 5 && strcmp(vis_mode_name(), "ORGANIC") == 0, "modes: cycle 4->5 ORGANIC");
    vis_mode_cycle();
    CHECK(vis_mode == 6 && strcmp(vis_mode_name(), "TUNNEL") == 0, "modes: cycle 5->6 TUNNEL");
    vis_mode_cycle();
    CHECK(vis_mode == 7 && strcmp(vis_mode_name(), "STARFIELD") == 0, "modes: cycle 6->7 STARFIELD");
    vis_mode_cycle();
    CHECK(vis_mode == 8 && strcmp(vis_mode_name(), "KALEIDOSCOPE") == 0, "modes: cycle 7->8 KALEIDOSCOPE");
    vis_mode_cycle();
    CHECK(vis_mode == 9 && strcmp(vis_mode_name(), "FIRE") == 0, "modes: cycle 8->9 FIRE");
    vis_mode_cycle();
    CHECK(vis_mode == 10 && strcmp(vis_mode_name(), "RADIAL") == 0, "modes: cycle 9->10 RADIAL");
    vis_mode_cycle();
    CHECK(vis_mode == 11 && strcmp(vis_mode_name(), "WAVE") == 0, "modes: cycle 10->11 WAVE");
    vis_mode_cycle();
    CHECK(vis_mode == 12 && strcmp(vis_mode_name(), "GOOM") == 0, "modes: cycle 11->12 GOOM");
    vis_mode_cycle();
    CHECK(vis_mode == 13 && strcmp(vis_mode_name(), "SYNTHWAVE") == 0, "modes: cycle 12->13 SYNTHWAVE");
    vis_mode_cycle();
    CHECK(vis_mode == 14 && strcmp(vis_mode_name(), "RADAR") == 0, "modes: cycle 13->14 RADAR");
    vis_mode_cycle();
    CHECK(vis_mode == 15 && strcmp(vis_mode_name(), "INVADERS") == 0, "modes: cycle 14->15 INVADERS");
    vis_mode_cycle();
    CHECK(vis_mode == 16 && strcmp(vis_mode_name(), "MAZE") == 0, "modes: cycle 15->16 MAZE");
    vis_mode_cycle();
    CHECK(vis_mode == 17 && strcmp(vis_mode_name(), "VECTCUBE") == 0, "modes: cycle 16->17 VECTCUBE");
    vis_mode_cycle();
    CHECK(vis_mode == 18 && strcmp(vis_mode_name(), "HELIX") == 0, "modes: cycle 17->18 HELIX");
    vis_mode_cycle();
    CHECK(vis_mode == 19 && strcmp(vis_mode_name(), "VORTEX") == 0, "modes: cycle 18->19 VORTEX");
    vis_mode_cycle();
    CHECK(vis_mode == 20 && strcmp(vis_mode_name(), "LISSAJOUS") == 0, "modes: cycle 19->20 LISSAJOUS");
    vis_mode_cycle();
    CHECK(vis_mode == 21 && strcmp(vis_mode_name(), "WARP") == 0, "modes: cycle 20->21 WARP");
    vis_mode_cycle();
    CHECK(vis_mode == 22 && strcmp(vis_mode_name(), "WAVEFORM") == 0, "modes: cycle 21->22 WAVEFORM");
    vis_mode_cycle();
    CHECK(vis_mode == 23 && strcmp(vis_mode_name(), "MILKDROP") == 0, "modes: cycle 22->23 MILKDROP");
    vis_mode_cycle();
    CHECK(vis_mode == 24 && strcmp(vis_mode_name(), "MATRIX") == 0, "modes: cycle 23->24 MATRIX");
    vis_mode_cycle();
    CHECK(vis_mode == 25 && strcmp(vis_mode_name(), "CONWAY") == 0, "modes: cycle 24->25 CONWAY");
    /* v22: the 14 scene modes follow CONWAY (26..39), then wrap. */
    vis_mode_cycle();
    CHECK(vis_mode == 26 && strcmp(vis_mode_name(), "FOREST") == 0, "v22 modes: cycle 25->26 FOREST");
    vis_mode_cycle();
    CHECK(vis_mode == 27 && strcmp(vis_mode_name(), "LAKE") == 0, "v22 modes: cycle 26->27 LAKE");
    vis_mode_cycle();
    CHECK(vis_mode == 28 && strcmp(vis_mode_name(), "SKY") == 0, "v22 modes: cycle 27->28 SKY");
    vis_mode_cycle();
    CHECK(vis_mode == 29 && strcmp(vis_mode_name(), "BEACH") == 0, "v22 modes: cycle 28->29 BEACH");
    vis_mode_cycle();
    CHECK(vis_mode == 30 && strcmp(vis_mode_name(), "DESERT") == 0, "v22 modes: cycle 29->30 DESERT");
    vis_mode_cycle();
    CHECK(vis_mode == 31 && strcmp(vis_mode_name(), "CLUB") == 0, "v22 modes: cycle 30->31 CLUB");
    vis_mode_cycle();
    CHECK(vis_mode == 32 && strcmp(vis_mode_name(), "CAMP") == 0, "v22 modes: cycle 31->32 CAMP");
    vis_mode_cycle();
    CHECK(vis_mode == 33 && strcmp(vis_mode_name(), "FARM") == 0, "v22 modes: cycle 32->33 FARM");
    vis_mode_cycle();
    CHECK(vis_mode == 34 && strcmp(vis_mode_name(), "CITY") == 0, "v22 modes: cycle 33->34 CITY");
    vis_mode_cycle();
    CHECK(vis_mode == 35 && strcmp(vis_mode_name(), "OCEAN") == 0, "v22 modes: cycle 34->35 OCEAN");
    vis_mode_cycle();
    CHECK(vis_mode == 36 && strcmp(vis_mode_name(), "MOUNTAINS") == 0, "v22 modes: cycle 35->36 MOUNTAINS");
    vis_mode_cycle();
    CHECK(vis_mode == 37 && strcmp(vis_mode_name(), "SPACE") == 0, "v22 modes: cycle 36->37 SPACE");
    vis_mode_cycle();
    CHECK(vis_mode == 38 && strcmp(vis_mode_name(), "RAIN") == 0, "v22 modes: cycle 37->38 RAIN");
    vis_mode_cycle();
    CHECK(vis_mode == 39 && strcmp(vis_mode_name(), "SUNSET") == 0, "v22 modes: cycle 38->39 SUNSET");
    CHECK(VIS_NMODES == 40, "v22 modes: 40 modes in all (got %d)", VIS_NMODES);
    vis_mode_cycle();
    CHECK(vis_mode == 0, "v22 modes: cycle wraps 39->0 SPECTRUM");
    /* A on VIS cycles the mode and plays no note; off VIS it does not
     * cycle (it plays its white key as before) */
    vis_active = 1;
    vis_mode = 0;
    keys_held = 0;
    ev_key(BTN_SOUTH, 1);
    CHECK(vis_mode == 1, "modes: A on VIS cycles SPECTRUM->SCOPE");
    CHECK((keys_held & 1u) == 0, "modes: A on VIS plays no note (F3 not held)");
    ev_key(BTN_SOUTH, 0);
    CHECK(vis_mode == 1, "modes: A release on VIS does not cycle again");
    vis_active = 0;
    vis_mode = 0;
    keys_held = 0;
    ev_key(BTN_SOUTH, 1);
    CHECK(vis_mode == 0, "modes: A off VIS does not cycle the mode");
    CHECK((keys_held & 1u) != 0, "modes: A off VIS still plays its white key (F3 held)");
    ev_key(BTN_SOUTH, 0);
    keys_held = 0;
    /* script "vmode" cycles the mode */
    vis_mode = 0;
    n_script_evs = 0;
    script_parse("0:vmode,100:vmode");
    CHECK(n_script_evs == 2, "modes: script vmode parses to 2 events");
    script_apply(0);
    CHECK(vis_mode == 1, "modes: script vmode cycles to SCOPE");
    script_apply(100);
    CHECK(vis_mode == 2, "modes: script vmode cycles to PLASMA");
    /* every mode renders something audio-driven and distinct: one
     * stereo sine pair (L bin 8, R bin 13 — the Lissajous opens up),
     * each mode rendered into a fresh frame, hash-checked distinct. */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            pcm[2 * i] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i + 1] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
        }
        vis_feed(pcm, 256);
        stub_tick = 0;                  /* on the beat: ring at full strength */
        vis_active = 1;
        uint64_t hashes[12] = { 0 };
        for (int m = 0; m < 12; m++) {
            vis_mode = m;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            uint64_t h = 146959ULL;
            for (int p = 0; p < 640 * 480; p++) { h ^= frame640[p]; h *= 1099511628211ULL; }
            hashes[m] = h;
        }
        {
            int distinct = 1;
            for (int a = 0; a < 12 && distinct; a++)
                for (int b = a + 1; b < 12; b++)
                    if (hashes[a] == hashes[b]) distinct = 0;
            CHECK(distinct, "modes render: all twelve modes draw a distinct frame");
        }
        /* SCOPE: the acid waveform fills the content area (tall span) */
        vis_mode = VIS_SCOPE;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int scope_px = 0, scope_ymin = 480, scope_ymax = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] == 0x1300u) {
                        scope_px++;
                        if (y < scope_ymin) scope_ymin = y;
                        if (y > scope_ymax) scope_ymax = y;
                    }
            CHECK(scope_px > 500 && scope_ymax - scope_ymin > 100, "modes render: SCOPE waveform fills the area (%d px, span %d)", scope_px, scope_ymax - scope_ymin);
        }
        /* PLASMA: the field covers the content area in the part hues */
        vis_mode = VIS_PLASMA;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int plasma_px = 0, plasma_parts = 0;
            for (int y = 26; y < 362; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] != 0x1100u) plasma_px++;
            for (int p = 0; p < 6; p++) {
                if (p == 1) continue;   /* part 1 IS the background colour in the stub */
                int found = 0;
                for (int y = 26; y < 362 && !found; y++)
                    for (int x = 0; x < 640; x++)
                        if (frame640[y * 640 + x] == (uint16_t)(0x1000u + p * 0x100)) { found = 1; break; }
                if (found) plasma_parts++;
            }
            CHECK(plasma_px > 100000 && plasma_parts == 5, "modes render: PLASMA field covers the area (%d px, %d/5 part hues)", plasma_px, plasma_parts);
        }
        /* VECTOR: the magenta Lissajous (part 0's colour — unchanged
         * in v18), inside the frame (the beat ring is dark red now,
         * so the border is excluded by colour too) */
        vis_mode = VIS_VECTOR;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int vec_px = 0;
            for (int y = 30; y < 360; y++)
                for (int x = 20; x < 620; x++)
                    if (frame640[y * 640 + x] == 0x1000u) vec_px++;
            CHECK(vec_px > 100, "modes render: VECTOR Lissajous drawn (%d px)", vec_px);
        }
        /* PLANETS: sun, bodies and trails in the part hues (not the
         * background part 1, not the border ring) */
        vis_mode = VIS_PLANETS;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int planet_px = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 12; x < 628; x++) {
                    uint16_t px = frame640[y * 640 + x];
                    if (px == 0x1000u || px == 0x1200u || px == 0x1300u || px == 0x1400u || px == 0x1500u) planet_px++;
                }
            CHECK(planet_px > 300, "modes render: PLANETS bodies+sun+trails drawn (%d px)", planet_px);
        }
        /* ORGANIC: big blobs in the part hues */
        vis_mode = VIS_ORGANIC;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int org_px = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 12; x < 628; x++) {
                    uint16_t px = frame640[y * 640 + x];
                    if (px == 0x1000u || px == 0x1200u || px == 0x1300u) org_px++;
                }
            CHECK(org_px > 5000, "modes render: ORGANIC blobs drawn (%d px)", org_px);
        }
        vis_active = 0;
        vis_mode = 0;
    }

    /* --- v16 modes: render signatures for the six new modes, and the
     * mode persisting for the session --- */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            pcm[2 * i] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i + 1] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
        }
        /* fill the whole waveform ring (WAVE reads it across its grid) */
        for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
        stub_tick = 0;                  /* on the beat: env at full strength */
        /* open VIS properly (the HOOKS tests leave stub_page off
         * GLOBAL, and vis_poll would close a directly-set VIS) */
        stub_page = 16;
        CHECK(vis_select_enc(+1) == 1 && vis_active == 1, "v16: open VIS via SELECT right past GLOBAL");
        /* TUNNEL: rings + spokes in the part hues (not the background) */
        vis_mode = VIS_TUNNEL;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int tun_px = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 12; x < 628; x++)
                    if (frame640[y * 640 + x] != 0x1100u) tun_px++;
            CHECK(tun_px > 200, "v16 render: TUNNEL rings+spokes drawn (%d px)", tun_px);
        }
        /* STARFIELD: stars in the part hues */
        vis_mode = VIS_STARFIELD;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int star_px = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 12; x < 628; x++) {
                    uint16_t px = frame640[y * 640 + x];
                    if (px == 0x1000u || px == 0x1200u || px == 0x1300u || px == 0x1400u || px == 0x1500u) star_px++;
                }
            CHECK(star_px > 40, "v16 render: STARFIELD stars drawn (%d px)", star_px);
        }
        /* KALEIDOSCOPE: the mirrored field covers the content area */
        vis_mode = VIS_KALEIDOSCOPE;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int kal_px = 0;
            for (int y = 26; y < 362; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] != 0x1100u) kal_px++;
            CHECK(kal_px > 100000, "v16 render: KALEIDOSCOPE field covers the area (%d px)", kal_px);
        }
        /* FIRE: let the flame rise (heat climbs one row per present),
         * then it must fill the lower half in more than one hue */
        vis_mode = VIS_FIRE;
        for (int f = 0; f < 30; f++) {
            memset(frame640, 0, sizeof frame640);
            render_vis();
        }
        {
            int fire_px = 0, fire_base = 0, fire_tip = 0;
            for (int y = 200; y < 362; y++)
                for (int x = 0; x < 640; x++) {
                    uint16_t px = frame640[y * 640 + x];
                    if (px != 0x1100u) fire_px++;
                    if (px == 0x1000u) fire_base++;
                    if (px == 0x1300u) fire_tip++;
                }
            CHECK(fire_px > 5000 && fire_base > 100 && fire_tip > 100,
                  "v16 render: FIRE flame risen (area %d px, base %d px, tip %d px)", fire_px, fire_base, fire_tip);
        }
        /* RADIAL: circular bars in the part hues */
        vis_mode = VIS_RADIAL;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int rad_px = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 12; x < 628; x++) {
                    uint16_t px = frame640[y * 640 + x];
                    if (px == 0x1000u || px == 0x1200u || px == 0x1300u || px == 0x1400u || px == 0x1500u) rad_px++;
                }
            CHECK(rad_px > 300, "v16 render: RADIAL circular bars drawn (%d px)", rad_px);
        }
        /* WAVE: the landscape grid in the part hues */
        vis_mode = VIS_WAVE;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            int wav_px = 0;
            for (int y = 26; y < 361; y++)
                for (int x = 12; x < 628; x++) {
                    uint16_t px = frame640[y * 640 + x];
                    if (px == 0x1000u || px == 0x1200u || px == 0x1300u || px == 0x1400u || px == 0x1500u) wav_px++;
                }
            CHECK(wav_px > 500, "v16 render: WAVE landscape grid drawn (%d px)", wav_px);
        }
        /* the mode persists across renders and polls, and A cycles
         * through the new modes and wraps */
        vis_mode = 9;   /* FIRE */
        render_vis();
        CHECK(vis_mode == 9 && strcmp(vis_mode_name(), "FIRE") == 0, "v16: mode persists across a render (FIRE)");
        vis_poll();   /* page unchanged: VIS stays, mode stays */
        CHECK(vis_active == 1 && vis_mode == 9, "v16: mode persists across vis_poll (FIRE)");
        ev_key(BTN_SOUTH, 1);
        CHECK(vis_mode == 10, "v16: A on VIS cycles FIRE->RADIAL");
        ev_key(BTN_SOUTH, 0);
        ev_key(BTN_SOUTH, 1);
        CHECK(vis_mode == 11 && strcmp(vis_mode_name(), "WAVE") == 0, "v16: A on VIS cycles RADIAL->WAVE");
        ev_key(BTN_SOUTH, 0);
        ev_key(BTN_SOUTH, 1);
        CHECK(vis_mode == 12 && strcmp(vis_mode_name(), "GOOM") == 0, "v17: A on VIS cycles WAVE->GOOM");
        ev_key(BTN_SOUTH, 0);
        ev_key(BTN_SOUTH, 1);
        CHECK(vis_mode == 13 && strcmp(vis_mode_name(), "SYNTHWAVE") == 0, "v19: A on VIS cycles GOOM->SYNTHWAVE");
        ev_key(BTN_SOUTH, 0);
        vis_mode = VIS_CONWAY;
        ev_key(BTN_SOUTH, 1);
        CHECK(vis_mode == 26 && strcmp(vis_mode_name(), "FOREST") == 0, "v22: A on VIS cycles CONWAY->FOREST");
        ev_key(BTN_SOUTH, 0);
        vis_mode = VIS_SUNSET;
        ev_key(BTN_SOUTH, 1);
        CHECK(vis_mode == 0, "v22: A on VIS wraps SUNSET->SPECTRUM");
        ev_key(BTN_SOUTH, 0);
        vis_active = 0;
        vis_mode = 0;
    }

    /* --- v17 GOOM: the vendored core renders, animates, and the HUD
     * strips stay solid over the full-frame picture. --- */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            pcm[2 * i] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i + 1] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
        }
        for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
        stub_tick = 0;
        stub_page = 16;
        CHECK(vis_select_enc(+1) == 1 && vis_active == 1, "v17 GOOM: open VIS via SELECT right past GLOBAL");
        vis_mode = VIS_GOOM;
        memset(frame640, 0, sizeof frame640);
        render_vis();
        {
            /* the picture area (below the title strip) is Goom's, not
             * the background; the HUD strips are the background. */
            int goom_px = 0;
            for (int y = 26; y < 364; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] != 0x1100u) goom_px++;
            CHECK(goom_px > 10000, "v17 GOOM: Goom picture drawn (%d px, not background)", goom_px);
            CHECK(frame640[0] == 0x1100u && frame640[639] == 0x1100u,
                  "v17 GOOM: title strip solid (corners are the background)");
            CHECK(frame640[479 * 640] == 0x1100u && frame640[479 * 640 + 639] == 0x1100u,
                  "v17 GOOM: info strip solid (bottom corners are the background)");
            {
                /* the title text is drawn AFTER the picture (v17 fix:
                 * Goom's HUD strips would erase it otherwise). */
                int title_px = 0;
                for (int y = 6; y < 22; y++)
                    for (int x = 0; x < 640; x++)
                        if (frame640[y * 640 + x] == 0xFFFFu) title_px++;
                CHECK(title_px > 20, "v17 GOOM: title text drawn over the picture (%d px)", title_px);
            }
        }
        /* a second present with fresh audio animates the picture.
         * v22: Goom now updates at half rate (15 fps), so a single
         * second present may show the same Goom frame — the update
         * runs on alternate presents. Render three more times and
         * check the last differs (at least one update ran), and
         * check the half-rate toggle flips each present. */
        {
            uint16_t first[640 * 480];
            memcpy(first, frame640, sizeof first);
            int half0 = vis_goom_half;
            for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
            render_vis();
            CHECK(vis_goom_half != half0, "v22 GOOM: half-rate toggle flips each present");
            for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
            render_vis();
            for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
            render_vis();
            int diff = 0;
            for (int i = 0; i < 640 * 480; i++)
                if (frame640[i] != first[i]) diff++;
            CHECK(diff > 1000, "v22 GOOM: fourth present differs (%d px) — it animates at 15 fps", diff);
        }
        /* mode persists across renders and polls. */
        render_vis();
        CHECK(vis_mode == 12 && strcmp(vis_mode_name(), "GOOM") == 0, "v17 GOOM: mode persists across a render");
        vis_poll();
        CHECK(vis_active == 1 && vis_mode == 12, "v17 GOOM: mode persists across vis_poll");
        vis_active = 0;
        vis_mode = 0;
    }

    /* --- v22 scene modes: each of the 14 renders a picture (not the
     * bare background) and animates — the frame at beat-phase 60
     * differs from the frame at phase 0. --- */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            pcm[2 * i] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i + 1] = (int16_t)(30000.0f * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
        }
        for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
        stub_tick = 0;
        stub_page = 16;
        vis_active = 1;
        for (int m = 26; m < 40; m++) {
            vis_mode = m;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            /* the picture is not the bare background: count pixels
             * that differ from the VIS background (part 1, 0x1100). */
            int pic = 0;
            for (int i = 0; i < 640 * 480; i++)
                if (frame640[i] != 0x1100u) pic++;
            CHECK(pic > 10000, "v22 scene: %s renders a picture (%d px, not background)", vis_mode_names[m], pic);
            /* it animates: render 60 frames with a varying feed
             * (the level swells and the spectrum shifts, like real
             * music) and take the largest change from the first
             * frame — a single end-frame comparison can land on
             * the same beat phase and miss the motion. */
            {
                uint16_t first[640 * 480];
                memcpy(first, frame640, sizeof first);
                int maxdiff = 0;
                for (int f = 0; f < 60; f++) {
                    stub_tick += 24;
                    for (int i = 0; i < 256; i++) {
                        float a = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (float)f / 60.0f);
                        float fr = 8.0f + 6.0f * sinf(2.0f * (float)M_PI * (float)f / 47.0f);
                        pcm[2 * i] = (int16_t)(30000.0f * a * sinf(2.0f * (float)M_PI * fr * (float)i / 256.0f));
                        pcm[2 * i + 1] = (int16_t)(30000.0f * a * sinf(2.0f * (float)M_PI * 13.0f * (float)i / 256.0f));
                    }
                    for (int k = 0; k < 8; k++) vis_feed(pcm, 256);
                    render_vis();
                    int diff = 0;
                    for (int i = 0; i < 640 * 480; i++)
                        if (frame640[i] != first[i]) diff++;
                    if (diff > maxdiff) maxdiff = diff;
                }
                CHECK(maxdiff > 1000, "v22 scene: %s animates (max %d px differ over 60 frames)", vis_mode_names[m], maxdiff);
            }
        }
        vis_active = 0;
        vis_mode = 0;
    }

    /* --- v15: WARP splash — the logo header converts cleanly --- */
    stub_expect_held = 0;
    CHECK(warp_splash_on() == 0, "splash: off when the logo is down");
    stub_expect_held = 1;
    CHECK(warp_splash_on() == 1, "splash: on while the logo is up");
    stub_expect_held = 0;
    {
        memset(frame640, 0, sizeof frame640);
        render_warp_splash();
        CHECK(frame640[0] == 0x0000u && frame640[639] == 0x0000u &&
              frame640[479 * 640] == 0x0000u && frame640[479 * 640 + 639] == 0x0000u,
              "splash: corners black");
        CHECK(frame640[240 * 640 + 320] == 0x07FFu,
              "splash: centre of the W is bright cyan (got 0x%04x)", frame640[240 * 640 + 320]);
        CHECK(frame640[67 * 640 + 315] == 0x27FFu,
              "splash: globe's brightest pixel (got 0x%04x)", frame640[67 * 640 + 315]);
        int splash_nz = 0;
        for (int i = 0; i < 640 * 480; i++) if (frame640[i]) splash_nz++;
        CHECK(splash_nz > 100000, "splash: %d non-black pixels", splash_nz);
    }

    /* --- v17: HOOKS — full-speed scheduling, loop wrap, clean stop --- */
    /* Full speed, exactly: one engine beat (136 BPM) is 480 hook-ticks
     * (v15's half-time 240 was a bad call — device testing showed the
     * half-speed hooks sounded awful). */
    CHECK(fabsf(HOOK_TICKS_PER_FRAME * 44100.0f * 60.0f / 136.0f - 480.0f) < 0.001f,
          "hook: one engine beat is 480 hook-ticks (full speed, got %.4f)",
          HOOK_TICKS_PER_FRAME * 44100.0f * 60.0f / 136.0f);
    {
        int16_t hbuf[512];
        memset(hbuf, 0, sizeof hbuf);
        hook_sel = HOOK_OFF;
        hook_select(HOOK_FLIM);
        CHECK(hook_sel == HOOK_FLIM, "hook: select FLIM");
        hook_mix(hbuf, 256);   /* block 0: the tick-0 pad chord */
        CHECK(hook_note_on(70) && hook_note_on(74), "hook: FLIM first chord (70/74) sounds in block 0");
        CHECK(!hook_note_on(35) && !hook_note_on(42) && !hook_note_on(38) && !hook_note_on(44),
              "hook: drum notes never sound (role 4 skipped)");
        CHECK(hook_voices_active() == 2, "hook: exactly 2 voices for the first chord (got %d)", hook_voices_active());
        /* the second chord is at tick 960: at full speed that is
         * 960 / 6.317 ticks per block = block 152. */
        for (int b = 1; b < 100; b++) hook_mix(hbuf, 256);
        CHECK(!hook_note_on(62) && !hook_note_on(65),
              "hook: second chord NOT sounding after 100 blocks (tick 960 needs 152 — full speed)");
        for (int b = 100; b < 160; b++) hook_mix(hbuf, 256);
        CHECK(hook_note_on(62) && hook_note_on(65), "hook: second chord (62/65) sounds by block 160");
        CHECK(!hook_note_on(70) && !hook_note_on(74), "hook: first chord released by block 160 (gate ends at tick 960)");
        /* a full loop: 15360 ticks / 6.317 ticks per block = 2432 blocks */
        for (int b = 160; b < 2440; b++) hook_mix(hbuf, 256);
        CHECK(hook_loop == 1, "hook: loop count is 1 after a full loop (got %d)", hook_loop);
        CHECK(hook_note_on(70) && hook_note_on(74), "hook: first chord sounds again in loop 2");
        /* deselect: every voice releases, none hangs */
        hook_select(HOOK_OFF);
        CHECK(hook_sel == HOOK_OFF, "hook: deselect sets OFF");
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);   /* 638 ms > 600 ms release (v18) */
        CHECK(hook_voices_active() == 0, "hook: all voices silent 638 ms after deselect (got %d)", hook_voices_active());
        /* HELIOSPHAN: tick-0 pad + lead, drums skipped */
        hook_select(HOOK_HELIOSPHAN);
        hook_mix(hbuf, 256);
        CHECK(hook_note_on(41) && hook_note_on(53) && hook_note_on(65),
              "hook: HELIOSPHAN first chord (41/53/65) sounds in block 0");
        CHECK(!hook_note_on(35) && !hook_note_on(42) && !hook_note_on(69),
              "hook: HELIOSPHAN drum notes never sound");
        CHECK(hook_voices_active() == 3, "hook: 3 voices for HELIOSPHAN's first chord (got %d)", hook_voices_active());
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
        CHECK(hook_voices_active() == 0, "hook: HELIOSPHAN voices silent after deselect");
        /* v17: every one of the 24 hooks loads and sounds. The table
         * is sane (events, pitched notes, artist), and each hook
         * produces a voice within one full loop (2432 blocks). */
        CHECK(HOOK_N == 25, "v17 hooks: 24 hooks + OFF = 25 rows (got %d)", HOOK_N);
        for (int h = 1; h < HOOK_N; h++) {
            CHECK(hook_defs[h].n > 0 && hook_defs[h].ev != NULL,
                  "v17 hooks: %s has events (%d)", hook_name(h), hook_defs[h].n);
            CHECK(hook_pitched_count(h) > 0,
                  "v17 hooks: %s has pitched notes (%d)", hook_name(h), hook_pitched_count(h));
            CHECK(hook_artist(h)[0] != 0,
                  "v17 hooks: %s has an artist (%s)", hook_name(h), hook_artist(h));
        }
        {
            hook_sel = HOOK_OFF;
            int sounded = 0;
            for (int h = 1; h < HOOK_N; h++) {
                hook_select(h);
                int on = 0;
                for (int b = 0; b < 2600 && !on; b++) {
                    hook_mix(hbuf, 256);
                    if (hook_voices_active() > 0) on = 1;
                }
                if (on) sounded++;
                else { failures++; printf("FAIL: v17 hooks: %s never sounded in a full loop\n", hook_name(h)); }
                hook_select(HOOK_OFF);
                for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
            }
            CHECK(sounded == 24, "v17 hooks: all 24 hooks sound within a loop (%d/24)", sounded);
        }
        /* the mix actually adds samples: a silent buffer gains energy */
        hook_select(HOOK_FLIM);
        memset(hbuf, 0, sizeof hbuf);
        hook_mix(hbuf, 256);
        int32_t energy = 0;
        for (int i = 0; i < 512; i++) energy += hbuf[i] < 0 ? -hbuf[i] : hbuf[i];
        CHECK(energy > 1000, "hook: the mix writes audible samples into a silent buffer (energy %d)", energy);
        hook_select(HOOK_OFF);
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
    }
    /* --- v22 DX7 voices: the six alive DX9 patches as hook voices. --- */
    {
        int16_t hbuf[512];
        /* the default is LUSH (0); the selector and its names. */
        CHECK(hook_dx7_voice == 0, "v22 DX7: default voice is LUSH (got %d)", hook_dx7_voice);
        CHECK(HOOK_DX7_NVOICES == 7, "v22 DX7: 7 voices — LUSH + 6 DX7 (got %d)", HOOK_DX7_NVOICES);
        CHECK(strcmp(hook_dx7_names[0], "LUSH") == 0 && strcmp(hook_dx7_names[1], "DX9.10") == 0
              && strcmp(hook_dx7_names[2], "DX9.18") == 0 && strcmp(hook_dx7_names[3], "DX9.2") == 0
              && strcmp(hook_dx7_names[4], "DX9.8") == 0 && strcmp(hook_dx7_names[5], "DX9.9") == 0
              && strcmp(hook_dx7_names[6], "DX9.14") == 0,
              "v22 DX7: voice names are LUSH, DX9.10, DX9.18, DX9.2, DX9.8, DX9.9, DX9.14");
        /* a DX7 voice sounds through the FM pool, not the lush pool. */
        hook_dx7_set(1);   /* DX9.10 */
        CHECK(hook_dx7_voice == 1, "v22 DX7: hook_dx7_set(1) selects DX9.10");
        hook_select(HOOK_FLIM);
        memset(hbuf, 0, sizeof hbuf);
        hook_mix(hbuf, 256);
        CHECK(dx7_active() > 0, "v22 DX7: DX9.10 sounds in block 0 (FM pool, got %d)", dx7_active());
        CHECK(hook_voices_active() == 0, "v22 DX7: no lush voice sounds while a DX7 voice is selected (got %d)", hook_voices_active());
        /* switching back to LUSH releases the FM pool and the lush
         * voice sounds again. Deselect first (hook_select early-
         * returns when the hook is already selected, so the
         * position would not reset), then re-select FLIM so the
         * first chord fires as lush voices. */
        hook_dx7_set(0);
        hook_select(HOOK_OFF);
        hook_select(HOOK_FLIM);
        memset(hbuf, 0, sizeof hbuf);
        hook_mix(hbuf, 256);
        CHECK(hook_voices_active() > 0, "v22 DX7: the lush voice sounds again after switching back (got %d)", hook_voices_active());
        /* the FM pool takes 1.5 s to fade out — render past it. */
        for (int b = 0; b < 300; b++) hook_mix(hbuf, 256);
        CHECK(!dx7_active(), "v22 DX7: the FM pool is silent 1.7 s after switching to LUSH");
        /* all seven voices render distinct audio for the same hook.
         * Render FLIM for 300 blocks (~1.7 s, several notes) per
         * voice and hash the output — the voices differ in
         * algorithm, ratios and levels, so the hashes must differ. */
        {
            uint32_t hash[HOOK_DX7_NVOICES];
            for (int v = 0; v < HOOK_DX7_NVOICES; v++) {
                hook_dx7_set(v);
                hook_select(HOOK_FLIM);
                uint32_t h = 2166136261u;   /* FNV-1a over the rendered samples */
                for (int b = 0; b < 300; b++) {
                    memset(hbuf, 0, sizeof hbuf);
                    hook_mix(hbuf, 256);
                    for (int i = 0; i < 512; i++) {
                        h ^= (uint32_t)(uint16_t)hbuf[i];
                        h *= 16777619u;
                    }
                }
                hash[v] = h;
                hook_select(HOOK_OFF);
                for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
            }
            hook_dx7_set(0);
            int distinct = 1;
            for (int i = 0; i < HOOK_DX7_NVOICES; i++)
                for (int j = i + 1; j < HOOK_DX7_NVOICES; j++)
                    if (hash[i] == hash[j]) distinct = 0;
            CHECK(distinct, "v22 DX7: all 7 voices render distinct audio for FLIM");
            for (int v = 0; v < HOOK_DX7_NVOICES; v++)
                CHECK(hash[v] != 2166136261u, "v22 DX7: %s renders non-silent audio", hook_dx7_names[v]);
        }
        /* the voice cycles with L1/R1 on HOOKS (wraps), and does
         * nothing when HOOKS is closed (ALGO keeps the turn). */
        hooks_active = 1;
        hook_dx7_set(0);
        CHECK(hooks_voice_enc(+1) == 1 && hook_dx7_voice == 1, "v22 DX7: R1 on HOOKS cycles LUSH -> DX9.10");
        CHECK(hooks_voice_enc(+1) == 1 && hook_dx7_voice == 2, "v22 DX7: R1 on HOOKS cycles DX9.10 -> DX9.18");
        CHECK(hooks_voice_enc(-1) == 1 && hook_dx7_voice == 1, "v22 DX7: L1 on HOOKS cycles DX9.18 -> DX9.10");
        hook_dx7_set(6);
        CHECK(hooks_voice_enc(+1) == 1 && hook_dx7_voice == 0, "v22 DX7: R1 wraps DX9.14 -> LUSH");
        hook_dx7_set(0);
        CHECK(hooks_voice_enc(-1) == 1 && hook_dx7_voice == 6, "v22 DX7: L1 wraps LUSH -> DX9.14");
        hooks_active = 0;
        hook_dx7_set(0);
        CHECK(hooks_voice_enc(+1) == 0 && hook_dx7_voice == 0, "v22 DX7: R1 off HOOKS does not cycle the voice");
        hook_dx7_set(0);
        /* the script "voice:NAME" action parses to a kind-20 event. */
        n_script_evs = 0;
        script_parse("0:voice:DX9.10,100:voice:LUSH,200:voice:BOGUS");
        CHECK(n_script_evs == 2, "v22 DX7: script voice:DX9.10/voice:LUSH parse to 2 events (BOGUS ignored, got %d)", n_script_evs);
        script_apply(0);
        CHECK(hook_dx7_voice == 1, "v22 DX7: script voice:DX9.10 selects DX9.10");
        script_apply(100);
        CHECK(hook_dx7_voice == 0, "v22 DX7: script voice:LUSH selects LUSH");
        hook_dx7_set(0);
        /* cleanup: let the FM release fade finish (1.5 s) so the
         * next test starts with a silent FM pool — otherwise the
         * release tail would pollute the v18 attack measurement. */
        {
            int b;
            for (b = 0; b < 400 && dx7_active(); b++) hook_mix(hbuf, 256);
            CHECK(!dx7_active(), "v22 DX7: the FM pool is silent after the release fade (took %d blocks)", b);
        }
        hook_select(HOOK_OFF);
    }
    /* navigation: GLOBAL -> VIS -> HOOKS -> VIS -> GLOBAL, and leaving
     * the page stops the hook. */
    vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16; hook_sel = HOOK_OFF;
    CHECK(hostpage_select_enc(+1) == 1 && vis_active == 1 && hooks_active == 0,
          "HOOKS: SELECT right past GLOBAL opens VIS");
    CHECK(hostpage_select_enc(+1) == 1 && vis_active == 0 && hooks_active == 1,
          "HOOKS: SELECT right from VIS opens HOOKS");
    CHECK(hostpage_select_enc(+1) == 1 && hooks_active == 0 && calib_active == 1,
          "CALIB: SELECT right from HOOKS opens CALIB");
    CHECK(hostpage_select_enc(+1) == 1 && calib_active == 1,
          "CALIB: SELECT right on CALIB stays on CALIB (end of the cycle)");
    CHECK(hostpage_select_enc(-1) == 1 && calib_active == 0 && hooks_active == 1,
          "CALIB: SELECT left from CALIB goes back to HOOKS");
    hook_select(HOOK_FLIM);
    CHECK(hostpage_select_enc(-1) == 1 && hooks_active == 0 && vis_active == 1,
          "HOOKS: SELECT left from HOOKS goes back to VIS");
    CHECK(hook_sel == HOOK_OFF, "HOOKS: leaving the page stops the hook");
    CHECK(hostpage_select_enc(-1) == 1 && vis_active == 0 && hooks_active == 0,
          "HOOKS: SELECT left from VIS closes it");
    /* D-pad and script go through the same gate */
    vis_active = 0; hooks_active = 0; stub_page = 16; hook_sel = HOOK_OFF;
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(vis_active == 1, "HOOKS: D-pad right past GLOBAL opens VIS");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_RIGHT, 1);
    CHECK(hooks_active == 1, "HOOKS: D-pad right from VIS opens HOOKS");
    ev_key(BTN_DPAD_RIGHT, 0);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(hook_sel == HOOK_FLIM, "HOOKS: D-pad up selects FLIM");
    ev_key(BTN_DPAD_UP, 0);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(hook_sel == HOOK_HELIOSPHAN, "HOOKS: D-pad up selects HELIOSPHAN");
    ev_key(BTN_DPAD_UP, 0);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(hook_sel == HOOK_ASSASSIN, "HOOKS: D-pad up selects ASSASSIN (the third hook)");
    ev_key(BTN_DPAD_UP, 0);
    /* cycle all the way to the last hook: 21 more ups from ASSASSIN */
    for (int k = 0; k < 21; k++) {
        ev_key(BTN_DPAD_UP, 1);
        ev_key(BTN_DPAD_UP, 0);
    }
    CHECK(hook_sel == HOOK_THUNDERSTRUCK, "HOOKS: D-pad up reaches the last hook (THUNDERSTRUCK)");
    CHECK(hooks_scroll == HOOK_N - HOOKS_ROWS_VISIBLE,
          "HOOKS: window scrolled to the bottom (scroll %d)", hooks_scroll);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: D-pad up wraps to OFF");
    CHECK(hooks_scroll == 0, "HOOKS: window back at the top (scroll %d)", hooks_scroll);
    ev_key(BTN_DPAD_UP, 0);
    ev_key(BTN_DPAD_DOWN, 1);
    CHECK(hook_sel == HOOK_THUNDERSTRUCK, "HOOKS: D-pad down wraps to THUNDERSTRUCK");
    CHECK(hooks_scroll == HOOK_N - HOOKS_ROWS_VISIBLE,
          "HOOKS: D-pad down scrolls to the bottom (scroll %d)", hooks_scroll);
    ev_key(BTN_DPAD_DOWN, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(hooks_active == 0 && vis_active == 1 && hook_sel == HOOK_OFF,
          "HOOKS: D-pad left leaves HOOKS for VIS and stops the hook");
    ev_key(BTN_DPAD_LEFT, 0);
    ev_key(BTN_DPAD_LEFT, 1);
    CHECK(vis_active == 0, "HOOKS: D-pad left closes VIS");
    ev_key(BTN_DPAD_LEFT, 0);
    /* D-pad U/D off HOOKS still drives PRESET, hook untouched */
    hook_sel = HOOK_OFF;
    memset(enc_acc, 0, sizeof enc_acc);
    ev_key(BTN_DPAD_UP, 1);
    CHECK(enc_acc[E_PRESET] == 1 && hook_sel == HOOK_OFF,
          "HOOKS: D-pad up off HOOKS drives PRESET, hook untouched");
    ev_key(BTN_DPAD_UP, 0);
    /* a firmware page change closes HOOKS too */
    vis_active = 0; hooks_active = 0; stub_page = 16;
    hostpage_select_enc(+1);
    hostpage_select_enc(+1);
    CHECK(hooks_active == 1, "HOOKS: open again for the poll test");
    stub_page = 15;
    hooks_poll();
    CHECK(hooks_active == 0, "HOOKS: firmware page change closes HOOKS");
    stub_page = 16;
    /* script "hook:NAME" */
    n_script_evs = 0; hook_sel = HOOK_OFF;
    script_parse("0:hook:FLIM,100:hook:OFF,200:hook:BOGUS");
    CHECK(n_script_evs == 2, "HOOKS: script hook:FLIM/hook:OFF parse to 2 events (BOGUS ignored)");
    script_apply(0);
    CHECK(hook_sel == HOOK_FLIM, "HOOKS: script hook:FLIM selects FLIM");
    script_apply(100);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: script hook:OFF deselects");
    /* v17: a Gen X hook by script name (with a space in it). */
    n_script_evs = 0; hook_sel = HOOK_OFF;
    script_parse("0:hook:THUNDERSTRUCK,100:hook:OFF");
    CHECK(n_script_evs == 2, "HOOKS: script hook:THUNDERSTRUCK parses to 2 events");
    script_apply(0);
    CHECK(hook_sel == HOOK_THUNDERSTRUCK, "HOOKS: script hook:THUNDERSTRUCK selects it");
    script_apply(100);
    CHECK(hook_sel == HOOK_OFF, "HOOKS: script hook:OFF deselects again");
    /* on HOOKS the left stick drives the selected knob whatever the
     * mode is (in GRID mode it would otherwise move the cursor) */
    hooks_active = 1;
    live_mode = LIVE_GRID;
    live_cursor = 0;
    knob_sel = 1;                       /* K2 */
    stub_echo = 0;
    memset(enc_acc, 0, sizeof enc_acc);
    memset(stick_state, 0, sizeof stick_state);
    memset(live_latched, 0, sizeof live_latched);
    memset(live_key_down, 0, sizeof live_key_down);
    ev_abs(ABS_X, 25000);
    CHECK(live_key_down[13] && live_src_active[7] && live_cursor == 0 && enc_acc[E_K2] == 0,
          "HOOKS: left stick X on HOOKS punches RISER, cursor unmoved, knob untouched");
    ev_abs(ABS_X, 0);
    hooks_active = 0;
    /* render: the selected row is red, the others are not. Rows are
     * 34 px from y 60 (OFF 60, FLIM 94, HELIOSPHAN 128). */
    {
        hooks_active = 1; hook_sel = HOOK_FLIM; hook_loop = 1; hook_bar = 3;
        hooks_scroll = 0;
        memset(frame640, 0, sizeof frame640);
        render_hooks();
        int red_off = 0, red_flim = 0, red_hel = 0;
        for (int y = 60; y < 94; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) red_off++;
        for (int y = 94; y < 128; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) red_flim++;
        for (int y = 128; y < 162; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) red_hel++;
        CHECK(red_flim > 0, "HOOKS render: selected FLIM row is red (got %d px)", red_flim);
        CHECK(red_off == 0, "HOOKS render: OFF row is not red (got %d px)", red_off);
        CHECK(red_hel == 0, "HOOKS render: HELIOSPHAN row is not red (got %d px)", red_hel);
        hooks_active = 0;
    }
    /* render, scrolled: the last hook is the bottom visible row and
     * it is red; the top visible row is not. */
    {
        hooks_active = 1; hook_sel = HOOK_OFF; hooks_scroll = 0;
        hook_select(HOOK_THUNDERSTRUCK);
        CHECK(hooks_scroll == HOOK_N - HOOKS_ROWS_VISIBLE,
              "HOOKS render: selecting THUNDERSTRUCK scrolls to %d", hooks_scroll);
        hook_loop = 2; hook_bar = 5;
        memset(frame640, 0, sizeof frame640);
        render_hooks();
        int red_top = 0, red_bottom = 0;
        for (int y = 60; y < 94; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) red_top++;
        for (int y = 298; y < 332; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) red_bottom++;
        CHECK(red_bottom > 0, "HOOKS render: scrolled THUNDERSTRUCK row is red (got %d px)", red_bottom);
        CHECK(red_top == 0, "HOOKS render: top visible row is not red (got %d px)", red_top);
        hooks_active = 0;
        hook_sel = HOOK_OFF;
        hooks_scroll = 0;
    }

    /* --- v18: hook rotation, the lush/dreamy voice, the battery
     * reader, and the idle screensaver. (The dark-red border is
     * already checked above, in the VIS render test.) --- */
    /* Rotation: a chapter change picks a random hook; no immediate
     * repeat across many simulated changes; ROTATE OFF leaves the
     * hook untouched; a manual pick still works with ROTATE on; the
     * HOOKS page renders the ROTATE state. */
    {
        hooks_active = 1; hook_sel = HOOK_OFF; hooks_rotate = 1;
        hooks_last_chapter = -1; hooks_rng = 0;
        stub_autoplay = 1; stub_chapter = 0;
        hooks_rotate_poll();
        CHECK(hook_sel != HOOK_OFF, "v18 rotate: first chapter picks a hook (%s)", hook_name(hook_sel));
        int prev = hook_sel, repeats = 0, off_picks = 0;
        int seen[25] = { 0 };
        seen[hook_sel] = 1;
        for (int c = 1; c <= 50; c++) {
            stub_chapter = c;
            hooks_rotate_poll();
            if (hook_sel == HOOK_OFF) off_picks++;
            if (hook_sel == prev) repeats++;
            prev = hook_sel;
            seen[hook_sel] = 1;
        }
        CHECK(repeats == 0, "v18 rotate: no immediate repeat across 50 chapter changes (%d repeats)", repeats);
        CHECK(off_picks == 0, "v18 rotate: OFF is never picked (%d OFF picks)", off_picks);
        int distinct = 0;
        for (int h = 1; h < HOOK_N; h++) if (seen[h]) distinct++;
        CHECK(distinct > 10, "v18 rotate: picks vary across chapters (%d distinct hooks in 51 picks)", distinct);
        /* ROTATE OFF: a chapter change leaves the hook untouched. */
        hooks_rotate_set(0);
        int held = hook_sel;
        stub_chapter = 51;
        hooks_rotate_poll();
        CHECK(hook_sel == held, "v18 rotate: ROTATE OFF leaves the hook untouched (%s)", hook_name(hook_sel));
        /* AUTO PLAY off: rotation does nothing (even with ROTATE on). */
        hooks_rotate_set(1);
        stub_autoplay = 0;
        stub_chapter = 52;
        hooks_rotate_poll();
        CHECK(hook_sel == held, "v18 rotate: AUTO PLAY off leaves the hook untouched");
        stub_autoplay = 1;
        /* A manual pick while ROTATE is on: it plays until the next
         * chapter change, and it does not turn ROTATE off. */
        hooks_cycle_enc(+1);
        int manual = hook_sel;
        CHECK(hooks_rotate == 1, "v18 rotate: a manual pick does not turn ROTATE off");
        CHECK(hooks_rotate_auto == 0, "v18 rotate: a manual pick is not marked as rotation-picked");
        stub_chapter = 52;
        hooks_rotate_poll();   /* re-arm: remember chapter 52, manual pick keeps playing */
        CHECK(hook_sel == manual, "v18 rotate: re-arming after AUTO PLAY keeps the manual pick");
        stub_chapter = 53;
        hooks_rotate_poll();
        CHECK(hook_sel != manual, "v18 rotate: the next chapter change replaces a manual pick (%s -> %s)", hook_name(manual), hook_name(hook_sel));
        CHECK(hooks_rotate_auto == 1, "v18 rotate: the chapter-change pick is marked as rotation-picked");
        /* the HOOKS page renders the ROTATE state. */
        hook_loop = 1; hook_bar = 3;
        memset(frame640, 0, sizeof frame640);
        render_hooks();
        int rot_px = 0;
        for (int y = 352; y < 368; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x] != 0x1100u) rot_px++;   /* background is part 1 (0x1100) */
        CHECK(rot_px > 0, "v18 rotate: the HOOKS page renders the ROTATE state (%d px)", rot_px);
        /* the ROTATE toggle (A) works: off, then on again. */
        hooks_rotate_toggle();
        CHECK(hooks_rotate == 0, "v18 rotate: A toggles ROTATE off");
        hooks_rotate_toggle();
        CHECK(hooks_rotate == 1, "v18 rotate: A toggles ROTATE back on");
        stub_autoplay = 0; stub_chapter = 0;
        hooks_active = 0; hook_sel = HOOK_OFF;
    }
    /* The lush, dreamy voice: a slow 60 ms attack (the note is still
     * blooming 20 ms in), a long 600 ms release (still sounding 300
     * ms after the gate ends, silent by 700 ms), a quiet 2nd harmonic,
     * and a phaser that resets when the hook stops. */
    {
        CHECK(HOOK_ATK_SAMPS == 2646u, "v18 voice: attack is 60 ms (%u samples)", HOOK_ATK_SAMPS);
        CHECK(HOOK_REL_SAMPS == 26460u, "v18 voice: release is 600 ms (%u samples)", HOOK_REL_SAMPS);
        CHECK(HOOK_HARM2 == 0.08f, "v18 voice: 2nd harmonic is 0.08 (was 0.40)");
        CHECK(HOOK_VOICE_LEVEL == 0.07f, "v18 voice: mix level is 0.07 (was 0.18)");
        int16_t hbuf[512];
        memset(hbuf, 0, sizeof hbuf);
        hook_sel = HOOK_OFF;
        hook_select(HOOK_FLIM);
        /* render 10 blocks (2560 samples) and compare the level in
         * the first 20 ms (attack still rising) with the steady
         * level at 1500..2500 samples. */
        int16_t vbuf[2560 * 2];
        memset(vbuf, 0, sizeof vbuf);
        for (int b = 0; b < 10; b++) hook_mix(vbuf + b * 512, 256);
        double early = 0.0, late = 0.0;
        for (int i = 0; i < 344 * 2; i++) early += (double)vbuf[i] * vbuf[i];
        for (int i = 1500 * 2; i < 2500 * 2; i++) late += (double)vbuf[i] * vbuf[i];
        early = sqrt(early / (344.0 * 2.0));
        late = sqrt(late / (1000.0 * 2.0));
        CHECK(late > 0.0 && early / late < 0.4, "v18 voice: slow attack — first 20 ms RMS %.0f vs steady %.0f (ratio %.2f)", early, late, late > 0.0 ? early / late : 9.9);
        /* release: still sounding 300 ms after deselect, silent by 700 ms. */
        hook_select(HOOK_OFF);
        for (int b = 0; b < 52; b++) hook_mix(hbuf, 256);   /* 300 ms */
        CHECK(hook_voices_active() > 0, "v18 voice: notes still sounding 300 ms after deselect (long release)");
        for (int b = 0; b < 70; b++) hook_mix(hbuf, 256);   /* 700 ms total */
        CHECK(hook_voices_active() == 0, "v18 voice: all voices silent 700 ms after deselect");
        /* the phaser resets when the hook stops: no tail leaks into
         * the next hook. */
        hook_select(HOOK_FLIM);
        for (int b = 0; b < 10; b++) hook_mix(hbuf, 256);   /* phaser state builds up */
        CHECK(hook_ph_lfo != 0.0f, "v18 voice: the phaser LFO advances while a hook plays");
        hook_select(HOOK_OFF);
        CHECK(hook_ph_lfo == 0.0f && hook_ph_x[0][0] == 0.0f && hook_ph_y[0][0] == 0.0f,
              "v18 voice: the phaser state resets when the hook stops");
        for (int b = 0; b < 110; b++) hook_mix(hbuf, 256);
    }
    /* The battery reader, against a fake sysfs tree. */
    {
        system("rm -rf /tmp/batt-test && mkdir -p /tmp/batt-test/power_supply/battery /tmp/batt-test/power_supply/AC");
        FILE *f;
        f = fopen("/tmp/batt-test/power_supply/battery/type", "w"); fputs("Battery\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/battery/capacity", "w"); fputs("78\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/battery/status", "w"); fputs("Discharging\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/battery/voltage_now", "w"); fputs("4100000\n", f); fclose(f);
        f = fopen("/tmp/batt-test/power_supply/AC/type", "w"); fputs("Mains\n", f); fclose(f);
        int pct = -1; char st[16] = ""; long v = -1;
        CHECK(battery_read_at("/tmp/batt-test/power_supply", &pct, st, sizeof st, &v) == 0,
              "v18 battery: reads a battery node from a fake sysfs tree");
        CHECK(pct == 78, "v18 battery: capacity 78%% (got %d)", pct);
        CHECK(!strcmp(st, "Discharging"), "v18 battery: status Discharging (got '%s')", st);
        CHECK(v == 4100000L, "v18 battery: voltage 4100000 uV (got %ld)", v);
        CHECK(battery_read_at("/tmp/batt-test/power_supply/AC", &pct, st, sizeof st, &v) != 0,
              "v18 battery: absent when no battery node exists");
        CHECK(battery_read_at("/tmp/does-not-exist", &pct, st, sizeof st, &v) != 0,
              "v18 battery: absent when the sysfs tree does not exist");
        system("rm -rf /tmp/batt-test");
    }
    /* The idle screensaver: 60 s with no input jumps to VIS and cycles
     * the mode every 30 s; any input exits and restores the page. */
    {
        vis_active = 0; hooks_active = 0; stub_page = 0;   /* on MAIN */
        hook_sel = HOOK_OFF; vis_mode = VIS_SPECTRUM;
        idle_active = 0; now_ms = 0; idle_last_input_ms = 0;
        now_ms = 59999; idle_poll(now_ms);
        CHECK(!idle_active, "v18 idle: no screensaver before 60 s");
        now_ms = 60000; idle_poll(now_ms);
        CHECK(idle_active && vis_active, "v18 idle: 60 s no input jumps to VIS");
        CHECK(idle_prev_vis == 0 && idle_prev_mode == VIS_SPECTRUM, "v18 idle: remembers the previous page/mode");
        int m0 = vis_mode;
        now_ms = 89999; idle_poll(now_ms);
        CHECK(vis_mode == m0, "v18 idle: no auto-cycle before 30 s");
        now_ms = 90000; idle_poll(now_ms);
        CHECK(vis_mode != m0, "v18 idle: auto-cycles the mode every 30 s (%s -> %s)", vis_mode_names[m0], vis_mode_names[vis_mode]);
        int m1 = vis_mode;
        now_ms = 90000;
        CHECK(idle_on_input(BTN_SOUTH, 1) == 1, "v18 idle: A is consumed while idle");
        CHECK(idle_active && vis_mode != m1, "v18 idle: A cycles the mode manually");
        int m2 = vis_mode;
        now_ms = 119999; idle_poll(now_ms);
        CHECK(vis_mode == m2, "v18 idle: the manual A reset the cycle timer (no cycle before 30 s)");
        now_ms = 120000; idle_poll(now_ms);
        CHECK(vis_mode != m2, "v18 idle: the cycle fires 30 s after the manual A");
        now_ms = 120000;
        CHECK(idle_on_input(BTN_DPAD_RIGHT, 1) == 1, "v18 idle: a non-A input is consumed while idle");
        CHECK(!idle_active && !vis_active && vis_mode == VIS_SPECTRUM, "v18 idle: input exits and restores the previous page/mode");
        now_ms = 120000 + 59999; idle_poll(now_ms);
        CHECK(!idle_active, "v18 idle: the timer resets on input");
        now_ms = 120000 + 60000; idle_poll(now_ms);
        CHECK(idle_active, "v18 idle: 60 s after the last input it fires again");
        idle_exit();
        vis_active = 0; hooks_active = 0; hook_sel = HOOK_OFF;
    }

    /* v18: PLAY (START) — the latch + AUTO PLAY off. The bug: a quick
     * tap could press+release between two input() calls (the interactive
     * loop skips input() while the renderer runs ahead and catches up),
     * so the firmware never saw the B_PLAY down-edge and the music would
     * not stop. */
    {
        /* the latch: press+release with no sample in between — the
         * firmware would have missed it; buttons_held must still show it. */
        buttons_held = 0; buttons_want = 0;
        panel_press_button(B_PLAY);
        panel_release_button(B_PLAY);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: a press+release with no sample in between stays latched");
        CHECK((buttons_want & (1u << B_PLAY)) == 0, "v18 play: the true state is released");
        plat_buttons_sync();   /* input() has now sampled it once */
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v18 play: after the sample the release applies");
        /* a genuinely held button survives the sync. */
        panel_press_button(B_PLAY);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: a held button survives plat_buttons_sync");
        panel_release_button(B_PLAY);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: the release is latched until the next sample");
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v18 play: the release applies on the next sample");
        buttons_held = 0; buttons_want = 0;
        /* AUTO PLAY off on stop: playing + AUTO PLAY on -> au_stop called. */
        stub_playing = 1; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        panel_press_button(B_PLAY);
        CHECK(stub_autoplay_stop_calls == 1, "v18 play: PLAY while playing with AUTO PLAY on turns AUTO PLAY off");
        plat_buttons_sync();
        /* starting the music leaves AUTO PLAY alone. */
        stub_playing = 0; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        panel_press_button(B_PLAY);
        CHECK(stub_autoplay_stop_calls == 0, "v18 play: PLAY while resting does not touch AUTO PLAY");
        plat_buttons_sync();
        /* AUTO PLAY already off: nothing to turn off. */
        stub_playing = 1; stub_autoplay_on = 0; stub_autoplay_stop_calls = 0;
        panel_press_button(B_PLAY);
        CHECK(stub_autoplay_stop_calls == 0, "v18 play: PLAY with AUTO PLAY already off does not call au_stop");
        plat_buttons_sync();
        stub_playing = 1; stub_autoplay_on = 0;
        buttons_held = 0; buttons_want = 0;
        /* the media-key STARTs map to B_PLAY, like BTN_START/KEY_ENTER. */
        ev_key(KEY_PLAYPAUSE, 1);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v18 play: KEY_PLAYPAUSE presses B_PLAY");
        ev_key(KEY_PLAYPAUSE, 0);
        ev_key(KEY_PLAY, 1);
        CHECK((buttons_want & (1u << B_PLAY)) != 0, "v18 play: KEY_PLAY presses B_PLAY");
        ev_key(KEY_PLAY, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v18 play: the media-key releases apply after the sample");
        buttons_held = 0; buttons_want = 0;
    }


    /* --- v19: CALIB — the button/axis diagnostic page --- */
    {
        idle_active = 0;
        vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16;
        calib_nev = 0; calib_nheld = 0;
        /* opening by the page chain, and by the script kind. */
        hostpage_select_enc(+1); hostpage_select_enc(+1); hostpage_select_enc(+1);
        CHECK(calib_active == 1, "CALIB: GLOBAL -> VIS -> HOOKS -> CALIB by SELECT right");
        calib_close();
        n_script_evs = 0;
        script_parse("0:calib");
        CHECK(n_script_evs == 1, "CALIB: script \"calib\" parses to 1 event");
        script_apply(0);
        CHECK(calib_active == 1, "CALIB: script \"calib\" opens the page");
        /* every key is recorded, with its evdev code, and held keys
         * are tracked — including a key the host does not map. */
        int n0 = calib_nev;
        now_ms = 20000;
        ev_key(BTN_START, 1);
        CHECK(calib_nev == n0 + 1 && calib_evs[calib_nev - 1].code == BTN_START && calib_evs[calib_nev - 1].value == 1,
              "CALIB: START press is recorded with its code");
        CHECK(calib_nheld == 1 && calib_held_code[0] == BTN_START, "CALIB: START shows as held");
        ev_key(BTN_START, 0);
        CHECK(calib_nev == n0 + 2 && calib_nheld == 0, "CALIB: START release is recorded and clears the held list");
        ev_key(0x123, 1);   /* an unmapped key: recorded as 0x123, not dropped */
        CHECK(calib_nev == n0 + 3 && calib_evs[calib_nev - 1].code == 0x123,
              "CALIB: an unmapped key (0x123) is recorded, not dropped");
        ev_key(0x123, 0);
        /* axes are recorded on state change only, with the range the
         * handler read — and the live readout follows every event. */
        for (int a = 0; a < 4; a++) {
            ev_abs_have[0][a] = 1; ev_abs_min[0][a] = 0; ev_abs_max[0][a] = 4095; ev_abs_flat[0][a] = 0;
        }
        int na = calib_nev;
        ev_abs(ABS_X, 4095);
        CHECK(calib_nev == na + 1 && calib_evs[calib_nev - 1].is_abs && calib_evs[calib_nev - 1].mn == 0 && calib_evs[calib_nev - 1].mx == 4095,
              "CALIB: axis state change is recorded with its 0..4095 range");
        CHECK(calib_ax_val[ABS_X - ABS_X] == 4095 && calib_ax_state[ABS_X - ABS_X] == 1,
              "CALIB: live axis readout shows LX 4095 (+)");
        ev_abs(ABS_X, 4095);   /* same state again: no new event */
        CHECK(calib_nev == na + 1, "CALIB: a held stick does not flood the list");
        ev_abs(ABS_X, 2047);
        CHECK(calib_nev == na + 2, "CALIB: returning to rest is recorded");
        for (int a = 0; a < 4; a++) ev_abs_have[0][a] = 0;
        /* A on CALIB clears the list; a firmware page change closes it. */
        ev_key(BTN_SOUTH, 1);
        CHECK(calib_nev == 0, "CALIB: A clears the event list");
        ev_key(BTN_SOUTH, 0);
        stub_page = 15;
        calib_poll();
        CHECK(calib_active == 0, "CALIB: firmware page change closes the page");
        stub_page = 16;
        /* render: the title and a recorded event both draw. */
        calib_open();
        ev_key(BTN_START, 1); ev_key(BTN_START, 0);
        memset(frame640, 0, sizeof frame640);
        render_calib();
        int title_px = 0, list_px = 0;
        for (int y = 6; y < 26; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x]) title_px++;
        for (int y = 64; y < 76; y++)
            for (int x = 0; x < 640; x++)
                if (frame640[y * 640 + x]) list_px++;
        CHECK(title_px > 20, "CALIB render: title row drawn (got %d px)", title_px);
        CHECK(list_px > 20, "CALIB render: recorded event drawn (got %d px)", list_px);
        /* v23: the credit line at the bottom of the page, in amber. */
        int credit_px = 0, credit_amber = 0;
        for (int y = 464; y < 470; y++)
            for (int x = 8; x < 130; x++) {
                if (frame640[y * 640 + x]) credit_px++;
                if (frame640[y * 640 + x] == 0xFDE0u) credit_amber++;
            }
        CHECK(credit_px > 20, "CALIB render: credit line drawn (got %d px)", credit_px);
        CHECK(credit_amber > 20, "CALIB render: credit is amber (got %d px)", credit_amber);
        calib_close();
    }

    /* --- v19: USB MIDI clock out — 24 ppq from the beat tick --- */
    {
        /* no /dev/snd/midi* on this machine: the probe falls back to
         * the file, and the clock bytes are read back from it. */
        midi_probe();
        int have_file = midi_file != NULL;
        stub_playing = 1; stub_tick = 0;
        midi_clock_poll();   /* START: 0xFA, tick seeded, no ticks yet */
        CHECK(midi_ticks == 0, "midi: first poll sends START, no ticks yet");
        stub_tick = 24; midi_clock_poll();   /* one beat = 24 ticks */
        CHECK(midi_ticks == 24, "midi: one beat advances 24 ticks (24 ppq)");
        stub_tick = 48; midi_clock_poll();
        CHECK(midi_ticks == 48, "midi: second beat advances 24 more");
        stub_tick = 248; midi_clock_poll();   /* a 200-tick jump: capped at 96 */
        CHECK(midi_ticks == 144, "midi: tick jump capped at 96 (no burst-flood)");
        stub_playing = 0; midi_clock_poll();   /* STOP: 0xFC */
        midi_clock_close();
        if (have_file) {
            FILE *f = fopen("midi-clock.bin", "rb");
            CHECK(f != NULL, "midi: midi-clock.bin exists to read back");
            uint8_t buf[512];
            size_t n = f ? fread(buf, 1, sizeof buf, f) : 0;
            if (f) fclose(f);
            int f8 = 0;
            for (size_t i = 0; i < n; i++) if (buf[i] == 0xF8) f8++;
            CHECK(n == 146 && buf[0] == 0xFA && buf[n - 1] == 0xFC && f8 == 144,
                  "midi: file is 0xFA + 144 x 0xF8 + 0xFC (%zu bytes, %d ticks)", n, f8);
            remove("midi-clock.bin");
        }
        stub_playing = 1;
    }

    /* --- v19: the new modes render (MATRIX + CONWAY, the two that
     * take the beat; a loud feed so the audio-reactive parts light). --- */
    {
        int16_t pcm[512];
        for (int i = 0; i < 256; i++) {
            int16_t s = (int16_t)(12000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
            pcm[2 * i] = s; pcm[2 * i + 1] = s;
        }
        vis_feed(pcm, 256);
        stub_tick = 0;
        vis_active = 1;
        /* the new modes paint the whole frame, so a pixel COUNT
         * cannot tell them apart — compare the content (a rolling
         * hash of the frame) instead. */
        uint32_t hashes[3];
        int counts[3];
        for (int m = 0; m < 3; m++) {
            vis_mode = m == 0 ? VIS_MATRIX : m == 1 ? VIS_CONWAY : VIS_SYNTHWAVE;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            int px = 0;
            uint32_t h = 2166136261u;
            for (int i = 0; i < 640 * 480; i++) {
                if (frame640[i]) px++;
                h = (h ^ frame640[i]) * 16777619u;
            }
            counts[m] = px; hashes[m] = h;
        }
        CHECK(counts[0] > 1000, "v19 render: MATRIX draws (got %d px)", counts[0]);
        CHECK(counts[1] > 1000, "v19 render: CONWAY draws (got %d px)", counts[1]);
        CHECK(counts[2] > 1000, "v19 render: SYNTHWAVE draws (got %d px)", counts[2]);
        CHECK(hashes[0] != hashes[1] && hashes[0] != hashes[2] && hashes[1] != hashes[2],
              "v19 render: the three new modes draw differently (hashes %08x/%08x/%08x)", hashes[0], hashes[1], hashes[2]);
        vis_active = 0; vis_mode = 0;
    }

    /* --- v20: two-step quit + play/pause indicator --- */
    {
        idle_active = 0;
        vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16;
        quit_confirm_armed = 0; quit_flag = 0; quit_cause = NULL;
        buttons_held = 0; buttons_want = 0;
        stub_playing = 1; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        stub_autoplay_start_calls = 0;
        now_ms = 1000;
        /* first dual press arms the confirmation, does NOT quit. */
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_flag == 0, "v20 quit: first START+SELECT arms, does not quit");
        CHECK(quit_confirm_armed == 1, "v20 quit: first dual press arms the confirmation");
        CHECK(quit_confirm_until == 1000 + 5000, "v20 quit: the window is 5 s (until %u)", quit_confirm_until);
        CHECK(quit_arm_playing == 1 && quit_arm_autoplay == 1, "v20 quit: the arm records playing + AUTO PLAY");
        /* the confirmation draws: a red-bordered box with the text. */
        memset(frame640, 0, sizeof frame640);
        quit_confirm_draw();
        int q_red = 0, q_white = 0;
        for (int y = 200; y < 260; y++)
            for (int x = 90; x < 550; x++) {
                uint16_t px = frame640[y * 640 + x];
                if (px == 0xF800u) q_red++;
                if (px == 0xFFFFu) q_white++;
            }
        CHECK(q_red > 100, "v20 quit: the confirmation box has a red border (got %d px)", q_red);
        CHECK(q_white > 10, "v20 quit: the confirmation text draws (got %d px)", q_white);
        /* a lone START or SELECT release does not cancel it. */
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        CHECK(quit_confirm_armed == 1, "v20 quit: releasing START/SELECT does not cancel the confirmation");
        /* second dual press within the window quits. */
        now_ms = 2000;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_flag == 1 && quit_cause && !strcmp(quit_cause, "START+SELECT"),
              "v20 quit: second START+SELECT within 5 s quits (cause %s)", quit_cause ? quit_cause : "?");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0;
        /* other input cancels and restores the transport. Re-arm,
         * then simulate the firmware having stopped (the START press
         * that armed it toggled play off and AUTO PLAY off). */
        now_ms = 10000;
        stub_playing = 1; stub_autoplay_on = 1;
        stub_autoplay_stop_calls = 0; stub_autoplay_start_calls = 0;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1, "v20 quit: re-arm for the cancel test");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        buttons_held = 0; buttons_want = 0;   /* clear the arm's own presses */
        stub_playing = 0; stub_autoplay_on = 0;   /* the firmware stopped */
        stub_autoplay_start_calls = 0;
        ev_key(BTN_SOUTH, 1);   /* A — other input */
        CHECK(quit_confirm_armed == 0, "v20 quit: another key cancels the confirmation");
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v20 quit: cancelling restores play (B_PLAY pressed)");
        CHECK(stub_autoplay_start_calls == 1, "v20 quit: cancelling restores AUTO PLAY");
        ev_key(BTN_SOUTH, 0);
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0;
        /* expiry cancels via quit_poll (and restores the transport). */
        now_ms = 20000;
        stub_playing = 1; stub_autoplay_on = 1;
        stub_autoplay_start_calls = 0;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1, "v20 quit: re-arm for the expiry test");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        quit_poll(20000 + 4000);   /* inside the window: still armed */
        CHECK(quit_confirm_armed == 1, "v20 quit: quit_poll inside the window does not cancel");
        buttons_held = 0; buttons_want = 0;
        stub_playing = 0; stub_autoplay_on = 0;
        stub_autoplay_start_calls = 0;
        quit_poll(20000 + 5000);   /* at the deadline: cancels */
        CHECK(quit_confirm_armed == 0, "v20 quit: quit_poll at the 5 s deadline cancels");
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v20 quit: expiry restores play");
        CHECK(stub_autoplay_start_calls == 1, "v20 quit: expiry restores AUTO PLAY");
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0;
        /* a single START or SELECT alone never arms. */
        quit_confirm_armed = 0; quit_flag = 0;
        now_ms = 30000;
        ev_key(BTN_START, 1);
        CHECK(quit_confirm_armed == 0, "v20 quit: START alone does not arm");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 0, "v20 quit: SELECT alone does not arm");
        ev_key(BTN_SELECT, 0);
        /* a second dual press AFTER the window re-arms instead of quitting. */
        now_ms = 40000;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v20 quit: a dual press arms again");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        now_ms = 46000;   /* past the 5 s window */
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_flag == 0 && quit_confirm_armed == 1, "v20 quit: a dual press after expiry re-arms, does not quit");
        CHECK(quit_confirm_until == 46000 + 5000, "v20 quit: the re-arm sets a fresh 5 s window");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        quit_confirm_armed = 0; quit_flag = 0; quit_cause = NULL;
        buttons_held = 0; buttons_want = 0;
        /* ESC still quits immediately (unchanged). */
        ev_key(KEY_ESC, 1);
        CHECK(quit_flag == 1 && quit_cause && !strcmp(quit_cause, "ESC key"), "v20 quit: ESC still quits immediately");
        quit_flag = 0; quit_cause = NULL;
        ev_key(KEY_ESC, 0);
        buttons_held = 0; buttons_want = 0;
        /* a real stick deflection cancels the confirmation. */
        now_ms = 50000;
        stub_playing = 1; stub_autoplay_on = 1;
        ev_key(BTN_START, 1);
        ev_key(BTN_SELECT, 1);
        CHECK(quit_confirm_armed == 1, "v20 quit: re-arm for the stick test");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 0);
        buttons_held = 0; buttons_want = 0;
        stub_playing = 0; stub_autoplay_on = 0;
        stub_autoplay_start_calls = 0;
        for (int a = 0; a < 4; a++) { ev_abs_have[0][a] = 1; ev_abs_min[0][a] = 0; ev_abs_max[0][a] = 4095; ev_abs_flat[0][a] = 0; }
        ev_abs(ABS_X, 4095);   /* full deflection: state 1 */
        CHECK(quit_confirm_armed == 0, "v20 quit: a stick deflection cancels the confirmation");
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v20 quit: stick cancel restores play");
        CHECK(stub_autoplay_start_calls == 1, "v20 quit: stick cancel restores AUTO PLAY");
        for (int a = 0; a < 4; a++) ev_abs_have[0][a] = 0;
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0;
        ev_abs(ABS_X, 2047);   /* back to rest (state 0) — no effect */
        /* the play/pause indicator: green triangle + PLAYING while
         * playing, red circle + STOPPED while resting. */
        stub_playing = 1;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        int ind_green = 0, ind_red = 0;
        for (int i = 0; i < 640 * 480; i++) {
            if (frame640[i] == 0x07E0u) ind_green++;
            if (frame640[i] == 0xF800u) ind_red++;
        }
        CHECK(ind_green > 10 && ind_red == 0, "v20 play: playing draws a green triangle + PLAYING (got %d green, %d red)", ind_green, ind_red);
        stub_playing = 0;
        memset(frame640, 0, sizeof frame640);
        play_ind_draw(100, 100, 2);
        ind_green = 0; ind_red = 0;
        for (int i = 0; i < 640 * 480; i++) {
            if (frame640[i] == 0x07E0u) ind_green++;
            if (frame640[i] == 0xF800u) ind_red++;
        }
        CHECK(ind_red > 10 && ind_green == 0, "v20 play: resting draws a red circle + STOPPED (got %d red, %d green)", ind_red, ind_green);
        /* the indicator is in the live panel (firmware pages). */
        stub_playing = 1;
        memset(frame640, 0, sizeof frame640);
        render_live();
        int live_green = 0;
        for (int y = 420; y < 435; y++)
            for (int x = 486; x < 640; x++)
                if (frame640[y * 640 + x] == 0x07E0u) live_green++;
        CHECK(live_green > 10, "v20 play: the live panel shows the green PLAYING indicator (got %d px)", live_green);
        stub_playing = 0;
        memset(frame640, 0, sizeof frame640);
        render_live();
        int live_red = 0;
        for (int y = 420; y < 435; y++)
            for (int x = 486; x < 640; x++)
                if (frame640[y * 640 + x] == 0xF800u) live_red++;
        CHECK(live_red > 10, "v20 play: the live panel shows the red STOPPED indicator (got %d px)", live_red);
        /* the VIS page carries the indicator on its BPM line. */
        {
            int16_t pcm[512];
            for (int i = 0; i < 256; i++) {
                int16_t s = (int16_t)(12000.0f * sinf(2.0f * (float)M_PI * 8.0f * (float)i / 256.0f));
                pcm[2 * i] = s; pcm[2 * i + 1] = s;
            }
            vis_feed(pcm, 256);
            stub_tick = 0;
            vis_active = 1; vis_mode = 0;
            stub_playing = 1;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            int vis_green = 0;
            for (int y = 372; y < 387; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] == 0x07E0u) vis_green++;
            CHECK(vis_green > 10, "v20 play: the VIS page shows the green PLAYING indicator (got %d px)", vis_green);
            stub_playing = 0;
            memset(frame640, 0, sizeof frame640);
            render_vis();
            int vis_red = 0;
            for (int y = 372; y < 387; y++)
                for (int x = 0; x < 640; x++)
                    if (frame640[y * 640 + x] == 0xF800u) vis_red++;
            CHECK(vis_red > 10, "v20 play: the VIS page shows the red STOPPED indicator (got %d px)", vis_red);
            vis_active = 0; vis_mode = 0;
        }
        /* the script "start"/"select" actions drive the real evdev
         * path (the headless quit proof uses them). */
        n_script_evs = 0;
        script_parse("0:start,0:select,1000:start,1000:select");
        CHECK(n_script_evs == 8, "v20 script: \"start\"/\"select\" parse to 8 events (got %d)", n_script_evs);
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0;
        stub_playing = 1; stub_autoplay_on = 1;
        now_ms = 0;
        script_apply(0);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v20 script: the first dual press arms (no quit)");
        now_ms = 1000;
        script_apply(1000);
        CHECK(quit_flag == 1, "v20 script: the second dual press within 5 s quits");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0;
        stub_playing = 1; stub_autoplay_on = 0;
    }

    /* --- v21: the GO-Super Gamepad's system buttons (0x2c0..0x2c4) --- */
    {
        idle_active = 0;
        vis_active = 0; hooks_active = 0; calib_active = 0; stub_page = 16;
        quit_confirm_armed = 0; quit_flag = 0; quit_cause = NULL;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        stub_playing = 1; stub_autoplay_on = 1; stub_autoplay_stop_calls = 0;
        stub_autoplay_start_calls = 0;
        now_ms = 1000;
        /* 0x2c1 (START) presses B_PLAY, exactly like BTN_START —
         * including the AUTO PLAY off on stop. */
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v21 map: 0x2c1 (START) presses B_PLAY");
        CHECK(stub_autoplay_stop_calls == 1, "v21 map: 0x2c1 (START) while playing with AUTO PLAY on turns AUTO PLAY off");
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_PLAY)) == 0, "v21 map: 0x2c1 (START) release applies after the sample");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* 0x2c0 (SELECT) presses B_SAVE, like BTN_SELECT. */
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK((buttons_held & (1u << B_SAVE)) != 0, "v21 map: 0x2c0 (SELECT) presses B_SAVE");
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_SAVE)) == 0, "v21 map: 0x2c0 (SELECT) release applies after the sample");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* the standard codes still work (a pad that sends them, e.g. ArkOS). */
        ev_key(BTN_START, 1);
        CHECK((buttons_held & (1u << B_PLAY)) != 0, "v21 map: BTN_START still presses B_PLAY");
        ev_key(BTN_START, 0);
        ev_key(BTN_SELECT, 1);
        CHECK((buttons_held & (1u << B_SAVE)) != 0, "v21 map: BTN_SELECT still presses B_SAVE");
        ev_key(BTN_SELECT, 0);
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* the dual press on the GO-Super codes arms and quits, like
         * the standard codes — and a single one never arms. */
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v21 quit: first 0x2c1+0x2c0 dual press arms, does not quit");
        CHECK(quit_confirm_until == 1000 + 5000, "v21 quit: the GO-Super arm window is 5 s (until %u)", quit_confirm_until);
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        CHECK(quit_confirm_armed == 1, "v21 quit: releasing the GO-Super pair does not cancel the confirmation");
        now_ms = 2000;
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK(quit_flag == 1 && quit_cause && !strcmp(quit_cause, "START+SELECT"),
              "v21 quit: second 0x2c1+0x2c0 dual press within 5 s quits (cause %s)", quit_cause ? quit_cause : "?");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        now_ms = 3000;
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        CHECK(quit_confirm_armed == 0, "v21 quit: a lone 0x2c1 (START) never arms");
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        CHECK(quit_confirm_armed == 0, "v21 quit: a lone 0x2c0 (SELECT) never arms");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* FN (0x2c4) cancels the confirmation (it is other input)
         * and fires B_GLO, like BTN_MODE. */
        now_ms = 4000;
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        ev_key(BTN_TRIGGER_HAPPY1, 1);
        CHECK(quit_confirm_armed == 1, "v21 quit: re-arm for the FN cancel test");
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        ev_key(BTN_TRIGGER_HAPPY1, 0);
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        ev_key(BTN_TRIGGER_HAPPY5, 1);
        CHECK(quit_confirm_armed == 0, "v21 quit: 0x2c4 (FN) cancels the confirmation");
        CHECK((buttons_held & (1u << B_GLO)) != 0, "v21 map: 0x2c4 (FN) presses B_GLO");
        ev_key(BTN_TRIGGER_HAPPY5, 0);
        plat_buttons_sync();
        CHECK((buttons_held & (1u << B_GLO)) == 0, "v21 map: 0x2c4 (FN) release applies after the sample");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* L3 (0x2c2) toggles GRID/MACRO, like BTN_THUMBL. */
        live_mode = LIVE_GRID;
        ev_key(BTN_TRIGGER_HAPPY3, 1);
        CHECK(live_mode == LIVE_MACRO, "v21 map: 0x2c2 (L3) toggles GRID -> MACRO");
        ev_key(BTN_TRIGGER_HAPPY3, 0);
        ev_key(BTN_TRIGGER_HAPPY3, 1);
        CHECK(live_mode == LIVE_GRID, "v21 map: 0x2c2 (L3) toggles MACRO -> GRID");
        ev_key(BTN_TRIGGER_HAPPY3, 0);
        /* R3 (0x2c3) jumps to the ECHO page, like BTN_THUMBR. */
        ev_key(BTN_TRIGGER_HAPPY4, 1);
        CHECK((buttons_held & (1u << B_FX)) != 0, "v21 map: 0x2c3 (R3) presses B_FX (ECHO jump)");
        ev_key(BTN_TRIGGER_HAPPY4, 0);
        plat_buttons_sync();
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        /* CALIB names the GO-Super codes. */
        CHECK(calib_key_name(0x2c0) && !strcmp(calib_key_name(0x2c0), "SELECT"), "v21 calib: 0x2c0 is named SELECT");
        CHECK(calib_key_name(0x2c1) && !strcmp(calib_key_name(0x2c1), "START"), "v21 calib: 0x2c1 is named START");
        CHECK(calib_key_name(0x2c2) && !strcmp(calib_key_name(0x2c2), "L3"), "v21 calib: 0x2c2 is named L3");
        CHECK(calib_key_name(0x2c3) && !strcmp(calib_key_name(0x2c3), "R3"), "v21 calib: 0x2c3 is named R3");
        CHECK(calib_key_name(0x2c4) && !strcmp(calib_key_name(0x2c4), "MENU"), "v21 calib: 0x2c4 is named MENU");
        /* CALIB records a GO-Super press with its code, and the page
         * renders it (the event row draws). The list caps at 18, so
         * check the newest slot, not the count. */
        calib_open();
        ev_key(BTN_TRIGGER_HAPPY2, 1);
        CHECK(calib_evs[calib_nev - 1].code == BTN_TRIGGER_HAPPY2 && calib_evs[calib_nev - 1].value == 1,
              "v21 calib: a 0x2c1 press is recorded with its code");
        ev_key(BTN_TRIGGER_HAPPY2, 0);
        memset(frame640, 0, sizeof frame640);
        render_calib();
        int calib_px = 0;
        for (int i = 0; i < 640 * 480; i++) if (frame640[i]) calib_px++;
        CHECK(calib_px > 100, "v21 calib: the page renders with the recorded event (got %d px)", calib_px);
        calib_close();
        /* a pad that only sends the TRIGGER_HAPPY codes still
         * classifies as a gamepad. */
        memset(kb, 0, sizeof kb);
        set_bit(kb, BTN_TRIGGER_HAPPY1);
        set_bit(kb, BTN_TRIGGER_HAPPY2);
        ev_classify(kb, ab, &gamepad, &keyboard, &anykey, &hasabs);
        CHECK(gamepad == 1, "v21 classify: TRIGGER_HAPPY-only bits -> gamepad");
        /* the script actions drive the GO-Super codes through the
         * real ev_key path (the headless proof uses them). */
        n_script_evs = 0;
        script_parse("0:gstart,0:gselect,1000:gstart,1000:gselect");
        CHECK(n_script_evs == 8, "v21 script: \"gstart\"/\"gselect\" parse to 8 events (got %d)", n_script_evs);
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        stub_playing = 1; stub_autoplay_on = 1;
        now_ms = 0;
        script_apply(0);
        CHECK(quit_confirm_armed == 1 && quit_flag == 0, "v21 script: the first GO-Super dual press arms (no quit)");
        now_ms = 1000;
        script_apply(1000);
        CHECK(quit_flag == 1, "v21 script: the second GO-Super dual press within 5 s quits");
        quit_flag = 0; quit_cause = NULL; quit_confirm_armed = 0;
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        n_script_evs = 0;
        script_parse("0:gmenu,0:gl3,0:gr3");
        CHECK(n_script_evs == 6, "v21 script: \"gmenu\"/\"gl3\"/\"gr3\" parse to 6 events (got %d)", n_script_evs);
        live_mode = LIVE_GRID;
        script_apply(0);
        CHECK((buttons_held & (1u << B_GLO)) != 0, "v21 script: \"gmenu\" presses B_GLO");
        CHECK(live_mode == LIVE_MACRO, "v21 script: \"gl3\" toggles GRID -> MACRO");
        CHECK((buttons_held & (1u << B_FX)) != 0, "v21 script: \"gr3\" presses B_FX");
        buttons_held = 0; buttons_want = 0; held_buttons = 0;
        stub_playing = 1; stub_autoplay_on = 0;
    }

    printf(failures ? "%d FAILURES\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
