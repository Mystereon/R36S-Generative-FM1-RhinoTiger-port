# v18 (WARP)

The v18 build of the RhinoTiger R36S port.

- **Tag:** *(to be decided)*
- **Repo:** https://github.com/Mystereon/R36S-Generative-FM1-RhinoTiger-port
- **Zip:** `rhinotiger-r36s-port-v18.zip` — md5 `d7e57d7fe5d38a76ac79fc3453dd36a4`, 3,053,455 bytes, 187 files
- **Host binary:** `RhinoTiger/rhinotiger-host` — md5 `7484fb49bec5b482b03970ba5005a9de`, 1,487,344 bytes, ELF aarch64, max GLIBC 2.38 (device has 2.40)

RhinoTiger v1.2 by hacha (GPL-3.0) — generative psytrance firmware for
the M-VAVE FM-1 — running natively on the R36S (KNULLI / PortMaster).
It plays by itself: dark psy to hi-tech, 8 worlds, 4 macros. No
`.rfm1`, no wasm3 — the engine is compiled into `rhinotiger-host`.

## What's new in v18

**Dark-red beat border.** The VIS page's frame border used to flash
magenta on the beat (KICK's colour). It now flashes **dark red**
(RGB565 `0x8000`, half-brightness red), which reads clearly against
the black frame and every mode picture and still dims sensibly through
the faintest step (`dim565` takes it to `0x4000`). Same three-step
pulse (4 px / 2 px / 1 px dimmed) and the same u*u envelope. Border
only — the mode-name colour, the VECTOR magenta lines, the world
rainbow and every other part hue are untouched.

**Hook rotation.** When AUTO PLAY is running, the host picks a
**random hook at every chapter change** — uniformly from the 24
(FLIM, HELIOSPHAN + the 22 Gen X hooks; OFF is never in the pool, so
every chapter gets a hook), never the same hook twice in a row, and
the order varies between runs (xorshift32 seeded from wall time +
pid + chapter count). A **ROTATE** toggle on the HOOKS page (default
**ON**, press **A** on the HOOKS page to toggle it) controls it:
ROTATE OFF is manual selection exactly as in v17, and AUTO PLAY off
means no rotation. A manual pick while ROTATE is on plays until the
next chapter change, when a new random one is picked. The HOOKS page
shows the ROTATE state (green when on) and whether the current hook
was picked by rotation. The switch is clean at the chapter boundary
(old voices released, phaser reset), exactly like a manual
deselect/select. Rotation only acts while the HOOKS page is open — a
hook only sounds on the HOOKS page — and leaving the page re-arms it,
so re-entering with ROTATE on and nothing selected picks a hook for
the current chapter.

**Lush, dreamy hook voice.** The hook synth was a bare sine + 2nd
harmonic with a fast attack — it sounded like a rave stab and sat too
loud. It is now a **flute with a phaser, made lush and dreamy**: three
detuned oscillators per voice (centre sine at full level + two layers
±7 cents at 0.35 each — chorus-like warmth), a near-pure fundamental
(2nd harmonic 0.08, fading in with the envelope), a slow **60 ms
attack** (notes bloom, no stab), **no decay to sustain** (holds at
1.0), a long **600 ms release** (notes blur into each other), a subtle
**5 Hz vibrato** (±5 cents), and a **4-stage all-pass phaser on the
hook bus only** (LFO 0.15 Hz sweeping the coefficient 0.25–0.75,
feedback 0.25, 50/50 wet/dry). No reverb (too expensive) and no
feedback echo — the detune + phaser + long release already achieve
the dreaminess. The phaser state resets when the hook stops
(deselect/page-leave/rotation switch), so no tail leaks into the next
hook or into generative-only playback. The engine audio is never
passed through the phaser.

**Softer hook mix.** The hook level is down from 0.18 to **0.07** per
voice. Measured (30 s rendered, sample-wise diff vs engine-only):
FLIM's hook alone peaks **−9.0 dB** against the engine peak (was
−2.0 dB), THUNDERSTRUCK **−9.4 dB** (was −4.9 dB); the mixed peak
rises only +0.4 dB / +0.6 dB over the engine alone (v17: +2.7 dB /
+2.5 dB). The hooks are clearly audible but clearly subordinate to
the generative backing. Same notes, same timing, same full speed.

