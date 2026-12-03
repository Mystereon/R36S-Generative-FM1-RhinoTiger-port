# R36S Generative FM1 — RhinoTiger port

A native port of **RhinoTiger** to the **R36S** handheld (KNULLI / PortMaster).
RhinoTiger v1.2 by [hacha](https://github.com/hacha/rhinotiger) (GPL-3.0) is a
generative psytrance firmware for the M-VAVE FM-1 — it plays by itself, eight
worlds, four macros (Energy / Detail / Dark / Drift). This port compiles
RhinoTiger's own C sources natively for the R36S chip (aarch64). There is no
emulation: the `.rfm1` WASM module is gone, the engine runs at over twice
realtime, and the music plays at full speed.

**This is the Alpha release (v15, "WARP").** Everything before it was beta.

## What's in v15 Alpha

- **WARP startup splash** — a glowing wireframe globe with WARP across it,
  full-screen while the port boots (about 2.4 s), then the music starts.
- **Visualisation page (VIS)** — six audio-reactive modes, D-pad right past
  GLOBAL: SPECTRUM, SCOPE, PLASMA, VECTOR, PLANETS, ORGANIC. Press **A** on
  the VIS page to cycle them. All in the world's own colours, with a
  beat-pulse frame, world name, BPM and AUTO PLAY state.
- **Real-music hooks** — recognisable melodies playing over the generative
  backing: **FLIM** and **HELIOSPHAN** (Aphex Twin), selectable on a HOOKS
  page one step past VIS. D-pad up/down picks OFF / FLIM / HELIOSPHAN; the
  selected hook loops at half-time so it keeps its slow, dreamy feel.
- **Performance setup** — all tempos pinned to **136 BPM**; **AUTO PLAY**
  (the DJ mode) on by default; **L2/R2 select the knob** to adjust
  (K1–K4 wrap, selected knob's name in red; left stick drives it in MACRO
  mode, right stick always K3/K4).
- **Live layer** — ECHO page 4×4 punch-in FX grid (left stick navigates,
  L3 toggles GRID/MACRO, R3 jumps to ECHO, quick click latches / long press
  is momentary), START+SELECT quits.
- **Diagnostics** — per-line fsync logging with a 2 s heartbeat, and
  `SAFE_VIDEO` / `NO_AUDIO` bisect flags (empty files in the port folder).

## Install (R36S, KNULLI, PortMaster)

1. Download the release zip (`rhinotiger-r36s-port-v15.zip`) from
   [Releases](https://github.com/Mystereon/R36S-Generative-FM1-RhinoTiger-port/releases).
2. Delete the old `RhinoTiger` folder and `RhinoTiger.sh` from
   `roms/ports/` on the SD card. (If you want to keep your settings, copy
   `rhinotiger.flash` out first and put it back before the first launch.)
3. Unzip the release into `roms/ports/` and launch **RhinoTiger** from the
   PortMaster menu. It plays by itself after the logo — no button needed.

## Controls

| Input | Does |
|---|---|
| START | Play (also skips the logo wait) |
| D-pad L/R | Page (SELECT encoder): … GLOBAL → VIS → HOOKS |
| D-pad U/D | World (PRESET encoder); on the HOOKS page, picks the hook |
| L1/R1 | Algorithm |
| L2/R2 | Select the knob to adjust (K1–K4, wraps) |
| L3 | Toggle GRID / MACRO |
| R3 | Jump to the ECHO page |
| Left stick | GRID cursor, or the selected knob (MACRO mode) |
| Right stick | K3 / K4 always |
| A (on VIS) | Cycle visualisation mode (plays no note on VIS) |
| A/B/X/Y | White-key one-shots (off the ECHO page) / FX punches (on it) |
| START+SELECT | Quit |

## Build from source

Prerequisites: an aarch64 cross toolchain (`gcc-aarch64-linux-gnu`) and,
for the headless checks, `qemu-aarch64`. Native x86_64 builds need only a
C compiler + libasound.

```sh
cd src
./build.sh          # native x86_64  -> build/host-x86_64
./build.sh arm64    # aarch64, DYNAMIC (links libasound.so.2) -> build/host-aarch64
./build.sh test     # regression tests -> build/test_evdev
```

The headless check under qemu:

```sh
qemu-aarch64 build/host-aarch64 --headless 5   # 220,672 frames, ~3x realtime
```

Notes on the source tree:

- `src/host.c` is assembled from the `part_*.c` files by
  `assemble_host.py` — never edit `host.c` directly; edit a part file and
  re-run the assembler.
- The vendored firmware lives under `src/rt/` and stays pristine; the
  136 BPM pin is `src/patches/tempo-136.patch`, applied by `build.sh` at
  build time.
- `src/hooks/` holds the hook data (`flim_core.h`, `heliosphan_core.h`)
  and the format a third hook needs.
- The cross build links libasound from the bundled `src/asound-arm64/`
  headers; the `libasound.so` binaries themselves are not in this repo —
  `build.sh` falls back to the cross sysroot
  (`/usr/aarch64-linux-gnu/lib/libasound.so`, e.g. from the Debian
  `libasound2-dev:arm64` package) if the bundled copy is absent.
- The splash and font headers are bundled (`src/generated/`), so the
  build works without the splash PNG or the Barlow fonts; if they are
  missing, `build.sh` regenerates them from
  `warp-logo-indy-640x480.png` (`tools/gen_splash.py`) and the Barlow
  fonts (`rt/base/tools/gen_font.py`).

`src/README.md` is the detailed build and proof record for this version.

## Credits

- **hacha** — RhinoTiger (GPL-3.0), the engine this port is built on.
- **Warp Records** — the globe logo; the WARP splash art in this release
  is an original design in that spirit.
- Aphex Twin — FLIM and HELIOSPHAN, the first real-music hooks.
- Goom and projectM (MilkDrop) visualisations are being investigated for
  later versions; Goom's core has already been proven to fit at 320×240.

## Licence

The RhinoTiger firmware is GPL-3.0 (see `LICENSE-RhinoTiger.txt`). The
port's host code in `src/` is released under GPL-3.0 as well.
