# Alpha 1 — v17 (WARP)

The v17 build of the RhinoTiger R36S port, released as **Alpha 1**.

- **Tag:** `alpha-1`
- **Title:** Alpha 1
- **Repo:** https://github.com/Mystereon/R36S-Generative-FM1-RhinoTiger-port
- **Zip:** `rhinotiger-r36s-port-v17.zip` — md5 `82f8b6c346812c4bd01a99034ec8f376`, 3,018,149 bytes, 186 files
- **Host binary:** `RhinoTiger/rhinotiger-host` — md5 `368bd90a35d139269b6bdcd470631466`, 1,487,328 bytes, ELF aarch64, max GLIBC 2.38 (device has 2.40)

RhinoTiger v1.2 by hacha (GPL-3.0) — generative psytrance firmware for
the M-VAVE FM-1 — running natively on the R36S (KNULLI / PortMaster).
It plays by itself: dark psy to hi-tech, 8 worlds, 4 macros. No
`.rfm1`, no wasm3 — the engine is compiled into `rhinotiger-host`.

## What's new in v17

**GOOM.** The VIS page has a thirteenth mode: the real Goom 2k4
visualiser (the one from Winamp/XMMS) — a glowing crystal ball of
lines and colour that changes its own patterns as the music plays.
Press **A** on the VIS page to cycle to it (last mode, after WAVE).
Goom makes its own colours, so this one picture is Goom's colours
rather than the world's — the title, beat border and info at the
bottom stay the port's own. Goom is vendored from GStreamer
`gst-plugins-good` 1.24.10 (`src/goom/`, LGPL-2.0-or-later), rendered
at 320x240 and upscaled 2x into the 640x480 frame. It costs more CPU
than the other modes, but the engine still runs at over twice
realtime (see proof below).

**Hooks at full speed.** The v15 half-time hook playback is gone.
Every hook now plays at its real speed against the 136 BPM backing —
one hook quarter = one engine beat, the 8-bar hook spans 8 engine
bars. Device testing showed the half-speed versions sounded awful;
the full-speed ones sound right. Fast motifs play fast — that is how
they are meant to sound.

**Twenty-four hooks.** The HOOKS page (one more D-pad right past VIS)
now lists FLIM and HELIOSPHAN plus 22 more: Muse (Assassin,
Supremacy, Uprising, Supermassive Black Hole), The Cure (Close To Me,
Friday I'm In Love), Deadmau5 (Alone With You, Everything You Are,
Strobe), Mogwai (Summer, Two Rights), Aphex Twin (Avril 14th),
Smashing Pumpkins (1979, Tonight Tonight), System of a Down (Chop
Suey!, Toxicity), Rage Against the Machine (Killing in the Name,
Bulls on Parade), The Cult (She Sells Sanctuary, Fire Woman), AC/DC
(Back in Black, Thunderstruck). **D-pad up/down** moves through the
list — it scrolls, 8 rows at a time, the selected hook in red — and
the selected hook loops while selected. OFF at the top is generative
only. Loop behaviour is unchanged: a hook stops cleanly (all voices
released) on deselect or page-leave.

Everything from v16 carries over unchanged: the twelve VIS modes,
the WARP splash (glowing wireframe globe, full-screen during boot),
all tempos pinned at 136 BPM, AUTO PLAY on by default, L2/R2 knob
select with the selected knob's name in red, and the v12 diagnostics
(fsync per log line, 2 s heartbeat, `SAFE_VIDEO` / `NO_AUDIO` bisect
flags).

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

## Proof (qemu-aarch64, same standard as v14/v15/v16)

- **333/333 unit tests pass, 0 failures** (238 from v16 + 95 new:
  13-mode cycle + wrap + names, GOOM renders distinctly and
  animates, A cycles WAVE→GOOM→SPECTRUM, full-speed tick mapping
  (480 hook-ticks per engine beat), FLIM loop wrap at 2432 blocks,
  all 24 hooks load and sound within one loop, D-pad cycling through
  all 24 with the list scrolling to the bottom, scrolled-list render,
  script `hook:THUNDERSTRUCK`).
- **Headless 5 s with no hook: 220,672 frames, peak 0.655, rms
  0.1557 — identical to v13/v14/v15/v16.**
- **60 s FLIM loop at full speed:** loop 1 bars 2–8, then loop 2
  bars 1–8, loop 3, loop 4 — a loop every 14.1 s (8 engine bars, not
  16). bpm=136 throughout, AUTO PLAY on, 24 clipped samples in
  5,292,032 (inaudible).
- **Drift, 30 s interactive runs, steady-state windows** (first two
  windows — logo silence and qemu warm-up — excluded; r is the
  engine ratio, present is the frame-present cost per 256-frame
  block):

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

  **0 xruns everywhere**; bpm=136 throughout, AUTO PLAY on. GOOM is
  the most expensive mode by far (~1.1 ms/block of present, ~6 ms per
  30 fps frame) and still holds r > 2.2.
- **PPMs viewed:** GOOM renders and animates (a developed
  crystal-ball sphere, unmistakably Goom, title and info chrome
  intact; two captures 2 s apart differ in 136,756 of 307,200
  pixels); the HOOKS page viewed at the top and scrolled to the
  bottom (THUNDERSTRUCK red, status line showing artist and loop).
- **Clean-copy build** from the packaged tree reproduces the
  identical binary (md5 `368bd90a35d139269b6bdcd470631466`).

## Known notes

- The GROOVE page's own TEMPO knob is not locked while AUTO PLAY is
  off — it is a manual override (an open decision, not a bug).
- Cosmetic: a small grey sliver can survive on the "ATMOS LEVEL" red
  label (the only knob name wider than the erase rect).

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