**Keep-awake.** The port disables console blanking (write 0 to
`/sys/module/kernel/parameters/consoleblank`) and the kernel
auto-sleep (write "off" to `/sys/power/autosleep`) at startup, and
restores both on clean exit (START+SELECT quit and SIGTERM). The
device no longer goes to sleep mid-set. Both actions are logged
("sleep: consoleblank was X, set to 0" / matching restore lines, or
"not present"/"not writable" when the node is absent). A crash or
SIGKILL cannot restore — the device stays awake until the next boot
or relaunch. Only the device test confirms it (qemu has no real
power management); the qemu runs prove the code paths are exercised
and the absence is handled gracefully.

**Battery monitor.** The port reads `/sys/class/power_supply/`
(finds the node whose `type` is "Battery"; reads `capacity` %,
`status`, `voltage_now`) and draws `BAT 78%` (plus ` CHG` when
charging, ` FULL` when full) in the info block — right of the BPM on
VIS and HOOKS, and at (486, 440) in the live panel on firmware pages.
Refreshed every 5 s. No battery node means it shows nothing — no
crash, no on-screen error. Tested against a fake sysfs tree (reads
78%, Discharging, 4,100,000 µV; absent with no battery node or no
tree). Only the device test confirms it.

**Idle screensaver.** **60 s with no input** (no button, stick, or
D-pad activity) jumps to the VIS page and **auto-cycles the
visualisation mode every 30 s** (through all 13 modes, wrapping).
**Any input exits idle immediately** and returns to the page the
user was on (restoring previous page/mode); while idle-cycling,
pressing **A** still cycles manually (and resets the 30 s cycle
timer); any other input also exits idle. The idle timer resets on
any input. The waking input is swallowed (a screensaver wake, not an
action); the next input acts normally — so a START+SELECT quit
attempt while idle just wakes, and must be pressed again to quit.
Idle cycling does not interfere with hook rotation or AUTO PLAY.

**Thumbstick fix.** The sticks were dead on the device: the handler
waited for a deflection past **±20000**, assuming a signed
−32768..32767 range, but the R36S sticks are ADC-based and report
**0..4095 (centre ~2047)** (or 0..1023) — never negative, never above
4095, so the state was always 0. The port now reads each axis's range
with **EVIOCGABS** (min/max/flat/fuzz) at open time, per device, and
**normalises** the value to −1..1 around the axis centre
((min+max)/2), with a **~0.3 deadzone** (30% of full deflection, or
the hardware `flat` if larger). It logs the axis ranges at startup
(per device, per axis: min/max/flat/fuzz/centre) so the device log
proves what the sticks report. **ABS_Z → axis 2 and ABS_RZ → axis 3**
are also mapped (some ADC layouts use Z/RZ for the right stick
instead of RX/RY). Without a range it falls back to −32768..32767.
Stick semantics are unchanged: left stick in GRID mode moves the FX
cursor; in MACRO mode (and on VIS/HOOKS) left stick X drives the
selected knob and Y drives K2; right stick always drives K3/K4;
transition-only firing (one step per push, no repeat while held).

**START (PLAY) fix.** Two fixes for "PLAY doesn't work from the
START button — I can't stop the music". First, the cause was a **lost
tap**: the firmware only sees a button if `input()` samples it while
held, and the interactive loop skips `input()` while the renderer
runs ahead and catches up (the sleep branch) — a press+release
inside that window was invisible, so PLAY looked dead. Button
presses are now **latched** until the firmware has sampled them at
least once (`buttons_held` holds the press, `buttons_want` holds the
true state, `plat_buttons_sync()` copies the true state in after
every `app_frame`/`app_input_only` in both main loops), so every tap
registers. Second, pressing **START to stop the music now also turns
AUTO PLAY off** (the firmware's own `au_stop(1)`, the K1-off-while-
playing), so the music stays stopped — AUTO PLAY used to re-stage
the set the moment the music stopped. Press START again to play;
AUTO PLAY stays off until it is turned back on from the AUTO page
(K1). START also works if the handheld reports it as a media key
(KEY_PLAYPAUSE / KEY_PLAY) instead of BTN_START. Note: the AUTO PLAY
restart hypothesis was tested and disproven — a scripted PLAY press
on v17 stopped the music and it stayed stopped (the WAV went silent
and stayed silent); the lost tap is the real cause, and the AUTO PLAY
off is belt-and-braces for the user's intent.

Everything from v17 carries over unchanged: the thirteen VIS modes
incl. GOOM, the 24 hooks at full speed, the scrollable HOOKS list,
the WARP splash, all tempos pinned at 136 BPM, AUTO PLAY on by
default, L2/R2 knob select with the selected knob's name in red, and
the v12 diagnostics (fsync per log line, 2 s heartbeat,
`SAFE_VIDEO` / `NO_AUDIO` bisect flags).

## The thirteen VIS modes

