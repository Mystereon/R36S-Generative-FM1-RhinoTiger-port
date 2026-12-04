# WARP on the R36S (KNULLI port) — v23 (the Warp rename)

Generative psytrance firmware **RhinoTiger v1.2** by hacha, running on the
R36S. It plays by itself — dark psy to hi-tech, 8 worlds, 4 macros — and
you steer it with the R36S controls.

## What's new in v23 — please read

v23 is v22 with one change: the install is renamed from RhinoTiger to
Warp. Same engine, same AUTO PLAY, same two-step quit and play
indicator, same CALIB page, same 40 VIS modes, same DX7 voices — the
music itself is unchanged, and the headless audio is bit-identical to
v22.

**What changed:** the folder is now `Warp/` (not `RhinoTiger/`), the
launcher is `Warp.sh`, the binary is `warp-host`, the host log is
`warp-host.log`, and the settings live in `warp.store0` / `warp.store1`
(a v9 `warp.flash` is read once, for migration, as before).
`launch.log` keeps its name. The repo is renamed too, to
`R36S-Generative-FM1-Warp-port` (the old URL redirects).

**Your settings carry over.** If you upgrade the way the install
steps say (copy `rhinotiger.flash` out of the old folder first, then
put it back into the new `Warp/` folder before the first launch), the
host reads it and your world and settings survive — and it copies the
file to `warp.flash` afterwards. A v22 `rhinotiger.store0` / `store1`
left in the folder is picked up the same way, so nothing is stranded
either way.

**What to try first.** Install it as `Warp` (delete the old
`RhinoTiger/` folder first, copy `rhinotiger.flash` across first if
you want your settings), launch **Warp** from Ports, and everything
should feel exactly like v22.

## What's new in v22 — please read

v22 is v21 with three changes. Same engine, same AUTO PLAY, same two-step
quit and play indicator, same CALIB page — the music itself is unchanged,
but Goom no longer stutters the audio, the VIS page has 14 new scene modes
(40 in all), and the hooks can now be played with real DX7 patches.

**Goom, tempered.** Goom was stuttering the audio on the device. The
cause is Goom's peak frame cost, not its average: measured on qemu,
a 320x240 Goom frame averages 5.3 ms but the worst frame costs 26 ms
(and 54 ms with the upscale outlier) — about nine times the 5.8 ms
audio-block budget — so a bad frame starves the audio callback.
v22 renders Goom at 160x120 (instead of 320x240) and at half rate
(15 fps instead of 30), with the existing drop-frame rule kept as a
backstop. The worst frame now costs 8.4 ms total, and the average is
about 1.4 ms. The picture is softer (a 4x upscale instead of 2x) and
moves at 15 fps, which suits Goom's slow flow — it is still Goom,
and a sustained 60-second GOOM run now has 0 xruns.

**Fourteen new VIS scene modes — 40 in all.** The VIS page now has
real places, not just abstractions: FOREST, LAKE, SKY, BEACH, DESERT,
CLUB, CAMP, FARM, CITY, OCEAN, MOUNTAINS, SPACE, RAIN, SUNSET. Each
one is a scene — a horizon, a sky, ground, and recognisable details
(trees, a tent and campfire, a disco ball and lasers, a windmill and
barn, a skyline, a lighthouse, a ringed planet) — and each has
details that move with the music: the beat makes the fire flare and
the lasers sweep, the spectrum drives one tree / building / wave /
ripple per band, and the level drives the sun, the mist, the
fireflies. A cycles through all 40 modes with wrap, and plays no
note on VIS, as before.

**DX7 voices for the hooks.** The hooks can now be played with six
real DX7 patches from the Richard_DX9 SysEx bank — DX9.10, DX9.18,
DX9.2, DX9.8, DX9.9, DX9.14 — through a 6-operator FM voice built
into the host synth (the algorithms those patches use, with their
own operator envelopes, ratios, levels, feedback and LFO). The
existing lush voice is still the default. On the HOOKS page, L1/R1
now cycle the hook voice (LUSH / DX9.10 / DX9.18 / DX9.2 / DX9.8 /
DX9.9 / DX9.14) — L1/R1 still drive the ALGO encoder on every other
page. The voice name shows in the HOOKS status line. The DX7 voices
bypass the phaser, so they sound like the raw patches.

**What to try first.** Open VIS (one SELECT right past GLOBAL) and
press A to walk through the new scenes — FOREST is first, then LAKE,
SKY, BEACH, DESERT, CLUB, CAMP, FARM, CITY, OCEAN, MOUNTAINS,
SPACE, RAIN, SUNSET. Leave it on GOOM for a minute and listen for
stutter — there should be none. On HOOKS, press L1/R1 to cycle the
voice and hear the DX7 patches on FLIM (DX9.10 and DX9.18 are the
full-level ones).

## What's new in v21 — please read

v21 is v20 with one change, and it is the one that matters most: the
buttons finally work. Same engine, same hooks, same AUTO PLAY, same 26
VIS modes, same CALIB page, same two-step quit and play indicator —
the music itself is unchanged, but START now stops and starts the
music, and START+SELECT now quits.

