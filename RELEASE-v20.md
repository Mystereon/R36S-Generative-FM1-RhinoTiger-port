# WARP on the R36S — v20 (two-step quit, play/pause indicator)

v20 is v19 with two changes. Same engine, same hooks, same AUTO PLAY, same 26 VIS modes, same CALIB page — the music itself is unchanged.

## What's new

**Two-step quit — START+SELECT, then START+SELECT again.** Quitting used to happen the instant you held START+SELECT together, with no confirmation — and since START itself is not being read on the device yet, it never fired at all. Now the first dual press shows a confirmation box in the middle of the screen — "PRESS START+SELECT AGAIN TO QUIT" — and a second dual press within 5 seconds quits cleanly back to the Ports menu. Any other input, or the 5 seconds running out, cancels the confirmation and returns to normal play — and cancelling puts the music (and AUTO PLAY) back exactly as it was before the first press, so arming the confirmation by accident never leaves the music stopped. The clean exit is unchanged: it restores the console blanking and auto-sleep, the CPU governor and the display, and logs the quit cause (`START+SELECT`) as before. ESC still quits immediately. The help text now reads "START+SEL 2x QUIT".

**Play/pause indicator — green triangle + PLAYING, red circle + STOPPED.** The shared info block at the bottom right (where BAT and LATCHED already live) now shows the transport state on every page: a green triangle + "PLAYING" while the engine plays, a red circle + "STOPPED" while it rests. It reads the engine's own play state, so it tells the truth even when the START button does not. The toggle input is still START itself, once the button-reading fix below lands.

**START (PLAY) — the button-reading fix still waits for the CALIB log.** The two-step quit and the indicator above both depend on the port actually reading START and SELECT, and that is still the open fault: on the device, START does not stop/start the music and START+SELECT does not quit, because the port is not seeing the buttons. The CALIB page (one SELECT right past HOOKS) is the diagnostic — open it, press START and SELECT, and send the host log (the `calib: key START ...` lines and any `unmapped EV_KEY` lines say exactly what the buttons emit). The mapping fix will follow from that log; nothing was guessed here.

## Install

Unzip into `roms/ports/` on the SD card (same as v19 — the zip contains `RhinoTiger.sh` at its root next to the `RhinoTiger/` folder). Launch **RhinoTiger** from the PortMaster menu. Quit with START+SELECT twice (the second press within 5 seconds). If you kept a v19 install, delete the old `RhinoTiger/` folder first so no stale files survive (settings live in `rhinotiger.flash` inside it — copy that file into the new folder first if you want to keep them).

## Proof (qemu-aarch64, Cortex-A35)

- **493/493 unit tests pass** (457 v19 + 36 new: the two-step quit — arm/no-quit, second press quits, other-key/stick/expiry cancel with the transport restored, single START/SELECT never arms, a dual press after expiry re-arms, ESC still quits immediately — the play indicator in both states on the live panel and the VIS page, and the script `start`/`select` actions driving the real evdev path).
- **Headless 5 s identical to v19:** 220,672 frames, peak 0.655, rms 0.1557, WAV md5 identical — the audio path is untouched. The frame differs only in the two intended places: the live-panel help line ("START+SEL 2x QUIT") and the new green PLAYING indicator.
- **Drift r (steady-state windows, 30 s interactive runs, 0 xruns everywhere):** SPECTRUM 2.08–2.22, GOOM 2.11–2.22, CALIB page 1.99–2.14 — all comfortably above 1x, bpm 136 throughout. (The first window reads 5.6–6.2x — logo silence, as in every version.)
- **Two-step quit, proven end to end on the scripted path:** the first dual press arms (`quit: START+SELECT — press again within 5 s to quit`), the confirmation draws over the MAIN page, the second dual press within the window exits the host on its own with cause `START+SELECT` (exit 0, no timeout kill); with no second press the confirmation cancels itself at the 5 s deadline (`quit: confirmation cancelled (timeout)`) and the music carries on.
- **Play indicator, proven in both states:** the live panel shows the green triangle + PLAYING while the engine plays; after a START press stops the music it shows the red circle + STOPPED (the log confirms `autoplay: PLAY pressed while playing — AUTO PLAY off, music stays stopped`); the VIS page carries the same indicator on its BPM line and CALIB carries it above the footer.
- **Clean-copy build reproduces the identical binary** (md5 below).
- **rt/ pristine:** the vendored RhinoTiger sources are byte-identical to v19. The only source changes are the host layer (the v20 reps in `assemble_host.py`, `part_main.c`, `part_vis.c`, `part_hooks.c`, `part_calib.c`, `test_evdev.c`).

## Checksums

- Zip md5: `cea0c3a22a9d8fa67ec2aae198307225` (3,206,065 bytes, 189 files)
- Host md5: `ff36a1b5e7e1a9fb163c72bf13838959` (1,618,960 bytes, ELF aarch64, max GLIBC 2.38 — runs on KNULLI's glibc 2.40)

## Known notes

- The button-reading fix (part 3) is not in v20 — it waits for the CALIB log from the device. Until it lands, the two-step quit and the play toggle will not work from START/SELECT on the device, because the port is not reading those buttons. The indicator itself works regardless: it reads the engine.
- The v18 PLAY fix did not hold on the device — see "START (PLAY)" above. The v18 device logs are still awaited for the re-diagnosis.
- The "ATMOS LEVEL" red-label cosmetic sliver from v13 is unchanged.
- The EGL probe for projectM/MilkDrop is still unanswered — if it comes back GO, projectM becomes a later project; the Goom/custom modes are the way until then.
- The ArkOS test of v17 is still unanswered — if v17 runs as-is on ArkOS, this build is already universal; if it fails on glibc, the host gets rebuilt against an older glibc sysroot.
