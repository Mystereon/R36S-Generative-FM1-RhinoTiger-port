#!/bin/bash
# WARP for the R36S (KNULLI) — launcher, v28 (NATIVE, 40 VIS modes incl.
# scene modes, WARP splash, real-music hooks at full speed — 24 hooks,
# DX7 voices, CALIB page, global tempo 50..250 BPM, USB MIDI clock out
# when the kernel offers a MIDI device, two-step quit, play/pause
# indicator, GO-Super button mapping, MACRO track + DICE page, hooks
# mix lift + key-following, 60-genre system, GLITCH knob, HOOK mixer
# track, WARP effect, dice full re-roll, nine screen themes).
# v28: seven changes — the splash is the new logo (orange taglines:
# "Open Source evolving sauce" / "made for free to free you"); the
# idle TIMEOUT knob moves from CALIB to GLOBAL K1 (OFF / 30 s / 60 s /
# 2 min / 5 min / 10 min, default 60 s, saved so it stays set; K1 was
# LIGHTS, dead on the R36S); GLOBAL K4 is a WARP amount knob (0..100,
# default 50) for the new WARP effect, which replaces FREEZE on the
# ECHO grid and in the auto-FX (spacey, phasey, flangey, sparse
# glitch chops; amount 0 = clean); the eight worlds are renamed
# (MIRE FM, ROOTROT, FROSTWIRE, BOUNCY CASTLE, HEAVY WATER, LIVE
# WIRE, CRYSTAL WASPS, QUICKSILVER — same indices, saved settings
# migrate); the DICE roll re-rolls the whole generative state (genre,
# world, macros, line style, part types, seed) and everything mixes
# in over four bars (the tempo never moves, a playing hook keeps
# playing, GENRE-LOCK is bypassed for the roll itself); four more
# screen themes (EMBER, VIOLET, FOREST, BLOOD — appended after the
# five, so a saved theme still selects the same one); and a fix:
# the idle screensaver now opens properly from any page (in v27 it
# closed again a frame later when the box had been left on GLOBAL,
# MIX, HOOKS or another page but MAIN/VIS).
# v27: two changes — the idle screensaver shows the VIS as pure picture
# (no title row, no info text, no beat border while idle; the normal VIS
# and everything on wake is unchanged), and a TIMEOUT knob on the CALIB
# page (D-pad U/D: OFF / 30 s / 60 s / 2 min / 5 min / 10 min, default
# 60 s, saved in warp.store2 so it stays set).
# v26: two changes — rotation now works on any page (a hook keeps
# playing off the HOOKS page and through the 60 s screensaver, and
# rotation picks a new hook at each AUTO PLAY chapter change whatever
# page is open); and a 7th MIX track called HOOK (slightly narrower
# strips) — K1 selects it like an engine, K2 is the hook bus level,
# K3 is the hook VOICE (LUSH / DX9.*), K4 mutes the hook bus.
# v25: three changes — one global BPM, set only by you (the GROOVE
# TEMPO knob); picking a genre never touches the tempo (its BPM is
# shown as the design tempo only) and GENRE-LOCK no longer moves the
# chapter tempo base; hooks default OFF (ROTATE defaults OFF, so no
# hook starts by itself — A on HOOKS turns rotation on); and a
# GLITCH knob on the MIX page (K3, KICK/BASS only) — a 0..100 random
# chop (1/8) / reverse / stutter amount, 0 = clean.
# v24: three new things — a MACRO track (a generative 16-step melodic
# line over the engine, with a tumbling 3D dice page that picks the
# engine + config) and smooth 2-beat crossfades; hooks brought forward
# in the mix (-7 dB) and each one now sets the key of the generated
# backing; a GENRE page with 60 genres, each a real preset, plus
# GENRE-LOCK. The DSP behind the MACRO track is a from-scratch stub
# in this build (see src/MACRO_DSP_NOTES.md) — the real
# macro-oscillator DSP is not vendored yet.
# v23: the install is named Warp — the folder is Warp/, the
# launcher Warp.sh, the binary warp-host. (Pre-Warp legacy installs
# under the old name are no longer picked up: see the folder choice
# below.)
# v12: the engine is compiled straight to ARM code now — no WASM
# interpreter, no .rfm1 module. The host runs the firmware's own C
# sources (app/app.c + app/dsp/psy.c) directly, so it should run at
# full speed instead of v9's half speed (and the slow-tape workaround
# should stay off). Everything else is v9's launcher: PIPEWIRE_LATENCY
# =512/48000 (OZMA 0.9.5's KNULLI practice), studio-mode CPU (all
# cores online, performance governor, floor raised — saved and
# restored on exit), and an amixer dump in the diagnostics.
# Flagship: one binary for KNULLI and ArkOS — the host is built
# against glibc 2.31 (Debian bullseye sysroot), so it runs on any
# device glibc >= 2.31. The launcher checks the device glibc at
# startup, logs the version and a one-line verdict to launch.log,
# and stops only if the glibc is genuinely too old (see the
# "glibc check" block below, right after the folder is chosen).
# Correct PortMaster layout: this .sh lives in roms/ports/ itself,
# with its data folder beside it: roms/ports/Warp/
#   roms/ports/Warp.sh
#   roms/ports/Warp/warp-host
# Quit from inside the app with START+SELECT.
HERE="$(cd "$(dirname "$0")" && pwd)"
# The Warp folder first, then beside the launcher itself. HOST_BIN
# is the binary to run, LOG_NAME the host log it writes. Pre-Warp
# legacy folders under the old install name are not detected.
if [ -f "$HERE/Warp/warp-host" ]; then
  CD="$HERE/Warp"; HOST_BIN="warp-host"
