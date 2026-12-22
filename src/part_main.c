/* ------------------------------------------------------------- main (v14) --- */
/* v14: no module file. Prime 250 ms of audio, then the loop. The loop
 * is wall-paced: each iteration renders one 256-frame block, and
 * rendering never runs more than 500 ms ahead of the wall clock (the
 * ALSA buffer is a jitter cushion, not the clock). If the engine ever
 * renders slower than realtime, the buffer drains and xruns appear —
 * the drift log shows it (block render us vs the 5805 us budget). */
/* ------------------------------------------------ max2flow: the ring --- */
/* max2flow (2026-12-13): THE DECOUPLING. Ian's device log from the
 * diag build convicted the old shape with numbers: the loop
 * rendered one block and wrote it with a BLOCKING alsa_write(), so
 * the device paced every turn of the loop. On his Max2 (libasound
 * "default" on dArkOS: period 4096, buffer 65536 frames — a ~1.49 s
 * device buffer) the write's max was 525–543 ms in EVERY 5 s phase
 * window and the audio phase max matched it; late windows rendered
 * only 247–349 blocks per 5 s instead of ~860. The picture, the
 * input and the present all waited inside that write: the staccato
 * pause, roughly every half second. (The same log cleared the
 * render, 0.03–4.66 ms max, and the logger's fsync, 2.4–6.5 ms.)
 *
 * The fix: the loop renders into this ring and NEVER waits on the
 * device. A drain at the top of every turn, and again right after
 * each render, offers the ring to alsa_write_nb(), which takes
 * what the device accepts right now and returns. When the device
 * accepts nothing for half a second — the dArkOS gulp — the ring
 * fills, the render frontier reaches the pace gate and rendering
 * pauses, but the loop keeps turning and the present keeps its
 * own 33 ms cadence. The samples are bit-for-bit the ones the old
 * loop wrote; only their delivery changed.
 *
 * Size: 8192 stereo frames ≈ 186 ms at 44.1 kHz. The interruptions
 * it absorbs are loop-side: another process preempting us, a
 * present spike (worst measured on device: ~33 ms), an fsync tail
 * (worst measured: 6.5 ms) — tens of ms, so 186 ms is several
 * times the worst of them, with the device's own buffer behind
 * it. It is NOT sized to fill that 1.49 s buffer: latency stays
 * bounded by the pace gate exactly as before, because the
 * frontier (rendered minus wall) counts every rendered sample
 * wherever it sits — ring or device — and never passes 500 ms.
 * Underrun: if the ring runs dry while the device is hungry the
 * stream underruns exactly as it did before (ALSA counts the
 * xrun, prepares, carries on). aring_starve counts those turns
 * (libasound path: state RUNNING with a period of room and an
 * empty ring) and the phase line reports the ring's high-water
 * mark per window, so a starving ring shows in the log instead
 * of going silent.
 *
 * darkos510 (this branch): the drain moved to a dedicated
 * writer thread — see the writer block below. On the dArkOS
 * 5.10 chain the nb call itself turned out to hide a ~530 ms
 * snd_pcm_prepare after every xrun (DIAGNOSIS-510-AUDIO), so
 * "never waits" had to become "never waits, and never even
 * calls": the loop only produces into the ring now. */
#define ARING_FRAMES 8192u
static int16_t aring[ARING_FRAMES * 2u];
/* darkos510: the ring is now a true single-producer/single-
 * consumer handoff. The main loop produces (audio_ring_push);
 * the writer thread consumes (audio_ring_drain). aring_wr is
 * written only by the producer, aring_rd only by the consumer;
 * aring_level_frames is the handshake both sides update — the
 * producer adds with release ordering AFTER writing the
 * samples, the consumer loads it with acquire ordering BEFORE
 * reading them and subtracts with release ordering after
 * consuming, so a sample is never visible before it is written
 * nor a slot reused before it was read. aring_high_frames and
 * aring_dropped stay plain: only the main loop touches them
 * (push + the phase line). aring_starve is bumped by the writer
 * and read by the phase line; atomic, like the rest of the
 * handoff. */
static _Atomic uint32_t aring_rd, aring_wr;   /* frame indices, mod ARING_FRAMES */
static _Atomic uint32_t aring_level_frames;   /* frames currently held */
static uint32_t aring_high_frames;         /* high-water mark, per phase window */
static _Atomic uint32_t aring_starve;      /* drains that found a hungry device, empty ring */
static uint32_t aring_dropped;             /* frames a push had to drop (the gate prevents it; counted) */

static uint32_t audio_ring_free(void) { return ARING_FRAMES - atomic_load_explicit(&aring_level_frames, memory_order_acquire); }

static void audio_ring_push(const int16_t *s, uint32_t frames)
{
    if (frames > audio_ring_free()) {
        /* the render gate sizes its blocks to the free space, so
         * this is a safety net, not a policy — but if it ever
         * fires it must not go unrecorded */
        static int dropped_logged;
        aring_dropped += frames - audio_ring_free();
        frames = audio_ring_free();
        if (!dropped_logged) {
            dropped_logged = 1;
            logmsg("audio: ring full — a push had to drop frame(s) (the render gate should have prevented this)\n");
        }
    }
    uint32_t wr = atomic_load_explicit(&aring_wr, memory_order_relaxed);
    for (uint32_t i = 0; i < frames; i++) {
        aring[wr * 2u] = s[i * 2u];
        aring[wr * 2u + 1u] = s[i * 2u + 1u];
        wr = (wr + 1u) % ARING_FRAMES;
    }
    atomic_store_explicit(&aring_wr, wr, memory_order_relaxed);
    /* release: the samples above must be visible to the writer
     * before the level that vouches for them is */
    uint32_t lvl = atomic_fetch_add_explicit(&aring_level_frames, frames, memory_order_release) + frames;
    if (lvl > aring_high_frames) aring_high_frames = lvl;
}

/* Offer the ring to the device: the longest contiguous run, then
 * the wrapped remainder, until it stops accepting. Never blocks
 * (alsa_write_nb makes one attempt per call).
 * darkos510: this runs ONLY on the writer thread — it is the one
 * place the ring meets the device — and returns the frames the
 * device took. Its starve check's "a period of room" uses the
 * period the chain actually granted (alsa_period_frames,
 * published by alsa_lib_setup; 4096 until the first grant). The
 * writer also publishes the stream state/avail snapshots here,
 * at both exits: the main loop's log lines read those, never
 * the device. */
static _Atomic int pcm_state_pub;      /* writer -> main: last seen snd_pcm_state */
static _Atomic long pcm_avail_pub;     /* writer -> main: last seen snd_pcm_avail */
static uint32_t audio_ring_drain(void)
{
    uint32_t level = atomic_load_explicit(&aring_level_frames, memory_order_acquire);
    if (level == 0) {
        if (libpcm) {
            /* darkos510: the writer polls ~1 kHz, far faster
             * than the loop turns that used to make this call,
             * so the state/avail query — and the starve count
             * it feeds — is throttled to ~4 ms: the counter
             * keeps roughly its old per-turn meaning, the
             * snapshots stay fresh, and the idle writer is not
             * a syscall mill. */
            static uint64_t last_q_ns;
            uint64_t qn = mono_ns();
            if (qn - last_q_ns >= 4000000ull) {
                last_q_ns = qn;
                int st = (int)snd_pcm_state(libpcm);
                long av = (long)snd_pcm_avail(libpcm);
                atomic_store_explicit(&pcm_state_pub, st, memory_order_relaxed);
                atomic_store_explicit(&pcm_avail_pub, av, memory_order_relaxed);
                uint32_t per = alsa_period_frames ? alsa_period_frames : 4096u;
                if (st == SND_PCM_STATE_RUNNING && av >= (long)per)
                    atomic_fetch_add_explicit(&aring_starve, 1, memory_order_relaxed);
            }
        }
        return 0;
    }
    uint32_t taken = 0;
    while (level > 0) {
        uint32_t rd = atomic_load_explicit(&aring_rd, memory_order_relaxed);
        uint32_t run = ARING_FRAMES - rd;
        if (run > level) run = level;
        uint32_t n = alsa_write_nb(aring + (size_t)rd * 2u, run);
        if (n == 0) break;
        atomic_store_explicit(&aring_rd, (rd + n) % ARING_FRAMES, memory_order_relaxed);
        /* release: the reads above complete before the space is
         * handed back to the producer */
        atomic_fetch_sub_explicit(&aring_level_frames, n, memory_order_release);
        taken += n;
        level -= n;
    }
    if (libpcm) {
        atomic_store_explicit(&pcm_state_pub, (int)snd_pcm_state(libpcm), memory_order_relaxed);
        atomic_store_explicit(&pcm_avail_pub, (long)snd_pcm_avail(libpcm), memory_order_relaxed);
    }
    return taken;
}

