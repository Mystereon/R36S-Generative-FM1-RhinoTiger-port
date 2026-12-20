# Warp

Warp is a generative music instrument for the R36S and R36S Max 2 handhelds.
It is not a player and not a sequencer you programme note by note: it composes
and performs electronic music on its own — 45 engines across six tracks
(kick, bass, line, percussion, hooks and events), worlds and genres that shape
the harmony and rhythm, dancers and visual modes that react to the sound, and
a performance layer of punch-in effects. You steer it; it plays.

It runs as a PortMaster drop-in: no flashing, no firmware changes.

## Install

1. Download `Warp.zip` from the Releases page and unzip it.
2. On the card, delete any old `Warp` folder and `Warp.sh` from `Ports` first.
3. Put the fresh `Warp` folder and `Warp.sh` into `Ports`.
4. Launch **Warp** from PortMaster / Ports.

Your own samples are welcome and stay yours: drop four-bar (16-beat) WAV
breaks into `Warp/samples/breaks/`, beds into `Warp/samples/nasa/` and
`Warp/samples/loops/`, and one-shots into `Warp/samples/orations/` or the
top level of `Warp/samples/`. The bank is scanned once at boot.

## Controls, briefly

- **START** — play / pause. **D-pad** — change page / world.
- **L2 / R2** — switch which knob the stick adjusts, on every page.
- **Right stick left / right** — step the voice within the current engine.
- **FX page** — left stick walks the effects grid, **A** punches a cell in or
  out: stutters from 1/1 to 1/64 (plus triplet T variants), riser, drop,
  baby scratch and spinback.
- **Fullscreen visuals** — D-pad left / right steps the visual mode, **A**
  fires a meld pulse, the sticks steer, zoom and lean the picture.
- **GLOBAL page** — SELECT saves.

## Building from source

The source is in `src/`. `src/build.sh` builds the host
(`./build.sh arm64` for the device build); the vendored Goom visualiser in
`src/goom/` is LGPL — see its COPYING file. Everything else is covered by
the licence in `LICENSE-RhinoTiger.txt`.
