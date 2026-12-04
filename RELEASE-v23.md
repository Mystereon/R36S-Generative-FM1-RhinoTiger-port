# RELEASE v23 — the Warp rename

- **Tag:** *(to be decided)*
- **Repo:** https://github.com/Mystereon/R36S-Generative-FM1-Warp-port (new name — see below)
- **Zip:** `rhinotiger-r36s-port-v23.zip` — md5 `bd21e338ba98732ce39b6bc298a72432`, 3,328,465 bytes, 190 entries (165 files + 25 directories), `Warp.sh` at the zip root
- **Host binary:** `Warp/warp-host` — md5 `22dd51bd636c84150636ff28ebee5d5b`, 1,684,512 bytes, ELF aarch64, max GLIBC 2.38 (device has 2.40)

## What's new in v23 — please read

v23 is v22 with one change: the install is renamed from RhinoTiger to
Warp. Same engine, same AUTO PLAY, same two-step quit and play
indicator, same CALIB page, same 40 VIS modes, same DX7 voices, same
24 hooks — the music itself is unchanged, and the headless 5 s audio
is bit-identical to v22 (WAV md5
`70f0524128aa67b5d4db65ebcaf19714`, MAIN page frame md5
`6b96db56b0883d16402f918751dbbb05`).

### Renamed

- Folder `RhinoTiger/` → `Warp/`; the PortMaster menu entry is now
  **Warp**.
- Launcher `RhinoTiger.sh` → `Warp.sh` (at the zip root next to
  `Warp/`).
- Binary `rhinotiger-host` → `warp-host`.
- Host log `rhinotiger-host.log` → `warp-host.log`. The launcher log
  keeps its name, `launch.log`.
- Settings `rhinotiger.store0` / `rhinotiger.store1` →
  `warp.store0` / `warp.store1`; the v9 flash file
  `rhinotiger.flash` → `warp.flash`.
- Every other on-device name that said RhinoTiger (startup banner,
  `store:` log lines, help text, version strings) → Warp.
- The repo URL references in the tree now point at the new repo name
  (see below).

### Deliberately NOT renamed

- **The RhinoTiger credit.** The README, the release notes and the
  source still credit RhinoTiger by hacha (GPL-3.0,
  https://github.com/hacha/rhinotiger) as the firmware this port is
  built on. `LICENSE-RhinoTiger.txt` keeps its name — it is the
  RhinoTiger GPL-3.0 licence. The splash already said WARP (since
  v15) and is unchanged.
- **The GitHub repo itself.** The repo is renamed separately, by
  hand on GitHub's site (see below) — this version only updates the
  tree's references to match.
- **Nothing else.** No engine, music, control, VIS mode, DX7 voice
  or behaviour change — rename only.

### Repo rename

The repo is being renamed to **R36S-Generative-FM1-Warp-port** — the
rename itself happens on GitHub's site, not in this version. The
tree's URL references (the `Repo:` lines in the old
`RELEASE-v17-alpha-1.md` and `RELEASE-v18.md` — the only two that
carried one) now use the new name,
https://github.com/Mystereon/R36S-Generative-FM1-Warp-port. The old
URL redirects automatically, so nothing breaks either way.

### Your settings carry over (migration, not stranding)

On first run, if `warp.store0` is absent and a legacy
`rhinotiger.store0` is beside the binary, the host copies it to
`warp.store0` (and `rhinotiger.store1` → `warp.store1`). Failing
that, a legacy `rhinotiger.flash` is read the same way as
`warp.flash`, and on a successful migration it is copied to
`warp.flash` — so the folder is self-consistent afterwards. A
`warp.flash` always wins over a legacy one. Proven end to end
(qemu, real binary):

- **migA** (legacy store0 world 5 + store1 + legacy flash world 7)
  → `warp.store0` world 5, `warp.store1` present, log
  "migrated legacy rhinotiger.store0 -> warp.store0" + store1 line.
- **migB** (legacy flash only, world 7) → `warp.store0` world 7 +
  `warp.flash` copied, log "migrated v9 flash object 0" +
  "legacy rhinotiger.flash copied to warp.flash".
- **migC** (`warp.flash` world 5 + legacy flash world 7) →
  `warp.store0` world 5 (warp wins).
- **migA run 2** → "store: settings file present, v9 flash ignored",
  no re-migration, world still 5.
