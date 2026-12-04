# rhinotiger-host v21 — harness + native engine source

`host.c` is the whole harness, assembled from the parts by
`assemble_host.py` — **never edit `host.c` directly**; edit a part
file and re-run the assembler (the v10-only edits to the spliced v9
code live in the assembler as `rep()` calls, so `host.c` is
reproducible). `build.sh` builds it:

```
./build.sh          # native x86_64  -> build/host-x86_64
./build.sh arm64    # aarch64, DYNAMIC (links libasound.so.2) -> build/host-aarch64
./build.sh test     # 528 regression tests -> build/test_evdev
```

Needs only a C compiler + libasound (native) or the bundled
`asound-arm64/` (cross). The font header is bundled
(`generated/felucca_font.h`); if it is missing, `build.sh`
regenerates it with `rt/base/tools/gen_font.py` (needs python3 +
Pillow) from the Barlow fonts in `rt/base/assets/fonts/`. The
WARP splash header (`generated/warp_splash.h`) is bundled the
same way; if it is missing, `build.sh` regenerates it with
`tools/gen_splash.py` from `warp-logo-indy-640x480.png`.

## v21 (2026-12-04) — the button-reading fix (GO-Super mapping)

One change on top of v20. Same engine, same hooks, same AUTO PLAY,
same 26 VIS modes, same CALIB page, same two-step quit, same play
indicator — the music itself is unchanged.

The device log showed the fault: the R36S's gamepad ("GO-Super
Gamepad", /dev/input/event2) sends its system buttons as
BTN_TRIGGER_HAPPY codes, not the standard codes, and the host's
`ev_key` handler did not map them — so START/SELECT/FN/L3/R3 were
logged as `input: unmapped EV_KEY code 0x2c0..0x2c4` and dropped.
The mapping (`assemble_host.py` v21 reps + `part_calib.c`):

- 0x2c0 (704, BTN_TRIGGER_HAPPY1) → SELECT → B_SAVE + quit bit 1
  (same action as BTN_SELECT 0x13a).
- 0x2c1 (705, BTN_TRIGGER_HAPPY2) → START → B_PLAY + quit bit 0
  (same action as BTN_START 0x13b).
- 0x2c2 (706, BTN_TRIGGER_HAPPY3) → L3 → GRID/MACRO toggle (same
  action as BTN_THUMBL).
- 0x2c3 (707, BTN_TRIGGER_HAPPY4) → R3 → ECHO page jump (same
  action as BTN_THUMBR).
- 0x2c4 (708, BTN_TRIGGER_HAPPY5) → FN/MENU → B_GLO (same action
  as BTN_MODE).

Both the press and the release go through the same path
(`panel_press`/`panel_release`, the `held_buttons` quit bits). The
standard codes stay mapped alongside, so the port still works on a
device that sends them. The quit-confirm cancel check now exempts
0x2c0/0x2c1 as well as BTN_START/BTN_SELECT (a lone GO-Super START
or SELECT while armed is part of the dual-press dance, not a
cancel); 0x2c4 still cancels. The CALIB name table gained all five
codes (START/SELECT/L3/R3/MENU). The `ev_classify` gamepad check
gained the five TRIGGER_HAPPY bits (belt and braces — the device
also sends standard codes so it already classified). New script
actions `gstart`/`gselect`/`gmenu`/`gl3`/`gr3` (kinds 18/19 with
the HAPPY codes, press + release 100 ms later) drive the real
`ev_key` path for the headless proof; the existing `start`/`select`
actions (BTN_START/BTN_SELECT) are kept.

Confidence: START/SELECT/FN are high (FN confirmed on the device;
START/SELECT from pocket-clawd + GrainBrick/SDL ordering agreeing,
anchored by FN=708). L3/R3 (0x2c2/0x2c3) are medium — the same
ordering (SDL leftstick:b14/rightstick:b15) plus both codes
appearing in the device log alongside stick deflections — and are
the assignment to confirm on the device.

## v20 (2026-12-03) — two-step quit, play/pause indicator

Two changes on top of v19. Same engine, same hooks, same AUTO PLAY,
same 26 VIS modes, same CALIB page — the music itself is unchanged.

- **Two-step quit** (`assemble_host.py` v20 reps + `part_main.c`).
  Holding START+SELECT together no longer quits at once: the first
  dual press arms a confirmation (`quit_confirm_armed`,
  `quit_confirm_until = now_ms + QUIT_CONFIRM_MS`, 5000 ms) and
  `quit_confirm_draw()` puts a centred red-bordered box on top of
  whatever page is showing ("PRESS START+SELECT AGAIN TO QUIT").
  A second dual press inside the window quits cleanly with the same
  cause (`START+SELECT`) and the same clean exit (consoleblank /
  autosleep, CPU governor, DRM all restored, cause logged). Any other
  input, or the window expiring, cancels it and returns to normal
  play: `quit_cancel()` restores the play state (and AUTO PLAY) from
  before the first dual press, so arming the confirmation by accident
  never leaves the music stopped — the restore presses B_PLAY only
  if `ps_playing()` changed, then restarts AUTO PLAY if it was on
  at arm time (play first, then AUTO PLAY: the B_PLAY press only
  touches AUTO PLAY while playing). Cancel triggers: any press of a
  non-START/SELECT key in `ev_key` (a lone START or SELECT is part
  of the dual-press dance, not a cancel), any real stick deflection
  in `ev_abs` (state != 0), and `quit_poll(now_ms)` next to
  `idle_poll` in both main loops (headless + interactive). From the
  idle screensaver the first dual press just wakes it (swallowed, as
  the existing idle rule says), then the normal two-step applies.
  ESC quit unchanged. `render_frame` was restructured from early
  returns to an if/else-if chain so `quit_confirm_draw()` runs on
  top of every page (splash, VIS, HOOKS, CALIB, firmware). Help text:
  "START+SEL QUIT" -> "START+SEL 2x QUIT" (live panel + CALIB
  footer). Script actions `start` / `select` (kinds 18/19 — an evdev
  press, release 100 ms later) drive the real evdev path for the
  headless quit proof.
- **Play/pause indicator** (`assemble_host.py` v20 reps +
  `part_vis.c` / `part_hooks.c` / `part_calib.c`). Shared helpers
  `ftri` (filled right-pointing triangle) and `fdisc` (filled disc)
  plus `play_ind_draw(x, y, sc)`: a green triangle + "PLAYING" in
  `C_LATCH` green while the engine plays, a red circle + "STOPPED"
  in `0xF800` red while it rests. The state is the engine's own
  `ps_playing()`. Drawn in all four info blocks so it is visible on
  every page: live panel at (486, 420, sc=2) (above the battery),
  VIS and HOOKS on the BPM line at y=372 after the battery (x
  computed dynamically), CALIB at (8, 432, sc=1) above the footer.
  The toggle input is still START itself, once the button-reading
  fix lands (part 3, below).
- **The button-reading fix is NOT in v20.** It waits for the CALIB
  log from the device (what codes START and SELECT actually emit).
  Nothing was guessed: the quit and the indicator both depend on
  the buttons being read, so on the device they only work once part
  3 lands.

## v19 (2026-12-03) — 13 more VIS modes, CALIB page, stick remap, global tempo, MIDI clock

Five changes on top of v18. Same engine, same hooks, same AUTO PLAY
— the music itself is unchanged.

- **13 more VIS modes — 26 in all** (`part_vis.c`, now 2,797
  lines). SYNTHWAVE, RADAR, INVADERS, MAZE, VECTCUBE, HELIX, VORTEX,
  LISSAJOUS, WARP, WAVEFORM, MILKDROP, MATRIX, CONWAY. A cycles all
  26 (`VIS_NMODES` 26); the plasma-ball rendering (additive, edges
  merge) is used for the four LED-cube modes. `vis_polyfill` was
  added with the modes.
- **CALIB page** (`part_calib.c`). One SELECT right past HOOKS
  (GLOBAL -> VIS -> HOOKS -> CALIB). Shows key name + evdev code +
  PRESS/RELEASE and axis name + raw value + min/max/centre, all
  fsync-logged; A clears; a firmware page change closes it. Script
  action `calib` (kind 17).
- **Stick remap** (the 19:47 refinement). The left stick is
  page-dependent: ECHO/GRID moves the cursor (MACRO punches);
  LINE_SEQ steps the line's STYLE (AUTO/SPARSE/RIFF) via the ALGO
  encoder; everywhere else it punches UP=STAIRS, DOWN=REVERSE,
  LEFT=TAPE, RIGHT=RISER (sources 4-7, quick flick latches, hold
  momentary). Right stick Y drives the selected knob's level.
- **Global tempo 50-250 BPM, default 136** (replaces the v13 pin:
  `src/patches/tempo-global.patch` — P_TEMPO -86..+114, `au.base`
  clamped 50-250, chapters inherit `au.base`). Control is the
  GROOVE page's TEMPO knob.