elif [ -f "$HERE/warp-host" ]; then
  CD="$HERE"; HOST_BIN="warp-host"
else
  CD="$HERE/Warp"; HOST_BIN="warp-host"
fi
LOG_NAME="warp-host.log"
cd "$CD" || exit 1
# --- glibc check (flagship) ---
# One binary serves KNULLI (glibc 2.40) and ArkOS (glibc 2.31+):
# the host only needs GLIBC_2.31-or-older symbols, so any device
# glibc >= 2.31 runs it. Log the device's glibc and a one-line
# verdict BEFORE anything else runs, so a too-old system is
# diagnosable from launch.log alone. Detection failure never
# blocks (unknown version -> log and continue); only a genuinely
# too-old glibc stops the launch, with the verdict logged and the
# log flushed to the card first.
GLIBC_VER=""
GLIBC_SRC=""
if command -v getconf >/dev/null 2>&1; then
  GLIBC_VER="$(getconf GNU_LIBC_VERSION 2>/dev/null | awk '{print $NF}')"
  [ -n "$GLIBC_VER" ] && GLIBC_SRC="getconf"
fi
if [ -z "$GLIBC_VER" ] && command -v ldd >/dev/null 2>&1; then
  GLIBC_VER="$(ldd --version 2>/dev/null | head -n 1 | awk '{print $NF}')"
  [ -n "$GLIBC_VER" ] && GLIBC_SRC="ldd"
fi
case "$GLIBC_VER" in
  ''|*[!0-9.]*)
    echo "glibc: could not determine the device glibc version - continuing anyway (Warp needs >= 2.31)" >> launch.log 2>&1
    ;;
  *)
    GLIBC_MAJ="${GLIBC_VER%%.*}"
    GLIBC_REST="${GLIBC_VER#*.}"
    GLIBC_MIN="${GLIBC_REST%%.*}"
    case "$GLIBC_MAJ" in ''|*[!0-9]*) GLIBC_MAJ=0 ;; esac
    case "$GLIBC_MIN" in ''|*[!0-9]*) GLIBC_MIN=0 ;; esac
    if [ "$GLIBC_MAJ" -gt 2 ] || { [ "$GLIBC_MAJ" -eq 2 ] && [ "$GLIBC_MIN" -ge 31 ]; }; then
      echo "glibc: $GLIBC_VER - OK (>= 2.31 required, via $GLIBC_SRC)" >> launch.log 2>&1
    else
      echo "glibc: $GLIBC_VER - TOO OLD, Warp needs 2.31+ (via $GLIBC_SRC); not starting" >> launch.log 2>&1
      sync 2>/dev/null || true
      exit 1
    fi
    ;;