SPECTRUM, SCOPE, PLASMA, VECTOR, PLANETS, ORGANIC, TUNNEL, STARFIELD,
KALEIDOSCOPE, FIRE, RADIAL, WAVE, GOOM. **A** cycles them on the VIS
page (and plays no note there); the mode persists for the session.

## The twenty-four hooks

FLIM, HELIOSPHAN, ASSASSIN, SUPREMACY, UPRISING, SUPERMASSIVE BLACK
HOLE, CLOSE TO ME, FRIDAY I'M IN LOVE, ALONE WITH YOU, EVERYTHING YOU
ARE, STROBE, SUMMER, TWO RIGHTS, AVRIL 14TH, 1979, TONIGHT TONIGHT,
CHOP SUEY!, TOXICITY, KILLING IN THE NAME, BULLS ON PARADE, SHE SELLS
SANCTUARY, FIRE WOMAN, BACK IN BLACK, THUNDERSTRUCK.

## Install (SD card, no SSH)

Standard PortMaster layout: the launcher `.sh` sits in `roms/ports/`
itself, with its data folder beside it — not inside it.

1. **Settings (optional, do this first to keep them):** copy
   `rhinotiger.flash` out of the old `roms/ports/RhinoTiger/` folder
   somewhere safe.
2. Delete the old attempt from the card: `roms/ports/RhinoTiger/`
   and any `roms/ports/rhinotiger.sh` / `RhinoTiger.sh`.
3. Unzip **this zip directly into `roms/ports/`** — do not unzip it
   into a new folder first. You should end up with exactly:
   ```
   roms/ports/RhinoTiger.sh
   roms/ports/RhinoTiger/rhinotiger-host
   roms/ports/RhinoTiger/README.md
   ```
4. If `rhinotiger.flash` was saved in step 1, put it back into the
   new `roms/ports/RhinoTiger/` folder now, before the first launch.
   It is only read once.
5. Put the card back in the R36S and boot KNULLI.
6. Start → Game Settings → Update Gamelists (or reboot), then open
   **Ports** and launch **RhinoTiger**.

The launcher writes `launch.log` in the `RhinoTiger/` folder even if
the host never starts, and the host writes `rhinotiger-host.log`
there. Settings live in `rhinotiger.store0` / `rhinotiger.store1`.
Note: the R36S clock is wrong (it reads July 2018), so ignore the
timestamps in the logs and go by the order of the lines.

## Requirements

- Anbernic RG35XX / R36S (RK3326) running KNULLI with PortMaster.
- A microSD card (the port is an SD drop-in; nothing is flashed).
- No SSH needed.

## Proof (qemu-aarch64, same standard as v14–v17)

- **401/401 unit tests pass, 0 failures** (389 from the earlier v18
  work + 12 new: the button latch — a press+release with no sample
  in between stays latched, the release applies after the sample, a
  held button survives the sync; AUTO PLAY off on stop — PLAY while
  playing with AUTO PLAY on calls au_stop, PLAY while resting does
  not, PLAY with AUTO PLAY already off does not; KEY_PLAYPAUSE /
  KEY_PLAY map to B_PLAY).
- **Headless 5 s with no hook: 220,672 frames, peak 0.655, rms
  0.1557 — identical to v13–v17.**
- **Engine-only render bit-identical to v17** (max diff 0.0 over a
  30 s render) — the phaser never touches the engine audio.
- **Hook levels, before/after (30 s rendered, sample-wise diff vs
  engine-only):** v17 — engine-only peak 0.655, rms 0.1820;
  engine+FLIM peak 0.899, FLIM hook alone peak 0.519 (−2.0 dB vs the
  engine peak); engine+THUNDERSTRUCK peak 0.876, hook alone peak
  0.372 (−4.9 dB). v18 (level 0.07) — engine-only bit-identical to
  v17; engine+FLIM peak 0.685, FLIM hook alone peak 0.233 (**−9.0
  dB**), rms 0.0513; engine+THUNDERSTRUCK peak 0.700, hook alone
  peak 0.222 (**−9.4 dB**), rms 0.0665. Mixed peaks rise only
  +0.4 dB / +0.6 dB over the engine alone (v17: +2.7 dB / +2.5 dB).
- **Voice character (FLIM note, before/after):** attack 60 ms (was
  8 ms; first 20 ms RMS 179 vs steady 1704, ratio 0.11), release
  600 ms (was 120 ms; notes still sounding 300 ms after deselect,
  silent by 700 ms), 2nd harmonic 0.08 (was 0.40), 3 detuned
  oscillators ±7 cents at 0.35, 5 Hz vibrato ±5 cents, phaser LFO
  advances while a hook plays and resets to zero when it stops.