- **USB MIDI clock — investigated, verdict: NOT feasible from the
  port alone on stock KNULLI** (no F_MIDI/g_midi/snd-usb-audio in
  the 4.4 BSP config — the verdict rests on a proxy config; the
  launcher now greps `/proc/config.gz` into launch.log so the
  device's own config settles it). Implemented anyway: clock engine
  driven by the beat tick (24 ppq, 0xFA start / 0xFC stop) with
  pluggable output — rawmidi if a device appears, else
  `midi-clock.bin` (1 MB cap).

## v18 (2026-12-03) — dark-red border, hook rotation, lush hooks, keep-awake, battery, idle screensaver, stick + START fixes

Eight changes on top of v17. Same engine, same 136 BPM, same 13 VIS
modes, same 24 hooks at full speed.

- **Dark-red VIS border** (`part_vis.c` only). The beat-pulse frame
  border was KICK's magenta (`r36s_vis_part_col(0, 255)`); it is now
  `VIS_BEAT_BORDER_COL` = `0x8000` (RGB565 half-brightness red:
  R=16/31, G=0, B=0 — reads clearly as dark red on black and every
  mode picture; `dim565()` takes the faintest step to `0x4000`).
  The 3-step pulse (4 px / 2 px / 1 px dimmed) and the u*u envelope
  are unchanged. Border only — the mode-name colour, VECTOR's
  magenta Lissajous lines, the world rainbow and all other part hues
  are untouched.
- **Hook rotation** (`part_hooks.c` + a `hooks_rotate_poll()` next
  to `hooks_poll()` in both main loops). When AUTO PLAY is running
  and the engine moves to a new chapter (`au.cur` via
  `r36s_expect("chapter", &chap)`), the host picks a random hook
  from the 24 (OFF never in the pool — every chapter gets a hook),
  never the same twice in a row (xorshift32 RNG seeded from wall
  time + pid + chapter count, so the order varies between runs).
  **ROTATE toggle on the HOOKS page, default ON** (A toggles it —
  the VIS precedent: A on a host page does its page action and plays
  no note). ROTATE OFF is manual selection exactly as in v17; AUTO
  PLAY off means rotation does nothing. A manual pick while ROTATE
  is on plays until the next chapter change. The HOOKS page shows
  the ROTATE state ("ROTATE ON/OFF" at y 352, green when on, dim
  when off) and whether the current hook was picked by rotation.
  Rotation only acts while the HOOKS page is open; leaving the page
  re-arms it (`hooks_last_chapter = -1`), so re-entering with ROTATE
  on and nothing selected picks a hook for the current chapter.
  Script action `rotate:on/off/toggle` (kind 16) for testing; script
  `hook:NAME` and `hooks_cycle_enc` (D-pad manual pick) clear
  `hooks_rotate_auto`. `hook_select()` switches cleanly at the
  boundary (old voices released, phaser reset).
- **Lush, dreamy hook voice** (`part_hooks.c` only). The hook synth
  was a sine + 0.4x 2nd harmonic, 8 ms attack, decay to 0.65
  sustain, 120 ms release, level 0.18 — a rave stab that sat too
  loud. Now: **3 detuned oscillators per voice** (centre sine at
  full level + two layers ±7 cents at 0.35 each); **near-pure
  fundamental** (2nd harmonic 0.08, fading in with the envelope);
  **slow 60 ms attack** (`HOOK_ATK_SAMPS` 2646); **no decay to
  sustain** (holds at 1.0 — `HOOK_SUSTAIN` removed); **long 600 ms
  release** (`HOOK_REL_SAMPS` 26460); **subtle 5 Hz vibrato** (±5
  cents, `HOOK_VIB_DEPTH` 0.003); **4-stage all-pass phaser on the
  hook bus only** (LFO 0.15 Hz sweeping the coefficient 0.25–0.75,
  feedback 0.25, 50/50 wet/dry — a few multiplies per sample).
  Phaser state resets in `hook_select()`. No reverb (too expensive);
  the short feedback echo was left out (the phaser + release already
  achieve it). **Mix level `HOOK_VOICE_LEVEL` 0.07** (was 0.18).
  Hook notes, timing and the full-speed mapping are unchanged; the
  engine is never passed through the phaser.
- **Keep-awake** (`part_platform.c`: `sleep_inhibit()` /
  `sleep_restore()`, called from `part_main.c`). At startup, save and
  disable the two kernel mechanisms a port can control — write 0 to
  `/sys/module/kernel/parameters/consoleblank` and "off" to
  `/sys/power/autosleep` — and restore both on clean exit
  (START+SELECT quit and SIGTERM). All best-effort with log lines.
  A crash or SIGKILL cannot restore. The device test is what
  confirms it (qemu has no real power management; the qemu runs
  log "consoleblank not present" / "autosleep not present" — the VM
  kernel genuinely lacks those nodes, verified with `ls`).
- **Battery monitor** (`part_platform.c`: `battery_read_at(root, …)`
  — the root is a parameter so the unit test can point it at a fake
  tree — plus a cached `battery_poll()` refreshing every 5 s of
  `now_ms`, and `battery_text()`). Reads `/sys/class/power_supply/`
  (the node whose `type` is "Battery"; `capacity` %, `status`,
  `voltage_now`), drawn as `BAT 78%` (plus ` CHG` / ` FULL`) in the
  info block — right of the BPM on VIS and HOOKS, and at (486, 440)
  in the live panel on firmware pages. Absence is handled gracefully
  (no battery node → shows nothing, no crash, no on-screen error).
  The device test is what confirms it.
- **Idle screensaver** (new part file `part_idle.c`,
  `IDLE_TIMEOUT_MS` 60000, `IDLE_CYCLE_MS` 30000;
  `idle_enter`/`idle_exit`/`idle_poll`/`idle_on_input`, spliced
  after `part_hooks.c` in `assemble_host.py`). **60 s with no input**
  jumps to the VIS page and **auto-cycles the visualisation mode
  every 30 s** (all 13 modes, wrapping). **Any input exits idle**
  and returns to the page the user was on (restoring previous
  page/mode); while idle-cycling, **A still cycles manually** (and
  resets the 30 s cycle timer). The idle timer resets on any input.
  Hooked into `ev_key`/`ev_abs` (evdev path) and `script_apply`
  (script path) via reps; `idle_poll(now_ms)` is called next to
  `vis_poll()`/`hooks_poll()` in both main loops. The firmware page
  is never changed by idle — idle only switches the host overlay to
  VIS — so restoring is just restoring host overlay state
  (`vis_active`/`hooks_active`/`vis_mode`/`hook_sel`); if the user
  was on HOOKS with a hook playing, the hook is stopped when idle
  fires and resumed on exit. The waking input is swallowed; the
  next input acts normally. Idle cycling does not interfere with
  hook rotation or AUTO PLAY. Note for proofs: a long headless run
  must send periodic script input (e.g. `enc:select:0` every ~20 s)
  to keep the idle timer reset, otherwise idle fires at 60 s of
  rendered time, jumps to VIS and stops the hook.
- **Thumbstick fix** (`assemble_host.py` reps in the v9 evdev
  splice). The stick handler assumed a signed −32768..32767 range
  and waited for a deflection past **±20000** (~61% deadzone). The
  R36S sticks are ADC-based and report **0..4095 (centre ~2047)**
  (or 0..1023), never negative and never above 4095, so `state` was
  always 0 and the sticks looked dead. Now: each axis's range is
  read with **EVIOCGABS** (min/max/flat/fuzz) at open time, per
  device, stored in `ev_abs_min/max/flat/have[MAX_EVDEV][4]`
  (axes 0/1 = left X/Y, 2/3 = right X/Y), and the value is
  **normalised** to −1..1 around the axis centre ((min+max)/2);
  deadzone **~0.3** of full deflection, or the hardware `flat` if
  larger (`flat/half`). **Log the axis ranges at startup** (per
  device, per axis) so the device log proves what the sticks
  report. **Defensive mapping:** ABS_Z → axis 2 and ABS_RZ → axis
  3 (some ADC layouts use Z/RZ for the right stick instead of
  RX/RY). Without a range the handler falls back to −32768..32767.
  Stick semantics are unchanged (GRID cursor / MACRO knob / K2 /
  K3/K4, transition-only firing). The EVIOCGABS query order is X,
  Y, Z, RZ, RX, RY so the standard RX/RY win if a device reports
  both.
- **START (PLAY) fix** (`part_platform.c` + `unity_r36s.c` +
  `r36s.h` + `part_main.c` + an `assemble_host.py` rep). Two fixes
  for "PLAY doesn't work from the START button — I can't stop the
  music". **Proved first** (headless scripted test on v17, AUTO PLAY
  on, PLAY pressed at 10 s): the music stopped and stayed stopped
  (WAV rms 0.20 → 0.005 → 0.000) — AUTO PLAY re-staged the set (the
  world changed to CHROME SWARM) but did **not** restart playback,
  so the AUTO PLAY-restart hypothesis is wrong. The real cause is a
  **lost tap**: the firmware only sees a button if `input()`
  samples it while held, and the interactive loop skips `input()`
  while the renderer runs ahead and catches up (the sleep branch) —
  a press+release inside that window was invisible. **Fix 1 — the
  latch:** `panel_release_button()` no longer clears `buttons_held`
  immediately; it clears `buttons_want` (the true state) and
  `buttons_held` stays set until the next `input()` sample, then
  `plat_buttons_sync()` (called after every `app_frame` /
  `app_input_only` in both main loops, and after the early frame)
  copies the true state in — so the firmware always sees the
  down-edge. **Fix 2 — AUTO PLAY off on stop:** `panel_press_button
  (B_PLAY)` turns AUTO PLAY off (`r36s_autoplay_stop()` →
  `au_stop(1)`, the firmware's own K1-off-while-playing) when the
  music is playing, so the music stays stopped; starting the music
  leaves AUTO PLAY alone. `maybe_autoplay_default()` already
  respects a manual off ("turned off by hand"), so AUTO PLAY does
  not re-enable itself. **Defensive:** KEY_PLAYPAUSE / KEY_PLAY also
  map to B_PLAY (some handheld key maps emit a media key for START).
  The START+SELECT quit and the R3/L3 handling are untouched (the
  quit uses the separate evdev-level `held_buttons`, not
  `buttons_held`).

Proof: **401/401 unit tests** (389 + 12 new PLAY tests: the latch,
AUTO PLAY off on stop, KEY_PLAYPAUSE/KEY_PLAY); headless 5 s =
**220,672 frames, peak 0.655, rms 0.1557 — identical to v13–v17**;
engine-only render **bit-identical to v17** (max diff 0.0);
hook levels FLIM −9.0 dB / THUNDERSTRUCK −9.4 dB vs the engine peak
(v17: −2.0 dB / −4.9 dB); drift SPECTRUM r 2.06, GOOM r 2.04, FLIM
r 2.09, 0 xruns, bpm 136; idle proof (60 s → VIS, +30 s auto-cycle
to SCOPE, input at 100 s → back to MAIN, 0 xruns); PPMs viewed
(dark-red border on-beat at RGB 131,0,0, GOOM unchanged, HOOKS page
with ROTATE ON and FLIM looping); rotation proof in
`v18proof/rotation18.log` (long headless qemu run, 1250 s rendered).

## v17 (2026-12-03) — GOOM mode, full-speed hooks, 22 Gen X hooks

Three changes on top of v16, and the v15 half-time mistake is fixed.

- **GOOM mode** (`part_vis.c` + `goom/` + `goom-shim/`, no assembler
  `rep()` changes: the mode list, the cycle and the render switch all
  live in `part_vis.c`). The real Goom 2k4 visualiser, vendored from
  GStreamer `gst-plugins-good` 1.24.10 (`src/goom/`, 16 C files +
  20 headers, verbatim, LGPL-2.0-or-later, `COPYING` kept) with two
  shim headers (`src/goom-shim/`: `glib.h`, `gst/gst.h`) standing in
  for glib/gst — see `goom-prep/README.md` for the full integration
  notes. `goom_init(320, 240)` lazily on the first GOOM present,
  kept for the session; one `goom_update(info, data, 0, 30.0f)` per
  VIS frame at 30 fps (forceMode 0 = auto — Goom changes its own
  zoom-filter modes on its beat events, the authentic behaviour);
  the feed is the latest 512 stereo samples from the PCM rings;
  the 32-bit BGRA output is converted to RGB565 and upscaled 2x
  into the whole frame (the PLASMA pattern), with solid HUD strips
  behind the title row and info block. Goom makes its own colours
  — the picture is Goom's, the chrome stays ours. Cost ~5-6 ms per
  30 fps frame under qemu (present ~1.1 ms/block); a drop-frame
  rule skips one Goom update after an update over 20 ms, so a
  state-switch spike cannot starve the engine. **One bug found
  while proving this:** the title row was drawn before the mode
  picture, and Goom's full-frame picture + HUD strips erased it —
  the title row is now drawn after the mode picture (a no-op for
  the other twelve modes, whose pictures never touch y < 26).
- **Hooks at full speed** (`part_hooks.c` only). Device testing of
  v15 showed the half-speed hooks sounded awful while the
  full-speed ones sounded right. The half-time mapping is gone: hook ticks map 1:1 onto the
  engine's 136 BPM grid (one engine beat = 480 hook-ticks, the
  8-bar hook spans 8 engine bars). This applies to FLIM and
  HELIOSPHAN too, not just the new hooks. The 60 s FLIM loop proof
  now shows loop 1 bars 2–8, then loop 2 bars 1–8, loop 3, loop 4
  (31 bar lines in 60 s — a loop every 14.1 s, not 28.2 s).
  Clipped samples in the 60 s run: 24 in 5.3M (v15: 10) — still
  inaudible; the hook's note density doubled, so peaks coincide
  more often.