/* ------------------------------------------------ darkos510: the writer thread --- */
/* DIAGNOSIS-510-AUDIO §7, implemented. On the dArkOS 5.10 chain
 * an xrun's snd_pcm_prepare() costs ~530 ms inside the PipeWire
 * ALSA plugin — and pre-darkos510 it ran inside alsa_write_nb()
 * on the MAIN loop, so every underrun froze the picture, the
 * input and the present for half a second (Ian's log: write max
 * 510–543 ms in every window, 73–200 blocks per 5 s instead of
 * ~860; a self-sustaining spiral — prepare stalls the loop, the
 * device drains, the next write underruns, prepare again).
 *
 * The structural fix: the PCM device has exactly ONE owner — a
 * dedicated writer thread. It alone calls the device functions:
 * snd_pcm_writei (via alsa_write_nb), snd_pcm_prepare (via the
 * timed helpers), snd_pcm_drop, snd_pcm_close and alsa_open on
 * a reopen, and the state/avail queries whose snapshots it
 * publishes above. The main loop renders into the ring and
 * NEVER calls a device function; a 530 ms prepare now stalls
 * only the writer, while the frame, the input and the present
 * keep the loop's own cadence. (The pace gate still bounds
 * latency at 500 ms: if the writer is stalled long enough the
 * frontier fills and rendering pauses — but the loop keeps
 * turning, which is the whole point.) The two exceptions are
 * setup and teardown, both single-threaded moments: the initial
 * alsa_open before the writer starts, and the final close
 * after it has been joined.
 *
 * The watcher keeps its brain on the main loop (it reasons in
 * rendered block time); only its hands moved: a step-3 stream
 * reset is now a REQUEST (pcm_reset_req) the writer executes,
 * and the play-toggle prime is a request (pcm_prime_req) the
 * same way. pcm_resets_done / pcm_primes_done count executions
 * on the writer, so the handoff itself is observable.
 *
 * logmsg is called from both threads now. Each logmsg emits a
 * line with a single vfprintf per stream, and glibc serialises
 * stdio calls per stream, so lines from the two threads may
 * interleave in ORDER but never mid-line; the fsync still
 * lands every line on the card. (The crash handler never calls
 * logmsg — it writes with write() — so no handler path can
 * wait on the logger.)
 *
 * If pthread_create ever fails, pcm_writer_fallback makes the
 * main loop drain the ring itself, exactly as pre-darkos510 —
 * degraded, never silent. */
static pthread_t pcm_thread;
static int pcm_thread_started;
static int pcm_writer_fallback;            /* thread failed to start: main drains */
static _Atomic int pcm_thread_run;         /* 1 while the writer should keep going */
static _Atomic int pcm_reset_req;          /* main -> writer: watcher step 3 */
static _Atomic int pcm_prime_req;          /* main -> writer: play-toggle prime */
static _Atomic uint32_t pcm_resets_done;   /* writer: stream resets executed */
static _Atomic uint32_t pcm_primes_done;   /* writer: primes executed */
static void pcm_do_stream_reset(void);     /* defined with the writer, below */
static void pcm_do_prime(void);

/* max2flow proof: WARP_PRESENT_DUMP=<dir> writes every frame the
 * present gate actually presents to <dir>/present-%04d.ppm — the
 * composed frame640, exactly what fb_present() just showed. Env-
 * gated, in the WARP_PRESENT_BENCH tradition: unset, it costs one
 * cached check per present. It exists so a scripted run can prove
 * the gate presents an animation (the dice tumble) frame by
 * frame; the still-frame proofs never could (DICE-TRACE §3). */