- **PLAY proof (headless, scripted):** v17 with AUTO PLAY on — a
  PLAY press at 10 s stops the music and it stays stopped (WAV rms
  0.20 → 0.005 → 0.000 by 16 s; AUTO PLAY re-stages the set — the
  world changes to CHROME SWARM — but does not restart playback).
  v18 — a PLAY press at 10 s logs "autoplay: PLAY pressed while
  playing — AUTO PLAY off, music stays stopped", AUTO PLAY goes off
  and stays off, the WAV goes silent (rms 0.20 → 0.005 → 0.000) and
  a second PLAY press at 20 s restarts the music (rms back to 0.19)
  with AUTO PLAY still off.
- **Drift, 30 s interactive runs** (r is the engine ratio):

  | state | r | xruns | bpm |
  |---|---|---|---|
  | SPECTRUM | 2.06 | 0 | 136 |
  | GOOM | 2.04 | 0 | 136 |
  | hook FLIM playing | 2.09 | 0 | 136 |

  **0 xruns everywhere**; bpm=136 throughout, AUTO PLAY on. The
  phaser + detune cost nothing measurable (FLIM r 2.09 vs v17's
  2.08–2.22).
- **Rotation proof (long headless qemu run, 1250 s rendered, HOOKS
  page open, AUTO PLAY on):** 1,250,000 ms rendered in 782 s wall
  (1.60x realtime), 55,125,248 audio frames, peak 1.000, rms 0.1948.
  Four ROTATE picks across four chapters: BACK IN BLACK (chapter 0,
  COLD SIGNAL), FIRE WOMAN (chapter 1, RUBBER CIRCUS), HELIOSPHAN
  (chapter 2, CHROME SWARM), SUPERMASSIVE (chapter 3, COPPER
  NERVE) — three chapter changes, no immediate repeat, the hook
  actually changes at each boundary, bpm=136 throughout, AUTO PLAY
  on. The audio kept playing throughout (music + hooks sounding).
  The order differs from the previous run (which picked HELIOSPHAN
  first), confirming the random sequence varies between runs.
- **Idle proof (scripted interactive qemu run, 120 s wall):** no
  input for 60 s → "idle: 60 s no input — screensaver on (VIS,
  cycling every 30 s)" and VIS appears (alive t=60s vis 1); the mode
  auto-cycles to SCOPE at +30 s; an input at 100 s → "idle: input —
  screensaver off, back to MAIN" and the previous page is restored
  (alive t=100s vis 0). 0 xruns, r 1.93–2.07, bpm 136.
- **PPMs viewed:** SPECTRUM with the dark-red border on a beat
  (8,768 border pixels at RGB 131,0,0 — RGB565 `0x8000` — 4 px wide;
  off-beat captures show no border, as designed); GOOM (the
  crystal-ball sphere, unchanged from v17); the HOOKS page showing
  ROTATE ON (green) and FLIM looping ("FLIM APHEX TWIN LOOPING LOOP
  1 BAR 1").
- **Clean-copy build** from the packaged tree reproduces the
  identical binary (md5 `7484fb49bec5b482b03970ba5005a9de` — the
  packaged tree's `src/rt/` is pristine and the tempo-136 patch is
  applied by `build.sh` at build time, as in v17).

## Known notes

- The GROOVE page's own TEMPO knob is not locked while AUTO PLAY is
  off — it is a manual override (an open decision, not a bug).
- Cosmetic: a small grey sliver can survive on the "ATMOS LEVEL" red
  label (the only knob name wider than the erase rect).
- Sleep inhibition and the battery monitor are only confirmed by the
  device test (qemu has no real power management or battery node);
  the qemu runs prove the code paths are exercised and absence is
  handled gracefully.
- The device log's `input:` axis-range lines are what confirm the
  thumbstick diagnosis on the handheld (whether its sticks report
  0..4095 or another range).

## Credits / licence

- **RhinoTiger v1.2** by **hacha** — GPL-3.0-only.
  Source: https://github.com/hacha/rhinotiger —
  manual: https://hacha.github.io/rhinotiger/manual/ —
  try it in a browser: https://hacha.github.io/rhinotiger/emu/
- **Goom 2k4** by Jean-Christophe Hoelt — LGPL-2.0-or-later,
  vendored from GStreamer `gst-plugins-good` 1.24.10 (`src/goom/`,
  with `COPYING`); it powers the GOOM visualisation mode.
- Port harness (`src/host.c`, `src/build.sh`, `src/unity_r36s.c`,
  `src/part_*.c`) — GPL-3.0-only.
