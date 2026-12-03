# Hooks — the real-music pattern data (v15)

The HOOKS page plays recognisable melodies over the generative
backing. Each hook is one header in this folder, in the PERF1
artist-seed format:

```c
typedef struct { uint16_t tick, gate; uint8_t note, velocity, role, lane; }
    artist_seed_event_t;
static const artist_seed_event_t <name>_core[] = { ... };
```

- `tick`, `gate`: PPQ=480 ticks per quarter note. The hook is 8
  bars = 15360 ticks; the player loops it at **full speed** (one
  hook quarter = 1 engine beat, so the 8 bars span 8 engine bars
  at the pinned 136 BPM). v15 played at half-time (one hook
  quarter = 2 engine beats, 68 BPM) — device testing of v15 showed
  the half-speed hooks sounded awful. The half-time mapping was
  removed in v17; do not bring it back.
- `note`: MIDI note number (the pitched roles only).
- `velocity`: 1..127 (the synth scales its peak by velocity/80).
- `role`: pad=0, bass=1, texture=2, lead=3 are **played**;
  drums=4 is **skipped** — the engine already has its own
  kick/perc, and drum pitches are not melody.
- `lane`: 255 for non-drums; ignored by the player.

## Adding another hook

1. Drop its `*_core.h` in this folder (same struct, same guard
   `ARTIST_SEED_EVENT_DEFINED` so several headers can be included
   in one file).
2. Add one row to `hook_defs[]` in `part_hooks.c` (name, artist,
   array, count) and one value to the `HOOK_*` enum — the page, the
   D-pad cycling, the script `hook:NAME` action and the loop all
   follow the table; nothing else needs to change. The name must
   not contain a comma (the script parser splits actions on
   commas).
3. Add tests in `test_evdev.c` (first-chord notes, loop wrap,
   deselect silence) and a headless run proving it loops.

## Current hooks (24 + OFF)

FLIM and HELIOSPHAN (copied verbatim from the PERF1 kit) plus the
22 Gen X hooks cut for v17 (hooks-genx/): Muse Assassin,
Supremacy, Uprising, Supermassive Black Hole; The Cure Close To
Me, Friday I'm In Love; Deadmau5 Alone With You, Everything You
Are, Strobe; Mogwai Summer, Two Rights; Aphex Twin Avril 14th;
Smashing Pumpkins 1979, Tonight Tonight; System of a Down Chop
Suey!, Toxicity; Rage Against the Machine Killing in the Name,
Bulls on Parade; The Cult She Sells Sanctuary, Fire Woman; AC/DC
Back in Black, Thunderstruck. 1,888 events across the 22; every
file passes `hooklib.py check` (range 48–84, peak simultaneous
pitched ≤ 3, ticks within 15360, sorted).

Why the host synth, not the engine: the firmware's only
note-injection point is `ps_key()` (key 0..26 = F3..G5), which
throws one-shot FM *event sounds* (white keys each a different
fixed timbre, black keys are rhythms, nothing sustains) — it
cannot play a coherent pitched melody. The LINE/BASS parts have
no note input at all. So the hook plays through the small host
synth in `part_hooks.c` (sine + 2nd harmonic, AR envelope),
mixed into the rendered PCM before gain/tape. See the header
comment in `part_hooks.c` for the full reasoning.
