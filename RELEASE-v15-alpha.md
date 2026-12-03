# Alpha — v15 (WARP)

**Tag:** `v15-alpha`

The first Alpha release. Everything before this was beta.

The port is now WARP: the WARP splash on boot, Warp artists' hooks in the
music, and six visualisations on the VIS page.

## What's new in v15

- **WARP splash** — Indy's glowing wireframe globe logo, full-screen for
  the ~2.4 s boot, then the music starts. Launcher log lines say WARP.
- **HOOKS page** — one step past VIS (GLOBAL → VIS → HOOKS). D-pad up/down
  picks OFF / FLIM / HELIOSPHAN (Aphex Twin); the selected hook loops over
  the generative backing at half-time, so the slow originals keep their
  feel. The selected row goes red and the page shows the loop and bar.
- **Six VIS modes** (from v14) — SPECTRUM, SCOPE, PLASMA, VECTOR, PLANETS,
  ORGANIC, cycled with A on the VIS page, all audio-reactive in the world's
  colours.
- **Performance setup** — all tempos pinned to 136 BPM, AUTO PLAY on by
  default, L2/R2 select the knob to adjust (selected knob's name in red).

## Install

1. Delete the old `RhinoTiger` folder and `RhinoTiger.sh` from
   `roms/ports/` on the SD card. (Copy `rhinotiger.flash` out first if you
   want to keep your settings, and put it back before the first launch.)
2. Unzip `rhinotiger-r36s-port-v15.zip` into `roms/ports/`.
3. Launch **RhinoTiger** from the PortMaster menu. It plays by itself
   after the logo.

Requirements: R36S handheld, KNULLI firmware, PortMaster.

## Known notes

- **Avril 14th is not in v15 yet** — its melody still has to be transcribed
  from the score. FLIM and HELIOSPHAN are in; Avril follows.
- The hooks play through a small **host synth**, not the engine's voices:
  the only way to feed notes into the engine is a set of fixed one-shot
  sounds — no pitched sustained notes, and Flim's black-key notes
  (Bb/Eb) are impossible there. The host synth is mixed in with the
  engine's audio, and the visualisations can see it too.
- The **v11/v12 reset cause was never proven** from device logs (a hard
  reset loses unwritten log data). v12+ logging fsyncs every line and
  heartbeats every 2 s, so a reset now leaves evidence on the card.

## Checksums

- Zip: `rhinotiger-r36s-port-v15.zip` — md5
  `7aa7f054a968574303fdf780510514e8`, 2,850,174 bytes, 121 files.
- Host: `rhinotiger-host` — md5 `1b65544ae9c637950ef508a2f5c5bc31`,
  1,386,912 bytes (bigger than v14 — the 600 KB splash array lives in it).

## Proof

220/220 unit tests. Headless 5 s under qemu identical to v13/v14
(220,672 frames). Drift r 2.00–2.22 with a hook playing, 0 xruns.
Clean-copy build reproduces the identical binary.