- **22 Gen X hooks** (`hooks/` + `part_hooks.c` only — one row each
  in `hook_defs[]`, which now carries an artist per hook). From
  `hooks-genx/`: Muse Assassin, Supremacy, Uprising, Supermassive
  Black Hole; The Cure Close To Me, Friday I'm In Love; Deadmau5
  Alone With You, Everything You Are, Strobe; Mogwai Summer, Two
  Rights; Aphex Twin Avril 14th (transcribed from the score);
  Smashing Pumpkins 1979, Tonight Tonight; System of a Down Chop
  Suey!, Toxicity; Rage Against the Machine Killing in the Name,
  Bulls on Parade; The Cult She Sells Sanctuary, Fire Woman; AC/DC
  Back in Black, Thunderstruck. 1,888 events; every file passes
  `hooklib.py check`. 24 hooks in total with FLIM + HELIOSPHAN.
  **The HOOKS page is now a scrollable list** (25 rows: OFF + 24):
  8 rows visible, the window follows the selection, a "ROWS a-b
  OF 25" readout plus ^/v markers show where the window sits, and
  the selected hook's artist shows in the status line. D-pad U/D
  cycles through all 24 and wraps; the loop behaviour is unchanged.
  Two latent bugs fixed while adding the table: `hook_pitched_count`
  had a hardcoded `{ -1, -1, -1 }` cache initializer that would have
  read "already computed, zero pitched" for every hook past the
  third (now initialised lazily for all HOOK_N rows).

Proof: **333/333 unit tests** (238 v16 + 95 new: the 13-mode cycle
+ wrap + names, GOOM renders distinctly + animates + title survives,
A cycles WAVE→GOOM→SPECTRUM, full-speed tick mapping (480/beat),
FLIM second chord at block 152 and loop wrap at 2432 blocks, all 24
hooks load and sound within a loop, D-pad cycling through all 24 +
scroll to the bottom, the scrolled list render, script
hook:THUNDERSTRUCK);
qemu-aarch64 `--help` exits 0, `--test-segfault` exits 139;
headless 5 s = **220,672 frames, peak 0.655, rms 0.1557, r 2.97x —
identical to v13/v14/v15/v16**; 60 s FLIM loop proof at full speed
(bpm=136, loop 1 bars 2–8 then loop 2 bars 1–8, 24 clipped samples
in 5.3M — inaudible); GOOM PPMs viewed (a developed crystal-ball
sphere, unmistakably Goom, title + info chrome intact; two captures
2 s apart differ in 136,756 of 307,200 pixels); HOOKS page PPMs
viewed (top + scrolled to THUNDERSTRUCK, selected row red);
interactive qemu drift, 30 s each, steady-state windows, all
thirteen modes + two hook states (first two windows — logo silence
and qemu warm-up — excluded; r is the engine ratio in the same
window; GOOM's log also caught the earlier standalone run, so its
row below is the sweep-only re-parse):

| state | r | present µs/block | xruns |
|---|---|---|---|
| SPECTRUM | 2.08–2.18 | 49–54 | 0 |
| SCOPE | 2.06–2.21 | 46–48 | 0 |
| PLASMA | 2.04–2.18 | 57–63 | 0 |
| VECTOR | 2.06–2.14 | 55–73 | 0 |
| PLANETS | 2.21–2.31 | 89–92 | 0 |
| ORGANIC | 2.18–2.26 | 190–200 | 0 |
| TUNNEL | 2.17–2.28 | 90–92 | 0 |
| STARFIELD | 2.17–2.25 | 50–52 | 0 |
| KALEIDOSCOPE | 2.16–2.24 | 68–70 | 0 |
| FIRE | 2.09–2.19 | 79–86 | 0 |
| RADIAL | 2.20–2.24 | 64–72 | 0 |
| WAVE | 2.10–2.26 | 103–109 | 0 |
| GOOM | 2.24–2.32 | 1043–1148 | 0 |
| hook FLIM playing | 2.08–2.22 | 29–33 | 0 |
| hook THUNDERSTRUCK playing | 2.16–2.28 | 34–37 | 0 |

