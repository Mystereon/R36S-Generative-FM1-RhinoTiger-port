# WARP on the R36S — v19 (13 more VIS modes, CALIB page, stick remap, global tempo, MIDI clock)

v19 is v18 with five changes. Same engine, same hooks, same AUTO PLAY — the music itself is unchanged.

## What's new

**Thirteen more VIS modes — 26 in all.** A cycles through all of them now: after GOOM come SYNTHWAVE (a striped sun over a grid road), RADAR (a phosphor-green scope), INVADERS (the arcade formation, one part colour per row), MAZE (a raycast maze with something stalking you — it turns red when it gets close), VECTCUBE, HELIX, VORTEX and LISSAJOUS (the LED cube's wireframe cube, DNA helix, black-hole vortex and Lissajous loop, drawn as plasma balls so the edges merge into glowing tubes), WARP and MILKDROP (MilkDrop-style feedback warp and a full MilkDrop preset with a waveform ring), WAVEFORM (the classic MilkDrop waveform ring), MATRIX (3-D Matrix rain that tumbles in time with the music) and CONWAY (Conway's Game of Life, fed by the music). The six v14 modes and the six v16 modes are untouched.

**The CALIB page — what the device actually sends.** One more D-pad right past HOOKS opens CALIB, a diagnostic page that shows every evdev event live on screen — key name + evdev code + PRESS/RELEASE, and axis name + raw value + min/max/centre — and logs them all (fsynced) to `rhinotiger-host.log`. A clears the list. This is how the START problem below gets diagnosed: if START emits something other than BTN_START, the log shows it here instead of a silent nothing.

**The sticks are remapped.** The left stick is page-dependent now: on the ECHO page (GRID mode) it still moves the FX cursor, exactly as before; on the LINE_SEQ page it steps the line's STYLE (the pattern slot — AUTO / SPARSE / RIFF); on every other page it punches in FX — UP glitch stutter, DOWN reverse, LEFT sweep down, RIGHT sweep up (quick flick latches, hold is momentary, same as the ECHO grid). The right stick up/down drives the level of the selected knob (the one L2/R2 picks); right stick left/right does nothing for now. The left stick no longer drives knobs anywhere — that job moved to the right stick.

**One global tempo, 50 to 250 BPM.** The v13 pin (136 everywhere) is gone: every world and every chapter now uses one global tempo, starting at 136, adjustable from 50 to 250 BPM. The control is the GROOVE page's TEMPO knob (K1 on GROOVE) — turn it and the whole set follows, engine, hooks and the VIS beat pulse together. AUTO PLAY chapter changes no longer reset it.

**USB MIDI clock out — investigated, and the port is ready.** The port now sends MIDI clock (0xF8, 24 ppq, with 0xFA on start and 0xFC on stop) at the global tempo — but on stock KNULLI there is nowhere to send it to: the kernel has no USB MIDI gadget (no CONFIG_USB_CONFIGFS_F_MIDI, no g_midi) and no USB-MIDI host support (no CONFIG_SND_USB_AUDIO), so no /dev/snd/midi* exists. The port probes at startup and logs what it finds (look for `midi: probe:` in the log), and records the clock to `midi-clock.bin` in the port folder when there is no device — the file is the proof the clock ran. What it would take for real clock-out: a kernel rebuild with CONFIG_USB_CONFIGFS_F_MIDI=y plus a configfs gadget setup (a script, not the port), or a USB MIDI interface plus a snd-usb-audio module build. The launcher now greps /proc/config.gz into launch.log so the device's own kernel config settles it.

**START (PLAY) — still under diagnosis.** The v18 latch fix did not hold on the device: START still does not reliably stop/start the music. The CALIB page above is the diagnostic for it — run it, press START, and send the log (the `calib: key START ...` lines and any `unmapped EV_KEY` lines say exactly what the button emits). No change to START was made in v19 until those logs say what is actually wrong.

## Install

Unzip into `roms/ports/` on the SD card (same as v18 — the zip contains `RhinoTiger.sh` at its root next to the `RhinoTiger/` folder). Launch **RhinoTiger** from the PortMaster menu. Quit with START+SELECT. If you kept a v18 install, delete the old `RhinoTiger/` folder first so no stale files survive (settings live in `rhinotiger.flash` inside it — copy that file into the new folder first if you want to keep them).

## Proof (qemu-aarch64, Cortex-A35)

- **457/457 unit tests pass** (401 v18 + 56 new/updated: the 26-mode cycle + A wrap, the stick remap incl. the ADC range/deadzone re-asserted as punches, the CALIB page chain/recording/render, the MIDI clock bytes, the new-mode renders).
- **Headless 5 s identical to v18:** 220,672 frames, peak 0.655, rms 0.1557 — the global-tempo path at the 136 default produces the identical engine state.
- **Drift r (steady-state windows, 30 s interactive runs, 0 xruns everywhere):** SPECTRUM 1.95–2.11, GOOM 2.08–2.21, VECTCUBE 2.21–2.30, MATRIX 1.93–2.21, CALIB page 2.01–2.16 — all comfortably above 1x, bpm 136 throughout. **Tempo extremes:** 50 BPM r 2.09–2.24, 250 BPM r 2.08–2.23 (alive lines confirm bpm 50 / bpm 250; the GROOVE TEMPO knob moves the whole set).
- **MIDI clock proof (headless 5 s):** `midi-clock.bin` is 171 bytes — 0xFA + 169 × 0xF8 + 0xFC, all bytes valid, exactly 24 ppq at 136 BPM (169 ticks = 7.04 beats = 3.11 s of playing). The startup probe logs `midi: probe:` lines (no device on the test system — the file fallback).
- **PPMs viewed:** VECTCUBE (the plasma-ball cube — the edges merge into glowing tubes with white-hot vertices), MATRIX (the 3-D rain, green glyph columns with trails), MILKDROP (the full preset with its waveform ring), and the CALIB page (title, subtitle, HELD row, live axis readout, footer).
- **Clean-copy build reproduces the identical binary** (md5 below).
- **rt/ pristine:** the vendored RhinoTiger sources differ from v18 only in the four tempo-global hunks (P_TEMPO −86..+114; `au.base` clamped 50..250; chapters inherit `au.base`; the AUTO PLAY tempo nudge restored with 50..250 clamps). `build.sh` applies `src/patches/tempo-global.patch` (replacing the v13 `tempo-136.patch`); the vendored tree stays untouched otherwise.

## Checksums

- Zip md5: `752e147a9d9e388a3c51f884ea3cafe3` (3,164,337 bytes, 189 files)
- Host md5: `4aa6ccbd1e20667252121ec543c26f29` (1,553,424 bytes, ELF aarch64, max GLIBC 2.38 — runs on KNULLI's glibc 2.40)

## Known notes

- The v18 PLAY fix did not hold on the device — see "START (PLAY)" above. The v18 device logs are still awaited for the re-diagnosis.
- The GROOVE page's TEMPO knob is the global tempo control now (this resolves the open v13 question about whether that knob should be locked — it drives the global tempo instead).
- The "ATMOS LEVEL" red-label cosmetic sliver from v13 is unchanged.
- The EGL probe for projectM/MilkDrop is still unanswered — if it comes back GO, projectM becomes a later project; the Goom/custom modes are the way until then.
- The ArkOS test of v17 is still unanswered — if v17 runs as-is on ArkOS, this build is already universal; if it fails on glibc, the host gets rebuilt against an older glibc sysroot.