**The fault, and the fix.** The R36S's own gamepad does not send the
standard button codes for its system buttons. START, SELECT, the FN
button and the two stick clicks arrive as BTN_TRIGGER_HAPPY codes
(0x2c0–0x2c4), which the port was not reading — so on the device,
START did nothing and START+SELECT never fired, even though every
other button worked. The v20 CALIB log proved it (the "unmapped
EV_KEY" lines), and the CALIB page showed the codes with no names.
v21 maps those codes to the same actions as the standard ones:

- 0x2c1 = **START** — stops/starts the music (the play/pause toggle)
- 0x2c0 = **SELECT** — saves on GLOBAL, and the second half of the quit
- 0x2c4 = **FN** — the menu/glow button
- 0x2c2 = **L3** (left stick click) — toggles GRID/MACRO on the ECHO page
- 0x2c3 = **R3** (right stick click) — jumps to the ECHO page

The standard codes (BTN_START, BTN_SELECT, BTN_MODE, BTN_THUMBL,
BTN_THUMBR) are still mapped too, so the port still works on a device
that sends them. CALIB now names these buttons — START, SELECT, MENU,
L3, R3 — instead of bare codes, so the page reads properly.

**Please check L3 and R3.** The START, SELECT and FN assignments are
certain (FN was confirmed on the device). The L3/R3 pair (0x2c2/0x2c3)
is the one to confirm: press the left stick in and the grid/macro
mode should toggle; press the right stick in and the ECHO page should
open. If they feel swapped, or one of them does nothing, say so and
it is a one-line fix.

**What to try first.** Press START once: the music stops and the
indicator shows the red circle + STOPPED. Press it again: the music
restarts, green triangle + PLAYING. Hold START+SELECT: the red
confirmation box appears ("PRESS START+SELECT AGAIN TO QUIT"); press
them again within 5 seconds and you are back at the Ports menu.

## What's new in v20 — please read

v20 is v19 with two changes. Same engine, same hooks, same AUTO PLAY,
same 26 VIS modes, same CALIB page — the music itself is unchanged, but
quitting now works the way KNULLI expects, and you can finally see
whether the music is playing or stopped.

**Two-step quit — START+SELECT, then START+SELECT again.** Quitting
used to happen the instant you held START+SELECT together, with no
confirmation — and since START itself is not being read on the device
yet, it never fired at all. Now the first dual press shows a
confirmation box in the middle of the screen — "PRESS START+SELECT
AGAIN TO QUIT" — and a second dual press within 5 seconds quits
cleanly back to the Ports menu. Any other input, or the 5 seconds
running out, cancels the confirmation and returns to normal play —
and cancelling puts the music (and AUTO PLAY) back exactly as it was
before the first press, so arming the confirmation by accident never
leaves the music stopped. The clean exit is unchanged: it restores the
console blanking and auto-sleep, the CPU governor and the display,
and logs the quit cause (`START+SELECT`) as before. ESC still quits
immediately. The help text now reads "START+SEL 2x QUIT".

**Play/pause indicator — green triangle + PLAYING, red circle +
STOPPED.** The shared info block at the bottom right (where BAT and
LATCHED already live) now shows the transport state on every page: a
green triangle + "PLAYING" while the engine plays, a red circle +
"STOPPED" while it rests. It reads the engine's own play state, so it
tells the truth even when the START button does not. The toggle input
is still START itself, once the button-reading fix below lands.

**START (PLAY) — fixed in v21.** The two-step quit and the indicator
above both depend on the port actually reading START and SELECT, and
in v20 that was still the open fault: on the device, START did not
stop/start the music and START+SELECT did not quit, because the port
was not seeing the buttons. v21 is the fix for exactly that — see
"What's new in v21" above.

## What's new in v19 — please read

v19 is v18 with five changes. Same engine, same hooks, same AUTO PLAY
— the music itself is unchanged, but there are thirteen more
visualisations, a diagnostic page, the sticks work differently, the
tempo is yours to set, and the port can send MIDI clock.

**Thirteen more VIS modes — 26 in all.** A cycles through all of them
now: after GOOM come SYNTHWAVE (a striped sun over a grid road),
RADAR (a phosphor-green scope), INVADERS (the arcade formation, one
part colour per row), MAZE (a raycast maze with something stalking you
— it turns red when it gets close), VECTCUBE, HELIX, VORTEX and
LISSAJOUS (the LED cube's wireframe cube, DNA helix, black-hole vortex
and Lissajous loop, drawn as plasma balls so the edges merge into
glowing tubes), WARP and MILKDROP (MilkDrop-style feedback warp and a
full MilkDrop preset with a waveform ring), WAVEFORM (the classic
MilkDrop waveform ring), MATRIX (3-D Matrix rain that tumbles in time
with the music) and CONWAY (Conway's Game of Life, fed by the music).
The six v14 modes and the six v16 modes are untouched. The engine
still runs at over twice realtime in the heaviest mode.

**The CALIB page — what the device actually sends.** One more D-pad
right past HOOKS opens CALIB, a diagnostic page that shows every evdev
event live on screen — key name + evdev code + PRESS/RELEASE, and axis
name + raw value + min/max/centre — and logs them all (fsynced) to
`rhinotiger-host.log`. A clears the list. This is how the START problem
below gets diagnosed: if START emits something other than BTN_START,
the log shows it here instead of a silent nothing.

**The sticks are remapped.** The left stick is page-dependent now: on
the ECHO page (GRID mode) it still moves the FX cursor, exactly as
before; on the LINE_SEQ page it steps the line's STYLE (the pattern
slot — AUTO / SPARSE / RIFF); on every other page it punches in FX —
UP glitch stutter, DOWN reverse, LEFT sweep down, RIGHT sweep up
(quick flick latches, hold is momentary, same as the ECHO grid). The
right stick up/down drives the level of the selected knob (the one
L2/R2 picks); right stick left/right does nothing for now. The left
stick no longer drives knobs anywhere — that job moved to the right
stick.

**One global tempo, 50 to 250 BPM.** The v13 pin (136 everywhere) is
gone: every world and every chapter now uses one global tempo, starting
at 136, adjustable from 50 to 250 BPM. The control is the GROOVE
page's TEMPO knob (K1 on GROOVE) — turn it and the whole set follows,
engine, hooks and the VIS beat pulse together. AUTO PLAY chapter
changes no longer reset it. The log shows
`tempo: global 50..250 BPM, default 136 ...` at startup and
`tempo: t=Ns bpm=...` every 5 seconds.

**USB MIDI clock out — investigated, and the port is ready.** The port
now sends MIDI clock (0xF8, 24 ppq, with 0xFA on start and 0xFC on
stop) at the global tempo — but on stock KNULLI there is nowhere to
send it to: the kernel has no USB MIDI gadget (no
CONFIG_USB_CONFIGFS_F_MIDI, no g_midi) and no USB-MIDI host support
(no CONFIG_SND_USB_AUDIO), so no /dev/snd/midi* exists. The port
probes at startup and logs what it finds (look for `midi: probe:` in
the log), and records the clock to `midi-clock.bin` in the port folder
when there is no device — the file is the proof the clock ran. What it
would take for real clock-out: a kernel rebuild with
CONFIG_USB_CONFIGFS_F_MIDI=y plus a configfs gadget setup (a script,
not the port), or a USB MIDI interface plus a snd-usb-audio module
build.

**START (PLAY) — still under diagnosis.** The v18 latch fix did not
hold on the device: START still does not reliably stop/start the
music. The CALIB page above is the diagnostic for it — run it, press
START, and send the log (the `calib: key START ...` lines and any
`unmapped EV_KEY` lines say exactly what the button emits). No change
to START was made in v19 until those logs say what is actually wrong.

## What's new in v18 — please read

v18 is v17 with seven changes. Same engine, same 136 BPM, same 13 VIS
modes, same 24 hooks at full speed — the music itself is unchanged, but
the hooks sound different and the controls are fixed.

**The beat border is dark red now.** The VIS page's frame border used
to flash magenta on the beat; it now flashes **dark red** (half-bright
red, `0x8000`), which reads clearly against the black frame and every
mode picture. Same three-step pulse (thick on the beat, fading away
through it). Nothing else changed colour — the mode names, the VECTOR
lines and the world rainbow are as they were.

**The hooks rotate.** When AUTO PLAY is running, the host now picks a
**random hook at every chapter change** — a different one each chapter,
never the same twice in a row, so a set walks through all 24 hooks
instead of looping one forever. There is a **ROTATE** toggle on the
HOOKS page (default **ON**, shown in green; press **A** on the HOOKS
page to turn it off). ROTATE OFF is manual selection exactly as in v17.
If you pick a hook by hand while ROTATE is on, it plays until the next
chapter change, then a new random one is picked. The HOOKS page shows
the ROTATE state and whether the current hook was picked by rotation.
AUTO PLAY off means no rotation.

**The hooks sound lush and dreamy now, and quieter.** Each hook note
is three slightly detuned oscillators (±7 cents) with a near-pure
fundamental, a slow 60 ms bloom instead of a sharp onset, a long
600 ms release so notes blur into each other, a shallow 5 Hz vibrato,
and a gentle 4-stage phaser (slow 0.15 Hz sweep) on the hook bus only —
the engine audio is never touched. The mix level is down too: the
hooks now sit about 9 dB under the generative backing (they were
roughly level with it), so they float over the music instead of
dominating it. Same notes, same timing, same full speed.

**The device stays awake while the port runs.** The port disables
console blanking and the kernel auto-sleep while it runs, and restores
both when you quit (START+SELECT twice, or power). It no longer goes to sleep
mid-set.

**Battery monitor.** The info block now shows `BAT 78%` (plus `CHG`
while charging) on the VIS and HOOKS pages and in the live panel, read
from the battery every 5 seconds. If there is no battery node it shows
nothing — no error, no crash.

**Idle screensaver.** 60 seconds with no input and the port jumps to
the VIS page and starts **cycling the visualisation every 30 seconds**
through all 13 modes. Any input wakes it immediately and returns to
the page you were on. While it is cycling, **A** still cycles the mode
by hand (and resets the 30-second timer).

**The thumbsticks work now.** The stick handler was waiting for a
deflection past ±20000, but the R36S sticks report 0..4095 (centre
~2047) — so they never crossed the threshold and looked dead. The port
now reads each axis's real range and normalises it, with a ~30%
deadzone. Left stick in GRID mode moves the FX cursor; in MACRO mode
it drives the selected knob (left/right) and K2 (up/down); the right
stick is always K3/K4. The device log now prints each axis's
min/max/flat/centre at startup.

**START (PLAY) works now.** Two fixes. First, a quick tap could be
lost: the renderer runs ahead and the firmware only samples the
buttons when it is not catching up, so a press+release inside that
window was invisible and PLAY looked dead. Button presses are now
latched until the firmware has sampled them at least once, so every
tap registers. Second, pressing **START to stop the music now also
turns AUTO PLAY off**, so the music stays stopped (AUTO PLAY used to
re-stage the set the moment the music stopped). Press START again to
start the music; AUTO PLAY stays off until you turn it back on from
the AUTO page (K1). START also works if the handheld reports it as a
media key (PLAY/PLAY-PAUSE) instead of BTN_START.

## What's new in v17 — please read

v17 is v16 with three new things. Same engine, same sound, same 136 BPM,
same AUTO PLAY, same knob select — nothing about the music changed.

**GOOM.** The VIS page has a thirteenth mode: the real **Goom** visualiser
(the one from Winamp/XMMS, back in the day) — a glowing crystal ball of
lines and colour that changes its own patterns as the music plays. Press
**A** on the VIS page to cycle to it (it's the last mode, after WAVE).
Goom makes its own colours, so this one picture is Goom's colours rather
than the world's — the title, beat border and info at the bottom stay
ours. It costs a bit more CPU than the other modes, but the engine still
runs at over twice realtime.

**The hooks play at full speed now.** Device testing of v15 showed
the half-speed versions sounded awful, so FLIM (and every other
hook) now plays at its real speed against the 136 BPM backing. If
a hook sounds fast, that's how it's meant to sound.

**Twenty-four hooks.** The HOOKS page (one more D-pad right past VIS)
now has a proper list: FLIM and HELIOSPHAN, plus 22 more — Muse
(Assassin, Supremacy, Uprising, Supermassive Black Hole), The Cure
(Close To Me, Friday I'm In Love), Deadmau5 (Alone With You,
Everything You Are, Strobe), Mogwai (Summer, Two Rights), Aphex Twin
(Avril 14th), Smashing Pumpkins (1979, Tonight Tonight), System of a
Down (Chop Suey!, Toxicity), Rage Against the Machine (Killing in the
Name, Bulls on Parade), The Cult (She Sells Sanctuary, Fire Woman),
AC/DC (Back in Black, Thunderstruck). **D-pad up/down** moves through
the list (it scrolls — 8 rows at a time, the selected one in red),
and the one you pick loops while it's selected. OFF at the top is
generative only.

## What's new in v14 — please read

v14 is v13 with one new thing: a **Visualisation page**. Same engine,
same sound, same speed, same 136 BPM, same AUTO PLAY, same knob
select — nothing about the music changed.

**How to get there.** Keep pressing **D-pad right** past the last page
(GLOBAL). One more press past GLOBAL opens the visualisation page —
it takes over the whole screen. **D-pad left** from there takes you
back to GLOBAL. Any other page change (R3 to ECHO, MENU to GLOBAL,
D-pad to another page) closes it too. The log shows
`vis: VIS page on (SELECT right past GLOBAL)`.

**Thirteen pictures, one button.** The page has thirteen visual modes, all
driven by the music itself — nothing is a fixed picture. Press **A**
to change mode (on this page A does not play its note; everywhere
else A works as before):

- **SPECTRUM** — bars that dance with the music (computed from the
  sound itself) with the scrolling waveform along the top.
- **SCOPE** — the waveform big, across the whole screen.
- **PLASMA** — a flowing, glowing field that pulses with the beat.
- **VECTOR** — a line figure drawn from the left and right sound
  channels (a vectorscope: the width of the music, side to side).
- **PLANETS** — six coloured bodies orbiting a pulsing sun, faster
  on the beat, bigger when their part of the music is loud, with
  short fading trails.
- **ORGANIC** — four slowly drifting wobbly blobs that swell with
  the beat.
- **TUNNEL** — a wireframe tunnel rushing at you, faster on the beat.
- **STARFIELD** — stars flying out from the centre, bursting on the
  beat.
- **KALEIDOSCOPE** — a mirrored, slowly shifting coloured pattern
  that dances with the music.
- **FIRE** — flames rising from the bottom, taller when the bass is
  loud.
- **RADIAL** — the spectrum as a sunburst of bars around a pulsing
  centre.
- **WAVE** — an undulating 3D landscape grid, its hills following
  the waveform.
- **GOOM** — the real Goom visualiser: a glowing crystal ball of lines
  and colour that changes its own patterns with the music. Goom's own
  colours; the title, beat border and info stay ours.

The mode's name is shown at the top (`VIS PLASMA`), and it stays
until you press A again. The beat makes the frame's border flash, in
time with the music.

**What stays on screen.** The world name (in its rainbow colours),
**the current tempo** (136 by default, 50–250), AUTO PLAY on/off, the
beat count, and the selected knob's name in red — and the **right
stick up/down** adjusts the selected knob on this page. L2/R2 still
select the knob; R3 still jumps to ECHO.

**The colours are the music's own.** The bars, planets and blobs use
the world's own colours (the same six colours the firmware uses for
its parts), so they change with the world and drift with the music.
Nothing is an invented palette.

**Speed.** The pictures are drawn cheaply (the plasma is computed
small and blown up, the rest is lines and dots), and the log proves
the engine doesn't slow down: the `drift:` speed ratio stays
comfortably above 1× in every mode (measured 2.0–2.5× through an
emulator, which is slower than the real chip — the real R36S should
do better). If any mode ever dragged, it would show up there first.

The log line to look for is now `v14: gain 1.00x, tempo auto, master
4096, native (no wasm)`. Everything else in this file is unchanged
from v13 — install it the same way, and please still wait a full 15
seconds after launching before switching off.

## What's new in v13 — please read

v13 is v12 with the performance setup you asked for — same engine, same
sound, same speed, same log-survival and reset-bisect from v12. Three
changes:

**All tempos are 136 BPM, everywhere.** Every world now runs at 136
BPM, and AUTO PLAY stays at 136 too — it used to drift up towards 150
as a set went on. The log proves it: look for `tempo: pinned 136 BPM
(worlds 136 136 136 136 136 136 136 136)` near the top of
`rhinotiger-host.log`, and `tempo: t=Ns bpm=136 ...` every 5 seconds
after that. (v19: the GROOVE page's TEMPO knob is now the global tempo
control — 50..250 BPM, default 136 — and it drives the whole set.
See 'What's new in v19'.)

**AUTO PLAY is on by default.** The DJ mode that plays a set by
itself — automatic effects, fills and part changes — now starts on its
own a moment after the logo finishes, with no button needed. The log
shows `autoplay: AUTO PLAY on by default` and lists the whole set's
chapter BPMs (all 136). To turn it off, go to the AUTO page (D-pad
left/right until AUTO shows) and turn K1 down; turning K1 up starts
it again. The music itself still starts by itself after the logo, as
before — this change is only about the DJ mode being on from the
start.

**L2 / R2 now select the knob — octave +/- is gone.** The rear
flippers no longer change the octave (they did nothing useful on the
R36S). Instead, **R2 = next knob, L2 = previous knob**, cycling
K1 → K2 → K3 → K4 → K1. The knob you have selected is the one the
**left stick left/right** adjusts — and its name on the screen is
drawn in **red** so you can see which one it is. Left stick up/down
is still K2, right stick is still K3/K4. The selection only changes
what the left stick left/right does; in GRID mode the left stick
still moves the FX cursor as before. The log shows each change as
`knob: selected K2 DETAIL`.

The log line to look for is now `v13: gain 1.00x, tempo auto, master
4096, native (no wasm)`. Everything else in this file is unchanged
from v12 — install it the same way, and please still wait a full 15
seconds after launching before switching off.

## What's new in v12 — please read

v12 is v11 with two fixes, nothing else changed: same engine, same
sound, same controls, same speed. It exists because v11's run **played
music for a few seconds, then reset the whole handheld** — a full
reboot, not a bounce back to the menu — and there were **no log files
at all** in the folder afterwards.

**Why the logs vanished:** when the handheld resets like that, anything
the programs wrote that hadn't yet been flushed to the SD card is lost
— the card only gets the data when the system syncs it. The v11 run
created fresh log files, wrote into them, and the reset hit before
anything reached the card. That is also why we still don't know what
caused the reset. v12 fixes the logging first, so the next reset
cannot take the evidence with it.

**Logs now survive a reset.** The program flushes every log line to the
card the moment it writes it, and the launcher syncs everything else
every 5 seconds. There is also a new **heartbeat**: every 2 seconds the
program writes `alive: t=Ns drift r=... tempo ... xruns ...` into its
log, so the last line before a reset shows exactly how far the run got
— how many seconds in, what speed ratio, whether the tape was on, how
many glitches. If the handheld resets again, the logs WILL be there
this time: send `launch.log`, `rhinotiger-host.log` and
`holder-scan.log` as usual, plus any file starting with `pstore-` if
one appears (the launcher now also rescues the previous kernel panic
log, if the system kept one).

**Finding the cause, one variable at a time.** The most likely causes
are the new display setup (the program takes over the screen directly)
and the sound path. v12 lets you test each on its own, with no other
change:

- **Run 1 — normal v12.** Install and launch exactly as before. If
  it plays and keeps playing, the reset is gone and the logs will show
  the speed ratio and everything else. Send the logs.
- **Run 2 — safe video (only if run 1 resets again).** In the
  `RhinoTiger` folder on the card, create an empty file called
  `SAFE_VIDEO` (on a laptop: new text file, rename it to exactly
  `SAFE_VIDEO`, no extension). Launch again. The program will skip the
  display takeover entirely — screen stays as the launcher left it,
  sound and controls still live. If this run does NOT reset, the reset
  was in the display setup. Send the logs, then delete the file.
- **Run 3 — no audio (only if run 2 also resets).** Delete
  `SAFE_VIDEO`, create an empty file called `NO_AUDIO` instead, and
  launch. The program will skip sound entirely (the engine still runs,
  silently). If this run does NOT reset, the reset was in the sound
  path. Send the logs, then delete the file.

Do the runs one at a time and send the logs after each — that is what
narrows it down. The log line to look for is now `v12: gain 1.00x,
tempo auto, master 4096, native (no wasm)`. Everything else in this
file is unchanged from v11 — install it the same way, and please still
wait a full 15 seconds after launching before switching off.

## What's new in v11 — please read

v11 is v10 with a diagnostic added, nothing else changed: same engine,
same sound, same controls, same speed. It exists because v10's first
run on the handheld **hung** — the launcher text scrolled on screen,
then froze there, no bounce back to the menu — and left a 0-byte host
log with nothing in `launch.log` either, so there was no way to tell
where it stopped.

**Before the program starts, v11 proves it can start.** The launcher
now runs a quick pre-flight first: it lists the program's libraries
and runs the program's built-in `--help`, which prints its usage and
quits without touching sound or video. Both land in `launch.log`.

**The program also speaks up the moment it starts.** Its first log
lines now appear immediately — `log open, pid ...`, then the
scheduling line, then `rhinotiger-host v11 native starting` — in both
logs at once, so even if it is killed a moment later, the lines are
already written.

**What the next run will tell us:**

- **Pre-flight lines missing or cut off** (`pre-flight: ldd + --help`
  is there but no `pre-flight done` after it) → the hang is in
  starting the program itself (the system loader / libraries).
- **Pre-flight fine, but the host lines stop early** → the hang is
  in the setup after starting (sound / display / controls), and the
  last `log open` / `video:` / `alsa:` / `input:` line says exactly
  where.
- **Host lines appear and the music plays** → v10's hang was
  somewhere else, and v11's log will show the speed ratio and
  everything else as normal.

The log line to look for is now `v11: gain 1.00x, tempo auto, master
4096, native (no wasm)`. Everything else in this file is unchanged
from v10 — install it the same way, and please still wait a full 15
seconds after launching before switching off.

## What's new in v10 — please read

v9's sound worked, but the music ran at about **half speed** — the
handheld couldn't keep up, so v9 stretched time like a slow tape to
stop the glitching. v10 fixes the actual cause instead of working
around it.

**The engine is now compiled straight to ARM code.** Up to v9, the
synth ran inside a little interpreter (wasm3) that translated the
firmware's code as it went — roughly 10–50× slower than running it
directly. That interpreter is gone. v10 compiles RhinoTiger's own
source code for the R36S chip itself, the same way it is compiled
for the FM-1 it was written for — no interpreter, no translation,
no `.rfm1` module file at all. The engine is inside the program now.

**What that should mean:** full tempo, no slow-tape stretching, no
glitching from a starved sound buffer. The v9 tape workaround is
still in the program as a safety net, but it should stay off — the
log will say `tempo: mode full`. If you ever see `tempo: mode tape`
in the log, that means the chip still can't keep up, and that's the
number to report.

**The headline number is the speed ratio.** Every few seconds the
log prints a `drift:` line with the engine speed — `r=2.47` means
the engine renders 2.47× faster than real time. On the build
machine (through an emulator, which is slower than the real chip)
it measured 2.3–3.7×; the real R36S runs the code directly, so it
should do better — but the log from your handheld is the proof,
as always. Anything comfortably above 1.00× is full speed.

**Two smaller fixes in v10:**

1. **The colours are correct now.** v9 showed red and blue swapped,
   so the amber theme came out yellow-green. v10 shows the true
   colours.
2. **Volume is the engine's full level, with no boost stage.** v9
   needed a ×2 volume boost because the master was turned down;
   v10 runs the master at full (4096, the FM-1's maximum) and no
   boost, so there is nothing to distort — the 30-second test
   peaked at 0.808 with zero clipping. It is very slightly quieter
   than v9's boosted level, but clean. Volume +/− now moves in
   bigger steps, because the range is 0..4096 instead of 0..1023.

**Your v9 settings can carry over.** If your `rhinotiger.flash`
from v9 is in the folder when v11 first launches, v11 reads the
settings (world, etc.) out of it once and saves them as
`rhinotiger.store0` — then the `.flash` file is ignored from then
on. See the install steps below for how to keep it; if you don't
bother, v11 just starts fresh on COLD SIGNAL as before.

**The lines to look for** in `rhinotiger-host.log` are the new
`v11: gain 1.00x, tempo auto, master 4096, native (no wasm)` line,
`panel ready: master 4096, world N NAME`, the `drift:` lines (the
speed ratio — the headline), the `tempo:` lines (should say `mode
full`), the `gain:` lines (peak, and `clips 0`), and — only if you
kept your flash file — `store: migrated v9 flash object 0 ...`.
In `launch.log`, look for `pipewire: PIPEWIRE_LATENCY=512/48000`
and the `studio:` lines, as in v9. Please still wait a full 15
seconds after launching before switching off.

**What to listen for:** full tempo (not slow and low like v9's
tape mode), clean sound with no glitching, and the colours looking
right — amber, not yellow-green.

## Install (SD card, no SSH) — same layout as v2–v9

This zip has the standard PortMaster layout: the launcher `.sh` sits
**in `roms/ports/` itself**, with its data folder **beside** it — not
inside it.

1. **Settings (optional, do this first if you want them kept):**
   copy `rhinotiger.flash` out of the old `roms/ports/RhinoTiger/`
   folder somewhere safe. If you skip this, v23 starts fresh.
2. Delete the old attempt from the card: `roms/ports/RhinoTiger/`
   and any `roms/ports/rhinotiger.sh` / `RhinoTiger.sh`.
3. Unzip **this zip directly into `roms/ports/`** — do not unzip it
   into a new folder first. You should end up with exactly:
   ```
   roms/ports/Warp.sh
   roms/ports/Warp/warp-host
   roms/ports/Warp/README.md
   ```
   There is no `.rfm1` file any more — the engine is compiled into
   `warp-host`.
4. If you saved `rhinotiger.flash` in step 1, put it back into the
   new `roms/ports/Warp/` folder now, before the first launch.
   It is only read once; after that first launch you can delete it.
   (The host also picks up a v22 `rhinotiger.store0` / `store1` left
   in the folder, and copies a migrated `rhinotiger.flash` to
   `warp.flash` — so the settings survive either way.)
5. Put the card back in the R36S and boot KNULLI.
6. Start → Game Settings → Update Gamelists (or reboot), then open
   **Ports** and launch **Warp**.

The launcher restores the exec bit on `warp-host` on every launch
anyway (harmless belt-and-braces — the files on the card are already
executable), and it writes `launch.log` in the `Warp/` folder
even if the harness never starts — so a bounce-back is never silent.

One quirk to know when reading the logs: the R36S clock is wrong (it
says July 2018), so ignore the timestamps in `launch.log` and
`warp-host.log` and go by the order of the lines instead.

No files are written anywhere else. Settings are saved in
`warp.store0` / `warp.store1` in the `Warp/`
folder (v9's `warp.flash` is only read once, for migration — a legacy
`rhinotiger.flash` is read the same way);
the harness log is `warp-host.log` there, and the launcher log
is `launch.log`.

## If it still bounces back to the menu — or hangs

Check the card afterwards for these files in `roms/ports/Warp/`:

- **No `launch.log` at all** → the `.sh` itself never ran (wrong
  place, or EmulationStation didn't pick it up after the gamelist
  refresh). Check the layout above, exactly.
- **`launch.log` exists but no `warp-host.log`** → the launcher
  ran, the harness didn't start. Send `launch.log` — it records
  `pwd`, the file listing, and whether the host was executable.
- **Both logs exist** → the harness started. Send both logs. How to
  tell a hang from a crash:
  - **Hang:** the log just stops — no `FATAL:` line, and no
    `Warp exited (code ...)` line in `launch.log`. (v10 hung
    exactly like this: the launcher text froze on screen and the
    host log was 0 bytes.) v11's pre-flight lines narrow it down:
    no `pre-flight done, starting host now` → the hang is in
    starting the program (loader / libraries); pre-flight done but
    the host's early lines stop → the last `log open` / `video:` /
    `alsa:` / `input:` line says where it stopped.
  - **Crash:** a `FATAL:` line with a fault address and code
    address, and `launch.log` shows an exit code (139 means
    segfault).
  - The log also tells us much more:
  - the `drm:` lines say whether the display could be taken over
    (`drm: modeset ok` means the picture should be on screen);
  - the `fb:` line reports the framebuffer's `smem_len` and virtual
    resolution;
  - the `alsa:` lines show the sound outputs tried in order and
    which one worked (`alsa: libasound default, s16 stereo 44100
    Hz, period 4096, buffer 65536` when one works);
  - the `input:` lines list every controller with its type
    (`gamepad` / `keyboard` / `axes`) and its full button list;
  - `drift: ... engine ...x realtime` every 5 seconds is the
    headline — the speed ratio (v9 on this chip: ~0.4x; v11
    should be comfortably above 1x);
  - the `quitting after ... (... )` line says how it quit —
    `START+SELECT`, `ESC key`, `SIGTERM` or `SIGINT`;
  - a `FATAL:` line prints the fault address and the crashing
    code's address first, so a real crash is diagnosable.

## Controls

### Live layer

The screen is the FM-1's 240x240 display, scaled x2 on the left, plus a
**live panel** on the right: a 4x4 **punch-in FX grid** (the app's ECHO
page), a one-shot key strip, and the mode. The generative engine keeps
playing underneath; the live layer is how you play *on top of it*.

- **R3 (right stick click)** jumps to the **ECHO page** — that is where
  the keys become the FX grid. The panel shows `ECHO` in green when
  you're there; otherwise the grid is dimmed.
- **Left stick** moves the **cursor** around the 4x4 grid (one cell per
  push) — on the ECHO page in GRID mode. The cell under the cursor is
  outlined in white, and its name is shown under the grid (`07 FLANGE`).
  Off the ECHO page the left stick punches FX instead (see below).
- **A** punches the cell under the cursor. **B / X / Y** punch cells
  2 / 3 / 4 directly (the REPEAT row: `1/4T`, `1/8`, `1/8T`).
- **Quick click TOGGLES the effect: it latches on** (green border)
  **until clicked again. Long press is MOMENTARY: the effect is on
  only while you hold the button, and releases when you let go**
  (amber border while held). A long press always ends with the effect
  off, even if it was latched. Several FX can be latched at once.
- The FX are, row by row: **REPEAT** `1/4 1/4T 1/8 1/8T`, **FILTER**
  `LOW HIGH FLANGE BAND`, **SPACE** `WASH DUB FREEZE REVERSE`,
  **MOTION** `TAPE RISER STAIRS GATE`.
- **L3 (left stick click)** toggles the left stick between **GRID**
  (cursor) and **MACRO** (punch-ins) mode — on the ECHO page only. Off
  the ECHO page the left stick always punches; the right stick up/down
  is the selected knob.
- **L2 / R2** select the knob: **R2 = next knob, L2 = previous knob**
  (K1 → K2 → K3 → K4 → K1). The selected knob's name is drawn in
  **red** on the knob row, and the **right stick up/down** adjusts it.
  The left stick no longer drives knobs anywhere. The octave buttons
  are gone — L2/R2 no longer change the octave at all.
- **Left stick punch-ins (every page except ECHO/GRID and LINE_SEQ):**
  **UP** glitch stutter (STAIRS), **DOWN** reverse (REVERSE),
  **LEFT** sweep down (TAPE), **RIGHT** sweep up (RISER) — quick flick
  latches, hold is momentary, same as the ECHO grid. **On LINE_SEQ**
  the left stick steps the line's STYLE (AUTO / SPARSE / RIFF) instead
  — left/down previous, right/up next.
- **A / B / X / Y** are also the one-shot keys F3 / G3 / A3 / B3: off
  the ECHO page they throw one-shot events into the music; on it they
  are the FX punches above.

| R36S | FM-1 panel | What it does |
|---|---|---|
| START | PLAY | start / stop the sequencer. **Stopping the music also turns AUTO PLAY off**, so it stays stopped (press START again to play; AUTO PLAY stays off until you turn it back on from the AUTO page). |
| SELECT | SAVE | break (drop) on most pages; **on the GLOBAL page: saves settings** |
| A | white key under cursor | punch FX cell (click = latch, hold = momentary). **On the VIS page: cycles the visual mode** (SPECTRUM → SCOPE → PLASMA → VECTOR → PLANETS → ORGANIC → TUNNEL → STARFIELD → KALEIDOSCOPE → FIRE → RADIAL → WAVE → GOOM → SYNTHWAVE → RADAR → INVADERS → MAZE → VECTCUBE → HELIX → VORTEX → LISSAJOUS → WARP → WAVEFORM → MILKDROP → MATRIX → CONWAY → FOREST → LAKE → SKY → BEACH → DESERT → CLUB → CAMP → FARM → CITY → OCEAN → MOUNTAINS → SPACE → RAIN → SUNSET → back) and plays no note. **On the HOOKS page: toggles ROTATE** (random hook each AUTO PLAY chapter) and plays no note. **On the CALIB page: clears the event list.** |
| B / X / Y | white keys G3 / A3 / B3 | punch FX cells 2 / 3 / 4 (same click/hold rule) |
| L1 / R1 | ALGO encoder - / + | kit / type |
| L2 / R2 | - | **select the knob**: R2 = next knob, L2 = previous knob (K1 → K2 → K3 → K4 → K1). The selected knob's name goes **red**; the left stick left/right adjusts it. Octave +/- is unmapped. |
| D-pad left / right | SELECT encoder - / + | page — one more right past GLOBAL opens the **VIS page**, then **HOOKS**, then **CALIB**; left steps back the same way |
| D-pad up / down | PRESET encoder - / + | **world** (COLD SIGNAL, RUBBER CIRCUS, ...). **On the HOOKS page: selects the hook** (the list scrolls, selected in red). |
| Left stick | grid cursor / STYLE / FX punches | **ECHO/GRID:** move the FX cursor. **LINE_SEQ:** step the line's STYLE (AUTO / SPARSE / RIFF). **Everywhere else:** punch FX — UP stutter, DOWN reverse, LEFT sweep down, RIGHT sweep up (click latches, hold is momentary) |
| Right stick | selected knob level | **up/down** adjusts the level of the selected knob (the one L2/R2 picks). Left/right does nothing for now. |
| L3 (left stick click) | - | toggle GRID / MACRO mode (ECHO page only — off ECHO the left stick always punches) |
| R3 (right stick click) | FX | jump to the ECHO page (the FX grid) |
| MENU | GLO | global page |
| Volume + / - | MASTER | volume |
| **START+SELECT twice** | - | **quit back to the Ports menu** (first press shows a confirmation — press again within 5 seconds to quit) |

## Test steps (first run)

1. Launch it. The WARP screen should appear within a couple of
   seconds: `COLD SIGNAL` at the top, **136 BPM**, KICK / BASS / PERC lanes.
2. The music should be playing at full tempo straight away — not slow
   and low the way v9's tape mode sounded. (Press **START** if it
   isn't playing; it plays by itself from boot.)
3. Press **D-pad up** — the world name at the top should change
   (e.g. COLD SIGNAL -> RUBBER CIRCUS) and the BPM **stay at 136**.
   Press it a few more times — every world is 136 now.
4. Press **D-pad left/right** until the AUTO page shows — AUTO PLAY
   should read **ON** (it starts by itself now). Leave it on.
5. Press **R2** — the knob name **DETAIL** should go red on the knob
   row, and the right stick up/down now moves DETAIL instead of
   ENERGY. Press **R2** twice more — DARK, then DRIFT, each going red
   in turn. Press **L2** — back to DARK.
6. Press **R3** — the LCD switches to the ECHO page and the right-hand
   panel shows `ECHO` in green.
7. Move the **left stick** — the white cursor should move around the
   FX grid on the right.
8. **Quick-click A** on a cell — it should latch on (green border).
   Click A again — it unlatches. **Hold A down** — the effect is on
   only while held (amber border) and stops when you let go.
9. Press **L3** — the header changes to `LIVE MACRO` and the left
   stick now punches FX instead of moving the cursor (UP stutter, DOWN
   reverse, LEFT/RIGHT sweep — quick flick latches, hold is momentary).
   The selected knob is now the right stick up/down. Press **L3** again
   — back to `LIVE GRID`, and the left stick moves the cursor again.
10. Press **START+SELECT** — a confirmation box appears in the
   middle of the screen ("PRESS START+SELECT AGAIN TO QUIT"). Press
   **START+SELECT** again within 5 seconds — it should quit back to
   the Ports menu. (Press any other button instead and the box goes
   away, back to normal play.)

## Test steps — the VIS page (v14, forty modes since v22)

11. Press **D-pad right** repeatedly until you have gone past GLOBAL
    — the visualisation page should take over the whole screen
    (`VIS SPECTRUM` at the top, bars moving with the music). Press
    **D-pad left** — back to GLOBAL.
12. On the VIS page, press **A** — the mode should change (SCOPE,
    then PLASMA, VECTOR, PLANETS, ORGANIC, TUNNEL, STARFIELD,
    KALEIDOSCOPE, FIRE, RADIAL, WAVE, GOOM, SYNTHWAVE, RADAR, INVADERS,
    MAZE, VECTCUBE, HELIX, VORTEX, LISSAJOUS, WARP, WAVEFORM, MILKDROP,
    MATRIX, CONWAY, FOREST, LAKE, SKY, BEACH, DESERT, CLUB, CAMP, FARM, CITY, OCEAN, MOUNTAINS, SPACE, RAIN, SUNSET, back to SPECTRUM), each one moving with the music,
    its name at the top. The beat should flash the frame border in time.
13. On the VIS page, press **R2** — the red knob name should change
    (K1 → K2 …), and the right stick up/down should still adjust
    it. Press **R3** — it should jump to the ECHO page, closing VIS.

## Test steps — the HOOKS page (v15, 24 hooks since v17)

14. From the VIS page, press **D-pad right** once more — the HOOKS
    page should open (a list headed `HOOKS`, OFF at the top, FLIM
    next). Press **D-pad up** — FLIM should turn red and start
    playing over the backing (at full speed, not half speed).
    Press **D-pad up** again — HELIOSPHAN, then the Muse songs,
    and so on down the list; the list should scroll as you go
    (the `ROWS a-b OF 25` readout at the top right tells you where
    you are). Pick **THUNDERSTRUCK** — it should play fast.
    Press **D-pad left** — back to VIS, and the hook should stop.
    Press **D-pad right** twice from GLOBAL to get back, pick a
    hook, then press **R3** — the hook should stop when ECHO opens.

## Test steps — v19 (CALIB, tempo, MIDI clock)

15. From the HOOKS page, press **D-pad right** once more — the CALIB
    page should open (`CALIB` at the top, `BUTTON / AXIS DIAGNOSTIC`).
    Press **START** — a line with `START` and `PRESS` should appear
    in the list, and `HELD: START` below it; release — `RELEASE`.
    Move a stick — an axis line with the raw value and the -1800..1800
    range should appear. Press **A** — the list should clear.
    Press **D-pad left** — back to HOOKS.
16. Press **D-pad left/right** until the GROOVE page shows. The first
    knob is TEMPO (136). Turn it down (K1) — the tempo should fall
    towards 50; turn it up — towards 250. The VIS beat pulse and the
    hooks should follow the new tempo. Set it back to 136.
17. After quitting, `midi-clock.bin` should exist in the port folder
    (raw MIDI clock bytes: 0xFA, then 0xF8 ticks, then 0xFC) and the
    log should have `midi: probe:` lines saying what MIDI the device
    has (expect: no MIDI device on stock KNULLI).

## Test steps — v20 (two-step quit, play indicator)

18. While the music is playing, the bottom right of the screen should
    show a green triangle + `PLAYING` (on every page — the live panel,
    VIS, HOOKS and CALIB all carry it). Press **START** — the music
    should stop and the indicator should turn into a red circle +
    `STOPPED`. Press **START** again — back to green `PLAYING`.
    (If START still does nothing on the device, the indicator still
    tells the truth — it reads the engine, not the button — and the
    CALIB step above is the one that diagnoses it.)
19. Press **START+SELECT** together — a red-bordered box should
    appear in the middle of the screen: "PRESS START+SELECT AGAIN TO
    QUIT". Press **any other button** — the box should go away and the
    music should carry on exactly as before. Press **START+SELECT**
    again — the box appears again; press **START+SELECT** a second
    time within 5 seconds — it should quit back to the Ports menu.
    Wait 5 seconds with the box up instead — it should disappear on
    its own and the music should carry on.

## What to report back

- Does the screen show? (If not: does it stay on the Ports menu, go
  black, or show something else?)
- Does it make sound, at full tempo? Through the speakers / headphones?
  Any stuttering or crackling?
- Is the tempo 136 by default in every world (D-pad up/down), and
  does it stay 136 while AUTO PLAY runs? Does the GROOVE page's TEMPO
  knob move it from 50 to 250, and does the whole set follow?
- Is AUTO PLAY on by itself on the AUTO page, with no button pressed?
- Do L2/R2 cycle the knob (K1 → K2 → K3 → K4 → K1), with the selected
  knob's name in red — and does the right stick up/down adjust it?
  Does the left stick punch FX off the ECHO page (UP stutter, DOWN
  reverse, LEFT/RIGHT sweep), and move the cursor on ECHO/GRID?
- **VIS page:** does it open (D-pad right past GLOBAL) and close
  (D-pad left)? Does **A** cycle through all forty modes, and does
  each one move with the music? Does the beat flash the border in time?
  The speed ratio (`drift:` lines) while a VIS mode is showing —
  especially PLASMA, ORGANIC, FIRE, KALEIDOSCOPE, GOOM, VECTCUBE and
  MATRIX.
- **CALIB page:** does it open (D-pad right past HOOKS)? Does START
  show up in the list when you press it — and what does the log say
  (`calib: key START ...`, any `unmapped EV_KEY` lines)?
- **MIDI clock:** is `midi-clock.bin` in the folder after a run, and
  what do the `midi: probe:` lines in the log say?
- Do the colours look right now (amber, not yellow-green)?
- Do the buttons do what the table says? Which ones don't?
- The speed ratio from the log (`drift:` lines — the `engine ...x
  realtime` number) and whether any `tempo: mode tape` line appears.
- If you kept your v9 flash file: did the `store: migrated v9 flash
  object 0` line appear, and did your world survive?
- If it quits or crashes, copy `launch.log` and
  `warp-host.log` off the card and send them.
- If a setting doesn't survive a restart (change something, go to the
  GLOBAL page with MENU, press SELECT to save, quit, relaunch), say so —
  and whether `warp.store0` exists in the folder.

## What's in this folder

| File | What it is |
|---|---|
| `../Warp.sh` | launcher (in `roms/ports/`, beside this folder) |
| `warp-host` | the harness + the RhinoTiger engine, aarch64, dynamically linked (needs `libasound.so.2` on the device — KNULLI has it — plus the kernel, `/dev/dri/card0`, `/dev/snd`, evdev) |
| `README.md` | this file |
| `LICENSE-RhinoTiger.txt` | GPL-3.0 (RhinoTiger) |
| `src/host.c`, `src/build.sh` | the harness source, so it can be reviewed and changed |
| `src/unity_r36s.c`, `src/r36s.h` | the app + graphics, compiled verbatim from RhinoTiger's sources, and the R36S screen definition |
| `src/part_*.c`, `src/assemble_host.py` | the platform layer (the ~15 functions the app needs, the panel, the store, the virtual clock), the VIS page (`src/part_vis.c`: FFT, forty modes incl. GOOM + scene modes, beat pulse), the HOOKS page (`src/part_hooks.c`: the 24 hooks at full speed, scrollable list) and the script that assembles `host.c` from the parts + the v9 harness pieces |
| `src/test_evdev.c` | 618 regression tests (run with `./build.sh test`) |
| `src/hooks/` | the 24 hook melodies (`*_core.h`, PPQ=480, 8 bars each) + `README.md` (how to add another) |
| `src/goom/` | the vendored Goom 2k4 visualiser core (GStreamer `gst-plugins-good`, LGPL-2.0-or-later) + `COPYING`; `src/goom-shim/` holds the two shim headers standing in for glib/gst |
| `src/patches/tempo-global.patch` | the v19 global tempo: one tempo, 50..250 BPM, default 136, driven by the GROOVE page's TEMPO knob. Applied by `build.sh` at build time; the vendored sources in `src/rt/` stay pristine. See `src/README.md` for the full v19 notes. |
| `src/rt/` | RhinoTiger's own sources, verbatim: `app/` (app.c, dsp/psy.c, events/fx/line/hands), `base/include` (plat.h, fastmath.h, fm1b_config.h), `base/device` (gfx.c, announce.c), `base/lib` (touch.h), the Barlow fonts + `gen_font.py` |
| `src/generated/felucca_font.h` | the generated font header (Barlow, plain format, as the device build) |
| `src/asound-arm64/` | the arm64 sound-library headers + link library the cross build needs, so the port is self-contained — `./build.sh arm64` works from this folder alone (the native build uses the system libasound2-dev instead) |

## How it works (short version)

RhinoTiger's own C sources (`app/app.c` + `app/dsp/psy.c`, verbatim
from https://github.com/hacha/rhinotiger, commit `2405ccf`) are
compiled for the R36S's ARM chip, together with a small platform
layer that provides the ~15 functions the app expects (clock,
buttons, keys, encoders, master volume, lights, MIDI stubs, a
single-core CPU stub, and the settings store as plain files), the
240x240 RGB565 screen (the app's own `gfx.c` + Barlow fonts), and
the panel over evdev. There is no interpreter and no emulator:
the code that runs on the FM-1's 320 MHz chip runs here as native
ARM code. Audio is libasound ("default" -> PipeWire on KNULLI,
with "sysdefault", "pulse" and the raw hardware as fallbacks, and
direct kernel ALSA ioctls on `/dev/snd/pcmC*D*p` as the last
resort); video is a DRM modeset on `/dev/dri/card0` (with the
framebuffer tried first); controls are evdev. The harness was built
with `aarch64-linux-gnu-gcc` 13.3.0, dynamically linked against the
toolchain's glibc 2.39 (the device has glibc 2.40 — older runs on
newer — and the build fails if any GLIBC_2.40+ symbol is required).
The engine renders in 256-frame blocks, 24-bit, at 44.1 kHz; the
app's clock is the wall clock (the virtual clock exists only for
headless testing).

## Credits / licence

- **RhinoTiger v1.2** by **hacha** — GPL-3.0-only.
  Source: https://github.com/hacha/rhinotiger —
  manual: https://hacha.github.io/rhinotiger/manual/ —
  try it in a browser: https://hacha.github.io/rhinotiger/emu/
- **Goom 2k4** by Jean-Christophe Hoelt — LGPL-2.0-or-later, vendored
  from GStreamer `gst-plugins-good` 1.24.10 (`src/goom/`, with
  `COPYING`); it powers the GOOM visualisation mode.
- Harness (`src/host.c`, `src/build.sh`, `src/unity_r36s.c`,
  `src/part_*.c`) — GPL-3.0-only.