**0 xruns everywhere**; bpm=136 throughout, AUTO PLAY on. No mode
or hook drags the engine under realtime. GOOM is the most expensive
mode by far (~1.1 ms/block of present, ~6 ms per 30 fps frame), and
it still holds r > 2.2. Clean-copy build from the packaged tree
reproduces the identical binary (md5 match).

## v16 (2026-12-03) — six more visualisation modes

More custom modes were chosen over Goom and over a projectM
investigation. Six new modes on the VIS page, twelve in total — A
cycles them all (wrap-around), the mode name shows in the title row
(`VIS TUNNEL`), the mode persists for the session, and the six v14
modes are untouched (same look, same behaviour).

- **New modes** (`part_vis.c` only — no assembler `rep()` changes:
  the mode list, the cycle and the render switch all live there,
  and A / script `vmode` already cycle whatever `VIS_NMODES` is):
  TUNNEL (3D wireframe tunnel rushing at the viewer; ring speed
  pulses with the beat, rings in the part hues), STARFIELD (stars
  flying out from the centre; speed scales with the level and
  bursts on the beat; 240 stars from a small LCG, initial depths
  biased low so the first frame is already spread out),
  KALEIDOSCOPE (a low-res sine field at 80x42, like PLASMA,
  mirrored into four quadrants; hue is a positional mosaic that
  slowly flows with time, brightness from the field + the spectrum
  bars + the beat), FIRE (a flame field rising from the bottom —
  integer heat grid 160x84, upscaled 4x, updated bottom-up so the
  heat cascades and the flame reaches full height in a couple of
  presents; the base is seeded with noise scaled by the bass level
  and the beat; heat below 8 renders as the background, so there
  is no low-heat haze), RADIAL (the spectrum as 24 circular bars
  radiating from a pulsing hub — the same 24 bands as SPECTRUM,
  but polar, so the two modes read completely differently), WAVE
  (an undulating 3D wireframe landscape grid; height from the
  waveform ring and the FFT bands, perspective from a low
  viewpoint, horizon at the top of the content area). All six use
  only the firmware's part hues, the rendered PCM / FFT bands /
  beat / level — nothing invented, nothing static.
- **Two fixes found while proving this**: (1) FIRE's heat update
  first ran top-down, so heat climbed one row per present — in
  headless runs a PPM capture is the only present, so the capture
  showed a 4-row strip. It now runs bottom-up (the classic fire
  algorithm), so heat cascades and the flame is full height in a
  couple of presents. (2) KALEIDOSCOPE's first draft keyed its hue
  to the field value, which quantised into giant flat bands; it
  now keys hue to position (flowing slowly with time) and lets
  the field drive brightness at higher spatial frequency, so the
  pattern is a fine symmetric mosaic.
- **Headless note**: the headless loop never presents (only a PPM
  capture renders a frame), so time-based modes only advance when
  a PPM is taken — the PPM proof for STARFIELD/FIRE waits for the
  mode to settle (or relies on the cascade / biased initial
  depths) rather than assuming wall-time animation. On the device
  (interactive loop, ~30 Hz presents) all modes animate freely.

Proof: **238/238 unit tests** (220 v15 + 18 new: the 12-mode
cycle + wrap + names, per-mode render signatures — TUNNEL 200+
px, STARFIELD 40+ px, KALEIDOSCOPE 100,000+ px, FIRE risen
(5,000+ px with base and tip hues), RADIAL 300+ px, WAVE 500+
px — all twelve frames hash-distinct, and the mode persisting
across renders/polls + A cycling FIRE→RADIAL→WAVE→SPECTRUM);
qemu-aarch64 `--help` exits 0, `--test-segfault` exits 139;
headless 5 s = **220,672 frames, peak 0.655, rms 0.1557, r
3.20x — identical to v13/v14/v15**; scripted headless run
navigates to VIS and captures one PPM per new mode (all six
md5-distinct from each other and from the wrap-around SPECTRUM
capture; TUNNEL/STARFIELD/KALEIDOSCOPE/FIRE/RADIAL/WAVE all
viewed); two TUNNEL captures 2 s apart differ in **18,518 of
307,200 pixels**, proving the modes animate with the audio.
Interactive qemu drift, 30 s each, steady-state windows, all
twelve modes (present cost per block in parentheses; the first
two present windows — logo silence and qemu warm-up — are
excluded; r is the engine ratio in the same window):
SPECTRUM 2.01–2.32 (47–64 µs), SCOPE 2.16–2.25 (44–47 µs),
PLASMA 2.09–2.18 (53–59 µs), VECTOR 2.16–2.26 (62–72 µs),
PLANETS 2.09–2.24 (90–95 µs), ORGANIC 2.16–2.26 (190–201 µs,
still the heaviest), TUNNEL 2.09–2.19 (81–84 µs), STARFIELD
2.06–2.20 (46–59 µs), KALEIDOSCOPE 2.22–2.30 (67–71 µs), FIRE
2.03–2.25 (77–91 µs), RADIAL 1.80–2.26 (62–75 µs — one window
dipped to 1.80, still comfortably realtime), WAVE 2.14–2.22
(104–109 µs). **0 xruns everywhere**; bpm=136 throughout,
AUTO PLAY on. No mode drags the engine under realtime. (Lesson
learned the hard way: the first drift pass was thrown away —
a clean-copy build running in parallel stole CPU from qemu and
dragged PLASMA under 1x. The table above is the clean re-run,
nothing else running, and the proof now lives under
`~/workspace/rhinotiger-r36s/v16proof/` in the workspace, not
`/tmp` — a service restart wiped `/tmp` mid-proof and took the
first pass's logs, PPMs and the merged qemu sysroot with it.)
Clean-copy build from the packaged tree reproduces the
identical binary (md5 match).

## v15 (2026-12-03) — WARP build: splash + real-music hooks

Two features, on top of v14 (VIS page, six modes, untouched).

- **WARP splash** (`part_splash.c`, `tools/gen_splash.py`). While
  the firmware's logo is up (~2.4 s, `boot_hold`), `render_frame()`
  draws Indy's WARP logo full-screen instead of the firmware's
  kanji logo: a 640x480 RGB PNG converted at build time to a
  `generated/warp_splash.h` RGB565 array (the framebuffer's own
  format — a plain memcpy into `frame640`). The firmware's logo
  timing underneath is untouched; play begins exactly when it
  always did. The classic Warp Records globe was the fallback if
  Indy's logo could not be converted cleanly; it converted fine.
  The launcher's log lines now say WARP ("WARP launch", "WARP
  exited"); the folder and `.sh` stay `RhinoTiger` (the settings
  path and the install steps depend on them).
- **HOOKS page + pattern player** (`part_hooks.c`, `hooks/`).
  FLIM and HELIOSPHAN (Aphex Twin, from the PERF1 artist kit) play
  over the generative backing as looping patterns, at **half-time**
  (one hook quarter = 2 engine beats, so the 8-bar hook spans 16
  engine bars; effective tempo 68 BPM — see the half-time note in
  `part_hooks.c`, which also corrects the brief's backwards
  "each hook tick = 2 engine ticks"). The page sits one SELECT
  step past VIS (GLOBAL -> VIS -> HOOKS); D-pad U/D on it cycles
  OFF -> FLIM -> HELIOSPHAN; the selected hook loops while
  selected and stops cleanly (all voices released) when deselected
  or when the page is left. Script action `hook:NAME`.
  **Voicing:** the engine cannot take arbitrary notes — its only
  injection point, `ps_key()` (key 0..26 = F3..G5), throws
  one-shot FM *event sounds* (each white key a different fixed
  timbre, black keys are rhythms, nothing sustains), and the
  LINE/BASS parts have no note input at all. So the hook plays
  through a small host synth (sine + 2nd harmonic,
  attack/sustain/release, max 8 voices — the hooks peak at 3
  simultaneous pitched notes), mixed into the rendered PCM after
  `native_render`, before gain/tape — through the master gain and
  the tape stretcher exactly like the engine's audio, and visible
  to VIS. Drum-role events (role 4) are skipped: the engine has
  its own kick/perc. To add a hook: drop its `*_core.h` in
  `hooks/` and add one row to `hook_defs[]` (see `hooks/README.md`).