esac
# --- end glibc check ---
# Windows/SD copies strip the Unix exec bit: restore it every launch.
chmod +x "./$HOST_BIN" 2>/dev/null
# v9: studio mode (OZMA 0.9.5's launcher practice, R36S subset).
# While the app runs: all CPU cores online, performance governor,
# minimum frequency raised to the maximum. Everything is saved and
# restored on exit (trap covers normal exit, INT, TERM, HUP).
# Best-effort only: a sysfs file that does not exist (or refuses a
# write) is logged and skipped — the launch never fails for it.
# No A133 clock values are used (those are the TrimUI Brick's chip,
# not the RK3326), no services are paused, no thermal guard: the
# governor's own thermal limits still apply.
# Disable: RT_STUDIO=0. Override the floor: RT_CPU_MIN_KHZ=<khz>.
STUDIO_CPU="/sys/devices/system/cpu"
STUDIO_TOUCHED=""   # "kind:path:old" entries, restored newest-first
studio_wr() { # file value -> 0 ok, 1 fail (logs the refusal)
  if echo "$2" > "$1" 2>/dev/null; then return 0; fi
  echo "studio: refused: cannot write '$2' to $1" >> launch.log 2>&1
  return 1
}
studio_on() {
  [ "${RT_STUDIO:-1}" = 0 ] && { echo "studio: disabled (RT_STUDIO=0)" >> launch.log 2>&1; return; }
  # cores online (cpu0 has no online file; loop the rest that exist)
  for f in "$STUDIO_CPU"/cpu[1-9]/online; do
    [ -f "$f" ] || continue
    old=$(cat "$f" 2>/dev/null)
    if [ "$old" != 1 ]; then
      if studio_wr "$f" 1; then
        STUDIO_TOUCHED="core:$f:$old $STUDIO_TOUCHED"
        _cpu=${f%/online}; _cpu=${_cpu##*cpu}
        echo "studio: cpu$_cpu online (was $old)" >> launch.log 2>&1
      fi
    fi
  done
  # governor: performance if the kernel offers it
  gov_f="$STUDIO_CPU/cpu0/cpufreq/scaling_governor"
  if [ -f "$gov_f" ]; then
    avail=$(cat "$STUDIO_CPU/cpu0/cpufreq/scaling_available_governors" 2>/dev/null)
    old_gov=$(cat "$gov_f" 2>/dev/null)
    case " $avail " in
      *" performance "*)
        if [ "$old_gov" != performance ] && studio_wr "$gov_f" performance; then
          STUDIO_TOUCHED="gov:$gov_f:$old_gov $STUDIO_TOUCHED"
          echo "studio: governor $old_gov -> performance" >> launch.log 2>&1
        elif [ "$old_gov" = performance ]; then
          echo "studio: governor already performance" >> launch.log 2>&1
        fi ;;
      *) echo "studio: performance governor not available (have: $avail)" >> launch.log 2>&1 ;;
    esac
  else
    echo "studio: no cpufreq governor file (scaling_governor absent)" >> launch.log 2>&1
  fi
  # minimum frequency: raise the floor to the ceiling (the
  # kernel's own thermal throttling still applies). An explicit
  # RT_CPU_MIN_KHZ overrides the ceiling.
  min_f="$STUDIO_CPU/cpu0/cpufreq/scaling_min_freq"
  max_f="$STUDIO_CPU/cpu0/cpufreq/scaling_max_freq"
  if [ -f "$min_f" ] && [ -f "$max_f" ]; then
    old_min=$(cat "$min_f" 2>/dev/null)
    target="${RT_CPU_MIN_KHZ:-$(cat "$max_f" 2>/dev/null)}"
    case "$target" in
      ''|*[!0-9]*) echo "studio: bad min-freq target '$target', skipping" >> launch.log 2>&1 ;;
      *)
        if [ "$old_min" = "$target" ]; then
          echo "studio: scaling_min_freq already $target kHz" >> launch.log 2>&1
        elif studio_wr "$min_f" "$target"; then
          STUDIO_TOUCHED="min:$min_f:$old_min $STUDIO_TOUCHED"
          echo "studio: scaling_min_freq $old_min -> $target kHz" >> launch.log 2>&1
        fi ;;
    esac
  else
    echo "studio: no cpufreq min/max files (scaling_min_freq absent)" >> launch.log 2>&1
  fi
}
studio_off() {
  trap - EXIT INT TERM HUP
  [ -n "$STUDIO_TOUCHED" ] || return 0
  for e in $STUDIO_TOUCHED; do
    kind=${e%%:*}; rest=${e#*:}; path=${rest%:*}; old=${rest##*:}
    if studio_wr "$path" "$old"; then
      echo "studio: restored $kind $path -> $old" >> launch.log 2>&1
    fi
  done
  STUDIO_TOUCHED=""
}
# v12: background sync loop — the v11 run ended in a FULL DEVICE
# RESET, and a hard reset loses page-cache writes that were never
# synced, so launch.log, warp-host.log and holder-scan.log all
# vanished with the run (they were fresh files; their data and even
# their directory entries never reached the SD card). The host fsyncs
# every log line now, and this loop syncs everything else (launch.log,
# the holder scan, the pstore copies) every 5 s, so at most 5 s of
# launcher output can ever be lost to a reset. Started after the
# preamble, stopped when the host exits (or by the EXIT trap). `sync`
# is a plain syscall wrapper — if the image lacks it, the loop is a
# harmless no-op (each sync is guarded).
SYNC_PID=""
sync_loop_start() {
  ( while true; do sleep 5; sync 2>/dev/null || true; done ) &
  SYNC_PID=$!
  echo "sync: background sync loop started (pid $SYNC_PID, every 5 s)" >> launch.log 2>&1
}
sync_loop_stop() {
  [ -n "$SYNC_PID" ] || return 0
  kill "$SYNC_PID" 2>/dev/null
  wait "$SYNC_PID" 2>/dev/null
  SYNC_PID=""
}
# v8: holder scan — BACKGROUND ONLY, never gates the host start. v7
# ran it inline before the host, and the v7 launch log ended right
# after the scan header with the host never starting: a scan that
# stalls (or is just slow) in the preamble blocks the whole launch
# and shows a black screen. So the scan runs in the background,
# writing holder-scan.log, and the host starts immediately whether
# the scan finishes, fails, or finds nothing. It is hard time-boxed
# (3 s via `timeout` when the image has it, else a 5 s watchdog
# kill) and writes a "holder scan done" marker when it completes —
# the marker's absence means it was cut short. The host's own
# holder scan (in warp-host.log, after the UI is up) is the
# primary mechanism now; this is only a backup.
scan_holder() {
  echo "--- audio holder scan (/dev/snd/pcmC*D*p) ---"
  for d in /proc/[0-9]*; do
    pid=${d#/proc/}
    for fd in "$d"/fd/*; do
      # -L (not only -e): an fd symlink's target may not exist here
      # (deleted node), and -e follows the link so it would skip it.
      [ -L "$fd" ] || [ -e "$fd" ] || continue
      t=$(readlink "$fd" 2>/dev/null) || continue
      case "$t" in
        /dev/snd/pcmC*D*p) echo "  $t held by pid $pid cmd: $(tr '\0' ' ' < "$d/cmdline" 2>/dev/null || echo '?')" ;;
      esac
    done
  done
  # v8: NO fuser here — it is redundant with the /proc scan above
  # and is itself a stall risk on minimal systems (v7 hung for ages
  # in exactly this section, scrolling the preamble). The /proc scan
  # alone is the diagnostic.
}
: > holder-scan.log 2>/dev/null || true   # fresh file each launch
if command -v timeout >/dev/null 2>&1; then
  ( if timeout 3 bash -c "$(declare -f scan_holder); scan_holder" >> holder-scan.log 2>&1; then
      echo "holder scan done" >> holder-scan.log
    else
      echo "holder scan: stopped early (exit $?)" >> holder-scan.log
    fi ) &
else
  ( scan_holder >> holder-scan.log 2>&1; echo "holder scan done" >> holder-scan.log ) &
  SCAN_PID=$!
  ( sleep 5; kill "$SCAN_PID" 2>/dev/null ) 2>/dev/null &
fi
{
  echo "--- WARP launch: $(date 2>/dev/null || echo unknown) ---"
  echo "pwd: $(pwd)"
  echo "launcher: $0  (HERE=$HERE)"
  ls -l
  echo "host executable? $(test -x "./$HOST_BIN" && echo YES || echo NO)"
  echo "native build (v17 WARP: no .rfm1 module — the engine is compiled in)"
  echo "snd devices:"; ls /dev/snd 2>/dev/null || echo "(no /dev/snd)"
  echo "audio holder scan: backgrounded to holder-scan.log — host starts now (the host log has the primary holder scan)"
  # v8: what audio stack is on this device? PipeWire with
  # pipewire-pulse is expected (KNULLI), and "default" should route
  # to it — list the libraries, the ALSA config that does the
  # routing, and the tools. All plain ls/cat/which: fast, never
  # blocks, never fatal.
  echo "audio libraries:"
  ls /usr/lib/libpulse* /usr/lib/libasound* /usr/lib/libpipewire* /lib/libpulse* /lib/libasound* /lib/libpipewire* /usr/lib/*/libpulse* /usr/lib/*/libasound* /usr/lib/*/libpipewire* /lib/*/libpulse* /lib/*/libasound* /lib/*/libpipewire* 2>/dev/null || echo "  (none found in /usr/lib or /lib)"
  echo "alsa config:"
  ls /etc/alsa/conf.d/ /usr/share/alsa/alsa.conf.d/ 2>/dev/null || echo "  (no conf.d dirs)"
  for f in /etc/alsa/conf.d/* /usr/share/alsa/alsa.conf.d/*; do
    [ -f "$f" ] || continue
    echo "  --- $f"
    grep -i -E "pipewire|pulse" "$f" 2>/dev/null | head -n 10 || true
  done
  echo "audio tools:"
  for t in pw-cli pactl pipewire pipewire-pulse; do
    command -v "$t" >/dev/null 2>&1 && echo "  $t: $(command -v "$t")"
  done
  echo "(end audio tools)"
  # v9: hardware mixer levels, so the next device log shows whether
  # the volume problem is the mixer rather than the app (capped at
  # 40 lines; amixer may be absent on minimal images).
  echo "mixer (amixer):"
  if command -v amixer >/dev/null 2>&1; then
    amixer 2>/dev/null | head -n 40 || echo "  (amixer produced no output)"
  else
    echo "  (no amixer)"
  fi
  ldd --version 2>/dev/null | head -1 || echo "(no ldd)"
  uname -a 2>/dev/null
  # v19: USB MIDI clock — what the kernel actually offers. The port
  # probes the same things itself, but the ground truth is the kernel
  # config: /proc/config.gz (if IKCONFIG_PROC is on) says whether the
  # MIDI gadget function and USB audio were built.
  echo "midi (USB MIDI clock):"
  echo "  /dev/snd/midi*: $(ls /dev/snd/midi* 2>/dev/null | tr '\n' ' ' || echo none)"
  echo "  /dev/snd/seq: $([ -e /dev/snd/seq ] && echo present || echo absent)"
  echo "  /sys/class/udc: $(ls /sys/class/udc 2>/dev/null | tr '\n' ' ' || echo absent)"
  echo "  /sys/kernel/config/usb_gadget: $([ -d /sys/kernel/config/usb_gadget ] && echo present || echo absent)"
  if [ -f /proc/config.gz ]; then
    echo "  /proc/config.gz (MIDI options):"
    zcat /proc/config.gz 2>/dev/null | grep -E "CONFIG_USB_CONFIGFS_F_MIDI|CONFIG_USB_F_MIDI|CONFIG_USB_G_MIDI|CONFIG_SND_USB_AUDIO|CONFIG_SND_RAWMIDI|CONFIG_SND_SEQUENCER|CONFIG_USB_CONFIGFS|CONFIG_IKCONFIG_PROC" | sed 's/^/    /' || echo "    (grep found nothing)"
  else
    echo "  /proc/config.gz: absent (kernel config not available)"
  fi
} >> launch.log 2>&1
# v12: pstore — if a previous run panicked the kernel, its log may
# survive in /sys/fs/pstore (RAM-backed, survives a reboot). Copy any
# files into this folder so they can be sent with the logs. Never
# fatal: most KNULLI images have no pstore at all.
if [ -d /sys/fs/pstore ]; then
  echo "pstore: /sys/fs/pstore present:" >> launch.log 2>&1
  ls -l /sys/fs/pstore >> launch.log 2>&1
  for pf in /sys/fs/pstore/*; do
    [ -f "$pf" ] || continue
    if cp "$pf" "./pstore-$(basename "$pf")" 2>/dev/null; then
      echo "pstore: saved $(basename "$pf") -> ./pstore-$(basename "$pf")" >> launch.log 2>&1
    else
      echo "pstore: could not copy $(basename "$pf")" >> launch.log 2>&1
    fi
  done
else
  echo "pstore: /sys/fs/pstore absent (no previous panic log available)" >> launch.log 2>&1
fi
# v12: start the background sync loop now (see sync_loop_start above)
# so everything from here on — pre-flight, host run, holder scan —
# reaches the card within 5 s even if the device resets. Flush the
# preamble itself first: it was written before the loop existed.
sync 2>/dev/null || true
sync_loop_start
# v9: PipeWire quantum (OZMA 0.9.5's KNULLI practice, device-proven
# on this R36S). Without this, PipeWire runs
# 64-frame cycles (~1.3 ms) and a slow producer starves constantly;
# OZMA uses 256/48000 (5.3 ms); we use 512/48000 (10.7 ms) because
# our producer is slower. PIPEWIRE_LATENCY is honored by the
# libasound -> PipeWire plugin when the stream is created.
# Override: set PIPEWIRE_LATENCY in the environment before launching.
export PIPEWIRE_LATENCY="${PIPEWIRE_LATENCY:-512/48000}"
if pidof pipewire >/dev/null 2>&1; then
  echo "pipewire: PIPEWIRE_LATENCY=$PIPEWIRE_LATENCY (pipewire running)" >> launch.log 2>&1
else
  echo "pipewire: PIPEWIRE_LATENCY=$PIPEWIRE_LATENCY (no pipewire process found — harmless if PipeWire is not running)" >> launch.log 2>&1
fi
# max2fix: console cursor hush. fbcon draws its blinking cursor
# into the same framebuffer memory the host presents to; on a
# system where the host presents through fb0 (dArkOS under
# EmulationStation) that cursor flashes through the picture at
# the top-left — the designer's device video showed it. Stop
# the blink while Warp runs (the host attempts the same from
# its side, and restores its own value on exit); the value
# found here is restored when the launcher exits. Best-effort:
# a missing sysfs knob or a refused write never blocks a launch.
CURSOR_BLINK_F="/sys/class/graphics/fbcon/cursor_blink"
CURSOR_BLINK_OLD=""
if [ -f "$CURSOR_BLINK_F" ]; then
  CURSOR_BLINK_OLD=$(cat "$CURSOR_BLINK_F" 2>/dev/null)
  if echo 0 > "$CURSOR_BLINK_F" 2>/dev/null; then
    echo "cursor: fbcon cursor_blink $CURSOR_BLINK_OLD -> 0 while Warp runs" >> launch.log 2>&1
  fi
fi
cursor_restore() {
  [ -n "$CURSOR_BLINK_OLD" ] && echo "$CURSOR_BLINK_OLD" > "$CURSOR_BLINK_F" 2>/dev/null
  return 0
}
# v9: studio-mode CPU on, with restore on exit (trap covers a kill
# as well as a clean exit). v12: the trap also stops the sync loop.
trap 'sync_loop_stop; studio_off; cursor_restore' EXIT INT TERM HUP
studio_on
# v11: the host takes no module argument — the engine is compiled in.
# v11 PRE-FLIGHT: v10's device run HUNG — the launcher preamble
# scrolled on screen, then froze; launch.log ends after the studio
# lines with no host output, no exit line, no trap lines, and the host
# log is 0 bytes. So before the real exec, prove the binary can even
# start: `ldd` exercises the loader + its libraries, `--help`
# exercises libc/startup up to arg parsing and exits 0 without
# touching audio/video. Both write to launch.log. If the pre-flight
# fails OR HANGS, that pins the fault to the loader/startup; if it
# returns promptly and the real host still goes silent, the hang is in
# the interactive init (app_init / DRM / ALSA / evdev) and the host's
# new early log lines show how far it gets. The real exec is still
# attempted afterwards, so one log captures both.
echo "pre-flight: ldd + --help" >> launch.log 2>&1
ldd "./$HOST_BIN" >> launch.log 2>&1
"./$HOST_BIN" --help >> launch.log 2>&1
echo "pre-flight done, starting host now" >> launch.log 2>&1
# v12: flush the pre-flight results to the card NOW, before the host
# runs — if the host then resets the device, the pre-flight is already
# safe (the background sync loop covers the rest within 5 s).
sync 2>/dev/null || true
# v12: bisect flags — one-run diagnosis only, never defaults. The v11
# run played music for a few seconds, then reset the whole handheld.
# Prime suspects are the new-in-v10 DRM modeset (kernel-touching) and
# the ALSA/PipeWire path. To test one at a time, either set the env
# var before launching (RT_SAFE_VIDEO=1 / RT_NO_AUDIO=1) or create an
# empty file in this folder named SAFE_VIDEO or NO_AUDIO (easy from a
# laptop: new text file, rename it) — delete the file to go back to
# normal. The flags are passed to the host; --safe-video skips the DRM
# modeset (fb0 mmap only, video-less if that fails), --no-audio skips
# ALSA entirely (engine renders to null).
HOST_ARGS=""
if [ "${RT_SAFE_VIDEO:-0}" = 1 ] || [ -f ./SAFE_VIDEO ]; then HOST_ARGS="$HOST_ARGS --safe-video"; fi
if [ "${RT_NO_AUDIO:-0}" = 1 ] || [ -f ./NO_AUDIO ]; then HOST_ARGS="$HOST_ARGS --no-audio"; fi
echo "host args:${HOST_ARGS:- (none)}" >> launch.log 2>&1
# shellcheck disable=SC2086  # HOST_ARGS is intentionally word-split
"./$HOST_BIN" $HOST_ARGS >> launch.log 2>&1
HOST_RC=$?
sync_loop_stop
studio_off
cursor_restore
echo "WARP exited (code $HOST_RC) at $(date 2>/dev/null || echo unknown). See launch.log and $LOG_NAME in this folder." >> launch.log 2>&1
# v8: fold the background holder scan into launch.log if it produced
# anything, so one file tells the story. holder-scan.log itself stays
# on the card either way.
if [ -s holder-scan.log ]; then
  { echo "--- holder scan (background, holder-scan.log) ---"; cat holder-scan.log; } >> launch.log 2>&1
fi
sync 2>/dev/null || true   # v12: final flush of the exit line + fold-in
sleep 2
