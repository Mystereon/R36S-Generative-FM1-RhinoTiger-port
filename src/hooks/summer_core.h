/* User-supplied MIDI prototype; not current PERF-1 ABI. */
#pragma once
#include <stdint.h>
#ifndef ARTIST_SEED_EVENT_DEFINED
#define ARTIST_SEED_EVENT_DEFINED
typedef struct { uint16_t tick, gate; uint8_t note, velocity, role, lane; } artist_seed_event_t;
#endif
/* PPQ=480; bars=8. Roles: pad=0,bass=1,texture=2,lead=3,drums=4; lane255=not a drum. */
/* MOGWAI — Summer | original BPM 151 (source MIDI tempo) | source: Mogwai—Summer[MIDIfind.com].mid (PERF1 kit, Developer/artist-seeds/MOGWAI/SUMMER/) | hook bars 9-16 of the source | transposed +12 (lead 43-55 -> 55-67; low bass notes octave-shifted individually) | adopted from the PERF1 kit array (drum events dropped) */
static const artist_seed_event_t summer_core[] = {
    {0,480,57,80,3,255},
    {0,1920,57,80,1,255},
    {480,480,61,80,3,255},
    {960,480,64,80,3,255},
    {1440,480,61,80,3,255},
    {1920,480,57,80,3,255},
    {1920,1920,57,80,1,255},
    {2400,480,59,80,3,255},
    {2880,480,67,80,3,255},
    {3360,480,59,80,3,255},
    {3840,480,57,80,3,255},
    {3840,1920,57,80,1,255},
    {4320,480,61,80,3,255},
    {4800,480,64,80,3,255},
    {5280,480,61,80,3,255},
    {5760,480,57,80,3,255},
    {5760,1920,57,80,1,255},
    {6240,480,59,80,3,255},
    {6720,480,67,80,3,255},
    {7200,480,59,80,3,255},
    {7680,480,57,80,3,255},
    {7680,1920,57,80,1,255},
    {8160,480,61,80,3,255},
    {8640,480,64,80,3,255},
    {9120,480,61,80,3,255},
    {9600,480,57,80,3,255},
    {9600,1920,57,80,1,255},
    {10080,480,59,80,3,255},
    {10560,480,67,80,3,255},
    {11040,480,59,80,3,255},
    {11520,480,55,80,3,255},
    {11520,1920,55,80,1,255},
    {12000,480,59,80,3,255},
    {12480,480,62,80,3,255},
    {12960,480,59,80,3,255},
    {13440,480,57,80,3,255},
    {13440,1920,57,80,1,255},
    {13920,480,61,80,3,255},
    {14400,480,62,80,3,255},
    {14880,480,61,80,3,255},
};
