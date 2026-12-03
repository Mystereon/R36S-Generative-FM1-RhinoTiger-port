/* User-supplied MIDI prototype; not current PERF-1 ABI. */
#pragma once
#include <stdint.h>
#ifndef ARTIST_SEED_EVENT_DEFINED
#define ARTIST_SEED_EVENT_DEFINED
typedef struct { uint16_t tick, gate; uint8_t note, velocity, role, lane; } artist_seed_event_t;
#endif
/* PPQ=480; bars=8. Roles: pad=0,bass=1,texture=2,lead=3,drums=4; lane255=not a drum. */
/* DEADMAU5 — Strobe | original BPM 128 (kit audition BPM 120) | source: Deadmau5-Strobe.mid (PERF1 kit Sources/) | hook bars 89-96 of the source (the Organ arp, anchored at the seed-bank excerpt start) | transposed +0 | cut verbatim from the source MIDI; note: the kit seed bank (Developer/strobe-seeds/strobe_seed_bank.h 01_SOURCE_LOCK) is an EDITED version of the same excerpt — same 43 notes, but it moves a few pitches (bars 3/5) and adds/drops two notes; this file keeps the source pitches exactly as played */
static const artist_seed_event_t strobe_core[] = {
    {0,240,56,76,3,255},
    {0,240,68,76,3,255},
    {360,240,59,76,3,255},
    {360,240,71,76,3,255},
    {720,240,61,76,3,255},
    {720,240,73,76,3,255},
    {1080,240,63,76,3,255},
    {1080,240,75,76,3,255},
    {1440,240,68,76,3,255},
    {1440,240,80,76,3,255},
    {3840,240,56,76,3,255},
    {3840,240,68,76,3,255},
    {4200,240,59,76,3,255},
    {4200,240,71,76,3,255},
    {4560,240,66,76,3,255},
    {4560,240,78,76,3,255},
    {4920,240,66,76,3,255},
    {4920,240,78,76,3,255},
    {5280,240,68,76,3,255},
    {5280,240,80,76,3,255},
    {7440,240,68,76,3,255},
    {7440,240,80,76,3,255},
    {7680,240,56,76,3,255},
    {7680,240,68,76,3,255},
    {8040,240,59,76,3,255},
    {8040,240,71,76,3,255},
    {8400,240,61,76,3,255},
    {8400,240,73,76,3,255},
    {8760,240,63,76,3,255},
    {8760,240,75,76,3,255},
    {9120,240,68,76,3,255},
    {9120,240,80,76,3,255},
    {11520,240,56,76,3,255},
    {11520,240,68,76,3,255},
    {11880,240,59,76,3,255},
    {11880,240,71,76,3,255},
    {12240,240,61,76,3,255},
    {12240,240,73,76,3,255},
    {12600,240,63,76,3,255},
    {12600,240,75,76,3,255},
    {12960,240,68,76,3,255},
    {12960,240,80,76,3,255},
    {15120,240,80,76,3,255},
};