Proof: **220/220 unit tests** (173 v14 + 47 new: splash
conversion spot-checks + on/off, half-time tick mapping — the
tick-960 chord needs 304 blocks, not 300 — loop wrap, note-off
on deselect, drum roles never sound, the mix writes audible
samples, HOOKS navigation/selection, script `hook:NAME`, the
left stick on HOOKS, the red FLIM row); qemu-aarch64 `--help`
exits 0, `--test-segfault` exits 139; headless 5 s = **220,672
frames, peak 0.655, rms 0.1557, r 3.13x — identical to v13/v14**
(no hook); headless 60 s with FLIM selected on the HOOKS page:
bpm=136 on every 5 s line, AUTO PLAY on, **FLIM loop 1 bars 2–8
then loop 2 bars 1–8**, 2,646,016 frames, r 2.07x — and the WAV
peaks at 1.000 with **10 clipped samples in 5.3M (0.000%)**,
inaudible, so the hook level (0.18/voice) stands. Interactive
qemu drift, 30 s each, steady-state windows: **no hook r
2.10–2.13** (audio phase 2740 us/block), **FLIM r 2.12–2.22**
(audio 2740–2848 us), **HELIOSPHAN r 2.00–2.08** (audio
3013–3089 us — the hook costs ~100 us/block for FLIM,
~300 us/block for HELIOSPHAN on top of the engine's ~2740 us,
against the 5805 us budget); **0 xruns everywhere**; the HOOKS
page presents at 28–32 us/block, cheaper than the firmware UI's
~170 us. PPMs: the splash (viewed — Indy's globe, WARP across
it, black background) and the HOOKS page with FLIM selected
(viewed — FLIM row red, loop 1 bar 1, 136 BPM, AUTO PLAY ON).
Clean-copy build from the packaged tree reproduces the
identical binary (md5 match); deleting `generated/warp_splash.h`
in the clean copy regenerates it from the PNG and the binary
still matches.

## v14 (2026-12-03) — visualisation page, six modes

One new feature: a host-owned VIS page, one SELECT step past GLOBAL
(the last firmware page). Everything from v13 is untouched (136 BPM
pin, AUTO PLAY default, knob select + red label, v12 diagnostics).

- **Navigation** (`part_vis.c`: `vis_select_enc()` / `vis_poll()`).
  SELECT right at GLOBAL opens VIS (the firmware's `page_go()`
  clamps at GLOBAL, so the turn is a firmware no-op the host takes);
  SELECT left from VIS closes it back to GLOBAL; any other firmware
  page change closes it too (`vis_poll()` after every `app_frame()`);
  R3 still jumps to ECHO. Blocked while the logo is up (`boot_hold`).
  Log lines: `vis: VIS page on (SELECT right past GLOBAL)` /
  `vis: VIS page off (...)`.
- **Modes** (`vis_mode`, `vis_mode_cycle()`). Six, cycled by **A**
  while VIS is on — the A intercept is in `ev_key` (BTN_SOUTH): on
  VIS it cycles the mode and plays no note; off VIS it behaves as
  before (white key F3 / ECHO punch). The mode persists for the
  session; its name is drawn in the title row (`VIS PLASMA`).
  Script action `vmode` (kind 14) cycles it for testing. Modes:
  SPECTRUM (24 FFT bars + waveform strip — the original design),
  SCOPE (waveform big across the page), PLASMA (sine field at 80x42,
  precomputed sine table, upscaled 8x, palette = the firmware's part
  hues, brightness pulsing with the beat), VECTOR (mid/side
  vectorscope — mono sum horizontal x2, stereo difference vertical
  x10; no channel delay, which turned kick transients into fake side
  energy and pinned the figure to the rails), PLANETS (six bodies,
  one per part hue, orbiting a pulsing sun; speed follows the beat,
  size follows the spectrum bars, 10-point fading trails), ORGANIC
  (four sine-warped blobs, fan-filled with 128 spokes, centres
  drifting, radii/warp following beat + level). Shared chrome:
  beat-pulse frame border (engine tick, 24/beat, u*u falloff — the
  firmware's own shape), world name in the firmware's rainbow,
  136 BPM, AUTO PLAY state, beat count, selected knob in red; the
  left stick drives the selected knob on VIS in either mode
  (GRID/MACRO).
- **What drives what**: spectrum bars from a 256-point radix-2
  float FFT (Hann window, hand-written, no library) on the mono mix
  of the latest rendered block, 24 log-spaced bands, fast attack /
  slow release; waveform/scope from the raw PCM ring (2048 samples);
  vector from the stereo L/R rings; beat from `ps_ui.tick` via the
  new `r36s_beat_tick()` accessor; colours from the firmware's own
  `part_col()`/`hsv()` via `r36s_vis_part_col()` /
  `r36s_vis_hue()` / `r36s_vis_world_col()` — no invented palette.
- **Three harness fixes found while proving this**: (1) the script
  `enc:select` path swallowed turns VIS did not consume (the page
  never moved) — `script_apply` case 4 now falls through to
  `panel_enc` when `vis_select_enc()` returns 0; (2) scripts were
  silently ignored in the interactive loop (`script_apply` was only
  called headless) — the interactive loop now calls it too, and
  script events fire when *due* (not at the exact ms) with a
  UINT32_MAX fired-sentinel, since the interactive clock jumps
  ~5 ms per pass; (3) `fb_present()` with no video device (qemu)
  returned before `render_frame()`, so the VIS cost measured as
  zero — it now renders into `frame640` first and then returns; on
  the device (fb/drm present) this branch is never taken.
- **Version markers**: v14 in the host log lines, `--help`, and the
  launcher's `native build` line.

Proof: 173/173 unit tests (151 v13 + 22 new: mode cycling + wrap +
names, A on/off VIS incl. no-note + still-plays-off-VIS, script
`vmode`, per-mode render signatures — SCOPE 1896 px span 274,
PLASMA 187,296 px 5/5 part hues, VECTOR 7,171 px, PLANETS 3,451 px,
ORGANIC 24,642 px — and all six frames hash-distinct); qemu-aarch64
`--help` exits 0; qemu headless 5 s: 220,672 frames (identical to
v13), peak 0.655, rms 0.1557, r ≈ 3.16x; `--test-segfault` exits
139; scripted headless run navigates to VIS and captures one PPM
per mode (all six differ; PLASMA/VECTOR/PLANETS/ORGANIC viewed);
interactive qemu runs, 30 s each, firmware UI vs all six modes —
drift r (engine ratio) and present cost per block, steady-state
windows: firmware UI r 2.09–2.19, present ~170 us; SPECTRUM
r 2.11–2.23, ~50 us; SCOPE r 2.15–2.22, ~47 us; PLASMA r 2.15–2.17,
~60 us; VECTOR r 2.16–2.21, ~65 us; PLANETS r 2.17–2.22, ~100 us;
ORGANIC (heaviest) r 2.04–2.17, ~207 us (~1.2 ms per present at
30 Hz) — all comfortably above 1x, 0 xruns everywhere,
rendered/wall 1.02x. VIS modes are mostly cheaper to present than
the firmware UI (which draws the LCD + live panel); only ORGANIC
costs more, by ~35 us/block, and its r sits in the same band. No
mode drags the engine under realtime. (Note: the first interactive
"baseline" run accidentally included the navigation script, so it
measured SPECTRUM, not the firmware UI — it was re-run with no
script, and the numbers above are from the clean run.)

## v13 (2026-12-03) — performance setup

Three changes: every tempo 136 BPM, AUTO PLAY on by
default, L2/R2 select the knob (octave +/- removed). v12's
diagnostics are untouched (pre-flight, fsync-per-line, 2 s
heartbeat, pstore check, SAFE_VIDEO/NO_AUDIO flags).

- **Tempo 136 — patch** (`src/patches/tempo-136.patch`, applied by
  `build.sh` at build time, grep-guarded so a re-run never
  re-applies it; the build FAILS if the pin does not take). The
  vendored firmware in `src/rt/` stays pristine in the tree — the
  patch is the only deliberate change to firmware data, and it is
  reviewable. What it pins: all 8 world base BPMs in
  `app/dsp/psy.c` (145/148/152/156/160/168/176/186 → 136);
  `au_plan()` in `app/auto.h` (`want = 136.0f;` before the chapter
  BPM is assigned); and `au_turn()`'s P_TEMPO branch in the same
  file (`au.bpm = 136.0f;` — the manual tempo nudge during AUTO
  PLAY, which would otherwise break the pin in the exact mode that
  is now on by default). Deliberately NOT pinned: the GROOVE page's
  own TEMPO knob (`P_TEMPO`) while AUTO PLAY is off — a manual
  override, and the brief's proof does not cover it. Runtime proof
  (`part_main.c`): startup logs `tempo: pinned 136 BPM (worlds
  136 136 136 136 136 136 136 136)` (with a WARNING if any world is
  not 136), and the headless loop logs `tempo: t=Ns bpm=136
  world=N NAME autoplay=1 chapter=C` every 5 s rendered; the
  interactive heartbeat carries bpm/world/auto too.
- **AUTO PLAY on by default — host only** (`part_main.c`:
  `maybe_autoplay_default()`, called once per loop iteration in
  both loops; the firmware stays verbatim). It fires once, right
  after the logo finishes (`r36s_expect("held")==0`, via the new
  `r36s_expect()` accessor in `unity_r36s.c` — the firmware's own
  `app_expect()` is behind `#ifdef PLAT_HOST`, which this build
  deliberately does NOT define, since it also gates
  `host_jitter`/`host_skew` and other host-only code we have not
  audited) and play has begun, calling the firmware's own
  `au_start()` (the "playing" path, `au_plan(1, current
  world/root, au.base)` — the set starts from the current music,
  not by yanking the world at boot). It logs `autoplay: AUTO PLAY
  on by default ...` plus `autoplay: AUTO PLAY on (au.on=1, N
  chapters, M min set, chapter BPMs: ...)` — the chapter dump is
  the proof the pin holds across chapters. The manual toggle still
  works (K1 down stops it; K1 up restarts it) and the default
  never re-enables it: if AUTO PLAY is seen on by hand, that
  counts as decided; if it is seen on and then off again before
  the default fires, the hand's off is respected.
- **Knob select — live layer** (assembler `rep()`s on the spliced
  v9 code + `unity_r36s.c` accessor `r36s_knob_name()`). State:
  `knob_sel` (0..3, K1..K4), `knob_select_next()/prev()` (wrap),
  logging `knob: selected K%d %s` (name from the firmware's own
  `knob_name(ui.page, k)` — labels differ per page). `ev_key`:
  BTN_TL2 → prev, BTN_TR2 → next (the OCT-/OCT+ calls are gone —
  the assembler asserts no `panel_press_button(B_OCTM/B_OCTP)`
  remains). `ev_abs`: left stick X (axis 0) in MACRO mode drives
  `E_K1 + knob_sel`; left stick Y stays K2, right stick X/Y stay
  K3/K4 (if the selected knob is one of those, both paths adjust
  the same knob — no conflict, same direction). In GRID mode the
  left stick still moves the cursor. Red label: at the end of
  `render_live()`, if the logo is done and the selected knob has a
  name on the current page, the firmware's grey label in that
  knob's column is erased (a black rect over the firmware's
  FONT_XS label, which the live-layer font cannot overdraw without
  double-imaging) and the name is redrawn in red with the
  live-layer font at frame (12+sel·118, 390) — the firmware draws
  its knob row at LCD y 180..240, ×2 into the left 480×480, so the
  labels sit at frame y 388..414. A `KNOB K<n> <name>` line (name
  in red) was also added to the live panel hints. Script actions
  `l2`/`r2` (kinds 11/12) for testing; the script's `oct-`/`oct+`
  actions were left in place (direct panel-button test hooks, not
  the R36S mapping). Edge case: the erase rect is one knob pitch
  (118 px) wide, so a small grey sliver of the firmware's label
  can survive for "ATMOS LEVEL" (132 frame px wide) — cosmetic,
  only on the ATMOS page.
