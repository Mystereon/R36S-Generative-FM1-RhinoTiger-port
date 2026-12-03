/* User-supplied MIDI prototype; not current PERF-1 ABI. */
#pragma once
#include <stdint.h>
#ifndef ARTIST_SEED_EVENT_DEFINED
#define ARTIST_SEED_EVENT_DEFINED
typedef struct { uint16_t tick, gate; uint8_t note, velocity, role, lane; } artist_seed_event_t;
#endif
/* PPQ=480; bars=8. Roles: pad=0,bass=1,texture=2,lead=3,drums=4; lane255=not a drum. */
/* MOGWAI — Two Rights Make One Wrong | original BPM 175 (source MIDI tempo) | source: Mogwai—TwoRightsMakesOneWrong[MIDIfind.com].mid (PERF1 kit, Developer/artist-seeds/MOGWAI/TWO_RIGHTS/) | hook bars 49-56 of the source | transposed +12 (lead 47-61 -> 59-73; low bass notes octave-shifted individually) | adopted from the PERF1 kit array (drum events dropped) */
static const artist_seed_event_t two_rights_core[] = {
    {0,1920,50,80,1,255},
    {0,480,62,80,3,255},
    {480,240,69,80,3,255},
    {720,720,73,80,3,255},
    {1440,480,69,80,3,255},
    {1920,480,62,80,3,255},
    {2400,240,69,80,3,255},
    {2640,720,73,80,3,255},
    {3360,480,69,80,3,255},
    {3840,480,62,80,3,255},
    {4320,240,69,80,3,255},
    {4560,720,73,80,3,255},
    {5280,480,69,80,3,255},
    {5760,960,57,80,1,255},
    {5760,480,62,80,3,255},
    {6240,240,69,80,3,255},
    {6480,720,73,80,3,255},
    {6720,960,56,80,1,255},
    {7200,480,69,80,3,255},
    {7680,480,59,80,3,255},
    {7680,1920,59,80,1,255},
    {8160,240,69,80,3,255},
    {8400,720,73,80,3,255},
    {9120,480,69,80,3,255},
    {9600,480,59,80,3,255},
    {10080,240,69,80,3,255},
    {10320,720,73,80,3,255},
    {11040,480,69,80,3,255},
    {11520,480,59,80,3,255},
    {12000,240,69,80,3,255},
    {12240,720,73,80,3,255},
    {12960,480,69,80,3,255},
    {13200,240,57,80,1,255},
    {13440,480,59,80,3,255},
    {13440,960,59,80,1,255},
    {13920,240,69,80,3,255},
    {14160,720,73,80,3,255},
    {14400,960,49,80,1,255},
    {14880,480,69,80,3,255},
};
