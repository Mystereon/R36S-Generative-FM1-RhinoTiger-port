/* ------------------------------------------------------------- main (v14) --- */
/* v14: no module file. Prime 250 ms of audio, then the loop. The loop
 * is wall-paced: each iteration renders one 256-frame block, and
 * rendering never runs more than 500 ms ahead of the wall clock (the
 * ALSA buffer is a jitter cushion, not the clock). If the engine ever
 * renders slower than realtime, the buffer drains and xruns appear —
 * the drift log shows it (block render us vs the 5805 us budget). */
#define PRIME_MS 250u
static uint32_t audio_prime(int16_t *abuf)
{
    if (alsa_backend == 0) return 0;
    double ms = 0.0;
    while (ms < (double)PRIME_MS) {
        uint32_t got = native_render(abuf);
        gain_apply(abuf, got);
        alsa_write(abuf, got);
        total_output_frames += got;
        ms += (double)got * 1000.0 / 44100.0;
        pump_releases((uint32_t)ms);
    }
    logmsg("audio: primed %u ms (%llu frames)\n", PRIME_MS,
           (unsigned long long)total_audio_frames);
    return PRIME_MS;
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

int main(int argc, char **argv)
{
    const char *wav_path = "out.wav", *ppm_path = "out.ppm";
    const char *audio_dev = NULL, *fb_dev = "/dev/fb0";   /* NULL audio = scan /dev/snd */
    const char *log_path = NULL;
    int headless = 0, no_log = 0, test_segfault = 0;
    int no_audio = 0;                /* v12: --no-audio: skip alsa_open entirely (bisect) */
    int master_arg = -1;             /* --master override, -1 = default */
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
        else if (!strcmp(argv[i], "--master") && i + 1 < argc) {
            master_arg = atoi(argv[++i]);
            if (master_arg < 0 || master_arg > 4096) {
                fprintf(stderr, "--master must be 0..4096\n"); return 2;
            }
        }
        else if (!strcmp(argv[i], "--help")) {
            printf("usage: %s [--headless SECONDS] [--wav F] [--ppm F] [--audio DEV] [--fb DEV] [--log F] [--no-log] [--safe-video] [--no-audio] [--test-segfault] [--gain G] [--tempo full|tape|auto] [--master V]\n", argv[0]);
            printf("v21 WARP native: no .rfm1 module file (the engine is compiled in).\n");
            fflush(stdout);
            return 0;
        } else if (argv[i][0] != '-') {
            fprintf(stderr, "v21 WARP native: no module file — just run %s (a .rfm1 is not used anymore)\n", argv[0]);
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
     * off until the user picks one on the HOOKS page. */
    logmsg("warp: splash on (Indy's WARP logo, 640x480) while the logo is up\n");
    logmsg("hook: HOOKS page off (GLOBAL -> VIS -> HOOKS); D-pad U/D selects from 24 hooks, full speed\n");
    if (headless) plat_set_virt_clock(1, 0);
    snprintf(store_dir, sizeof store_dir, "%s", dirbuf);
    if (!log_path && !no_log) {
        char lp[600];
        snprintf(lp, sizeof lp, "%s/rhinotiger-host.log", dirbuf);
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
    logmsg("WARP host v21 native starting, pid %d\n", (int)getpid());
    fprintf(stderr, "WARP host v21 native starting, pid %d\n", (int)getpid());
    fflush(stderr);
    /* v18: keep the device awake while the port runs (consoleblank +
     * autosleep off), restored on clean exit. */
    sleep_inhibit();
    migrate_v9_flash();
    app_init();
    app_splash();
    app_ui_init();
    /* v13: panel master default 4096 (full — the FM-1's MASTER at max).
     * v9 used 768/1023 + 2.0x software gain; native at full master is
     * about as loud without the gain stage (gain now defaults 1.0x).
     * --master overrides (0..4096). */
    panel_master(master_arg >= 0 ? master_arg : 4096);
    logmsg("panel ready: master %d, world %d %s\n", panel_master_get(),
           ps_world_now(), ps_world_name(ps_world_now()));
logmsg("v21: gain %.2fx, tempo %s, master %d, native (no wasm)\n", audio_gain,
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
    logmsg("calib: CALIB page is one SELECT right past HOOKS (GLOBAL -> VIS -> HOOKS -> CALIB)\n");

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
            hooks_poll();   /* v15: a firmware page change closes HOOKS (and stops the hook) */
            calib_poll();   /* v19: a firmware page change closes CALIB */
            hooks_rotate_poll();   /* v18: a new AUTO PLAY chapter picks a random hook */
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
                logmsg("tempo: t=%us bpm=%d world=%d %s autoplay=%d chapter=%d hook=%s\n",
                       now / 1000, ps_bpm(), ps_world_now(), ps_world_name(ps_world_now()), au_on, chap, hook_name(hook_sel));
            }
            now++;
            while (audio_due <= (double)now) {
                uint32_t got = native_render(abuf);
                hook_mix(abuf, got);   /* v15: the hook synth, before gain/tape like the engine audio */
                gain_apply(abuf, got);
                vis_feed(abuf, got);   /* v14: VIS waveform + spectrum */
                midi_clock_poll();   /* v19: MIDI clock out, one 0xF8 per engine tick */
                wav_write(abuf, got);
                audio_due += (double)APP_BLOCK * 1000.0 / 44100.0;
            }
        }
        wav_close();
        ppm_write(ppm_path);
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
    evdev_open();
    logmsg("input: evdev_open done, %d device(s)\n", ev_n);
    uint32_t prime_ms = audio_prime(abuf);
    uint64_t t0 = mono_ms();
    double rendered_ms = (double)prime_ms;
    uint64_t last_drift_wall = 0;
    uint32_t last_drift_ms = 0;
    uint32_t last_frame_ms = 0, last_screen_ms = 0;
    uint32_t last_lcd_writes = 0;
    uint64_t last_beat_ms = 0;   /* v12: heartbeat (see loop) */
    int r_measured = 0;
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
        /* pace: never render more than 500 ms ahead of the wall clock.
         * Without this the loop would spin rendering as fast as it can
         * while the ALSA buffer has room (and spin forever if silent).
         * The sleep is the tick phase in the log below. */
        if (rendered_ms - (double)wall_now > 500.0) {
            uint64_t t = mono_ns();
            struct timespec ts = { 0, 5 * 1000 * 1000 };
            nanosleep(&ts, NULL);
            ph_tick_ns += mono_ns() - t;
            ev_poll();
            continue;
        }
        uint64_t t;
        t = mono_ns();
        if (now_ms - last_frame_ms >= 16) { last_frame_ms = now_ms; app_frame(); }
        else app_input_only();
        plat_buttons_sync();   /* v18: apply the true button state now input() has sampled it */
        ph_frame_ns += mono_ns() - t;
        maybe_autoplay_default();
        vis_poll();   /* v14: a firmware page change closes VIS */
        hooks_poll();   /* v15: a firmware page change closes HOOKS (and stops the hook) */
        calib_poll();   /* v19: a firmware page change closes CALIB */
        hooks_rotate_poll();   /* v18: a new AUTO PLAY chapter picks a random hook */
        idle_poll(now_ms);   /* v18: 60 s no input -> VIS screensaver */
        quit_poll(now_ms);   /* v20: two-step quit confirmation expires after 5 s */
        t = mono_ns();
        {
            uint32_t got = native_render(abuf);
            hook_mix(abuf, got);   /* v15: the hook synth, before gain/tape like the engine audio */
            gain_apply(abuf, got);
            vis_feed(abuf, got);   /* v14: VIS waveform + spectrum */
            midi_clock_poll();   /* v19: MIDI clock out, one 0xF8 per engine tick */
            tape_slew();
            if (tape_active) {
                uint32_t ogot = tape_feed(abuf, got, tape_out, TAPE_OUT_FRAMES);
                if (ogot) alsa_write(tape_out, ogot);
                total_output_frames += ogot;
            } else {
                alsa_write(abuf, got);
                total_output_frames += got;
            }
            rendered_ms += block_ms;
        }
        ph_audio_ns += mono_ns() - t;
        t = mono_ns(); ev_poll(); ph_input_ns += mono_ns() - t;
        pump_releases(now_ms);   /* fire scheduled button releases (R3 tap) */
        /* v9: present at most every 33 ms while the screen is
         * changing, every 100 ms when static (the check itself is one
         * read; the saving is the present work). */
        {
            uint32_t w = r36s_lcd_writes;
            int changing = (w != last_lcd_writes || live_dirty);
            uint32_t interval = changing ? 33 : 100;
            t = mono_ns();
            if (now_ms - last_screen_ms >= interval) {
                if (changing) {
                    fb_present();
                    last_lcd_writes = w;
                    live_dirty = 0;
                }
                last_screen_ms = now_ms;
            }
            ph_present_ns += mono_ns() - t;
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
            if (render_blocks)
                logmsg("phase: tick %.0f us, frame %.0f us, audio %.0f us, input %.0f us, present %.0f us per block (window %u blocks)\n",
                       ph_tick_ns / 1000.0 / render_blocks,
                       ph_frame_ns / 1000.0 / render_blocks,
                       ph_audio_ns / 1000.0 / render_blocks,
                       ph_input_ns / 1000.0 / render_blocks,
                       ph_present_ns / 1000.0 / render_blocks,
                       render_blocks);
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
    if (pcm_fd >= 0) close(pcm_fd);
    if (libpcm) { snd_pcm_close(libpcm); libpcm = NULL; }
    fb_close();
    if (g_logf) fclose(g_logf);
    free(abuf);
    return 0;
}