- Default log file confirmed as `warp-host.log`.

The install steps still say: copy `rhinotiger.flash` out of the old
folder first, delete the old folder, unzip v23, put the flash back
into the new `Warp/` folder before the first launch. Either way —
flash or store files — the settings survive.

The launcher still runs a legacy `RhinoTiger/` folder if `Warp/` is
missing (it says so in `launch.log`), so a bad unzip does not leave
you with nothing.

### CALIB page credit

The CALIB page carries a short credit line at the bottom, in amber:
"WARP - built by Ian and Indigo" — proven by a CALIB PPM
(`v23proof/ppm-CALIB-1.png`). This credit is there at Ian's
request, and it is the one place the name scrub is overridden: the
packaged README stays scrubbed (no name in it), and this release
note names it only here.

## Drive-by README fixes (not behaviour)

While the packaged README was open for the rename, three stale
facts were corrected: the VIS mode lists now say forty modes (v22's
14 scene modes were never added to them), the CALIB axis range now
says -1800..1800 (the sticks are signed, centre 0 — not 0..4095 as
the v18 note said), and the file table now lists
`src/patches/tempo-global.patch` (v19) instead of the superseded
`tempo-136.patch`, and 618 regression tests instead of 333.

## Proof

- **618/618 unit tests, 0 FAIL** (599 v22 + 19 new/updated for the
  rename: legacy store0/1 migration, legacy flash migration,
  warp.flash precedence, no re-migration, CALIB credit line + amber).
  The suite was run 5 times during the build (618/617/618/618/618
  ok); the single 617 was the known pre-existing flaky v18 rotation
  test (xorshift32 seeded from wall time + pid, also fails on the v20
  baseline) — unrelated to v23. After the final comment-only change
  the suite was run twice more: 618/618, 0 FAIL both times.
- **qemu `--help` exits 0.**
- **Headless 5 s identical to v22:** 220,672 frames, peak 0.655,
  rms 0.1557, WAV md5 `70f0524128aa67b5d4db65ebcaf19714`, MAIN PPM md5
  `6b96db56b0883d16402f918751dbbb05` — exact matches.
- **Drift (30 s interactive, qemu, 0 xruns everywhere, bpm 136):**
  SPECTRUM r 2.05–2.14, GOOM r 2.06–2.21, FOREST (mode 26) r
  2.12–2.31, CALIB r 2.07–2.18.
- **CALIB PPM viewed** (`v23proof/ppm-CALIB-1.png`): the page renders
  as before, with the amber credit at the bottom.
- **Clean-copy build reproduces the identical binary** (md5
  `22dd51bd636c84150636ff28ebee5d5b`).
- **Zip layout diffed vs v22:** same 165 files, every path the v22
  path with `RhinoTiger/` → `Warp/` (plus `rhinotiger-host` →
  `warp-host`, `RhinoTiger.sh` → `Warp.sh`); `LICENSE-RhinoTiger.txt`
  is the one name that stays. `Warp.sh` at the zip root; `bash -n`
  OK.
- **0 active `.rfm1`/wasm3 refs** (only the historical "no wasm3
  anymore" mentions and the `build.sh` guard).
- **`src/rt/` byte-identical to v22.**
- **Name scrub clean:** the name appears only in the allowed
  `assemble_host.py:504` rep needle (the historical v9 comment text
  it matches-and-removes, which never reaches `host.c`, the binary or
  any document) and in the CALIB credit string literal itself
  (`part_calib.c`, `host.c`) — the one sanctioned on-device
  exception. "Mystereon" appears only as the repo URL's account path
  in the two old release notes above. The packaged README and this
  release note carry no other name.

Source diff vs v22 is exactly 5 files (`assemble_host.py`,
`host.c`, `part_calib.c`, `part_main.c`, `part_platform.c`) +
`test_evdev.c` + READMEs + the launcher header + the binary.
`host.c` was never hand-edited — regenerated by `assemble_host.py`.
Proof artefacts: `~/workspace/rhinotiger-r36s/v23proof/`.

## What to try first

Install it as **Warp** (delete the old `RhinoTiger/` folder first,
copy `rhinotiger.flash` across first if you want your settings),
launch **Warp** from Ports, and check the CALIB page (one SELECT
right past HOOKS) — everything else should feel exactly like v22.

## Status

Not pushed, no tag — your call.
