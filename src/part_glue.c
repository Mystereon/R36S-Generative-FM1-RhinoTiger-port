/* ------------------------------------------------------- native render --- */
/* One 256-frame block (APP_BLOCK) through the real engine. The app
 * renders 24-bit int32 (its 1.0 is 8388000, just under 2^23); the
 * harness shifts >> 8 to s16 with clamping, exactly as the wasm host
 * (rfm1.c) did. MASTER comes from the panel via APP_GAIN, as on the
 * device (main_fm1.c render_block). Render time is measured per block
 * for plat_cpu_pct() and the drift log. */
static int32_t render24[APP_BLOCK * 2];
static uint64_t render_us_total;     /* render time, this drift window */
static uint64_t render_us_peak;      /* slowest block, this drift window */
static uint32_t render_blocks;       /* blocks rendered, this drift window */
static uint64_t total_audio_frames;  /* blocks rendered since start (frames) */
static uint64_t total_output_frames; /* frames actually written (tape stretches) */
static uint64_t mono_ns(void);       /* defined with the tempo/gain section, below */

static uint32_t native_render(int16_t *out)
{
    uint32_t master_q12 = (uint32_t)APP_GAIN(panel_master_v);
    uint64_t t0 = mono_ns();
    app_render(render24, APP_BLOCK, master_q12);
    uint64_t us = (mono_ns() - t0) / 1000ull;
    cpu_note_render_us(us);
    render_us_total += us;
    if (us > render_us_peak) render_us_peak = us;
    render_blocks++;
    total_audio_frames += APP_BLOCK;
    for (uint32_t i = 0; i < APP_BLOCK * 2u; i++) {
        int32_t v = render24[i] >> 8;
        if (v > 32767) v = 32767;
        else if (v < -32768) v = -32768;
        out[i] = (int16_t)v;
    }
    return APP_BLOCK;
}
