# WARP on the R36S — v21 (the button-reading fix)

v21 is v20 with one change: the port now reads the R36S's system buttons. Same engine, same hooks, same AUTO PLAY, same 26 VIS modes, same CALIB page, same two-step quit, same play indicator — the music itself is unchanged.

## What's new

**The buttons are read now.** On the device, START did not stop/start the music and START+SELECT did not quit — not because the buttons are broken, but because the port was not seeing them at all. The device log showed why: the R36S's gamepad ("GO-Super Gamepad") does not send the standard evdev codes for its system buttons. Instead it sends BTN_TRIGGER_HAPPY codes — 0x2c0–0x2c4 — which the host's button handler did not map, so they were logged as `input: unmapped EV_KEY code 0x2c0/0x2c1/0x2c4` and dropped. v21 maps all five:

| Code | Name | Does |
|------|------|------|
| 0x2c0 (704) | SELECT | Save + quit bit 1 (same as BTN_SELECT) |
| 0x2c1 (705) | START | Play/pause + quit bit 0 (same as BTN_START) |
| 0x2c2 (706) | L3 | Left stick click — GRID/MACRO toggle (same as BTN_THUMBL) |
| 0x2c3 (707) | R3 | Right stick click — jump to ECHO (same as BTN_THUMBR) |
| 0x2c4 (708) | FN / MENU | Global page (same as BTN_MODE) |

The standard codes (BTN_START 0x13b, BTN_SELECT 0x13a, BTN_MODE, BTN_THUMBL, BTN_THUMBR) are still mapped alongside — the port accepts both, so it still works on a device that sends the standard codes. The quit-confirmation cancel check treats 0x2c0/0x2c1 as the quit buttons too, so pressing START or SELECT while the confirmation is armed confirms it instead of cancelling it (any other press, including FN, still cancels). CALIB now shows the names START, SELECT, MENU, L3, R3 for these codes instead of bare hex.

**Please check L3 and R3 on the device.** START, SELECT and FN are high confidence — FN was confirmed on the device itself, and START/SELECT come from two independent references that agree (pocket-clawd: "its SELECT and START arrive as BTN_TRIGGER_HAPPY1/2, 704 and 705"; GrainBrick calibration SELECT→button 12, START→button 13, MENU→button 16, matching the SDL mapping back:b12/start:b13/guide:b16, and FN=708 anchors that ordering). The L3/R3 assignment (0x2c2 = left stick click, 0x2c3 = right stick click) is medium confidence — it follows the same ordering (SDL leftstick:b14/rightstick:b15) and both codes appear in the device log alongside stick deflections, but it has not been confirmed on the device. If L3 does not toggle GRID/MACRO, or R3 does not jump to ECHO, say so — the fix is a two-line swap.

**What to try first:** press START — the music should stop and the indicator should show the red circle + STOPPED; press START again and it restarts (green triangle + PLAYING). Hold START+SELECT, then press them together again within 5 seconds — it should quit cleanly back to the Ports menu. On CALIB (one SELECT right past HOOKS), press each button and check the name it shows: START, SELECT, MENU, L3, R3.

## Install

Unzip into `roms/ports/` on the SD card (same as v20 — the zip contains `RhinoTiger.sh` at its root next to the `RhinoTiger/` folder). Launch **RhinoTiger** from the PortMaster menu. Quit with START+SELECT twice (the second press within 5 seconds). If you kept a v20 install, delete the old `RhinoTiger/` folder first so no stale files survive (settings live in `rhinotiger.flash` inside it — copy that file into the new folder first if you want to keep them).

## Proof (qemu-aarch64, Cortex-A35)

- **528/528 unit tests pass** (493 v20 + 35 new: 0x2c1→B_PLAY with AUTO PLAY off on stop, 0x2c0→B_SAVE, the standard codes still work, a GO-Super dual press arms the 5 s quit and a second dual press quits with cause START+SELECT, a single 0x2c0 or 0x2c1 never arms, 0x2c4 cancels the confirmation and presses B_GLO, 0x2c2 toggles GRID/MACRO both ways, 0x2c3 presses B_FX, CALIB names all five codes, a TRIGGER_HAPPY-only gamepad is still recognised, and the new script actions `gstart`/`gselect`/`gmenu`/`gl3`/`gr3` driving the real evdev path).
- **Headless 5 s identical to v20:** 220,672 frames, peak 0.655, rms 0.1557, WAV md5 identical and frame md5 identical — the audio and render paths are untouched.
- **Drift r (steady-state windows, 30 s interactive runs, 0 xruns everywhere):** SPECTRUM 2.11–2.17, GOOM 2.19–2.26, CALIB page 2.07–2.16 — all comfortably above 1x, bpm 136 throughout. (The first window reads 4.0–8.4x — logo silence, as in every version.)
- **PLAY toggle, proven end to end on the device's own codes:** pressing 0x2c1 stops the music (`autoplay: PLAY pressed while playing — AUTO PLAY off, music stays stopped`) and the indicator shows the red circle + STOPPED; pressing 0x2c1 again restarts it — the indicator shows the green triangle + PLAYING, the engine is playing again, and the firmware itself announces the restart with its own "PLAYING" say-text (app/app.c:1049), which clears a few seconds later.
- **Two-step quit, proven end to end on the device's own codes:** the 0x2c0+0x2c1 dual press arms (`quit: START+SELECT — press again within 5 s to quit`), the confirmation box draws over the MAIN page, the second dual press within the window exits the host on its own with cause `START+SELECT` (exit 0, 0 xruns); with no second press the confirmation cancels itself at the 5 s deadline (`quit: confirmation cancelled (timeout)`) and the music carries on. A single 0x2c0 or 0x2c1 never arms the quit (0 arm lines in 12 s).
- **CALIB names, proven on the page:** the CALIB event list shows `5002 START PRESS`, `5200 SELECT PRESS`, `5400 MENU PRESS`, `5600 L3 PRESS` — names, not bare codes — and the log records `calib: key R3 0x2c3 PRESS` with `live: FX page (ECHO)` for the R3 jump and `live: mode MACRO` for the L3 toggle.
- **Clean-copy build reproduces the identical binary** (md5 below).
- **rt/ pristine:** the vendored RhinoTiger sources are byte-identical to v20. The only source changes are the host layer (the v21 reps in `assemble_host.py`, `part_calib.c`, `part_main.c`, `test_evdev.c`).

## Checksums

- Zip md5: `da5d112241e994c9c419332a52b292f6` (3,211,216 bytes, 189 files)
- Host md5: `81d0fc3e112f892d2992229ce0a70cbd` (1,618,960 bytes, ELF aarch64, max GLIBC 2.38 — runs on KNULLI's glibc 2.40)

## Known notes

- The L3/R3 assignment (0x2c2/0x2c3) is the one to confirm on the device — see "Please check L3 and R3" above.
- The EGL probe for projectM/MilkDrop is still unanswered — if it comes back GO, projectM becomes a later project; the Goom/custom modes are the way until then.
- The ArkOS test of v17 is still unanswered — if v17 runs as-is on ArkOS, this build is already universal (v21 keeps the standard BTN_START/BTN_SELECT codes mapped alongside the TRIGGER_HAPPY codes, so it should work on a device that sends the standard codes); if it fails on glibc, the host gets rebuilt against an older glibc sysroot.