- **Version markers**: host log lines, `--help`, and the
  launcher's `native build` line say v13 (`v13: gain 1.00x, tempo
  auto, master 4096, native (no wasm)`).

Proof: 121/121 unit tests (97 v12 + 24 new: knob cycling + wrap,
L2/R2 via `ev_key` with octave gone, stick routing in both modes,
script `l2`/`r2`, and the red-label pixel check — red in the
selected column only, 212 px, 0 in the others); qemu-aarch64
`--help` exits 0; qemu headless 5 s: 220,672 frames, peak 0.655,
rms 0.1557, block render avg 1642 us, r ≈ 3.11x realtime (v12 was
~3.60x — same engine, qemu/host-load variance; the steady-state
drift windows are the number to compare); `--test-segfault`
exits 139; tempo proof — headless 30 s with scripted world steps
(worlds 3→4→5→6→5, every `tempo:` line bpm=136, autoplay=1) and
the chapter dump (9 chapters, all BPMs 136) plus a 900 s headless
run (tempo logged every 5 s, bpm never leaves 136 across chapter
transitions); autoplay proof — qemu interactive run with NO
scripted input shows `autoplay: AUTO PLAY on by default` and
heartbeats with `bpm 136 world 2 COLD SIGNAL auto 1`, 0 xruns,
clean SIGTERM quit; knob proof — scripted `r2`×3 logs K2/K3/K4
and a PPM shows the selected knob's label red (176 px) with the
other three grey and the values intact (see the crop in the build
notes).

## v12 (2026-12-03) — log survival + reset bisect

v11's run on the real R36S **played music for a few seconds, then
reset the whole handheld** (full reboot, not a return to the menu),
and there were **no log files at all** in the folder. Explanation: a
hard reset loses page-cache writes that were never synced to the SD
card; the v11 run's logs were fresh files whose data (and even
directory entries) never reached the card. The reset cause is unknown
— prime suspects, in order: the new-in-v10 DRM modeset/page-flip path
panicking kernel 4.4.189; the ALSA/PipeWire path; power/thermal under
the faster native engine at studio-mode max freq (v9 ran 41 s fine at
the same studio settings but with a much slower engine, so the new
kernel-touching code is the likelier culprit). v12 does two things:
make the logs survive a reset, and allow bisecting the cause.

- **Log survival — host** (`logmsg`, via an assembler `rep()` on the
  spliced v9 code): every line is now `fsync(fileno(g_logf))` after
  the `fflush`. Log lines are infrequent, so the per-line fsync is
  affordable. **Heartbeat** (`part_main.c`, interactive loop): every
  2 s of wall time, at the top of the loop so it fires even on
  pace-sleep iterations — `alive: t=Ns drift r=%.2f tempo %s xruns %u`
  (measured_r is the latest drift-window value; note the first drift
  window is inflated by logo silence, as in v10/v11 — read the second
  window onwards). **Launcher** (`RhinoTiger.sh`): `sync` immediately
  after the pre-flight, a background sync loop (`while true; do sleep
  5; sync; done &`, pid saved, killed in the EXIT trap and after the
  host exits) covering launch.log / holder-scan.log / pstore copies,
  plus a final `sync` after the exit line and holder-scan fold-in.
- **Bisect flags — host** (`part_main.c`): `--safe-video` (sets the
  `safe_video` flag declared by an assembler `rep()` just above
  `fb_open` in the spliced DRM code — fb0 mmap only, DRM modeset
  skipped entirely, video-less if the mmap fails; audio + input still
  live) and `--no-audio` (skips `alsa_open`; `alsa_backend` stays 0
  and `pcm_fd` stays -1, so every `alsa_write` is a no-op and the
  engine renders to null; video + input live). **Launcher**: env
  overrides `RT_SAFE_VIDEO=1` / `RT_NO_AUDIO=1`, or flag files
  `SAFE_VIDEO` / `NO_AUDIO` in the port folder (an
  empty file created on the laptop, deleted to go back to normal) —
  passed through as `HOST_ARGS`, logged as `host args: ...`.
- **Pstore check — launcher**: after the preamble, if
  `/sys/fs/pstore` exists it is listed and any files are copied into
  the port folder as `pstore-<name>` and noted in `launch.log`
  (a previous kernel panic may have left its log there). Never fatal
  if pstore is absent.
- **Version markers**: host log lines and the launcher's `native
  build` line say v12 (`v12: gain 1.00x, tempo auto, master 4096,
  native (no wasm)`).

Proof: 97/97 unit tests; qemu-aarch64 `--help` exits 0 (usage lists
the new flags, `v12 is native...`); qemu headless 5 s identical to
v11 (220,672 frames, peak 0.667, rms 0.1570, block render avg 1614 us,
r ≈ 3.60x engine / 3.16x realtime overall); `--test-segfault` exits
139 with real addr 0xdead0000 + PC; interactive `--safe-video` and
`--no-audio` runs under qemu each complete with clean SIGTERM quit
and log the mode (`video: safe-video mode...` /
`audio: --no-audio, ALSA skipped...`) plus `alive:` heartbeats every
2 s; kill -9 survival: SIGKILL mid-run, log on disk complete through
the last heartbeat (fsync works — nothing lost); launcher end-to-end
(native build in place of the arm64 binary): pre-flight, sync lines,
pstore line, `host args:` line, doubled early lines, clean exit.

## v11 (2026-12-03) — diagnostic iteration on v10, no redesign

v10's first run on the real R36S **hung**: the launcher preamble
scrolled on screen, then froze — no bounce back to the menu.
`launch.log` ends after the studio lines (governor → performance,
min freq 1008000 → 1512000 kHz) with no host output, no exit line,
no trap lines; `rhinotiger-host.log` exists but is 0 bytes. The
binary on the card is byte-identical to the verified build, and the
loader setup is clean on paper — so v11 pins down the failure on
the next device run instead of guessing. Engine, live layer, audio,
DRM, evdev, store/migration and launcher diagnostics are byte-for-
byte v10 otherwise.

- **Launcher pre-flight** (`RhinoTiger.sh`, after `studio_on`):
  `ldd ./rhinotiger-host` then `./rhinotiger-host --help`, both
  appended to `launch.log`, bracketed by `pre-flight: ldd + --help`
  and `pre-flight done, starting host now`. `--help` prints usage +
  `v11 is native...` and exits 0 without touching audio/video — it
  exercises the loader, libc and startup up to arg parsing. The
  real exec is still attempted afterwards, so one log captures
  both. If the pre-flight itself hangs, the hang is in the
  loader/startup; if it returns and the host still goes silent,
  the hang is in the interactive init.
- **Host early lines** (`part_main.c`): a `log open, pid %d` logmsg
  immediately after the fopen of `rhinotiger-host.log` (no gap
  between file creation and the first flushed line), and the first
  three startup lines (`log open`, the `sched: nice(-5)` result,
  `rhinotiger-host v11 native starting`) are also written to stderr
  directly (`fprintf(stderr, ...)` + `fflush(stderr)` — stderr is
  unbuffered, so they land in `launch.log` instantly even if the
  host is killed later). Note: `logmsg` already mirrors every line
  to stderr, so the early lines appear **twice** in `launch.log`
  by design — two independent write paths. `fflush(stdout)` after
  the `--help` prints.
- **Version markers**: host log lines and the launcher's `native
  build` line say v11 (`v11: gain 1.00x, tempo auto, master 4096,
  native (no wasm)`).
- **Build note**: `assemble_host.py` splices the v9 harness from
  `../../harness-v9/src/host.c`, so it only runs in the harness
  scratch dir (`rhinotiger-r36s/harness-v11/src/`); the packaged
  tree ships the assembled `host.c`, and `./build.sh arm64` from
  the packaged tree builds from that file (the WSL path).

Proof: 97/97 unit tests; qemu-aarch64 `--help` exits 0, loader
`--list` resolves all four NEEDED libs; qemu headless 5 s identical
to v10 (220,672 frames, peak 0.667, rms 0.1570, block render avg
1588 us, r ≈ 3.66x engine / 3.19x realtime overall); `--test-segfault`
exits 139 with real addr 0xdead0000 + PC; launcher pre-flight proven
end-to-end (native build in place of the arm64 binary): pre-flight
lines, ldd output, `--help` output and the doubled early lines all
in `launch.log`, host reached `interactive: running`, clean SIGTERM
quit with cause logged, `RhinoTiger exited (code 0)`.

## v10 (2026-12-03) — the native port

v9 ran the firmware as WebAssembly inside wasm3 at ~0.4× real time
on the RK3326, and stretched time (slow tape) to stay gapless. v10
deletes the interpreter and compiles RhinoTiger's own C sources for
the R36S chip: `app/app.c` + `app/dsp/psy.c` (+ `events.c`, `fx.c`,
`line.c`, `hands.c`, which psy.c #includes) **verbatim** from
https://github.com/hacha/rhinotiger (commit `2405ccf`, fm1-base
submodule `968d570`), under `rt/`. No `.rfm1`, no wasm3 anywhere —
`build.sh` fails the build if any wasm3 reference creeps back.

- **Unity TU (`unity_r36s.c`)**: includes `plat.h`, `app.h`,
  `touch.h`, `r36s.h`, then `gfx.c`, `announce.c` and `app.c`
  verbatim. It defines `lcd_fill`/`lcd_blit`/`lcd_sync` over
  `r36s_lcd` (a 240x240 buffer of TRUE RGB565 — `lcd_blit` swaps
  gfx.c's byte-swapped canvas back, which also fixes v9's R/B
  colour swap by construction) and `r36s_page_is_echo()`, which
  reads the app's own `ui.page == PG_ECHO` in the same TU.
  No `PLAT_HOST` is defined: the app takes its device code path
  (render time from `plat_ticks24()`, MIDI clock from
  `plat_midi_in_t24()`).
- **Platform layer (`part_platform.c`, assembled into `host.c`)**:
  the ~15 `plat_*` functions the app calls (clocks, buttons, keys,
  encoders, master, battery/headphones stubs, lights no-ops, MIDI
  stubs, cpu2 stubs returning -1 so the engine uses its single-core
  inline fallback, `plat_cpu_pct` from measured render times),
  the `touch_*` shims over the panel state, and
  `plat_store_load/save` as plain files (`rhinotiger.store0/1`
  beside the binary, atomic temp+rename writes).
  `migrate_v9_flash()` parses a v9 `rhinotiger.flash` (FMB1:
  magic `0x31424D46`, count, length, per-object number/length/
  bytes, CRC-32) once and copies object 0 into `store0`; the
  `.flash` is ignored afterwards. `app_init()` accepts RHT7–RHTD
  with its versioned upgrade path; a wrong length/magic falls back
  to defaults.
- **Native API**: `app_init()`, `app_render(int32_t *lr, n,
  master_q12)` in 256-frame blocks (APP_BLOCK), 24-bit, `app_frame()`
  ~60 Hz, `app_input_only()`, `app_ui_init()`. There is NO
  `app_tick()` — the engine advances inside `app_render()` and
  `plat_ms()` is the real wall clock; the loop is wall-paced with
  a 500 ms render-ahead cap, not sim-paced.
- **Virtual clock** (`plat_set_virt_clock`): in headless runs only,
  `plat_ms()`/`plat_ticks24()` read the rendered ms instead of the
  wall clock — without it the logo (timed by `plat_ms`) never
  finished in a run that renders 5 s of audio in 0.02 s of wall
  time, and `boot_hold` silenced everything. It is turned on
  BEFORE `app_init()`/`app_ui_init()` in headless mode, or the
  logo's wall-clock timestamps are never reached. Interactive
  mode always uses the wall clock.
- **Master / gain**: master default 4096 (full — the FM-1's
  MASTER at max; v9 was 768/1023), gain default 1.0x (v9 was
  2.0x). The 30 s headless peak is 0.808, rms 0.193, clips 0.
  Volume keys move ±128 now (MASTER is 0..4096).
- **Slow tape + gain stage kept** (from v9) but expected dead
  code: tape only engages if r < 0.9.
- **Live layer**: unchanged in behaviour, but the FX names now
  come from the engine itself (`ps_fx_name(id)`) instead of a
  copied table, grid state comes from `r36s_page_is_echo()` and
  PLAY state from `ps_playing()` instead of hunting LED bytes
  through module memory, and `render_frame()`/`fb_present()`
  read `r36s_lcd` directly.
- **Launcher**: v9's (PIPEWIRE_LATENCY=512/48000, studio-mode
  CPU, amixer dump, backgrounded holder scan), with the `.rfm1`
  references removed; the host is called with no module argument.
- **ABI confirmations** (read from the real fm1-base, not the
  feasibility report's inferences): `PLAT_TICKS_PER_US = 24`;
  `plat_cpu2_set()` returning -1 means one core; `APP_GAIN(m) =
  ((m)*(m)>>12)`; `plat_master()` returns 0..4096 and is never
  called by the app (master comes via the `app_render` argument);
  keys come via `touch_keys()`, never `plat_keys()`; `settings_t`
  is 148 bytes (`sizeof` — 145 + 3 trailing padding); P_NPARAMS
  is 67; `plat_store_load` returns bytes loaded (< 0 = none).
  The report's inferred ABI was right in every case that matters;
  the one correction was the settings size (145 → 148), found by
  the migration test.
- **fm1-emu / FM1-NTT (reference only)**: the
  fm1-emu Rust workspace (joakimeriksson/fm1-emu, JIT backends
  for x64/AArch64/WASM) and FM1-NTT (joashchee/FM1-NTT, R36S-first
  sandbox over vendored fm1-emu crates) were consulted as
  references while building. Neither changed the route: the
  direct-C port is cleaner (no Rust toolchain, no emulation
  overhead, direct native code). Two corroborations worth
  recording: FM1-NTT's `docs/HARDWARE.md` confirms the store map
  (`0xFC000`: settings, `0xDC000`: panel — TRIO's APP_STORE_MAP,
  same as `app.h`), and its `docs/PERFORMANCE.md` warns that
  cold-start 3 s benchmarks overstate speed because the firmware
  gets heavier after warm-up — the same pattern v10's numbers
  show (5 s: r=3.67x, 30 s: r=2.34x under qemu), so the 30 s
  and steady-state figures are the honest ones. FM1-NTT has
  never run on a real R36S and its R36S package is a .deb for
  r3i6nos, not KNULLI.

## Corrections made during the v10 build (don't re-break these)

- **`*/` inside `/* */` comments** closes the comment early:
  `plat_*/touch_*`, `B_*/EN_*`, `cv_*/lcd_*` in the part files
  broke the build with nonsense errors. They are spaced out now
  (`plat_* / touch_*` etc.) — never write `*/` inside a block
  comment.
- **The script was right; the "fix" was wrong.** The v9 script
  line `live_press(a, a == 0 ? live_cursor : a)` looks like a
  bug (B/X/Y punch their own index as the cell) but it matches
  the hardware exactly: evdev A punches the cursor cell, B/X/Y
  punch fixed cells 1/2/3 (the G3/A3/B3 white keys). An earlier
  draft "fixed" it to punch the cursor for all four and the test
  was rewritten to expect that — both were reverted. The note in
  `assemble_host.py` says the same. Do not "fix" this line.
- **Headless silence, twice.** (1) The virtual clock was first
  turned on inside the headless loop, after `app_ui_init()` had
  taken the logo timestamps from the wall clock — the rendered-ms
  clock never reached them and `boot_hold` silenced the run.
  Fixed by turning it on before `app_init()`. (2) The first
  synthetic migration record was 145 bytes (missing the struct's
  3 trailing padding bytes) with all-zero params; `app_init()`
  rejected it on length. The record must be 148 bytes. (All-zero
  params are in range for every parameter — 0 is within [lo,hi]
  for all 67 — so the params were never the problem.)

## Proof (this machine)

- **97 unit checks pass** (`./build.sh test`): the v9 set
  (evdev classify incl. the v5 BTN_SOUTH/BTN_DPAD_UP bug, ALSA
  hw_params, node matcher incl. the v6 capture-node bug, fake
  /dev/snd scan, EBUSY retry mocks, gain bit-identical at 1.0 /
  double+clamp at 2.0, tape ratio 1.0 identity / 2.0 stretch /
  cross-block continuity, tempo mode selection) plus v10: gain
  default 1.0, virtual clock (plat_ms/ticks24 at 5000 ms and 0,
  wall clock when off), live latch/momentary incl. the exact
  350 ms boundary (349 ms latches, 350 ms is momentary), grid
  active/inactive via `r36s_page_is_echo()`, script punches
  (A→cursor, B/X/Y→cells 1/2/3, final mask 0x000A), FMB1
  migration (no flash → no store0; valid flash → 148-byte
  store0, world byte 5; bad CRC → no store0).
- **Native x86_64 headless**: 5 s — 220,672 frames, peak 0.667,
  rms 0.1570, lcd 7,343 px / 283 colours, lcd_writes 278, world 2
  COLD SIGNAL, rendered in 0.08 s wall (61x realtime), block
  render avg 57 us peak 138 us (budget 5805 us, r ≈ 102x).
  30 s — 1,323,008 frames, peak 0.808, rms 0.1929, lcd 7,567 px /
  283 colours, lcd_writes 1841, rendered in 0.62 s wall (48x),
  block render avg 103 us peak 266 us (r ≈ 56x). These figures
  do NOT match v1–v9 (256-frame blocks, 24-bit, native — the
  wasm path was 128-frame blocks through an interpreter); report
  the new figures, don't force a match.
- **Scripted live layer** (headless 6 s, r3 + cursor moves +
  latch/un-latch/momentary): `live: cursor 8 (BAND), latched
  0x000a, mode GRID, grid active` — matches the hand trace
  exactly (cursor is printed 1-based; latched cells {1,3}).
- **`--test-segfault`**: exit 139, `FATAL: signal 11 fault addr
  0xdead0000 pc 0x...` (real fault addr + PC).
- **Migration, end to end** (real binary): synthetic FMB1 with
  a valid RHTD record (world 5, engine defaults for all 67
  params) → `store: migrated v9 flash object 0 (148 bytes) —
  settings carried over`, `panel ready: master 4096, world 5
  COPPER NERVE`. A real v9 `.flash` carries the same record
  (written by the same app code), so the migration path is the
  same one.
- **aarch64 cross build** (`./build.sh arm64`, gcc 13.3.0):
  ELF 64-bit LSB aarch64, DYNAMIC, NEEDED libasound.so.2 /
  libm.so.6 / libc.so.6 / ld-linux-aarch64.so.1, max GLIBC 2.38
  (device 2.40). Host md5 `bec7dc6d62142a53102b002250d88a17`.
- **qemu-aarch64 headless** (real aarch64 binary, `-L
  /usr/aarch64-linux-gnu`, bundled libasound): 5 s — figures
  identical to x86_64 (220,672 frames, peak 0.667, rms 0.1570),
  block render avg 1597 us peak 17205 us (r = 3.64x), 3.21x
  realtime overall. 30 s — identical figures (1,323,008 frames,
  peak 0.808, rms 0.1929), block render avg 2480 us peak
  16443 us (r = 2.34x), 2.25x realtime overall. Peak-block
  spikes are qemu translation artefacts; the averages are the
  number. **r comfortably > 1 under qemu, and qemu is slower
  than the real chip (it translates every instruction) — the
  real RK3326 number comes from a device log.**
- **qemu-aarch64 interactive** (no /dev/snd, no /dev/input, no
  /dev/fb0): fb fails gracefully ("running audio-only"), all
  four libasound devices fail cleanly in their probe children,
  ioctl path finds no nodes → silent + continue, evdev 0
  devices, reaches `interactive: running`, steady-state drift
  window r = 2.47x (block render avg 2354 us), xruns 0, gain
  peak 0.667 clips 0, clean SIGTERM quit with cause logged.

## Design (unchanged from v9 unless noted)

- **Video:** `/dev/fb0` first, then a real DRM modeset on
  `/dev/dri/card0` (real UAPI headers + `_Static_assert`s on
  struct sizes, all id arrays supplied — the v5 fix). One
  640x480 composite frame: the FM-1 LCD x2 on the left (480x480)
  and the live panel on the right (160 px). Any other
  framebuffer size falls back to the LCD alone, centred. No
  framebuffer and no modeset → audio-only, logged.
- **Audio:** libasound first ("default" → PipeWire on KNULLI,
  then sysdefault, pulse, hw:0,0; period 4096 / buffer 65536,
  granted values logged), with the direct kernel ALSA ioctl
  path as the last resort (s16 stereo 44.1 kHz, period 1024 /
  buffer 8192). One probe child per device, 3 s timeout,
  1 s heartbeat; EBUSY retried every 500 ms for up to 10 s
  per node with the holder identified by a `/proc` fd scan.
  No ALSA → silent, logged, never gates the interactive stage.
  Nothing is `dlopen`'d (v2/v5 lesson).
- **Input:** scans `/dev/input/event*`, opens anything with
  gamepad buttons or a keyboard (12-long key arrays — the v5
  bug was a 4-long array). Button map is in the port README and
  in `host.c` (`ev_key` / `ev_abs`). Quit is START+SELECT (or
  ESC on a USB keyboard, or SIGINT/SIGTERM). A punches the
  cursor cell; B/X/Y punch fixed cells 1/2/3.
- **Live layer** (`host.c`, "live layer" block): the app's ECHO
  page turns the white keys into a 4x4 punch-in FX grid
  (REPEAT / FILTER / SPACE / MOTION; names from the engine's
  `ps_fx_name()`). Quick click (< 350 ms) toggles a latch, long
  press is momentary and always ends off; several FX can latch
  at once. L3 toggles GRID/MACRO; R3 taps FX to jump to ECHO.
- **Store:** `rhinotiger.store0/1` beside the binary (plain
  files); SAVE writes settings on the GLOBAL page, elsewhere it
  is a musical break. A v9 `rhinotiger.flash` beside the binary
  is migrated once (see above).
- **Modes:** default is interactive. `--headless SECONDS` runs
  N rendered seconds with no fb/ALSA/evdev and writes a WAV + a
  240x240 PPM of the LCD; `--script "ms:action,..."` injects
  panel input in headless mode (`play`, `save`, `glo`, `keyN`,
  `enc:ROLE:DELTA`, `master:V` (0..4096), and the live layer:
  `aclick`/`bclick`/`xclick`/`yclick`, `ahold:MS`/`bhold:MS`/
  `xhold:MS`/`yhold:MS`, `cur:DX:DY`, `l3`, `r3`).
  `--test-segfault` proves the crash handler. `--gain`,
  `--tempo full|tape|auto`, `--master`, `--audio`, `--fb`,
  `--log` as before. A crash prints a backtrace to stderr and
  the log file.

## Known limits (only the real R36S can answer)

- True drift ratio r on the RK3326, glitch rate, and volume on
  the real chip — the device log is the proof, as always.
  (Under qemu the averages are 2.3–3.7x; the real chip runs
  native code directly, so it should do better, but the A35 is
  a much weaker core than the build host — don't quote qemu as
  the device number.)
- Whether the DRM modeset still completes on the real panel,
  whether "default" opens through PipeWire, and the evdev
  codes for the R36S controls — all logged, all unproven here.
- The first drift window's ratio is inflated (it covers the
  logo silence, where blocks render in ~2 us) — read the
  second window onwards for the steady-state number.
