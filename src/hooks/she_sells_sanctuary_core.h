/* User-supplied MIDI prototype; not current PERF-1 ABI. */
#pragma once
#include <stdint.h>
#ifndef ARTIST_SEED_EVENT_DEFINED
#define ARTIST_SEED_EVENT_DEFINED
typedef struct { uint16_t tick, gate; uint8_t note, velocity, role, lane; } artist_seed_event_t;
#endif
/* PPQ=480; bars=8. Roles: pad=0,bass=1,texture=2,lead=3,drums=4; lane255=not a drum. */
/* The Cult - She Sells Sanctuary | original BPM 142 | source: the-cult-she-sells-sanctuary.mid (midifind.com) |
   hook bars 9-16 of the source (Crunch Guitar 1, intro riff as played with the band) | transposed 0 | 40 events, lead role 3 */
static const artist_seed_event_t she_sells_sanctuary_core[] = {
    {0,480,69,72,3,255},
    {480,240,69,72,3,255},
    {720,480,67,72,3,255},
    {1200,240,67,72,3,255},
    {1440,480,66,72,3,255},
    {1920,240,67,72,3,255},
    {2160,240,66,72,3,255},
    {2400,480,62,72,3,255},
    {2880,480,62,72,3,255},
    {3360,240,62,72,3,255},
    {3600,240,62,72,3,255},
    {3840,480,60,72,3,255},
    {4320,240,60,72,3,255},
    {4560,480,62,72,3,255},
    {5040,240,62,72,3,255},
    {5280,480,57,72,3,255},
    {5760,240,67,72,3,255},
    {6000,240,66,72,3,255},
    {6240,480,62,72,3,255},
    {6720,480,62,72,3,255},
    {7680,480,69,72,3,255},
    {8160,240,69,72,3,255},
    {8400,480,67,72,3,255},
    {8880,240,67,72,3,255},
    {9120,480,66,72,3,255},
    {9600,240,67,72,3,255},
    {9840,240,66,72,3,255},
    {10080,480,62,72,3,255},
    {10560,480,62,72,3,255},
    {11040,240,62,72,3,255},
    {11280,240,62,72,3,255},
    {11520,480,60,72,3,255},
    {12000,240,60,72,3,255},
    {12240,480,62,72,3,255},
    {12720,240,62,72,3,255},
    {12960,480,57,72,3,255},
    {13440,240,67,72,3,255},
    {13680,240,66,72,3,255},
    {13920,480,62,72,3,255},
    {14400,480,62,72,3,255},
};