static void present_dump_hook(void)
{
    static int dir_checked, enabled, n;
    static char dir[512];
    if (!dir_checked) {
        dir_checked = 1;
        const char *d = getenv("WARP_PRESENT_DUMP");
        if (d && d[0]) { snprintf(dir, sizeof dir, "%s", d); enabled = 1; }
    }
    if (!enabled) return;
    char path[600];
    snprintf(path, sizeof path, "%s/present-%04d.ppm", dir, ++n);
    FILE *f = fopen(path, "wb");
    if (!f) { enabled = 0; return; }
    fprintf(f, "P6\n640 480\n255\n");
    for (int i = 0; i < 640 * 480; i++) {
        uint16_t px = frame640[i];
        uint8_t rgb[3] = { (uint8_t)(((px >> 11) & 31) * 255 / 31),
                           (uint8_t)(((px >> 5) & 63) * 255 / 63),
                           (uint8_t)((px & 31) * 255 / 31) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

#define PRIME_MS 250u
static uint32_t audio_prime(int16_t *abuf)
{
    if (alsa_backend == 0) return 0;
    double ms = 0.0;
    while (ms < (double)PRIME_MS) {
        uint32_t got = native_render(abuf);
        gain_apply(abuf, got);
        /* max2flow: prime through the ring, like the loop. The old
         * prime blocking-wrote each block; now the ring fills and
         * the drain takes what the device accepts. If the ring
         * fills first (a device that accepts nothing yet), priming
         * stops early and the loop tops it up — the returned ms is
         * what was actually rendered, as the frontier expects. */
        audio_ring_push(abuf, got);
        /* darkos510: no drain call here — the writer thread
         * (started before prime) drains concurrently; only the
         * fallback (its start failed) drains on the main loop,
         * as pre-darkos510. */
        if (pcm_writer_fallback) audio_ring_drain();
        total_output_frames += got;
        ms += (double)got * 1000.0 / 44100.0;
        pump_releases((uint32_t)ms);
        if (audio_ring_free() < (uint32_t)APP_BLOCK) break;
    }
    logmsg("audio: primed %.0f ms (%llu frames)\n", ms,
           (unsigned long long)total_audio_frames);
    return (uint32_t)ms;
}

/* v13: AUTO PLAY on by default. The firmware's DJ mode (AUTO page
 * K1) is switched on once, right after the logo finishes and play
 * begins — the set starts from where the music is, via the firmware's
 * own au_start() (unity_r36s.c). The user can still turn it off with
 * K1 down, and the default never re-enables it: if AUTO PLAY is seen
 * on by hand, that counts as decided; if it is seen on and then off
 * again before the default fires, the hand's off is respected. */
static int autoplay_default_done;   /* the default has fired, or the user decided */
static int autoplay_seen_on;        /* AUTO PLAY was seen on (by hand) */
static int autoplay_plan_logged;    /* the chapter-BPM dump has been logged */
static void maybe_autoplay_default(void)
{
    int au_on = 0, held = 1;
    r36s_expect("autoplay", &au_on);
    if (au_on) {
        autoplay_seen_on = 1;
        autoplay_default_done = 1;
    } else if (autoplay_seen_on) {
        autoplay_default_done = 1;   /* turned off by hand: respect it */
    } else if (!autoplay_default_done) {
        r36s_expect("held", &held);
        if (!held && ps_playing()) {
            r36s_autoplay_start();
            autoplay_default_done = 1;
            r36s_expect("autoplay", &au_on);
            logmsg("autoplay: AUTO PLAY on by default (set starts from the current music)\n");
        }
    }
    if (au_on && !autoplay_plan_logged) {
        /* the set's plan, so the log proves the 136 pin across chapters */
        int nch = r36s_au_nch();
        int au_len = 1, minutes, i, o = 0;
        char bpmbuf[80];
        r36s_expect("auto_len", &au_len);
        minutes = au_len == 0 ? 30 : au_len == 1 ? 60 : au_len == 2 ? 90 : 60;
        for (i = 0; i < nch && i < 16; i++)
            o += snprintf(bpmbuf + o, sizeof bpmbuf - (size_t)o, "%s%d",
                          i ? " " : "", r36s_au_chapter_bpm(i));
        autoplay_plan_logged = 1;
        logmsg("autoplay: AUTO PLAY on (au.on=%d, %d chapters, %d min set, chapter BPMs: %s)\n",
               au_on, nch, minutes, bpmbuf);
    }
}

/* --------------------------------------------------- v39: the audio watcher --- */
/* AUDIO-BUG-DIAGNOSIS §5, implemented. The engine-side half lives
 * in psy.c: the plate's input and output are sanitised sample by
 * sample, a per-block canary resets the plate in place if its wet
 * peak ever exceeds 4.0, and a finite guard watches the pre-master
 * mix. This half is the watcher: once per rendered block it reads
 * the health snapshot (ps_health) and decides whether the output
 * has died while the parts are still alive.
 *
 * The discriminator is pre-plate vs post-master energy: parts
 * alive + master dead = a downstream fault (plate/limiter/stream);
 * both dead while playing = an upstream fault (voices/engines).
 * Composed silences are never "repaired": the watcher only arms
 * while ps is playing AND not in a GAP (GAP mutes at the master by
 * design, with the parts still playing into the plate).
 *
 * The ladder, in place, sequencer keeps its place:
 *   step 1 — downstream reset: plate + limiter + master filters
 *   step 2 — engine reset: + all voices off, echo cleared, the
 *            bank voices' native state reset (trk_reset_all)
 *   step 3 — stream reset: snd_pcm_drop + prepare; if the stream
 *            will not run, close and reopen through alsa_open()
 * One climb at a time, a 1 s re-check between steps, one climb per
 * 5 s at most; after 3 climbs inside a minute it stays at the
 * highest step that worked. Every intervention is logged and
 * counted; the count shows on the CONTROLS page, which also
 * carries the manual AUDIO RESET (A). All timing is in rendered
 * block time (5.805 ms per block), so the headless proofs exercise
 * exactly the device logic. */
#define AW_BLOCK_MS 5.805f
static uint32_t aw_resets;            /* interventions this run (CONTROLS shows it) */
static float aw_sil_ms;               /* continuous post-master silence while playing */
static int aw_pre_alive;              /* pre-plate energy seen inside this silence */
static int aw_pending;                /* ladder step awaiting its re-check (0 = none) */
static float aw_wait_ms;              /* time left on the re-check */
static float aw_cool_ms;              /* rate-limit cooldown */
static float aw_win_ms;               /* the rolling one-minute window */
static int aw_win_climbs;             /* climbs inside the window */
static int aw_hold_step;              /* highest step that restored output */
static uint32_t aw_last_plate;        /* ps_health snapshots */
static uint32_t aw_last_trips;
static uint32_t aw_last_trips_logged;
static int aw_last_toggles;
static uint32_t aw_last_xruns;
static uint64_t aw_last_rus;
static uint32_t aw_last_rblocks;
static int aw_over_blocks;            /* consecutive over-budget blocks */
static double aw_block_us;            /* last measured average block render us */

int audio_resets_total(void) { return (int)aw_resets; }

static const char *aw_pcm_state_name(int st)
{
    switch (st) {
    case 0: return "OPEN"; case 1: return "SETUP"; case 2: return "PREPARED";
    case 3: return "RUNNING"; case 4: return "XRUN"; case 5: return "DRAINING";
    case 6: return "PAUSED"; case 7: return "SUSPENDED"; case 8: return "DISCONNECTED";
    default: return "?";
    }
}

static void aw_stream_reset(void)
{
    if (!libpcm) { logmsg("audio: watcher stream reset — no libasound stream live, nothing to reset\n"); return; }
    /* darkos510: the reset EXECUTES on the writer thread
     * (pcm_do_stream_reset, below) — drop, prepare and any
     * close/reopen are device calls, and the device has one
     * owner. The watcher's decision is made here; the request
     * is a single atomic store, so this call never waits on
     * the chain. If the writer failed to start, the main loop
     * IS the device owner (fallback) and executes it directly. */
    if (pcm_writer_fallback) { pcm_do_stream_reset(); return; }
    atomic_store_explicit(&pcm_reset_req, 1, memory_order_release);
    logmsg("audio: watcher stream reset — handed to the writer thread\n");
}

static void aw_do_step(int step, const char *why)
{
    if (step < 1) step = 1;
    if (step > 3) step = 3;
    if (step == 1) ps_master_reset();
    else if (step == 2) { ps_engine_reset(); trk_reset_all(); }
    else aw_stream_reset();
    aw_resets++;
    aw_pending = step;
    aw_wait_ms = 1000.0f;
    aw_cool_ms = 5000.0f;
    aw_win_climbs++;
    logmsg("audio: WATCHER step %d (%s) — %s — resets: %u\n", step,
           step == 1 ? "downstream reset: plate + limiter + master filters" :
           step == 2 ? "engine reset: voices off, echo cleared, bank state reset" :
                       "stream reset: drop + prepare (reopen if it will not run)",
           why, aw_resets);
}

/* The CONTROLS page's AUDIO RESET (and the script "areset"): step 1
 * now; if the silence persists the ladder escalates by itself. */
void audio_reset_manual(void)
{
    aw_do_step(1, "manual AUDIO RESET");
}

static float aw_wet_max;             /* the highest healthy wet peak seen (canary headroom evidence) */
static void audio_watch_poll(int interactive)
{
    ps_health_t h;
    ps_health(&h);
    if (h.wet_peak > aw_wet_max && h.wet_peak < 90.0f) {
        aw_wet_max = h.wet_peak;
        logmsg("audio: plate wet peak max now %.3f (canary bound 32)\n", (double)aw_wet_max);
    }
    /* the plate canary fired inside ps_render — say so */
    if (h.plate_resets != aw_last_plate) {
        aw_last_plate = h.plate_resets;
        logmsg("audio: plate poisoned — canary reset the plate in place (plate reset #%u, guard trips %u)\n",
               h.plate_resets, h.guard_trips);
    }
    if (h.guard_trips != aw_last_trips) {
        aw_last_trips = h.guard_trips;
        if (h.guard_trips - aw_last_trips_logged >= 256) {
            aw_last_trips_logged = h.guard_trips;
            logmsg("audio: finite guard has substituted %u non-finite sample(s) so far\n", h.guard_trips);
        }
    }
    /* per-block render time, from the drift counters (they reset
     * every 5 s in the interactive loop — a backwards delta just
     * re-snapshots) */
    if (render_blocks >= aw_last_rblocks && render_blocks != aw_last_rblocks) {
        aw_block_us = (double)(render_us_total - aw_last_rus) / (double)(render_blocks - aw_last_rblocks);
        aw_last_rus = render_us_total;
        aw_last_rblocks = render_blocks;
    }
    /* Bug-1 toggle diagnostics (diagnosis §5.4): every play toggle
     * logs the stream's state, so one device occurrence settles
     * PipeWire-vs-CPU. Healthy starts also prime the stream. */
    {
        int tg = ps_play_toggles();
        if (tg != aw_last_toggles) {
            aw_last_toggles = tg;
            if (libpcm) {
                /* darkos510: state/avail are the writer thread's
                 * published snapshots (at most a drain cycle
                 * stale) — the main loop never queries the
                 * device. The prime itself is a request the
                 * writer executes; its result line is logged
                 * there, by the writer. */
                int st = atomic_load_explicit(&pcm_state_pub, memory_order_relaxed);
                long av = atomic_load_explicit(&pcm_avail_pub, memory_order_relaxed);
                logmsg("audio: play toggle #%d — pcm state %s, avail %ld, xruns %u, block avg %.0f us (budget 5805)\n",
                       tg, aw_pcm_state_name(st), av, alsa_xruns, aw_block_us);
                if (h.playing && st != 3 /* RUNNING */) {
                    if (pcm_writer_fallback) pcm_do_prime();
                    else atomic_store_explicit(&pcm_prime_req, 1, memory_order_release);
                }
            } else {
                logmsg("audio: play toggle #%d — no libasound stream (state n/a), xruns %u, block avg %.0f us (budget 5805)\n",
                       tg, alsa_xruns, aw_block_us);
            }
        }
    }
    /* over-budget tracking for trigger C */
    if (interactive && libpcm && aw_block_us > 5805.0) aw_over_blocks++;
    else aw_over_blocks = 0;
    /* timers */
    if (aw_cool_ms > 0.0f) aw_cool_ms -= AW_BLOCK_MS;
    aw_win_ms += AW_BLOCK_MS;
    if (aw_win_ms >= 60000.0f) { aw_win_ms = 0.0f; aw_win_climbs = 0; }
    /* silence bookkeeping — never armed over a composed silence */
    if (!h.playing || h.gap) {
        aw_sil_ms = 0.0f;
        aw_pre_alive = 0;
        aw_pending = 0;
    } else if (h.post_peak < 0.001f) {   /* below -60 dBFS */
        aw_sil_ms += AW_BLOCK_MS;
        if (h.pre_peak >= 0.001f) aw_pre_alive = 1;
    } else {
        if (aw_pending) {
            logmsg("audio: watcher — output restored after step %d (resets: %u)\n", aw_pending, aw_resets);
            aw_hold_step = aw_pending;
            aw_pending = 0;
            aw_win_climbs = 0;
        }
        aw_sil_ms = 0.0f;
        aw_pre_alive = 0;
    }
    /* a pending step's re-check: still silent -> climb */
    if (aw_pending && h.playing && !h.gap) {
        aw_wait_ms -= AW_BLOCK_MS;
        if (aw_wait_ms <= 0.0f) {
            int next = aw_pending + 1;
            if (aw_win_climbs >= 3) {
                logmsg("audio: watcher — 3 climbs inside a minute; staying at step %d (the highest that worked)\n",
                       aw_hold_step ? aw_hold_step : 3);
                aw_do_step(aw_hold_step ? aw_hold_step : 3, "rate limit: holding the working step");
            } else if (next <= 3) {
                aw_do_step(next, "still silent after the previous step");
            } else {
                aw_do_step(3, "still silent at the top of the ladder");
            }
        }
        return;   /* one climb at a time */
    }
    if (aw_cool_ms > 0.0f) { aw_last_xruns = alsa_xruns; return; }
    /* triggers */
    if (h.playing && !h.gap && aw_sil_ms > 1500.0f && aw_pre_alive) {
        int step = aw_win_climbs >= 3 && aw_hold_step ? aw_hold_step : 1;
        aw_do_step(step, "output dead >1.5 s while the parts are alive (downstream fault)");
    } else if (h.playing && !h.gap && aw_sil_ms > 3000.0f && !aw_pre_alive) {
        int step = aw_win_climbs >= 3 && aw_hold_step ? aw_hold_step : 2;
        aw_do_step(step, "output and parts both dead >3 s while playing (upstream fault)");
    } else if (interactive && libpcm && aw_over_blocks >= 3 && alsa_xruns > aw_last_xruns) {
        aw_do_step(3, "3+ consecutive over-budget blocks with xruns climbing");
        aw_over_blocks = 0;
    }
    aw_last_xruns = alsa_xruns;
}

/* darkos510: the writer thread's hands. pcm_do_stream_reset is
 * the old aw_stream_reset body, unchanged in behaviour (drop +
 * prepare; close + reopen if the stream will not run) — it just
 * runs here, on the device's one owner, when the watcher asks.
 * The reopen's alsa_open() probes in forked children from this
 * thread; the probe parent kills a hung child at its timeout,
 * so the worst case of a fork racing another thread's libc
 * locks is one slow probe, retried by the ladder — bounded, and
 * named here rather than hidden. */
static void pcm_do_stream_reset(void)
{
    if (!libpcm) return;   /* the requester already logged the no-stream case */
    int st = (int)snd_pcm_state(libpcm);
    int drc = snd_pcm_drop(libpcm);
    int prc = alsa_prepare_timed(libpcm);
    logmsg("audio: watcher stream reset — drop rc=%d, prepare rc=%d (state was %s) (writer thread)\n",
           drc, prc, aw_pcm_state_name(st));
    st = (int)snd_pcm_state(libpcm);
    if (st != 3 /* RUNNING */ && st != 2 /* PREPARED */) {
        logmsg("audio: watcher stream reset — stream will not run (state %s), closing and reopening (writer thread)\n",
               aw_pcm_state_name(st));
        snd_pcm_close(libpcm);
        libpcm = NULL;
        if (alsa_open(NULL) != 0)
            logmsg("audio: watcher stream reset — reopen failed; the engine keeps rendering silently\n");
    }
    atomic_fetch_add_explicit(&pcm_resets_done, 1, memory_order_relaxed);
}

/* darkos510: the play-toggle prime, executed on the writer: if
 * the stream is not RUNNING, prepare it. The state is re-read
 * here — the requester's snapshot only decided the request was
 * worth making. */
static void pcm_do_prime(void)
{
    if (!libpcm) return;
    int st = (int)snd_pcm_state(libpcm);
    if (st == 3 /* RUNNING */) return;
    int prc = alsa_prepare_timed(libpcm);
    logmsg("audio: start prime — stream was %s, prepare rc=%d (writer thread)\n",
           aw_pcm_state_name(st), prc);
    atomic_fetch_add_explicit(&pcm_primes_done, 1, memory_order_relaxed);
}

/* The writer loop: requests first (a reset can reopen the
 * stream the drain is about to use), then the drain, then a
 * 1 ms sleep if nothing moved. The sleep bounds the added
 * delivery latency at ~1 ms — nothing beside the ring's 186 ms
 * and the device buffer's own depth. While a device call
 * stalls (a ~530 ms prepare on the bad chain), this loop is
 * the only thing that waits. */
static void *pcm_writer_main(void *arg)
{
    (void)arg;
    while (atomic_load_explicit(&pcm_thread_run, memory_order_acquire)) {
        int worked = 0;
        if (atomic_exchange_explicit(&pcm_reset_req, 0, memory_order_acq_rel)) {
            pcm_do_stream_reset();
            worked = 1;
        }
        if (atomic_exchange_explicit(&pcm_prime_req, 0, memory_order_acq_rel)) {
            pcm_do_prime();
            worked = 1;
        }
        if (audio_ring_drain() > 0) worked = 1;
        if (!worked) {
            struct timespec ts = { 0, 1 * 1000 * 1000 };
            nanosleep(&ts, NULL);
        }
    }
    return NULL;
}

static void pcm_writer_start(void)
{
    if (pcm_thread_started || pcm_writer_fallback) return;
    atomic_store_explicit(&pcm_thread_run, 1, memory_order_release);
    if (pthread_create(&pcm_thread, NULL, pcm_writer_main, NULL) == 0) {
        pcm_thread_started = 1;
        logmsg("audio: writer thread started (darkos510: the PCM device has one owner)\n");
    } else {
        pcm_writer_fallback = 1;
        logmsg("audio: writer thread FAILED to start — the main loop drains the ring itself (pre-darkos510 behaviour)\n");
    }
}

/* Signal and JOIN — called on the interactive quit path before
 * the device is closed, so the writer can never be inside a
 * device call when snd_pcm_close lands, and no thread outlives
 * the process. The join waits out at most the writer's current
 * device call (a prepare on the bad chain measured ~530 ms);
 * it cannot hang on the ring, which the writer only polls. */
static void pcm_writer_stop(void)
{
    if (!pcm_thread_started) return;
    atomic_store_explicit(&pcm_thread_run, 0, memory_order_release);
    pthread_join(pcm_thread, NULL);
    pcm_thread_started = 0;
    logmsg("audio: writer thread stopped (resets %u, primes %u executed there)\n",
           atomic_load_explicit(&pcm_resets_done, memory_order_relaxed),
           atomic_load_explicit(&pcm_primes_done, memory_order_relaxed));
}

int main(int argc, char **argv)
{
    const char *wav_path = "out.wav", *ppm_path = "out.ppm";
    const char *audio_dev = NULL, *fb_dev = "/dev/fb0";   /* NULL audio = scan /dev/snd */
    const char *log_path = NULL;
    int headless = 0, no_log = 0, test_segfault = 0;
    int no_audio = 0;                /* v12: --no-audio: skip alsa_open entirely (bisect) */
    int master_arg = -1;             /* --master override, -1 = default */
    int fb_want_w = 0, fb_want_h = 0;   /* max2: --fbsize WxH (the proof's fake panel) */
    const char *fbppm_path = NULL;      /* max2: --fbppm F (dump the presented frame) */
    long headless_secs = 0;
    char dirbuf[512] = "";
    /* default store/log live beside the binary */
    ssize_t dl = readlink("/proc/self/exe", dirbuf, sizeof dirbuf - 1);
    if (dl > 0) { dirbuf[dl] = 0; char *s = strrchr(dirbuf, '/'); if (s) *s = 0; }
    else snprintf(dirbuf, sizeof dirbuf, ".");

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--headless") && i + 1 < argc) { headless = 1; headless_secs = atol(argv[++i]); }
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) script_parse(argv[++i]);
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav_path = argv[++i];
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm_path = argv[++i];
        else if (!strcmp(argv[i], "--audio") && i + 1 < argc) audio_dev = argv[++i];
        else if (!strcmp(argv[i], "--fb") && i + 1 < argc) fb_dev = argv[++i];
        else if (!strcmp(argv[i], "--log") && i + 1 < argc) log_path = argv[++i];
        else if (!strcmp(argv[i], "--no-log")) no_log = 1;
        else if (!strcmp(argv[i], "--safe-video")) safe_video = 1;
        else if (!strcmp(argv[i], "--render640")) warp_render640_set(1);   /* wf12 s5: bench/launch flag for the session-only 640x480 mode */
        else if (!strcmp(argv[i], "--no-audio")) no_audio = 1;
        else if (!strcmp(argv[i], "--test-segfault")) test_segfault = 1;
        else if (!strcmp(argv[i], "--gain") && i + 1 < argc) {
            audio_gain = atof(argv[++i]);
            if (!(audio_gain > 0.0) || audio_gain > 16.0) {
                fprintf(stderr, "--gain must be 0 < G <= 16\n"); return 2;
            }
        }
        else if (!strcmp(argv[i], "--tempo") && i + 1 < argc) {
            const char *t = argv[++i];
            if (!strcmp(t, "full")) tempo_opt = 1;
            else if (!strcmp(t, "tape")) tempo_opt = 2;
            else if (!strcmp(t, "auto")) tempo_opt = 0;
            else { fprintf(stderr, "--tempo must be full|tape|auto\n"); return 2; }
        }
        else if (!strcmp(argv[i], "--fbsize") && i + 1 < argc) {
            const char *t = argv[++i];
            fb_want_w = atoi(t);
            const char *x = strchr(t, 'x');
            fb_want_h = x ? atoi(x + 1) : 0;
        }
        else if (!strcmp(argv[i], "--fbppm") && i + 1 < argc) fbppm_path = argv[++i];
        else if (!strcmp(argv[i], "--master") && i + 1 < argc) {
            master_arg = atoi(argv[++i]);
            if (master_arg < 0 || master_arg > 4096) {
                fprintf(stderr, "--master must be 0..4096\n"); return 2;
            }
        }
        else if (!strcmp(argv[i], "--help")) {
            printf("usage: %s [--headless SECONDS] [--wav F] [--ppm F] [--audio DEV] [--fb DEV] [--log F] [--no-log] [--safe-video] [--no-audio] [--test-segfault] [--gain G] [--tempo full|tape|auto] [--master V]\n", argv[0]);
            printf("v23 WARP native: no .rfm1 module file (the engine is compiled in).\n");
            fflush(stdout);
            return 0;
        } else if (argv[i][0] != '-') {
            fprintf(stderr, "v23 WARP native: no module file — just run %s (a .rfm1 is not used anymore)\n", argv[0]);
            return 2;
        }
        else { fprintf(stderr, "unknown option: %s\n", argv[i]); return 2; }
    }
    /* Headless runs on rendered time from boot: turn the virtual clock
     * on BEFORE app_init/app_ui_init, or the logo's timestamps (taken
     * from the wall clock) would never be reached by the rendered-ms
     * clock and boot_hold would silence the whole run. */
    /* v14: the script "ppm" action writes <stem>-<n>.ppm from --ppm. */
    vis_ppm_stem = ppm_path;
    /* v15: the WARP splash shows while the logo is up; the hooks are
     * off until one is picked (max2frames: by script or ROTATE —
     * the HOOKS page is gone). */
    logmsg("warp: splash on (Indy's WARP logo, 640x480) while the logo is up\n");
    logmsg("hook: no HOOKS page (max2frames: removed from the ring); a hook is picked by script or ROTATE from the 25 hooks, full speed\n");
    if (headless) plat_set_virt_clock(1, 0);
    snprintf(store_dir, sizeof store_dir, "%s", dirbuf);
    if (!log_path && !no_log) {
        char lp[600];
        snprintf(lp, sizeof lp, "%s/warp-host.log", dirbuf);
        g_logf = fopen(lp, "a");
    } else if (log_path) {
        g_logf = fopen(log_path, "a");
    }
    /* v11: FIRST line, immediately after the fopen — v10's device run
     * left a 0-byte host log and nothing in launch.log either, so the
     * gap between file creation and the first flushed line must not
     * exist. Each early line is also written to stderr directly
     * (unbuffered — it lands in launch.log instantly even if the host
     * is killed later). logmsg mirrors to stderr too, so the early
     * lines appear twice in launch.log by design: two independent
     * write paths proving the host was alive at that point. */
    logmsg("log open, pid %d\n", (int)getpid());
    fprintf(stderr, "log open, pid %d\n", (int)getpid());
    fflush(stderr);
    /* v9: raise scheduling priority (best effort, never fatal). */
    errno = 0;
    int new_nice = nice(-5);
    if (new_nice == -1 && errno != 0) {
        logmsg("sched: nice(-5) refused (%s), continuing at default priority\n", strerror(errno));
        fprintf(stderr, "sched: nice(-5) refused (%s), continuing at default priority\n", strerror(errno));
        fflush(stderr);
    } else {
        logmsg("sched: nice(-5) ok, nice value now %d\n", new_nice);
        fprintf(stderr, "sched: nice(-5) ok, nice value now %d\n", new_nice);
        fflush(stderr);
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    struct sigaction sa = {0};
    sa.sa_sigaction = on_crash;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    if (test_segfault) {
        /* hidden test flag (v3): prove the fixed handler. Dereference a
         * deliberately bad non-NULL address so the log must show a real
         * fault address (0xdead0000) and the real fault PC. The handler
         * exits with 128+11 = 139; the line after this never runs. */
        logmsg("test-segfault: triggering a deliberate bad dereference now\n");
        *(volatile unsigned char *)0xdead0000UL = 0;
        _exit(42);
    }
    logmsg("WARP host v35 native starting, pid %d\n", (int)getpid());
    fprintf(stderr, "WARP host v35 native starting, pid %d\n", (int)getpid());
    fflush(stderr);
    /* v18: keep the device awake while the port runs (consoleblank +
     * autosleep off), restored on clean exit. */
    sleep_inhibit();
    migrate_v9_flash();
    app_init();
    app_splash();
    app_ui_init();
    fw_adopt_enable();   /* max2ours: the host renders the firmware's pages from here on (part_fw.c) */
    /* v13: panel master default 4096 (full — the FM-1's MASTER at max).
     * v9 used 768/1023 + 2.0x software gain; native at full master is
     * about as loud without the gain stage (gain now defaults 1.0x).
     * --master overrides (0..4096). */
    panel_master(master_arg >= 0 ? master_arg : 4096);
    logmsg("panel ready: master %d, world %d %s\n", panel_master_get(),
           ps_world_now(), ps_world_name(ps_world_now()));
logmsg("v23: gain %.2fx, tempo %s, master %d, native (no wasm)\n", audio_gain,
           tempo_opt == 0 ? "auto" : tempo_opt == 1 ? "full" : "tape",
           panel_master_get());
    /* v19: ONE global tempo, 50..250 BPM, default 136 (the GROOVE
     * page's TEMPO knob drives it — the v13 pin is superseded).
     * Confirm at runtime, so the log proves it on the device too
     * (the build already fails if the patch did not apply): all
     * eight world BPMs are 136 (the base) and the tempo reads 136
     * with the knob at its default (0). */
    {
        int wb[8], bad = 0, w;
        for (w = 0; w < 8; w++) { wb[w] = ps_world_bpm(w); if (wb[w] != 136) bad = 1; }
        logmsg("tempo: global 50..250 BPM, default 136 (worlds %d %d %d %d %d %d %d %d, P_TEMPO -86..+114, now %d)%s\n",
               wb[0], wb[1], wb[2], wb[3], wb[4], wb[5], wb[6], wb[7], ps_bpm(),
               bad ? " WARNING: not all worlds 136" : "");
    }
    /* v19: MIDI clock out — probe what this device can do, and start
     * the clock (rawmidi if one exists, else midi-clock.bin). */
    midi_probe();
    logmsg("calib: CALIB page is one SELECT right past VIS (GLOBAL -> VIS -> CALIB)\n");
    logmsg("macro: MACRO page is one SELECT right past CALIB, DICE one past MACRO (GLOBAL -> VIS -> CALIB -> MACRO -> DICE)\n");
    logmsg("genre: GENRE page is one SELECT right past DICE (GLOBAL -> VIS -> CALIB -> MACRO -> DICE -> GENRE); 61 rows (OFF + 60), A toggles GENRE-LOCK\n");
    genre_boot();   /* v24: re-apply the stored genre (warp.store2), before AUTO PLAY starts */
    idle_timeout_boot();   /* v27: re-apply the stored idle timeout (warp.store2), before AUTO PLAY starts */
    dice_sides_boot();   /* v29e: re-apply the stored DICE SIDES (warp.store4) */
    samples_boot_scan();   /* v35: the SD sample bank (Warp/samples/) — beds + one-shots for the SAMPLER engine */

    int16_t *abuf = malloc(APP_BLOCK * 2u * sizeof(int16_t));
    if (!abuf) { fprintf(stderr, "out of memory\n"); return 1; }

    if (headless) {
        wav_open(wav_path);
        uint32_t target_ms = (uint32_t)(headless_secs * 1000);
        uint64_t wall0 = mono_ns();
        logmsg("headless: running %ld s of rendered time\n", headless_secs);
        uint32_t now = 0, frame_due = 0;
        double audio_due = 0.0;
        while (now < target_ms) {
            now_ms = now;
            plat_set_virt_clock(1, now);
            script_apply(now);
            pump_releases(now);
            if (now >= frame_due) { frame_due = now + 16; app_frame(); }
            else app_input_only();
            plat_buttons_sync();   /* v18: apply the true button state now input() has sampled it */
            maybe_autoplay_default();
            vis_poll();   /* v14: a firmware page change closes VIS */
            hooks_poll();   /* v29d: completes the MAIN -> CONTROLS wrap (max2frames: hooks_poll no longer watches a page — there is no HOOKS page) */
            hooks_voice_poll();   /* v26: the MIX HOOK track's VOICE knob, applied once a frame */
            calib_poll();   /* v19: a firmware page change closes CALIB */
            controls_poll();   /* v29d: a firmware page change closes CONTROLS */
            macro_poll();   /* v24-p1: a firmware page change closes MACRO (the track keeps playing) */
            dice_poll();   /* v24-p1: a firmware page change closes DICE */
            genre_poll();   /* v24: a firmware page change closes GENRE */
        tess_poll();   /* max2: a firmware page change closes TESSERACT; the axes drive while open */
        scope_poll();   /* wf11: a firmware page change closes OSCILLOSCOPE */
        breaks_poll();   /* wf13: a firmware page change closes BREAKS */
            hooks_rotate_poll();   /* v18: a new AUTO PLAY chapter picks a random hook */
            hook_follow_poll();   /* v24: re-assert the hook's follow root after a chapter change */
            macro_chapter_poll();   /* v24-p1: a new AUTO PLAY chapter re-rolls the MACRO track */
            idle_poll(now_ms);   /* v18: 60 s no input -> VIS screensaver */
            quit_poll(now_ms);   /* v20: two-step quit confirmation expires after 5 s */
            /* v13: tempo proof — log the BPM every 5 s of rendered time,
             * so a long run shows it holds the set tempo across world
             * changes and AUTO PLAY chapters (v19: the global tempo,
             * not the v13 pin). */
            if (now % 5000u == 0) {
                int au_on = 0, chap = 0;
                r36s_expect("autoplay", &au_on);
                r36s_expect("chapter", &chap);
                logmsg("tempo: t=%us bpm=%d world=%d %s autoplay=%d chapter=%d hook=%s genre=%s\n",
                       now / 1000, ps_bpm(), ps_world_now(), ps_world_name(ps_world_now()), au_on, chap, hook_name(hook_sel), genre_status_name());
            }
            now++;
            while (audio_due <= (double)now) {
                uint32_t got = native_render(abuf);
                audio_watch_poll(0);   /* v39: the audio watcher (rendered-time, same logic as on device) */
                hook_mix(abuf, got);   /* v15: the hook synth, before gain/tape like the engine audio */
                macro_mix(abuf, got);   /* v24-p1: the MACRO track, after the hooks, before gain/tape */
                breaks_mix(abuf, got);   /* wf13: the BREAKS track, after MACRO, before the FX bus */
                fx_mix(abuf, got);   /* wf12: the FX page's master-bus stutters/gestures (bypassed when off) */
                gain_apply(abuf, got);
                vis_feed(abuf, got);   /* v14: VIS waveform + spectrum */
                midi_clock_poll();   /* v19: MIDI clock out, one 0xF8 per engine tick */
                wav_write(abuf, got);
                audio_due += (double)APP_BLOCK * 1000.0 / 44100.0;
            }
        }
        wav_close();
        ppm_write(ppm_path);
        /* max2 proof: --fbsize WxH --fbppm F renders the current
         * page through the real present path (render + framework
         * compose + the scaled present) into a fake framebuffer
         * of that size and writes it as a PPM — exactly what a
         * panel of that size would show. */
        if (fbppm_path && fb_want_w > 0 && fb_want_h > 0) {
            uint8_t *fake = calloc(1, (size_t)fb_want_w * (size_t)fb_want_h * 4u);
            if (fake) {
                fb_mem = fake; fb_w = fb_want_w; fb_h = fb_want_h;
                fb_bpp = 32; fb_line = fb_want_w * 4;
                render_frame();
                frame_compose();
                frame_present_fb();
                FILE *f = fopen(fbppm_path, "wb");
                if (f) {
                    fprintf(f, "P6\n%d %d\n255\n", fb_want_w, fb_want_h);
                    for (int i = 0; i < fb_want_w * fb_want_h; i++) {
                        uint32_t v = ((const uint32_t *)fake)[i];
                        uint8_t rgb[3] = { (uint8_t)(((v >> 19) & 31u) * 255u / 31u),
                                           (uint8_t)(((v >> 10) & 63u) * 255u / 63u),
                                           (uint8_t)(((v >> 3) & 31u) * 255u / 31u) };
                        fwrite(rgb, 1, 3, f);
                    }
                    fclose(f);
                    logmsg("fbppm: wrote %s (%dx%d through the present path)\n",
                           fbppm_path, fb_want_w, fb_want_h);
                }
                free(fake);
                fb_mem = NULL; fb_w = fb_h = 0;
            }
        }
        midi_clock_close();   /* v19: stop the clock, flush the file */
        /* screen: count distinct colours in the LCD (true RGB565 now) */
        uint32_t nonzero = 0;
        static uint8_t seen[65536 / 8];
        uint32_t distinct = 0;
        for (int i = 0; i < 240 * 240; i++) {
            if (r36s_lcd[i]) nonzero++;
            if (!(seen[r36s_lcd[i] >> 3] >> (r36s_lcd[i] & 7)) & 1) {
                seen[r36s_lcd[i] >> 3] |= 1u << (r36s_lcd[i] & 7);
                distinct++;
            }
        }
        double wall_s = (double)(mono_ns() - wall0) / 1e9;
        double r = wall_s > 0.0 ? (double)target_ms / 1000.0 / wall_s : 0.0;
        double avg_us = render_blocks ? (double)render_us_total / render_blocks : 0.0;
        logmsg("headless done: %llu audio frames, peak %.3f rms %.4f, lcd nonzero %u px, %u distinct colours, lcd_writes %u, world %d %s\n",
               (unsigned long long)total_audio_frames, gain_peak,
               gain_frames ? sqrt(gain_sum_sq / ((double)gain_frames * 2.0)) : 0.0,
               nonzero, distinct, r36s_lcd_writes,
               ps_world_now(), ps_world_name(ps_world_now()));
        logmsg("headless: rendered %u ms in %.2f s wall (%.2fx realtime), block render avg %.0f us peak %.0f us (budget 5805 us)\n",
               target_ms, wall_s, r, avg_us, (double)render_us_peak);
        uint32_t latched_mask = 0;
        for (int i = 0; i < 16; i++) if (live_latched[i]) latched_mask |= 1u << i;
        logmsg("live: cursor %d (%s), latched 0x%04x, mode %s, grid %s\n",
               live_cursor + 1, ps_fx_name(live_cursor), latched_mask,
               live_mode == LIVE_GRID ? "GRID" : "MACRO",
               live_grid_active() ? "active" : "not on ECHO page");
        app_panic();
        sleep_restore();   /* v18: give the device its sleep back */
        if (g_logf) fclose(g_logf);
        free(abuf);
        return 0;
    }

    /* interactive */
    if (safe_video) logmsg("video: safe-video mode (DRM modeset disabled, fb0 mmap only)\n");
    int fb_rc = fb_open(fb_dev);
    if (fb_rc) logmsg("video: no framebuffer, running audio-only\n");
    logmsg("video: fb_open done rc=%d\n", fb_rc);
    if (fb_rc == 0) {
        /* v7: paint one frame NOW, before audio setup. The screen
         * stayed black until the main loop's first fb_present, so a
         * slow audio phase looked exactly like a freeze and the
         * user power-cycled. */
        app_frame();
        plat_buttons_sync();   /* v18: apply the true button state now input() has sampled it */
        fb_present();
        logmsg("video: early frame painted\n");
    }
    /* v12: --no-audio skips ALSA entirely (bisect: is the reset in the
     * audio path?). alsa_backend stays 0 and pcm_fd stays -1, so every
     * alsa_write is a no-op and the engine still renders. */
    int alsa_rc = -1;
    if (no_audio) {
        logmsg("audio: --no-audio, ALSA skipped (bisect mode: engine renders to null)\n");
    } else {
        alsa_rc = alsa_open(audio_dev);
    }
    if (alsa_rc) logmsg("audio: no ALSA, running silent (audio still rendered)\n");
    logmsg("audio: alsa_open done rc=%d\n", alsa_rc);
    /* reapproach amendment B: the ENVIRONMENT FINGERPRINT — once,
     * after the video and audio open attempts. Facts only, read at
     * runtime (uname, /etc/os-release, gethostname, the display
     * negotiation's winner, the ALSA layer's published grants);
     * every unreadable field is the literal "unknown". This block
     * is what settles a card/OS identity question from a log alone
     * (the 2026-12-16 dArkOS lesson: never name a card from its
     * label when os-release + hostname can say it). */
    {
        char kbuf[160] = "unknown", ibuf[64] = "unknown", hbuf[128] = "unknown";
        struct utsname un;
        if (uname(&un) == 0)
            snprintf(kbuf, sizeof kbuf, "%s %s %s", un.sysname, un.release, un.machine);
        FILE *of = fopen("/etc/os-release", "r");
        if (of) {
            char line[256];
            while (fgets(line, sizeof line, of)) {
                if (!strncmp(line, "ID=", 3)) {
                    char *v = line + 3, *e;
                    if (*v == '"') v++;
                    e = strpbrk(v, "\"\r\n");
                    if (e) *e = 0;
                    if (*v) snprintf(ibuf, sizeof ibuf, "%s", v);
                    break;
                }
            }
            fclose(of);
        }
        if (gethostname(hbuf, sizeof hbuf) != 0 || !hbuf[0])
            snprintf(hbuf, sizeof hbuf, "unknown");
        else
            hbuf[sizeof hbuf - 1] = 0;
        char dbuf[192];
        if (disp_route == 1)
            snprintf(dbuf, sizeof dbuf, "drm /dev/dri/card0");
        else if (disp_route == 2)
            snprintf(dbuf, sizeof dbuf, "fbdev %s %dx%d smem %lu",
                     disp_dev_name ? disp_dev_name : "unknown", fb_w, fb_h, disp_smem);
        else
            snprintf(dbuf, sizeof dbuf, "none");
        logmsg("env: kernel %s\n", kbuf);
        logmsg("env: os-release ID %s\n", ibuf);
        logmsg("env: hostname %s\n", hbuf);
        logmsg("env: display %s\n", dbuf);
        if (alsa_rc == 0 && alsa_opened_name[0]) {
            uint32_t per = alsa_granted_period ? alsa_granted_period : alsa_period_frames;
            logmsg("env: alsa %s period %u buffer %u\n",
                   alsa_opened_name, per, alsa_buffer_frames);
        } else {
            logmsg("env: alsa unknown\n");
        }
    }
    /* darkos510: the writer starts before prime, so priming
     * drains through it from the first block. Started whatever
     * alsa_open found — with no device it simply idles and the
     * drains no-op, exactly the old silent behaviour. */
    pcm_writer_start();
    evdev_open();
    logmsg("input: evdev_open done, %d device(s)\n", ev_n);
    uint32_t prime_ms = audio_prime(abuf);
    uint64_t t0 = mono_ms();
    double rendered_ms = (double)prime_ms;
    uint64_t last_drift_wall = 0;
    uint32_t last_drift_ms = 0;
    uint32_t last_frame_ms = 0, last_present_ms = 0;   /* darkos510p: the present scheduler's clock (the v9 gate's last_screen_ms, repurposed) */
    uint32_t last_lcd_writes = 0;
    uint64_t last_beat_ms = 0;   /* v12: heartbeat (see loop) */
    int r_measured = 0;
    int do_render = 0;   /* max2flow: this turn renders a block (the pace/ring gate below) */
    uint64_t ph_frame_max_ns = 0, ph_audio_max_ns = 0, ph_present_max_ns = 0;   /* max2diag: per-window maxima for the phase line (hang diagnosis §3.1) */
    const double block_ms = (double)APP_BLOCK * 1000.0 / 44100.0;
    logmsg("interactive: running (START+SELECT x2 quits)\n");
    while (!quit_flag) {
        uint64_t wall_now = mono_ms() - t0;
        now_ms = (uint32_t)wall_now;
        /* v12: heartbeat every 2 s of wall time, at the top of the
         * loop so it fires even on pace-sleep iterations. The v11 run
         * ended in a full device reset and the logs never reached the
         * card, so the last line before a reset must show exactly how
         * far the run got. logmsg fsyncs every line now, so this line
         * is on the card within milliseconds of being written. */
        if (wall_now - last_beat_ms >= 2000u) {
            last_beat_ms = wall_now;
            int au_on = 0;
            r36s_expect("autoplay", &au_on);
            logmsg("alive: t=%llus drift r=%.2f tempo %s xruns %u bpm %d world %d %s auto %d vis %d hook %s\n",
                   (unsigned long long)(wall_now / 1000),
                   measured_r, tape_active ? "tape" : "full", alsa_xruns,
                   ps_bpm(), ps_world_now(), ps_world_name(ps_world_now()), au_on, vis_active, hook_name(hook_sel));
        }
        script_apply(now_ms);   /* v14: scripts also drive the interactive loop (qemu proof: D-pad to VIS) — events fire when due, so the ~5 ms clock steps can't skip one */
        /* max2flow: drain first — the device gets first claim on
         * every turn, and the room it frees decides whether this
         * turn renders.
         * darkos510: the drain runs on the writer thread now;
         * this site keeps only the fallback (the thread failed
         * to start) on the old behaviour. The room the WRITER
         * frees decides, read through the ring's atomic level
         * in the pace gate below. */
        if (pcm_writer_fallback) audio_ring_drain();
        /* pace: never render more than 500 ms ahead of the wall
         * clock (the standing bound — it is also the latency
         * bound, since the frontier counts samples in the ring
         * and in the device alike), and never render into a ring
         * without room for the block (the tape path can emit up
         * to TAPE_OUT_FRAMES, so it asks for that much room).
         * A turn that renders nothing is NOT a skipped turn any
         * more: pre-max2flow it `continue`d past the frame, the
         * polls and the present, so a loop catching up — or
         * waiting on the device — froze the picture too. Now it
         * sleeps 1 ms as its tick and still presents below. The
         * loop's cadence is its own; the device's appetite only
         * decides how much of the ring it takes, and when. */
        {
            uint32_t need = tape_active ? (uint32_t)TAPE_OUT_FRAMES : (uint32_t)APP_BLOCK;
            do_render = (rendered_ms - (double)wall_now <= 500.0)
                        && (audio_ring_free() >= need);
        }
        uint64_t t;
        if (!do_render) {
            t = mono_ns();
            struct timespec ts = { 0, 1 * 1000 * 1000 };
            nanosleep(&ts, NULL);
            ph_tick_ns += mono_ns() - t;
        }
        t = mono_ns();
        if (now_ms - last_frame_ms >= 16) { last_frame_ms = now_ms; app_frame(); }
        else app_input_only();
        plat_buttons_sync();   /* v18: apply the true button state now input() has sampled it */
        { uint64_t d = mono_ns() - t; ph_frame_ns += d; if (d > ph_frame_max_ns) ph_frame_max_ns = d; }
        maybe_autoplay_default();
        vis_poll();   /* v14: a firmware page change closes VIS */
        hooks_poll();   /* v29d: completes the MAIN -> CONTROLS wrap (max2frames: hooks_poll no longer watches a page — there is no HOOKS page) */
        hooks_voice_poll();   /* v26: the MIX HOOK track's VOICE knob, applied once a frame */
        calib_poll();   /* v19: a firmware page change closes CALIB */
        controls_poll();   /* v29d: a firmware page change closes CONTROLS */
        macro_poll();   /* v24-p1: a firmware page change closes MACRO (the track keeps playing) */
        dice_poll();   /* v24-p1: a firmware page change closes DICE */
        genre_poll();   /* v24: a firmware page change closes GENRE */
        tess_poll();   /* max2: a firmware page change closes TESSERACT; the axes drive while open */
        scope_poll();   /* wf11: a firmware page change closes OSCILLOSCOPE */
        breaks_poll();   /* wf13: a firmware page change closes BREAKS */
        hooks_rotate_poll();   /* v18: a new AUTO PLAY chapter picks a random hook */
        hook_follow_poll();   /* v24: re-assert the hook's follow root after a chapter change */
        macro_chapter_poll();   /* v24-p1: a new AUTO PLAY chapter re-rolls the MACRO track */
        idle_poll(now_ms);   /* v18: 60 s no input -> VIS screensaver */
        quit_poll(now_ms);   /* v20: two-step quit confirmation expires after 5 s */
        t = mono_ns();
        if (do_render) {
            uint32_t got = native_render(abuf);
            hook_mix(abuf, got);   /* v15: the hook synth, before gain/tape like the engine audio */
            macro_mix(abuf, got);   /* v24-p1: the MACRO track, after the hooks, before gain/tape */
            breaks_mix(abuf, got);   /* wf13: the BREAKS track, after MACRO, before the FX bus */
            fx_mix(abuf, got);   /* wf12: the FX page's master-bus stutters/gestures (bypassed when off) */
            gain_apply(abuf, got);
            vis_feed(abuf, got);   /* v14: VIS waveform + spectrum */
            midi_clock_poll();   /* v19: MIDI clock out, one 0xF8 per engine tick */
            tape_slew();
            /* max2flow: into the ring, then offer it to the
             * device at once. The old code alsa_write()d here —
             * blocking, device-paced, the convicted stall. The
             * samples are unchanged; only their delivery is. */
            if (tape_active) {
                uint32_t ogot = tape_feed(abuf, got, tape_out, TAPE_OUT_FRAMES);
                if (ogot) audio_ring_push(tape_out, ogot);
                total_output_frames += ogot;
            } else {
                audio_ring_push(abuf, got);
                total_output_frames += got;
            }
            if (pcm_writer_fallback) audio_ring_drain();   /* darkos510: normally the writer thread drains */
            rendered_ms += block_ms;
            audio_watch_poll(1);   /* v39: the audio watcher */
        }
        { uint64_t d = mono_ns() - t; ph_audio_ns += d; if (d > ph_audio_max_ns) ph_audio_max_ns = d; }
        t = mono_ns(); ev_poll(); ph_input_ns += mono_ns() - t;
        pump_releases(now_ms);   /* fire scheduled button releases (R3 tap) */
        /* darkos510p: THE PRESENT IS SCHEDULED, NOT PER-TURN.
         * History: the v9 gate presented at most every 33 ms
         * while the screen was changing (100 ms when static),
         * measuring the interval in wall time. On the dArkOS
         * 5.10 card a tier-2 present COSTS ~37 ms (Ian's log
         * warp-host-00bd2628.log: present 36,940–38,145 us per
         * block in every window) — more than the interval — so
         * the interval was always already elapsed and EVERY turn
         * presented: one audio block rendered per ~39 ms turn,
         * ~130 blocks a window against a full rate of ~860, the
         * ring starved by the picture. The writer thread freed
         * the write; the present was the next pacer in line.
         * Now the audio loop is the pacer: a present may happen
         * ONLY on a non-render turn (a slow present can never
         * sit between two audio blocks — the ring's 186 ms and
         * the 500 ms frontier absorb it while the writer keeps
         * the device fed), at most once per ~16.7 ms of wall
         * (60 Hz, the panel's own rate: a flip queued more often
         * was never displayable, so the cap is uniform across
         * tiers and the tier mechanics in fb_present / fb_flip
         * are untouched), and only when the frame is dirty by
         * the SAME signals the max2flow gate established
         * (below). In steady state the loop spends most turns
         * non-rendering (frontier/ring-paced), so presents flow
         * at up to display rate whenever the render headroom
         * allows — and yield automatically when it does not. */
        {
            uint32_t w = r36s_lcd_writes;
            /* the dirty signals, unchanged since max2flow:
             * max2ours: with the pages adopted the app no longer
             * writes the LCD, so lcd_writes stops moving — a
             * firmware page on screen is itself the "changing"
             * signal (it animates at the app's redraw cadence,
             * as it did when the blits drove this check).
             * max2flow: an animating page is "changing" by its
             * OWN signal. The adoption's gate covered only the
             * firmware pages, so the DICE page presented only on
             * unrelated events while its tumble stepped on in
             * wall time — the contorted dice (DICE-TRACE §2).
             * dice_active: the die tumbles continuously, idle
             * included — dice_tick steps it every 33 ms whenever
             * the page is open. vis_active / idle_active: the
             * VIS page and the screensaver are continuous
             * animation by definition. hooks_active: the hook's
             * meter and playhead move while it sounds. The dice
             * renderer itself is untouched, as the trace
             * directed: the fix is here, in the gate.
             * darkos510p REGRESSION GUARD: the same one max2flow
             * stood up — under this scheduler a dice roll must
             * still present every tumble step. The steps land
             * every 33 ms, presents may land every ~16.7 ms, and
             * dice_active holds the frame dirty for the whole
             * roll, so every step is presentable; the present-
             * dump proof stages exactly that roll. */
            int dirty = (w != last_lcd_writes || live_dirty || fw_pages_active()
                         || dice_active || vis_active || idle_active || hooks_active);
            t = mono_ns();
            if (!do_render && dirty && now_ms - last_present_ms >= 17u) {
                fb_present();
                present_dump_hook();   /* max2flow proof: no-op unless WARP_PRESENT_DUMP is set */
                last_lcd_writes = w;
                live_dirty = 0;
                last_present_ms = now_ms;
            }
            { uint64_t d = mono_ns() - t; ph_present_ns += d; if (d > ph_present_max_ns) ph_present_max_ns = d; }
        }
        /* v10: first r measurement after 1 s wall (so tape can engage
         * quickly if the engine is ever slow), then every 5 s. r here
         * is the ENGINE ratio (block budget / render time), not the
         * loop's sim/wall — the loop is wall-paced by construction,
         * so rendered/wall is ~1.00 by design and says nothing. */
        if (wall_now - last_drift_ms >= (r_measured ? 5000u : 1000u)) {
            double avg_us = render_blocks ? (double)render_us_total / render_blocks : 0.0;
            double r_eng = avg_us > 0.0 ? 5805.0 / avg_us : 0.0;
            if (r_eng > 0.0) {
                measured_r = r_eng;
                tempo_update(r_eng);
            }
            logmsg("drift: wall %llu ms, rendered %.0f ms (%.2fx), block render avg %.0f us peak %.0f us (budget 5805 us), engine %.2fx realtime, xruns %u\n",
                   (unsigned long long)wall_now, rendered_ms,
                   wall_now ? rendered_ms / (double)wall_now : 0.0,
                   avg_us, (double)render_us_peak, r_eng, alsa_xruns);
            logmsg("tempo: mode %s, r=%.2f (window), ratio %.2f, xruns %u\n",
                   tape_active ? "tape" : "full", measured_r, tape_ratio, alsa_xruns);
            /* max2diag: the window maxima of the flip, the logger
             * and the audio write — taken (and reset) every window,
             * printed on the phase line below (hang diagnosis §3).
             * Averages cannot convict a 1 s spike; maxima can. */
            uint64_t mx_pan = fb_pan_max_ns, mx_vsync = fb_vsync_max_ns;
            uint64_t mx_logsync = logsync_max_ns, mx_write = alsa_write_max_ns;
            uint64_t mx_prep = alsa_prepare_max_ns;   /* darkos510: prepare, timed alone (diagnosis §8) */
            int mx_tier = fb_tier;
            /* max2flow: the ring's window — its high-water mark
             * (reset with the window) and the run's starve/drop
             * totals, so the decoupled delivery is as visible in
             * the log as the write it replaced. */
            uint32_t mx_ring = aring_high_frames;
            uint32_t mx_starve = atomic_load_explicit(&aring_starve, memory_order_relaxed);
            aring_high_frames = atomic_load_explicit(&aring_level_frames, memory_order_relaxed);
            fb_pan_max_ns = fb_vsync_max_ns = logsync_max_ns = alsa_write_max_ns = 0;
            alsa_prepare_max_ns = 0;   /* darkos510 */
            if (render_blocks)
                logmsg("phase: tick %.0f us, frame %.0f us, audio %.0f us, input %.0f us, present %.0f us per block (window %u blocks) | max ms: frame %.2f, audio %.2f, present %.2f, pan %.2f, vsync %.2f (tier %d), logsync %.2f, write %.2f, prep %.2f, ring %.1f ms max, starve %u, dropped %u\n",
                       ph_tick_ns / 1000.0 / render_blocks,
                       ph_frame_ns / 1000.0 / render_blocks,
                       ph_audio_ns / 1000.0 / render_blocks,
                       ph_input_ns / 1000.0 / render_blocks,
                       ph_present_ns / 1000.0 / render_blocks,
                       render_blocks,
                       (double)ph_frame_max_ns / 1e6, (double)ph_audio_max_ns / 1e6,
                       (double)ph_present_max_ns / 1e6,
                       (double)mx_pan / 1e6, (double)mx_vsync / 1e6, mx_tier,
                       (double)mx_logsync / 1e6, (double)mx_write / 1e6,
                       (double)mx_prep / 1e6,
                       (double)mx_ring * 1000.0 / 44100.0, mx_starve, aring_dropped);
            logmsg("gain: peak %.3f, rms %.4f, clips %llu (cumulative)\n",
                   gain_peak,
                   gain_frames ? sqrt(gain_sum_sq / ((double)gain_frames * 2.0)) : 0.0,
                   (unsigned long long)gain_clips);
            logmsg("cpu: plat_cpu_pct %u%%\n", plat_cpu_pct());
            ph_win_sim_ms = (uint32_t)(wall_now - last_drift_wall);
            last_drift_ms = (uint32_t)wall_now;
            last_drift_wall = wall_now;
            render_us_total = 0;
            render_us_peak = 0;
            render_blocks = 0;
            ph_tick_ns = ph_frame_ns = ph_audio_ns = ph_input_ns = ph_present_ns = 0;
            ph_frame_max_ns = ph_audio_max_ns = ph_present_max_ns = 0;   /* max2diag */
            r_measured = 1;
        }
    }
    /* v6: say HOW it quit — START+SELECT, ESC, SIGTERM/SIGINT, or
     * unknown. */
    const char *cause = quit_cause;
    if (!cause) {
        if (quit_sig == SIGINT) cause = "SIGINT";
        else if (quit_sig == SIGTERM) cause = "SIGTERM";
        else if (quit_sig) cause = "signal";
        else cause = "?";
    }
    logmsg("quitting after %llu ms wall, %.0f ms rendered, %llu audio frames (%llu output), %u xruns, tempo %s r=%.2f ratio %.2f, gain %.2fx peak %.3f clips %llu (%s)\n",
           (unsigned long long)(mono_ms() - t0), rendered_ms,
           (unsigned long long)total_audio_frames,
           (unsigned long long)total_output_frames, alsa_xruns,
           tape_active ? "tape" : "full", measured_r, tape_ratio,
           audio_gain, gain_peak, (unsigned long long)gain_clips, cause);
    midi_clock_close();   /* v19: stop the clock, flush the file */
    app_panic();
    sleep_restore();   /* v18: give the device its sleep back */
    /* darkos510: the writer is signalled and JOINED before the
     * device is closed — it can never be inside a device call
     * when the close lands, and no thread outlives the process. */
    pcm_writer_stop();
    if (pcm_fd >= 0) close(pcm_fd);
    if (libpcm) { snd_pcm_close(libpcm); libpcm = NULL; }
    fb_close();
    if (g_logf) fclose(g_logf);
    free(abuf);
    return 0;
}
