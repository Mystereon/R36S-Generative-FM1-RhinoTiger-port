/* ------------------------------------------------------------ GENRE (v24) --- */
/* Sixty genres, one knob. The first 32 (voice call 2026-12-04 05:48-05:52,
 * in spoken order), 25 additions ("All of them, please", 05:53) and
 * 3 combos (Sci-dub plus Industrial techno and Acid techno). The full
 * spec is genres-prep/GENRES.md (the sixty presets) and
 * genres-prep/DESIGN.md (the design); this file is the table + the
 * page + the apply function.
 *
 * WHAT A GENRE IS — a preset bundle, not a label: world + global
 * tempo + root offset + 4 macros + bass shape + line style + the 6
 * part types + a short list of P_ overrides + BREAKS/BREAK_LEN/
 * BUILD_LEN + echo + a fit tag (NATIVE/STRETCH/SKETCH) + a
 * rhythm/feel tag. Applying one:
 *   1. resets ALL P_ parameters to their PAR defaults (so the knob
 *      is deterministic — picking any genre from any state gives the
 *      same result, and the order you pick genres in does not
 *      matter; without this, a previous genre's overrides would
 *      leak into the next one),
 *   2. sets the world (ps_world, from the next bar), the global
 *      tempo (P_TEMPO = BPM - 136 — all eight worlds are 136, so
 *      the v19 global tempo is the genre's BPM), the root, the
 *      macros, the part types, the bass shape and the line style,
 *   3. applies the genre's P_ overrides (in the table's order —
 *      an override wins over the macro it names; only GLITCH
 *      differs from its M line, DETAIL 85 over 80).
 * What it does NOT touch: master volume, the hook selection and DX7
 * voice (host layer), the MACRO track (v24 part 1), the VIS mode,
 * the port's own settings. Those stay as the user had them. OFF
 * means no genre has been picked — the engine is as the user left
 * it (selecting OFF changes nothing in the engine).
 *
 * THE HONEST LIMIT — the engine is a fixed 4/4 groove (kick on the
 * beat, bass K-B-B-B, hats on sixteenths, clap on 2 and 4), with no
 * swing, a Phrygian-only line and no drum-kit system (verified from
 * app/dsp/psy.c, app/dsp/line.c, app/dsp/psy.h — see DESIGN.md).
 * 26 of the sixty are SKETCH: the closest the engine gets, tagged
 * SKETCH on the page with a one-line "needs: ..." note saying
 * exactly what is missing (half-time + wobble bass for DUBSTEP, a
 * break + a reese bass for DnB, and so on). They are on the knob,
 * tagged, because the spec keeps them on the knob — but they are not the genre,
 * and the page says so. They need the v26+ rhythm-pattern layer +
 * swing + scale selector + new voices; when that lands, the table
 * is the only thing that changes.
 *
 * v36 — THE LAYER LANDED. Every genre now also carries (below,
 * genre_gram / genre_pal): a RHYTHM GRAMMAR in the engine (16th
 * masks for kick/hats/clap/bass, swing on the tick grid, drum
 * weight none/light/full, a 12-against-16 polyrhythm switch,
 * openness, per-16th bass offsets — psy.c's ps_grammar), and a
 * VOICE PALETTE of weighted preferences from the full bank, never
 * fences — drawn onto the tracks by the DICE re-roll only (v38,
 * audit F7: a hand pick applies the grammar and preserves the
 * performer's engines; v36 drew on every pick). The fixed 4/4
 * groove above is now only the DEFAULT (genre OFF): two-step
 * skips, breakbeat and DnB kick in their own places, jazz swings
 * and walks, ambient and classical play with no drums at all.
 * What remains of the old limit: the line is still Phrygian-only
 * (no scale selector), and the SKETCH tags still stand where a
 * genre wants more than grammar + palette (a true wobble LFO, a
 * chopped break) — the page still says so.
 *
 * THE PAGE — GENRE is a host-owned page, following the HOOKS
 * pattern (part_hooks.c): a scrollable list, 8 rows visible, the
 * selected row in red, the window follows the selection, a "ROWS
 * a-b OF 61" readout plus ^/v markers. 61 rows: OFF + the 60, in
 * family cycle order (PSY 7, TECHNO 8, DANCE 8, DARK 7, BASS 10,
 * DUB 4, ROCK 4, GROOVE 6, FEEL 6 — within a family, the first-pick
 * genres first in spoken order, then the additions in the order named,
 * then the combos). D-pad U/D cycles with wrap and applies the
 * genre immediately (from the next bar for the world; parameters at
 * once). L1/R1 jump by family (next/previous family's first genre).
 * A toggles GENRE-LOCK (default ON). D-pad L/R is the page
 * (SELECT encoder), as everywhere. A firmware page change closes
 * it, as with VIS/HOOKS/CALIB — but leaving the page does NOT
 * un-apply the genre (unlike a hook, which stops): the preset
 * stays in the engine until another genre is picked or the user
 * steers the knobs.
 *
 * PAGE ORDER — the genres DESIGN.md puts GENRE after HOOKS, but
 * that would move CALIB and break its 19-D-pad-rights position
 * from a fresh launch (the CALIB directions in the README and the
 * v23 proof depend on it). The coordinator's decision: GENRE goes
 * AFTER DICE instead. Final page order: GLOBAL -> VIS -> HOOKS ->
 * CALIB -> MACRO -> DICE -> GENRE (CALIB 19 D-pad rights, MACRO
 * 20, DICE 21, GENRE 22). MACRO/DICE are part 1's pages and do not
 * exist in this copy, so here GENRE is appended at the end of the
 * page list (GLOBAL -> VIS -> HOOKS -> CALIB -> GENRE, 20 D-pad
 * rights); the coordinator places it after DICE at merge. This
 * file uses only the symbolic page state (genre_active), never a
 * numeric page index, so the move is a one-line change in
 * hostpage_select_enc (part_hooks.c).
 *
 * GENRE-LOCK — A on the GENRE page, default ON. With the lock on,
 * AUTO PLAY chapters stay in the genre: the chapter generator
 * draws its world from the genre's world plus the two neighbouring
 * worlds, keeps the genre's macros as the chapter's macro base (within
 * +/-15), and keeps the chapter's key near the genre's root
 * (+/-2). The tempo is never the genre's: every chapter inherits
 * the set's tempo (au.base), which is the global BPM and moves only
 * when the TEMPO knob turns. With it off, chapters roam exactly as
 * today and the genre is only the starting point. The constraint lives in
 * app/auto.h (patches/genre-lock.patch — the vendored firmware
 * stays pristine apart from patches, as with the v19 tempo patch):
 * au_plan reads the genre_lock_* globals below, and
 * au_genre_apply() moves a running set onto a genre picked
 * mid-set (macro glide values; with the lock on, the
 * current chapter's macros too). The hook key still wins over the
 * genre's root while a hook is selected (part 2's key-following);
 * the genre's root returns when the hook is deselected.
 *
 * MODIFIED FLAG — if the user changes the world, macros or
 * root after picking a genre, the display gains a "*": "GENRE DARK
 * PSY*". The parameters stay exactly as edited — no snap-back.
 * Re-selecting the genre re-applies it cleanly. With AUTO PLAY
 * off the comparison is exact (world, macros, root against
 * the applied bundle). The tempo is not part of the comparison:
 * it is the global BPM, the user's, and a genre never sets it.
 * With AUTO PLAY on and the lock off, the
 * flag is set at the first chapter change (the engine has moved on
 * from the preset, as DESIGN.md says). With AUTO PLAY on and the
 * lock on, no flagging: the chapters stay in-genre by
 * construction, and a hand change is the hand's for AU_HOLD bars
 * then glides back — transient by design.
 *
 * PERSISTENCE — the genre index plus the GENRE-LOCK state are
 * saved in the settings store (plat_store_save, object OBJ_GENRE
 * = warp.store2 — the enum lives in app.h, added by the same
 * genre-lock patch) and re-applied on boot (genre_boot, from
 * main(), after app_init).
 *
 * ECHO-TIME FLOOR — the echo buffer (ECHO_N 20480 samples =
 * 0.464 s) fits a TIME only when the BPM is at least the TIME's
 * floor (3/16 needs BPM >= 97, 1/4T >= 86, 1/8 >= 65, 3/32 >= 48).
 * The floor is validated at runtime against the current global
 * BPM (genre_echo_time_fit, v25): a genre's TIME that needs a
 * higher BPM than the global one falls back to the longest TIME
 * that fits, and the fallback is logged. The table is still built
 * so every genre's TIME fits its own design BPM (3/16 needs
 * BPM >= 97, and the slowest genre in the sixty is DOOM METAL
 * (65 BPM), which uses 3/32 only). The engine also clamps an
 * over-long echo time to the buffer (psy.c: fm_minf(..., ECHO_N - 2)),
 * so an over-long time would degrade gracefully, never misbehave.
 * A genre with no echo override keeps the PAR defaults (FB 42,
 * TIME 3/16, LEVEL 50) — the fallback covers it too when the
 * global BPM is below 97. The unit tests check the whole table
 * against the floors, and the fallback at several global BPMs.
 */

/* part-type indices (TYPE_NAME in app/dsp/psy.c, 0-based per part) */
#define GTK_SOLID 0
#define GTK_HARD 1
#define GTK_KNOCK 2
#define GTK_ZIP 3
#define GTK_CRACK 4
#define GTB_ROUND 0
#define GTB_BITTEN 1
#define GTB_METAL 2
#define GTB_HOLLOW 3
#define GTB_SNAP 4
#define GTB_NASAL 5
#define GTL_ACID 0
#define GTL_GLASS 1
#define GTL_GROWL 2
#define GTL_REED 3
#define GTL_BEND 4
#define GTL_CRUSH 5
#define GTP_HISS 0
#define GTP_TIN 1
#define GTP_TICK 2
#define GTP_GRIT 3
#define GTP_SEED 4
#define GTE_ALIVE 0
#define GTE_METAL 1
#define GTE_LIQUID 2
#define GTE_SHARD 3
#define GTE_GHOST 4
#define GTE_RATCHET 5
#define GTA_MIST 0
#define GTA_CHIME 1
#define GTA_DRONE 2
#define GTA_GRAIN 3
#define GTA_PULSE 4
/* bass shapes (PS_SHAPE_* in psy.h) and line styles (LS_* in
 * app/dsp/line.c: 0 AUTO, 1 SPARSE, 2 RIFF — the enum is not in
 * psy.h, so the numbers are spelled out here). */
#define GSH_AUTO PS_SHAPE_AUTO
#define GSH_ROLL PS_SHAPE_ROLL
#define GSH_GALLOP PS_SHAPE_GALLOP
#define GSH_OFF PS_SHAPE_OFF
#define GLS_AUTO 0
#define GLS_SPARSE 1
#define GLS_RIFF 2
/* echo times (P_ECHO_TIME: ECHO_TIME_NAME in psy.c) and the
 * BREAK_LEN / BUILD_LEN codes (BREAK_BARS / BUILD_BARS in psy.c). */
#define GET_3_16 0
#define GET_1_8 1
#define GET_1_4T 2
#define GET_3_32 3
#define GBL_WORLD 0
#define GBL_4 1
#define GBL_8 2
#define GBL_16 3
#define GBL_32 4
#define GBD_2 0
#define GBD_4 1
#define GBD_8 2

enum { GEN_FAM_PSY, GEN_FAM_TECHNO, GEN_FAM_DANCE, GEN_FAM_DARK, GEN_FAM_BASS,
       GEN_FAM_DUB, GEN_FAM_ROCK, GEN_FAM_GROOVE, GEN_FAM_FEEL, GEN_FAM_N };
enum { GEN_FIT_NATIVE, GEN_FIT_STRETCH, GEN_FIT_SKETCH };
enum { GEN_TAG_RHYTHM, GEN_TAG_FEEL };
#define GENRE_OFF 0
#define GENRE_N 61   /* OFF + 60 */
#define GENRE_ROWS_VISIBLE 7   /* v29e: 7, not 8 — the unified knob strip owns the bottom band; the detail/info block below moved up one row */

typedef struct { int8_t p; int16_t v; } genre_ov_t;
#define OV(p, v) { (p), (v) }
#define OV_END { -1, 0 }
typedef struct {
    const char *name;     /* page + script name (no commas — the script parser splits on them) */
    uint8_t family;       /* GEN_FAM_* */
    uint8_t fit;          /* GEN_FIT_* */
    uint8_t tag;          /* GEN_TAG_* */
    uint8_t world;        /* 0..7 (W0 MIRE FM .. W7 QUICKSILVER) */
    uint8_t bpm;          /* 50..250 — the genre's design tempo (reference only, never applied: the music plays at the global BPM) */
    int8_t root;          /* P_ROOT offset, -5..+6 */
    uint8_t mac[4];       /* Energy / Detail / Dark / Drift, 0..100 */
    uint8_t shape;        /* PS_SHAPE_* */
    uint8_t style;        /* GLS_* */
    uint8_t type[6];      /* K/B/L/P/E/A — indices into TYPE_NAME per part */
    genre_ov_t ov[10];    /* P_ overrides, terminated by OV_END */
    uint8_t brk;          /* P_BREAKS, 0..100 */
    uint8_t brk_len;      /* P_BREAK_LEN code (GBL_*) */
    uint8_t bld_len;      /* P_BUILD_LEN code (GBD_*) */
    const char *needs;    /* SKETCH only: what is missing (NULL otherwise) */
} genre_def_t;
/* One row per genre, in family cycle order. The field order is:
 * name, family, fit, tag, world, bpm, root, E, D, Dk, Dr, shape,
 * style, K, B, L, P, E, A, breaks, break_len, build_len, needs,
 * then the P_ overrides. Every value is from GENRES.md, transcribed
 * verbatim — the unit tests check the ranges and the echo floors,
 * and the headless proof logs the applied values per genre. */
#define GROW(nm, fam, fit, tag, w, bpm, r, e, d, dk, dr, bs, ls, k, b, l, p, ev, a, brk, brkl, bldl, needs, ...) \
    { nm, fam, fit, tag, w, bpm, r, { e, d, dk, dr }, bs, ls, { k, b, l, p, ev, a }, { __VA_ARGS__ }, brk, brkl, bldl, needs }
static const genre_def_t genre_defs[GENRE_N] = {
    { "OFF", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 2, 136, 0, { 50, 50, 50, 50 },
      GSH_AUTO, GLS_AUTO, { GTK_SOLID, GTB_ROUND, GTL_ACID, GTP_HISS, GTE_ALIVE, GTA_MIST },
      { OV_END }, 50, GBL_WORLD, GBD_4, NULL },
    /* --- PSY (7): the engine's home, all additions. --- */
    GROW("PSYTRANCE", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 2, 145, 0, 65, 60, 55, 55,
         GSH_ROLL, GLS_AUTO, GTK_SOLID, GTB_ROUND, GTL_ACID, GTP_HISS, GTE_ALIVE, GTA_MIST,
         50, GBL_16, GBD_4, NULL,
         OV(P_BASS_DRIVE, 60), OV(P_LINE_DENSITY, 60), OV(P_EV_DENSITY, 55), OV(P_KICK_PUNCH, 65),
         OV(P_ECHO_FB, 60), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 60), OV_END),
    GROW("GOA", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 2, 144, 1, 65, 55, 50, 55,
         GSH_ROLL, GLS_AUTO, GTK_SOLID, GTB_ROUND, GTL_REED, GTP_HISS, GTE_GHOST, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_COLOUR, 70), OV(P_LINE_RANGE, 70), OV(P_EV_SPREAD, 65),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("FULL-ON", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 3, 146, 0, 70, 60, 40, 45,
         GSH_ROLL, GLS_AUTO, GTK_HARD, GTB_BITTEN, GTL_ACID, GTP_TIN, GTE_ALIVE, GTA_CHIME,   /* v39 (audit item 14): shape GALLOP -> ROLL, the full-on bass's actual gait */
         50, GBL_8, GBD_4, NULL,
         OV(P_BASS_DRIVE, 60), OV(P_LINE_DENSITY, 60), OV(P_EV_DENSITY, 60), OV(P_KICK_PUNCH, 65),
         OV(P_ATMOS_LEVEL, 60), OV_END),
    GROW("DARK PSY", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 2, 150, 0, 60, 55, 75, 50,
         GSH_ROLL, GLS_AUTO, GTK_CRACK, GTB_METAL, GTL_ACID, GTP_GRIT, GTE_SHARD, GTA_MIST,
         50, GBL_WORLD, GBD_4, NULL,
         OV(P_BASS_DRIVE, 70), OV(P_KICK_DRIVE, 65), OV(P_EV_DENSITY, 65), OV(P_ATMOS_LEVEL, 45),
         OV(P_ECHO_FB, 55), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 55), OV_END),
    GROW("HI-TECH", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 6, 185, 0, 75, 80, 60, 60,   /* v39 (audit item 16): design BPM 176 -> ~185, the genre's actual floor */
         GSH_ROLL, GLS_RIFF, GTK_CRACK, GTB_METAL, GTL_GLASS, GTP_TIN, GTE_RATCHET, GTA_MIST,
         50, GBL_8, GBD_4, NULL,
         OV(P_LINE_DENSITY, 70), OV(P_EV_RUNS, 70), OV(P_BASS_BITE, 70), OV(P_KICK_PUNCH, 70),
         OV(P_ECHO_FB, 40), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 50), OV_END),
    GROW("FOREST", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 1, 148, 0, 55, 60, 80, 70,
         GSH_ROLL, GLS_AUTO, GTK_KNOCK, GTB_HOLLOW, GTL_GROWL, GTP_SEED, GTE_LIQUID, GTA_DRONE,
         60, GBL_WORLD, GBD_4, NULL,
         OV(P_BASS_DRIVE, 60), OV(P_ATMOS_LEVEL, 70), OV(P_EV_DENSITY, 55), OV(P_LINE_SLIDE, 70), OV_END),
    GROW("PROGRESSIVE PSY", GEN_FAM_PSY, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 0, 138, 0, 50, 45, 45, 60,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_HISS, GTE_ALIVE, GTA_MIST,
         55, GBL_16, GBD_4, NULL,
         OV(P_ATMOS_LEVEL, 75), OV(P_LINE_DENSITY, 40), OV(P_EV_DENSITY, 40), OV(P_BASS_LEN, 65),
         OV(P_ECHO_FB, 65), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 65), OV_END),
    /* --- TECHNO (8): first picks first, then the additions, then the combos. --- */
    GROW("PUNK TECHNO", GEN_FAM_TECHNO, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 5, 160, 0, 80, 70, 70, 50,
         GSH_ROLL, GLS_RIFF, GTK_HARD, GTB_METAL, GTL_CRUSH, GTP_GRIT, GTE_RATCHET, GTA_PULSE,
         55, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 80), OV(P_BASS_DRIVE, 80), OV(P_EV_RUNS, 65), OV(P_LINE_BITE, 75),
         OV(P_HAT_TONE, 70), OV_END),
    GROW("TECHNO", GEN_FAM_TECHNO, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 2, 130, 0, 60, 55, 65, 60,
         GSH_ROLL, GLS_AUTO, GTK_SOLID, GTB_ROUND, GTL_ACID, GTP_HISS, GTE_GHOST, GTA_DRONE,
         50, GBL_16, GBD_4, NULL,
         OV(P_BASS_DRIVE, 60), OV(P_LINE_LEN, 70), OV(P_EV_DENSITY, 40), OV(P_ATMOS_LEVEL, 65),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 65), OV_END),
    GROW("HARD TECHNO", GEN_FAM_TECHNO, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 4, 148, 0, 80, 55, 75, 40,
         GSH_ROLL, GLS_AUTO, GTK_HARD, GTB_METAL, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_MIST,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 80), OV(P_BASS_DRIVE, 80), OV(P_HAT_TONE, 70), OV(P_EV_DENSITY, 70),
         OV(P_CLAP, 70), OV_END),
    GROW("DETROIT", GEN_FAM_TECHNO, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 0, 128, 0, 55, 50, 50, 65,
         GSH_OFF, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_HISS, GTE_GHOST, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 75), OV(P_LINE_RANGE, 70), OV(P_BASS_LEN, 70), OV(P_EV_DENSITY, 40),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("DUB TECHNO", GEN_FAM_TECHNO, GEN_FIT_STRETCH, GEN_TAG_FEEL, 2, 120, 0, 50, 45, 60, 70,
         GSH_OFF, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_HISS, GTE_GHOST, GTA_DRONE,
         55, GBL_16, GBD_8, NULL,
         OV(P_ECHO_FB, 80), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 75), OV(P_ATMOS_LEVEL, 75),
         OV(P_LINE_LEN, 75), OV(P_EV_DENSITY, 30), OV(P_PERC_LEVEL, 50), OV_END),
    GROW("EBM", GEN_FAM_TECHNO, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 4, 132, 0, 70, 55, 75, 50,
         GSH_OFF, GLS_AUTO, GTK_HARD, GTB_METAL, GTL_GROWL, GTP_GRIT, GTE_SHARD, GTA_PULSE,
         50, GBL_8, GBD_4, NULL,
         OV(P_BASS_BITE, 75), OV(P_KICK_PUNCH, 75), OV(P_LINE_DRIVE, 70), OV(P_EV_DENSITY, 55),
         OV(P_HATS, 65), OV_END),
    GROW("INDUSTRIAL TECHNO", GEN_FAM_TECHNO, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 4, 142, 0, 80, 60, 80, 45,
         GSH_ROLL, GLS_RIFF, GTK_CRACK, GTB_METAL, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 85), OV(P_BASS_DRIVE, 85), OV(P_HAT_TONE, 80), OV(P_EV_DENSITY, 70),
         OV(P_LINE_BITE, 75), OV_END),
    GROW("ACID TECHNO", GEN_FAM_TECHNO, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 3, 135, 0, 65, 65, 60, 55,
         GSH_GALLOP, GLS_RIFF, GTK_HARD, GTB_BITTEN, GTL_ACID, GTP_TICK, GTE_LIQUID, GTA_MIST,
         50, GBL_8, GBD_4, NULL,
         OV(P_LINE_BITE, 80), OV(P_LINE_DRIVE, 75), OV(P_LINE_DECAY, 40), OV(P_BASS_BITE, 70),
         OV(P_KICK_PUNCH, 70), OV(P_EV_RUNS, 60), OV_END),
    /* --- DANCE (8): first picks first, then the additions. --- */
    GROW("CHICAGO", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 0, 122, 0, 55, 50, 40, 60,
         GSH_OFF, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_HISS, GTE_ALIVE, GTA_CHIME,
         50, GBL_16, GBD_4, NULL,
         OV(P_BASS_LEN, 70), OV(P_LINE_LEN, 75), OV(P_EV_DENSITY, 35), OV(P_ATMOS_LEVEL, 65),
         OV(P_ECHO_FB, 60), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 60), OV_END),
    GROW("EURO", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 3, 140, 0, 70, 60, 35, 40,
         GSH_GALLOP, GLS_AUTO, GTK_HARD, GTB_BITTEN, GTL_BEND, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         50, GBL_8, GBD_4, NULL,
         OV(P_BASS_LEN, 60), OV(P_LINE_DENSITY, 65), OV(P_EV_DENSITY, 60), OV(P_KICK_PUNCH, 70),
         OV(P_CLAP, 75), OV_END),
    GROW("RAVE", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 6, 150, 0, 75, 65, 50, 45,
         GSH_ROLL, GLS_RIFF, GTK_HARD, GTB_SNAP, GTL_GLASS, GTP_TIN, GTE_RATCHET, GTA_CHIME,
         50, GBL_8, GBD_4, NULL,
         OV(P_LINE_DENSITY, 70), OV(P_BASS_BITE, 70), OV(P_EV_RUNS, 65), OV(P_KICK_PUNCH, 70),
         OV(P_ECHO_FB, 55), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 60), OV_END),
    GROW("RAVE TRANCE", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 6, 145, 0, 70, 60, 40, 50,
         GSH_ROLL, GLS_AUTO, GTK_HARD, GTB_ROUND, GTL_GLASS, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_LINE_DENSITY, 65), OV(P_ATMOS_LEVEL, 70),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("EUROTRANCE", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 6, 142, 0, 65, 55, 35, 55,
         GSH_ROLL, GLS_AUTO, GTK_SOLID, GTB_ROUND, GTL_GLASS, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         60, GBL_16, GBD_8, NULL,
         OV(P_LINE_DENSITY, 65), OV(P_ATMOS_LEVEL, 75),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("SYNTHWAVE", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 6, 100, 0, 55, 55, 45, 60,
         GSH_ROLL, GLS_AUTO, GTK_SOLID, GTB_ROUND, GTL_GLASS, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_LINE_RANGE, 75), OV(P_ATMOS_LEVEL, 70),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV(P_BASS_LEN, 65), OV_END),
    GROW("ACID HOUSE", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 0, 122, 0, 60, 60, 45, 60,
         GSH_OFF, GLS_RIFF, GTK_SOLID, GTB_BITTEN, GTL_ACID, GTP_HISS, GTE_ALIVE, GTA_MIST,
         50, GBL_16, GBD_4, NULL,
         OV(P_LINE_BITE, 80), OV(P_LINE_DRIVE, 75), OV(P_LINE_DECAY, 40), OV(P_BASS_LEN, 70),
         OV(P_EV_DENSITY, 40), OV(P_ECHO_FB, 60), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 60), OV_END),
    GROW("DEEP HOUSE", GEN_FAM_DANCE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 0, 120, 0, 45, 45, 40, 70,
         GSH_OFF, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_HISS, GTE_GHOST, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 80), OV(P_LINE_LEN, 80), OV(P_BASS_LEN, 75), OV(P_EV_DENSITY, 30),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    /* --- DARK (7): first picks first, then the additions. --- */
    GROW("INDUSTRIAL", GEN_FAM_DARK, GEN_FIT_NATIVE, GEN_TAG_RHYTHM, 4, 140, 0, 75, 65, 85, 45,
         GSH_ROLL, GLS_RIFF, GTK_CRACK, GTB_METAL, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 85), OV(P_BASS_DRIVE, 85), OV(P_HAT_TONE, 80), OV(P_EV_DENSITY, 70),
         OV(P_ATMOS_COLOUR, 75), OV_END),
    GROW("HORROR", GEN_FAM_DARK, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 100, 0, 50, 55, 90, 70,
         GSH_ROLL, GLS_SPARSE, GTK_KNOCK, GTB_HOLLOW, GTL_GROWL, GTP_SEED, GTE_SHARD, GTA_GRAIN,
         60, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 80), OV(P_DARK, 90), OV(P_EV_DENSITY, 40), OV(P_EV_PITCH, -6),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("GOTH", GEN_FAM_DARK, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 1, 120, 0, 55, 55, 80, 65,
         GSH_ROLL, GLS_AUTO, GTK_SOLID, GTB_HOLLOW, GTL_REED, GTP_SEED, GTE_GHOST, GTA_DRONE,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 80), OV(P_LINE_LEN, 75), OV(P_BASS_LEN, 70), OV(P_EV_DENSITY, 35),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV(P_BASS_DRIVE, 60), OV_END),
    GROW("DARKWAVE", GEN_FAM_DARK, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 110, 0, 50, 50, 75, 65,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_HOLLOW, GTL_REED, GTP_SEED, GTE_GHOST, GTA_DRONE,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 80), OV(P_LINE_LEN, 75), OV(P_BASS_LEN, 70), OV(P_EV_DENSITY, 35),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("POST-PUNK", GEN_FAM_DARK, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 1, 130, 0, 55, 55, 70, 60,
         GSH_ROLL, GLS_SPARSE, GTK_KNOCK, GTB_HOLLOW, GTL_REED, GTP_TICK, GTE_GHOST, GTA_DRONE,
         55, GBL_16, GBD_8, NULL,
         OV(P_BASS_LEN, 80), OV(P_BASS_LEVEL, 75), OV(P_LINE_LEN, 70), OV(P_ATMOS_LEVEL, 70),
         OV(P_EV_DENSITY, 35), OV(P_ECHO_FB, 60), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 60), OV_END),
    GROW("SHOEGAZE", GEN_FAM_DARK, GEN_FIT_STRETCH, GEN_TAG_FEEL, 0, 110, 0, 50, 60, 45, 75,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_HISS, GTE_GHOST, GTA_CHIME,
         60, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 90), OV(P_LINE_LEVEL, 60),
         OV(P_ECHO_FB, 85), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 80), OV(P_BASS_LEVEL, 50),
         OV(P_EV_DENSITY, 30), OV_END),
    GROW("DOOM METAL", GEN_FAM_DARK, GEN_FIT_STRETCH, GEN_TAG_FEEL, 4, 65, 0, 60, 40, 90, 60,
         GSH_ROLL, GLS_SPARSE, GTK_CRACK, GTB_METAL, GTL_GROWL, GTP_GRIT, GTE_SHARD, GTA_DRONE,
         70, GBL_32, GBD_8, NULL,
         OV(P_BASS_DRIVE, 90), OV(P_BASS_LEN, 90), OV(P_KICK_DRIVE, 85), OV(P_ATMOS_LEVEL, 70),
         OV(P_EV_DENSITY, 25), OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_32), OV(P_ECHO_LEVEL, 70), OV_END),
    /* --- BASS (10): first picks first, then the additions. --- */
    GROW("DUBSTEP", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 4, 140, 0, 60, 50, 70, 55,
         GSH_ROLL, GLS_SPARSE, GTK_HARD, GTB_METAL, GTL_GROWL, GTP_GRIT, GTE_SHARD, GTA_DRONE,
         60, GBL_16, GBD_8, NULL,
         OV(P_BASS_DRIVE, 80), OV(P_BASS_LEN, 80), OV(P_SITOUT, 60), OV(P_EV_DENSITY, 35),
         OV(P_ECHO_FB, 75), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 70), OV(P_ATMOS_LEVEL, 60), OV_END),
    GROW("BREAKBEAT", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 5, 135, 0, 70, 70, 55, 60,
         GSH_GALLOP, GLS_RIFF, GTK_KNOCK, GTB_SNAP, GTL_CRUSH, GTP_TICK, GTE_RATCHET, GTA_PULSE,
         55, GBL_8, GBD_4, NULL,
         OV(P_EV_RUNS, 70), OV(P_LINE_MUTATE, 70), OV(P_HATS, 70), OV(P_BASS_BITE, 70),
         OV(P_KICK_PUNCH, 70), OV_END),
    GROW("UK DRUM AND BASS", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 7, 174, 0, 75, 80, 60, 65,
         GSH_ROLL, GLS_RIFF, GTK_ZIP, GTB_METAL, GTL_BEND, GTP_TICK, GTE_RATCHET, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_BASS_DRIVE, 80), OV(P_BASS_BITE, 75), OV(P_EV_DENSITY, 75), OV(P_EV_RUNS, 70),
         OV(P_LINE_MUTATE, 75), OV(P_DETAIL, 80), OV_END),
    GROW("JUNGLE", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 7, 165, 0, 70, 75, 60, 65,
         GSH_ROLL, GLS_RIFF, GTK_ZIP, GTB_METAL, GTL_BEND, GTP_TICK, GTE_RATCHET, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_BASS_DRIVE, 80), OV(P_BASS_BITE, 75), OV(P_EV_DENSITY, 75), OV(P_EV_RUNS, 70),
         OV(P_LINE_MUTATE, 75), OV_END),
    GROW("LIQUID", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 6, 174, 0, 60, 65, 40, 70,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_GLASS, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 85), OV(P_LINE_LEN, 80), OV(P_BASS_LEN, 75), OV(P_EV_DENSITY, 50),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_3_16), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("NEUROFUNK", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 7, 174, 0, 80, 80, 75, 60,
         GSH_ROLL, GLS_RIFF, GTK_ZIP, GTB_METAL, GTL_CRUSH, GTP_TICK, GTE_RATCHET, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_BASS_DRIVE, 85), OV(P_BASS_BITE, 80), OV(P_EV_DENSITY, 75), OV(P_LINE_MUTATE, 80),
         OV(P_DETAIL, 80), OV_END),
    GROW("GRIME", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 4, 140, 0, 70, 60, 75, 50,
         GSH_ROLL, GLS_SPARSE, GTK_KNOCK, GTB_METAL, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_PULSE,
         55, GBL_16, GBD_8, NULL,
         OV(P_BASS_BITE, 75), OV(P_PERC_LEVEL, 60), OV(P_EV_DENSITY, 40), OV(P_LINE_BITE, 70),
         OV(P_ECHO_FB, 60), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 60), OV_END),
    GROW("IDM", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 7, 150, 0, 70, 85, 60, 75,
         GSH_ROLL, GLS_RIFF, GTK_ZIP, GTB_NASAL, GTL_BEND, GTP_TICK, GTE_RATCHET, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_EV_DENSITY, 80), OV(P_EV_RUNS, 75), OV(P_LINE_MUTATE, 80), OV(P_DETAIL, 85),
         OV(P_DRIFT, 75), OV_END),
    GROW("GLITCH", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 7, 130, 0, 65, 80, 55, 80,
         GSH_ROLL, GLS_RIFF, GTK_ZIP, GTB_NASAL, GTL_CRUSH, GTP_TICK, GTE_RATCHET, GTA_GRAIN,
         50, GBL_8, GBD_4, NULL,
         OV(P_EV_DENSITY, 85), OV(P_EV_RUNS, 80), OV(P_LINE_MUTATE, 85), OV(P_DETAIL, 85),
         OV(P_DRIFT, 80), OV(P_HAT_TONE, 70), OV_END),
    GROW("PHONK", GEN_FAM_BASS, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 4, 100, 0, 65, 60, 70, 70,   /* v39 (audit item 1): design BPM 135 -> 100 (classic phonk 80-100, drift phonk's half-time weight) */
         GSH_ROLL, GLS_SPARSE, GTK_KNOCK, GTB_METAL, GTL_GROWL, GTP_TICK, GTE_SHARD, GTA_GRAIN,
         55, GBL_16, GBD_8, NULL,
         OV(P_BASS_DRIVE, 80), OV(P_BASS_LEN, 80), OV(P_HAT_TONE, 75), OV(P_EV_DENSITY, 50),
         OV(P_ECHO_FB, 65), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 65), OV(P_DRIFT, 70), OV_END),
    /* --- DUB (4): DUB first, then the additions, then the combo. --- */
    GROW("DUB", GEN_FAM_DUB, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 80, 0, 40, 40, 65, 70,
         GSH_OFF, GLS_SPARSE, GTK_KNOCK, GTB_HOLLOW, GTL_REED, GTP_SEED, GTE_GHOST, GTA_DRONE,
         60, GBL_WORLD, GBD_8, NULL,
         OV(P_ECHO_FB, 85), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 80), OV(P_ATMOS_LEVEL, 70),
         OV(P_BASS_DRIVE, 55), OV(P_EV_DENSITY, 30), OV_END),
    GROW("REGGAE", GEN_FAM_DUB, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 1, 75, 0, 45, 45, 40, 65,
         GSH_OFF, GLS_SPARSE, GTK_KNOCK, GTB_HOLLOW, GTL_REED, GTP_SEED, GTE_GHOST, GTA_DRONE,
         60, GBL_16, GBD_8, NULL,
         OV(P_BASS_LEN, 85), OV(P_BASS_LEVEL, 75), OV(P_ATMOS_LEVEL, 70), OV(P_EV_DENSITY, 25),
         OV(P_ECHO_FB, 75), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 75), OV(P_CLAP, 60), OV_END),
    GROW("DANCEHALL", GEN_FAM_DUB, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 1, 95, 0, 55, 50, 45, 60,
         GSH_OFF, GLS_SPARSE, GTK_KNOCK, GTB_HOLLOW, GTL_REED, GTP_SEED, GTE_ALIVE, GTA_DRONE,
         55, GBL_16, GBD_8, NULL,
         OV(P_BASS_LEN, 80), OV(P_BASS_LEVEL, 75), OV(P_HATS, 60), OV(P_EV_DENSITY, 35),
         OV(P_ECHO_FB, 70), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 70), OV_END),
    GROW("SCI-DUB", GEN_FAM_DUB, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 80, 0, 40, 45, 65, 75,
         GSH_OFF, GLS_SPARSE, GTK_KNOCK, GTB_HOLLOW, GTL_BEND, GTP_SEED, GTE_GHOST, GTA_DRONE,
         70, GBL_WORLD, GBD_8, NULL,
         OV(P_ECHO_FB, 85), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 85), OV(P_ATMOS_LEVEL, 80),
         OV(P_BASS_DRIVE, 60), OV(P_LINE_LEN, 80), OV(P_EV_DENSITY, 25), OV_END),
    /* --- ROCK (4): in spoken order. --- */
    GROW("PUNK", GEN_FAM_ROCK, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 5, 172, 0, 80, 60, 60, 40,
         GSH_ROLL, GLS_RIFF, GTK_HARD, GTB_SNAP, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_PULSE,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 80), OV(P_BASS_DRIVE, 75), OV(P_CLAP, 75), OV(P_EV_DENSITY, 65),
         OV(P_HAT_TONE, 65), OV_END),
    GROW("ROCK", GEN_FAM_ROCK, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 3, 138, 0, 70, 55, 50, 45,
         GSH_GALLOP, GLS_AUTO, GTK_HARD, GTB_BITTEN, GTL_BEND, GTP_TIN, GTE_ALIVE, GTA_MIST,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 70), OV(P_BASS_DRIVE, 65), OV(P_CLAP, 70), OV(P_LINE_DENSITY, 60),
         OV(P_EV_DENSITY, 55), OV_END),
    GROW("HARD ROCK", GEN_FAM_ROCK, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 4, 148, 0, 80, 60, 65, 40,
         GSH_ROLL, GLS_RIFF, GTK_HARD, GTB_METAL, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_MIST,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 80), OV(P_BASS_DRIVE, 80), OV(P_CLAP, 75), OV(P_LINE_BITE, 70),
         OV(P_EV_DENSITY, 65), OV_END),
    GROW("PUNK ROCK", GEN_FAM_ROCK, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 5, 168, 0, 80, 65, 60, 45,
         GSH_ROLL, GLS_RIFF, GTK_HARD, GTB_SNAP, GTL_CRUSH, GTP_GRIT, GTE_SHARD, GTA_PULSE,
         50, GBL_8, GBD_4, NULL,
         OV(P_KICK_DRIVE, 80), OV(P_BASS_DRIVE, 75), OV(P_CLAP, 75), OV(P_EV_RUNS, 60),
         OV(P_LINE_MUTATE, 65), OV_END),
    /* --- GROOVE (6): in spoken order. --- */
    GROW("BAILE FUNK", GEN_FAM_GROOVE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 3, 135, 0, 70, 65, 50, 55,
         GSH_GALLOP, GLS_RIFF, GTK_KNOCK, GTB_SNAP, GTL_CRUSH, GTP_SEED, GTE_RATCHET, GTA_PULSE,
         50, GBL_8, GBD_4, NULL,
         OV(P_HATS, 75), OV(P_BASS_BITE, 75), OV(P_EV_RUNS, 65), OV(P_LINE_MUTATE, 65),
         OV(P_KICK_PUNCH, 70), OV_END),
    GROW("TRIBAL", GEN_FAM_GROOVE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 1, 150, 0, 65, 60, 70, 70,
         GSH_GALLOP, GLS_AUTO, GTK_KNOCK, GTB_HOLLOW, GTL_GROWL, GTP_SEED, GTE_ALIVE, GTA_DRONE,
         60, GBL_16, GBD_4, NULL,
         OV(P_HATS, 70), OV(P_BASS_LEN, 70), OV(P_EV_DENSITY, 60), OV(P_ATMOS_LEVEL, 65), OV_END),
    GROW("TWO-STEP", GEN_FAM_GROOVE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 0, 132, 0, 60, 60, 50, 60,
         GSH_OFF, GLS_SPARSE, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_TICK, GTE_GHOST, GTA_MIST,
         50, GBL_16, GBD_4, NULL,
         OV(P_HATS, 70), OV(P_BASS_LEN, 70), OV(P_LINE_LEN, 70), OV(P_EV_DENSITY, 40),
         OV(P_ECHO_FB, 55), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 55), OV_END),
    GROW("UK GARAGE", GEN_FAM_GROOVE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 2, 130, 0, 60, 60, 55, 60,
         GSH_OFF, GLS_AUTO, GTK_SOLID, GTB_BITTEN, GTL_BEND, GTP_TICK, GTE_GHOST, GTA_MIST,
         50, GBL_16, GBD_4, NULL,
         OV(P_BASS_BITE, 65), OV(P_HATS, 70), OV(P_EV_DENSITY, 45), OV(P_LINE_BITE, 60),
         OV(P_ECHO_FB, 55), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 55), OV_END),
    GROW("FUNK", GEN_FAM_GROOVE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 3, 112, 0, 60, 55, 40, 60,
         GSH_OFF, GLS_AUTO, GTK_KNOCK, GTB_SNAP, GTL_BEND, GTP_TICK, GTE_ALIVE, GTA_MIST,
         50, GBL_16, GBD_4, NULL,
         OV(P_BASS_BITE, 75), OV(P_BASS_LEN, 70), OV(P_HATS, 65), OV(P_LINE_LEN, 70),
         OV(P_EV_DENSITY, 45), OV(P_ECHO_FB, 50), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 50), OV_END),
    GROW("DISCO", GEN_FAM_GROOVE, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 3, 118, 0, 65, 55, 35, 50,
         GSH_OFF, GLS_AUTO, GTK_SOLID, GTB_ROUND, GTL_BEND, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         50, GBL_16, GBD_4, NULL,
         OV(P_BASS_LEN, 70), OV(P_CLAP, 75), OV(P_LINE_LEN, 70), OV(P_ATMOS_LEVEL, 65),
         OV(P_EV_DENSITY, 45), OV(P_ECHO_FB, 55), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 55), OV_END),
    /* --- FEEL (6): first picks first, then HYPERPOP. --- */
    GROW("CLASSICAL", GEN_FAM_FEEL, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 70, 0, 20, 30, 40, 80,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_HOLLOW, GTL_BEND, GTP_SEED, GTE_GHOST, GTA_DRONE,
         80, GBL_WORLD, GBD_8, NULL,
         OV(P_KICK_LEVEL, 0), OV(P_BASS_LEVEL, 0), OV(P_PERC_LEVEL, 0), OV(P_ATMOS_LEVEL, 95),
         OV(P_LINE_LEVEL, 70), OV(P_LINE_LEN, 85),
         OV(P_ECHO_FB, 80), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 75), OV_END),
    GROW("NEOCLASSICAL", GEN_FAM_FEEL, GEN_FIT_STRETCH, GEN_TAG_FEEL, 0, 80, 0, 25, 35, 45, 80,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_HOLLOW, GTL_BEND, GTP_SEED, GTE_GHOST, GTA_CHIME,
         70, GBL_16, GBD_8, NULL,
         OV(P_KICK_LEVEL, 0), OV(P_BASS_LEVEL, 0), OV(P_PERC_LEVEL, 0), OV(P_ATMOS_LEVEL, 90),
         OV(P_LINE_LEVEL, 75), OV(P_LINE_LEN, 85),
         OV(P_ECHO_FB, 80), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 80), OV_END),
    GROW("JAZZ", GEN_FAM_FEEL, GEN_FIT_STRETCH, GEN_TAG_RHYTHM, 0, 110, 0, 45, 50, 40, 70,
         GSH_ROLL, GLS_SPARSE, GTK_KNOCK, GTB_ROUND, GTL_REED, GTP_TICK, GTE_GHOST, GTA_CHIME,
         55, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 75), OV(P_LINE_LEN, 80), OV(P_BASS_LEN, 75), OV(P_EV_DENSITY, 30),
         OV(P_ECHO_FB, 65), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 65), OV(P_PERC_LEVEL, 60), OV_END),
    GROW("AMBIENT", GEN_FAM_FEEL, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 70, 0, 25, 30, 60, 80,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_HOLLOW, GTL_BEND, GTP_SEED, GTE_GHOST, GTA_DRONE,
         70, GBL_WORLD, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 90), OV(P_EV_DENSITY, 20), OV(P_BASS_LEVEL, 40), OV(P_PERC_LEVEL, 30),
         OV(P_ECHO_FB, 85), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 80), OV_END),
    GROW("SOUNDTRACK", GEN_FAM_FEEL, GEN_FIT_STRETCH, GEN_TAG_FEEL, 1, 90, 0, 40, 45, 60, 75,
         GSH_ROLL, GLS_SPARSE, GTK_SOLID, GTB_HOLLOW, GTL_BEND, GTP_SEED, GTE_GHOST, GTA_DRONE,
         70, GBL_16, GBD_8, NULL,
         OV(P_ATMOS_LEVEL, 85), OV(P_LINE_LEN, 80), OV(P_EV_DENSITY, 25), OV(P_BASS_LEVEL, 50),
         OV(P_ECHO_FB, 75), OV(P_ECHO_TIME, GET_1_4T), OV(P_ECHO_LEVEL, 75), OV_END),
    GROW("HYPERPOP", GEN_FAM_FEEL, GEN_FIT_STRETCH, GEN_TAG_FEEL, 6, 150, 0, 80, 75, 25, 50,
         GSH_GALLOP, GLS_AUTO, GTK_HARD, GTB_BITTEN, GTL_GLASS, GTP_TIN, GTE_ALIVE, GTA_CHIME,
         50, GBL_8, GBD_4, NULL,
         OV(P_LINE_DENSITY, 75), OV(P_ATMOS_LEVEL, 75), OV(P_EV_DENSITY, 70),
         OV(P_ECHO_FB, 60), OV(P_ECHO_TIME, GET_1_8), OV(P_ECHO_LEVEL, 60), OV(P_CLAP, 75), OV_END),
};
#undef GROW

/* v36: the bass-offset patterns the grammars share
 * (GRAM_OFF_*): ZERO the root line, WALK a jazz walking
 * contour, FIFTHS root/fifth movement, OCT the disco
 * octave pop, SYNC funk octave/fifth pops. */
enum { GRAM_OFF_ZERO, GRAM_OFF_WALK, GRAM_OFF_FIFTHS, GRAM_OFF_OCT, GRAM_OFF_SYNC, GRAM_OFF_SUB4 };
static const int8_t GRAM_OFFS[6][16] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 1, 3, 0, 0, 1, 5, 0, 0, 3, 7, 0, 5, 3 },
    { 0, 0, 0, 0, 7, 0, 0, 0, 5, 0, 0, 0, 7, 0, 0, 0 },
    { 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0 },
    { 0, 0, 12, 0, 0, 10, 0, 0, 0, 0, 12, 0, 10, 0, 7, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0 },   /* v39: SUB4 — the second sub hit drops to the fourth (jungle) */
};

/* v36: one rhythm grammar per genre (row 0 = OFF: all zero,
 * the native groove). kick/hat/clap/bass are 16th masks;
 * swing delays the odd 16ths; drum_w 0 none / 1 light /
 * 2 full; poly runs the perc masks in 12 against the bar;
 * open is openness; spread is the palette's pull (%).
 * v38 (audit F4): the completion pass over the 26 rows v36
 * still tagged SKETCH. Each row's grammar now encodes its
 * genre's signature in the masks themselves — the one-drop
 * (REGGAE: kick + clap together on step 9 — v39 CORRECTION:
 * the v38 text said "step 8" and the shipped mask also kept a
 * kick on step 1, which is rockers, not one-drop; the genre-
 * truth audit caught both, and v39's mask is step 9 only), the 3+3+2 riddim
 * (DANCEHALL and BAILE FUNK's tamborzao, 0x4949), the 2-step
 * kick pair (UK DRUM AND BASS and TWO-STEP, 0x0401, split by
 * swing 0 vs 24), DUBSTEP's half-time kit over a sustained
 * quarter bass, BREAKBEAT's chopped kick (0x0681) against
 * sparse sub pulses, NEUROFUNK split from UK DRUM AND BASS
 * (ghost kick, SYNC bass movement, tighter openness), PUNK's
 * kick on 1+3 as its own spec asked, JAZZ's walk (GRAM_OFF_WALK
 * at swing 28), DISCO's octave pop (GRAM_OFF_OCT). Palettes
 * re-pointed where they named the wrong voice (GRIME's square
 * bass leads, BAILE FUNK's chants are the SAMPLER leading
 * EVENTS, UK GARAGE's organ out of the bass row). All 26 are
 * re-graded STRETCH with needs NULL — the standing
 * approximations are the bank's, not the rows': there is no
 * guitar, piano, cowbell or wobble-LFO voice in the bank, so
 * those genres lean on the closest engines (STRING/CRUSH
 * lines, MODAL/CHORD, the PERC tick, driven sustained bass) —
 * the same bargain the other STRETCH rows have always made. */
typedef struct {
    uint16_t kick, hat, clap, bass;
    uint8_t hat_prob, off, swing, drum_w, poly, open, spread;
} genre_gram_t;
static const genre_gram_t genre_gram[GENRE_N] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },   /* OFF */
    { 0x1111, 0xBBBB, 0x1010, 0xFFFF, 95, 0, 0, 2, 0, 30, 70 },   /* PSYTRANCE */
    { 0x1111, 0xBBBB, 0x0000, 0xFFFF, 90, 0, 0, 2, 0, 40, 70 },   /* GOA */
    { 0x1111, 0xFFFF, 0x1010, 0xFFFF, 95, 0, 0, 2, 0, 25, 70 },   /* FULL-ON */
    { 0x1111, 0xEEEE, 0x0000, 0xFFFF, 90, 0, 0, 2, 0, 35, 70 },   /* DARK PSY */
    { 0x1111, 0xFFFF, 0x1010, 0xFFFF, 100, 0, 0, 2, 0, 15, 75 },   /* HI-TECH */
    { 0x1111, 0xAAAA, 0x0000, 0xFFFF, 80, 0, 2, 2, 0, 55, 65 },   /* FOREST */
    { 0x1111, 0xBBBB, 0x1010, 0x2222, 85, 0, 4, 2, 0, 45, 70 },   /* PROGRESSIVE PSY — v39 (item 14): the offbeat-bass variant (0x2222), prog's signature placement */
    { 0x5111, 0xFFFF, 0x1010, 0xFFFF, 95, 0, 0, 2, 0, 20, 70 },   /* PUNK TECHNO */
    { 0x1111, 0xBBBB, 0x0000, 0xFFFF, 85, 0, 2, 2, 0, 35, 70 },   /* TECHNO */
    { 0x1111, 0xFFFF, 0x1010, 0xFFFF, 100, 0, 0, 2, 0, 10, 75 },   /* HARD TECHNO */
    { 0x1111, 0xBBBB, 0x1010, 0xFFFF, 85, 4, 10, 2, 0, 40, 70 },   /* DETROIT */
    { 0x1111, 0x8888, 0x0000, 0xFFFF, 70, 0, 6, 1, 0, 65, 65 },   /* DUB TECHNO */
    { 0x1111, 0x5555, 0x0000, 0xFFFF, 90, 0, 0, 2, 0, 25, 70 },   /* EBM */
    { 0x1191, 0xFFFF, 0x1010, 0xFFFF, 90, 0, 0, 2, 0, 20, 70 },   /* INDUSTRIAL TECHNO */
    { 0x1111, 0xBBBB, 0x0000, 0xFFFF, 90, 0, 0, 2, 0, 30, 70 },   /* ACID TECHNO */
    { 0x1111, 0x5555, 0x1010, 0x2222, 90, 0, 12, 2, 0, 35, 70 },   /* CHICAGO */
    { 0x1111, 0xFFFF, 0x1010, 0x2222, 95, 3, 0, 2, 0, 25, 70 },   /* EURO */
    { 0x1111, 0xFFFF, 0x1010, 0xFFFF, 100, 0, 0, 2, 0, 15, 75 },   /* RAVE */
    { 0x1111, 0xBBBB, 0x1010, 0x2222, 90, 3, 0, 2, 0, 30, 70 },   /* RAVE TRANCE */
    { 0x1111, 0xBBBB, 0x0000, 0x2222, 90, 3, 0, 2, 0, 35, 70 },   /* EUROTRANCE */
    { 0x1111, 0x5555, 0x1010, 0x5555, 85, 0, 0, 2, 0, 40, 70 },   /* SYNTHWAVE */
    { 0x1111, 0xBBBB, 0x1010, 0xFFFF, 90, 0, 8, 2, 0, 35, 70 },   /* ACID HOUSE */
    { 0x1111, 0x5555, 0x1010, 0x2222, 80, 0, 14, 2, 0, 50, 70 },   /* DEEP HOUSE */
    { 0x1511, 0xFFFF, 0x0000, 0xFFFF, 85, 0, 0, 2, 0, 30, 70 },   /* INDUSTRIAL */
    { 0x1001, 0x8888, 0x0000, 0x1111, 60, 0, 0, 1, 0, 75, 60 },   /* HORROR */
    { 0x1111, 0x5555, 0x1010, 0x5555, 80, 0, 4, 2, 0, 45, 70 },   /* GOTH */
    { 0x1111, 0xBBBB, 0x1010, 0xFFFF, 85, 0, 2, 2, 0, 40, 70 },   /* DARKWAVE */
    { 0x1111, 0x5555, 0x1010, 0x5555, 85, 3, 0, 2, 0, 40, 70 },   /* POST-PUNK */
    { 0x1111, 0xFFFF, 0x1010, 0xFFFF, 60, 0, 0, 1, 0, 70, 60 },   /* SHOEGAZE */
    { 0x0101, 0x1111, 0x0000, 0x1111, 60, 0, 0, 2, 0, 70, 65 },   /* DOOM METAL */
    { 0x0401, 0x5555, 0x0100, 0x1111, 80, 0, 0, 2, 0, 35, 75 },   /* DUBSTEP */
    { 0x0681, 0xFFFF, 0x1010, 0x1111, 90, 0, 6, 2, 0, 30, 75 },   /* BREAKBEAT */
    { 0x0401, 0xFFFF, 0x1010, 0xFFFF, 95, 0, 0, 2, 0, 25, 75 },   /* UK DRUM AND BASS */
    { 0x1481, 0xFFFF, 0x1010, 0x0101, 100, 5, 4, 2, 0, 20, 75 },   /* JUNGLE — v39 (item 5): the sub thinned to dotted-quarter half-speed placement (steps 1 + 9, the 9 dropping to the fourth via GRAM_OFF_SUB4); the break itself is the pat4 Amen chop (genre_gramx) */
    { 0x0401, 0xBBBB, 0x1010, 0xFFFF, 85, 2, 8, 2, 0, 45, 70 },   /* LIQUID */
    { 0x0481, 0xFFFF, 0x1010, 0xFFFF, 95, 4, 0, 2, 0, 15, 75 },   /* NEUROFUNK */
    { 0x0141, 0x5555, 0x0100, 0x0849, 85, 0, 0, 2, 0, 35, 70 },   /* GRIME — v39 (item 11): the bass is a sparse syncopated riff now, not a 16th wall */
    { 0x0821, 0xFFFF, 0x1080, 0xFFFF, 80, 0, 8, 2, 0, 40, 65 },   /* IDM */
    { 0x0409, 0xFFFF, 0x1080, 0xFFFF, 75, 0, 12, 2, 0, 45, 65 },   /* GLITCH */
    { 0x1141, 0x5555, 0x0100, 0xFFFF, 85, 0, 10, 2, 0, 35, 70 },   /* PHONK — v39 (item 1): half-time frame — the snare lands on 3 only (0x0100), the full-time 2 & 4 backbeat is gone */
    { 0x0101, 0x8888, 0x1000, 0xFFFF, 60, 2, 8, 1, 0, 70, 65 },   /* DUB */
    { 0x0100, 0x5555, 0x0100, 0xFFFF, 70, 2, 25, 1, 0, 60, 65 },   /* REGGAE — v39 (item 6): the one-drop made real — kick OFF beat 1, kick + clap together on step 9 only; swing raised toward the genre's 25-35 */
    { 0x4949, 0x5555, 0x4848, 0xFFFF, 85, 0, 0, 2, 0, 40, 70 },   /* DANCEHALL */
    { 0x0101, 0x8888, 0x1000, 0xFFFF, 55, 0, 10, 1, 0, 75, 65 },   /* SCI-DUB */
    { 0x0101, 0x5555, 0x1010, 0x5555, 95, 0, 0, 2, 0, 20, 70 },   /* PUNK */
    { 0x0501, 0x5555, 0x1010, 0x5555, 90, 0, 0, 2, 0, 30, 70 },   /* ROCK */
    { 0x0511, 0x5555, 0x1010, 0x5555, 95, 0, 0, 2, 0, 25, 70 },   /* HARD ROCK */
    { 0x1111, 0xFFFF, 0x1010, 0x5555, 95, 0, 0, 2, 0, 20, 70 },   /* PUNK ROCK */
    { 0x4949, 0x2222, 0x1010, 0xFFFF, 80, 0, 0, 2, 1, 30, 75 },   /* BAILE FUNK — v39 (item 16): hats sparse (offbeats only — every source agrees the tamborzao does not wear a 16th hat wall) */
    { 0x1111, 0xFFFF, 0x8888, 0xFFFF, 90, 0, 4, 2, 1, 35, 75 },   /* TRIBAL */
    { 0x0401, 0xBBBB, 0x1010, 0x0481, 80, 0, 24, 2, 0, 35, 70 },   /* TWO-STEP — v39 (item 10): sparse syncopated bass; the swing moves to the hats only (genre_gramx) */
    { 0x1111, 0xBBBB, 0x1010, 0x0421, 85, 4, 20, 2, 0, 35, 70 },   /* UK GARAGE — v39 (item 10): sparse staccato sub stabs; hats-only swing (genre_gramx); ORGAN is home at the BASS palette's head again */
    { 0x0481, 0xFFFF, 0x1010, 0xFFFF, 90, 4, 16, 2, 0, 30, 70 },   /* FUNK */
    { 0x1111, 0x6666, 0x1010, 0x2222, 90, 3, 6, 2, 0, 30, 70 },   /* DISCO */
    { 0x0000, 0x0000, 0x0000, 0xFFFF, 0, 2, 0, 0, 0, 85, 60 },   /* CLASSICAL */
    { 0x1001, 0x8888, 0x0000, 0xFFFF, 40, 2, 0, 1, 0, 80, 55 },   /* NEOCLASSICAL */
    { 0x0101, 0x5555, 0x0000, 0xFFFF, 70, 1, 28, 1, 0, 55, 75 },   /* JAZZ */
    { 0x0000, 0x0000, 0x0000, 0xFFFF, 0, 0, 0, 0, 0, 90, 60 },   /* AMBIENT */
    { 0x1001, 0x8888, 0x0000, 0xFFFF, 45, 2, 0, 1, 0, 75, 55 },   /* SOUNDTRACK */
    { 0x1111, 0xFFFF, 0x1010, 0x5555, 100, 0, 4, 2, 0, 10, 75 },   /* HYPERPOP */
};

/* v39: the grammar extension — the genre-truth audit's second
 * layer. Everything here defaults to 0 = the v38 behaviour; a
 * row opts into exactly the machinery its genre was missing:
 * a scale/mode and a chord loop for the line and bass to follow
 * (item 7), the ride's own pattern + triplet swing for jazz
 * (item 9), hats-only swing for the garage rows (item 10), the
 * ghost-snare layer (items 3/5), the LINE polyrhythm (item 14),
 * the bass-lead arrangement (item 13), and the 4-bar break
 * grids (items 2/5 + the Amen workstream: BREAKBEAT carries
 * the canonical grid, JUNGLE its chopped re-ordering, RAVE the
 * grid's snare/hat layers over its own four-floor kick).
 * The Amen masks are the published transcription (see
 * part_macro.cpp's PAT_AMEN note for the sources): kick
 * {0x0C05, 0x0C05, 0x0405, 0x040C}, snare mains {0x1010,
 * 0x1010, 0x4010, 0x4010}, ghosts {0x8280, 0x8280, 0x0280,
 * 0x0282}, ride {0x5555, 0x5555, 0x5555, 0x5155}. */
typedef struct {
    uint8_t mode, swing_mode, swing_hats, line_poly, bass_lead, pat4;
    int8_t chord[4];
    uint16_t ghost_mask, ride_mask;
    uint16_t p4_kick[4], p4_snare[4], p4_hat[4], p4_ghost[4];
} genre_gramx_t;
static const genre_gramx_t genre_gramx[GENRE_N] = {
    [1]  = { .line_poly = 12 },   /* PSYTRANCE — the lead layers a 12-cycle against the bar */
    [2]  = { .line_poly = 12 },   /* GOA — polyrhythmic lead layers (Ian's ground truth) */
    [11] = { .mode = 2, .chord = { 0, 5, 7, 9 } },   /* DETROIT */
    [16] = { .mode = 2, .chord = { 0, 5, 0, 7 } },   /* CHICAGO */
    [18] = { .pat4 = 1,   /* RAVE — the break over the four-floor kick */
             .p4_kick = { 0x1111, 0x1111, 0x1111, 0x1111 },
             .p4_snare = { 0x1010, 0x1010, 0x4010, 0x4010 },
             .p4_hat = { 0x5555, 0x5555, 0x5555, 0x5155 },
             .p4_ghost = { 0x8280, 0x8280, 0x0280, 0x0282 } },
    [23] = { .mode = 1, .chord = { 0, 8, 10, 0 } },   /* DEEP HOUSE */
    [26] = { .mode = 1, .bass_lead = 1, .chord = { 0, 0, 8, 10 } },   /* GOTH — bass-lead, i-VI-VII */
    [27] = { .mode = 1, .chord = { 0, 8, 0, 10 } },   /* DARKWAVE — the moving synth twin (item 13: separated from GOTH) */
    [28] = { .mode = 1, .chord = { 0, 0, 8, 0 } },   /* POST-PUNK */
    [30] = { .chord = { 0, 0, 1, 0 } },   /* DOOM METAL — the flat-II lurch */
    [32] = { .pat4 = 1,   /* BREAKBEAT — the Amen, canonical 4-bar form */
             .p4_kick = { 0x0C05, 0x0C05, 0x0405, 0x040C },
             .p4_snare = { 0x1010, 0x1010, 0x4010, 0x4010 },
             .p4_hat = { 0x5555, 0x5555, 0x5555, 0x5155 },
             .p4_ghost = { 0x8280, 0x8280, 0x0280, 0x0282 } },
    [33] = { .ghost_mask = 0x8480 },   /* UK DRUM AND BASS — ghost snares on steps 8, 11, 16: the two-step rolls */
    [34] = { .pat4 = 1,   /* JUNGLE — the Amen CHOPPED: bar 4's figure arrives a bar early (the 2-bar chop variation) */
             .p4_kick = { 0x0C05, 0x0C05, 0x040C, 0x0405 },
             .p4_snare = { 0x1010, 0x1010, 0x4010, 0x4010 },
             .p4_hat = { 0x5555, 0x5555, 0x5155, 0x5555 },
             .p4_ghost = { 0x8280, 0x8280, 0x0282, 0x0280 } },
    [35] = { .mode = 3, .chord = { 0, 7, 9, 5 } },   /* LIQUID — I-V-vi-IV */
    [51] = { .swing_hats = 1 },   /* TWO-STEP — hats shuffle, kick/snare straight */
    [52] = { .swing_hats = 1 },   /* UK GARAGE — hats shuffle, kick/snare straight */
    [53] = { .mode = 2, .chord = { 0, 0, 0, 5 } },   /* FUNK */
    [54] = { .mode = 4, .chord = { 0, 0, 5, 7 } },   /* DISCO — I-I-IV-V */
    [55] = { .mode = 3, .chord = { 0, 5, 7, 0 } },   /* CLASSICAL — I-IV-V-I (item 15's rename call stays Ian's) */
    [56] = { .mode = 5, .chord = { 0, 5, 7, 0 } },   /* NEOCLASSICAL — harmonic minor */
    [57] = { .mode = 2, .swing_mode = 1, .ride_mask = 0xDDDD, .chord = { 0, 5, 7, 0 } },   /* JAZZ — Dorian, triplet swing, spang-a-lang (0xDDDD: steps 1,3,4 of every beat), i-iv-V-i */
};

/* v36: one voice palette per genre — three preferred engines
 * per part (TRK_ENGINES indices), drawn with weights 3/2/1
 * when the palette wins the spread roll; the rest of the
 * time the draw is the full unified list. Preferences,
 * never fences. Rows are in the genre table's part order
 * (K/B/L/P/E/A); genre_palette_engine maps PART_* onto them. */
static const uint8_t genre_pal[GENRE_N][6][3] = {
    { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } },   /* OFF */
    { { 29, 30, 25 }, { 31, 11, 10 }, { 2, 11, 14 }, { 29, 24, 18 }, { 17, 19, 13 }, { 12, 6, 21 } },   /* PSYTRANCE */
    { { 29, 30, 25 }, { 31, 11, 10 }, { 3, 4, 5 }, { 29, 24, 18 }, { 17, 19, 13 }, { 13, 15, 12 } },   /* GOA */
    { { 29, 22, 25 }, { 31, 10, 11 }, { 2, 11, 14 }, { 29, 24, 18 }, { 17, 19, 13 }, { 12, 6, 21 } },   /* FULL-ON */
    { { 30, 25, 29 }, { 10, 18, 31 }, { 18, 2, 11 }, { 29, 24, 18 }, { 18, 16, 19 }, { 12, 18, 6 } },   /* DARK PSY */
    { { 29, 24, 22 }, { 31, 11, 10 }, { 8, 14, 13 }, { 24, 29, 23 }, { 19, 17, 16 }, { 12, 6, 21 } },   /* HI-TECH */
    { { 30, 27, 29 }, { 20, 21, 11 }, { 11, 6, 20 }, { 29, 24, 18 }, { 19, 33, 17 }, { 12, 21, 6 } },   /* FOREST */
    { { 29, 30, 25 }, { 31, 14, 11 }, { 14, 2, 15 }, { 29, 24, 18 }, { 17, 19, 13 }, { 12, 13, 6 } },   /* PROGRESSIVE PSY */
    { { 22, 29, 23 }, { 31, 10, 18 }, { 2, 9, 11 }, { 23, 29, 22 }, { 18, 16, 19 }, { 12, 18, 21 } },   /* PUNK TECHNO */
    { { 29, 30, 22 }, { 31, 10, 18 }, { 2, 9, 11 }, { 29, 23, 24 }, { 18, 19, 17 }, { 12, 18, 21 } },   /* TECHNO */
    { { 29, 22, 30 }, { 31, 18, 10 }, { 2, 9, 11 }, { 29, 24, 23 }, { 18, 19, 17 }, { 12, 18, 21 } },   /* HARD TECHNO */
    { { 30, 29, 27 }, { 14, 31, 15 }, { 39, 15, 3 }, { 27, 29, 24 }, { 13, 15, 17 }, { 7, 15, 12 } },   /* DETROIT — v39 (item 8): EP stabs head LINE */
    { { 30, 29, 0 }, { 31, 20, 11 }, { 6, 21, 2 }, { 29, 18, 24 }, { 12, 19, 17 }, { 12, 6, 21 } },   /* DUB TECHNO */
    { { 22, 29, 30 }, { 10, 31, 18 }, { 9, 2, 8 }, { 23, 29, 24 }, { 18, 19, 17 }, { 12, 18, 21 } },   /* EBM */
    { { 22, 30, 29 }, { 18, 31, 10 }, { 18, 2, 10 }, { 29, 23, 24 }, { 18, 19, 16 }, { 18, 12, 33 } },   /* INDUSTRIAL TECHNO */
    { { 29, 30, 22 }, { 31, 10, 11 }, { 31, 2, 11 }, { 29, 23, 24 }, { 18, 19, 17 }, { 12, 18, 21 } },   /* ACID TECHNO */
    { { 30, 29, 27 }, { 14, 31, 20 }, { 39, 15, 14 }, { 27, 24, 29 }, { 13, 15, 17 }, { 7, 13, 12 } },   /* CHICAGO — v39 (item 8): the EP heads LINE (the house piano) */
    { { 29, 25, 30 }, { 31, 14, 9 }, { 9, 39, 15 }, { 29, 24, 23 }, { 15, 13, 17 }, { 7, 13, 12 } },   /* EURO — v39 (item 8): EP stabs in the LINE palette */
    { { 29, 22, 25 }, { 31, 11, 10 }, { 41, 39, 9 }, { 28, 29, 23 }, { 16, 19, 17 }, { 7, 13, 12 } },   /* RAVE — v39 (item 2): HOOVER + EP in the LINE palette, BREAKBEAT heads PERC (the break layer, with the pat4 grid in genre_gramx) */
    { { 29, 30, 25 }, { 31, 14, 11 }, { 7, 14, 15 }, { 29, 24, 23 }, { 13, 17, 15 }, { 7, 13, 15 } },   /* RAVE TRANCE */
    { { 29, 30, 25 }, { 31, 14, 11 }, { 9, 14, 7 }, { 29, 24, 23 }, { 13, 17, 15 }, { 13, 7, 12 } },   /* EUROTRANCE — v39 (item 16): VIRTUAL ANALOG heads LINE (the supersaw approximation) */
    { { 30, 29, 27 }, { 9, 31, 14 }, { 9, 1, 14 }, { 27, 29, 24 }, { 13, 14, 17 }, { 7, 12, 13 } },   /* SYNTHWAVE */
    { { 29, 30, 25 }, { 31, 10, 14 }, { 31, 2, 9 }, { 29, 24, 27 }, { 13, 17, 15 }, { 7, 13, 12 } },   /* ACID HOUSE */
    { { 30, 27, 29 }, { 20, 14, 31 }, { 39, 15, 14 }, { 27, 24, 29 }, { 13, 21, 17 }, { 12, 13, 21 } },   /* DEEP HOUSE — v39 (item 8): the EP heads LINE */
    { { 22, 30, 18 }, { 18, 10, 31 }, { 18, 10, 2 }, { 29, 23, 18 }, { 34, 18, 33 }, { 18, 33, 12 } },   /* INDUSTRIAL — v39 (item 16): SAMPLER heads EVENTS */
    { { 22, 0, 30 }, { 20, 21, 18 }, { 21, 20, 16 }, { 29, 23, 18 }, { 33, 16, 18 }, { 12, 21, 18 } },   /* HORROR */
    { { 29, 30, 27 }, { 20, 31, 9 }, { 40, 20, 9 }, { 27, 29, 23 }, { 19, 17, 13 }, { 7, 12, 20 } },   /* GOTH — v39 (items 12/13): GUITAR heads LINE (the chorus texture); the bass-lead flag is in genre_gramx */
    { { 29, 30, 22 }, { 9, 31, 20 }, { 9, 20, 2 }, { 29, 23, 18 }, { 18, 16, 19 }, { 18, 12, 6 } },   /* DARKWAVE */
    { { 27, 29, 22 }, { 20, 9, 31 }, { 40, 20, 9 }, { 27, 23, 29 }, { 19, 13, 17 }, { 18, 12, 6 } },   /* POST-PUNK — v39 (item 12): GUITAR heads LINE (the angular figures) */
    { { 27, 29, 30 }, { 20, 14, 31 }, { 40, 7, 14 }, { 27, 29, 24 }, { 13, 17, 19 }, { 7, 12, 13 } },   /* SHOEGAZE — v39 (item 12): GUITAR heads LINE (the wall) */
    { { 22, 27, 30 }, { 20, 18, 31 }, { 40, 20, 10 }, { 22, 27, 23 }, { 18, 19, 33 }, { 21, 12, 18 } },   /* DOOM METAL — v39 (item 12): GUITAR heads LINE (the downtuned riff voice the row always lacked) */
    { { 25, 22, 29 }, { 36, 10, 18 }, { 10, 2, 18 }, { 28, 23, 29 }, { 19, 16, 17 }, { 12, 18, 6 } },   /* DUBSTEP — v39 (item 4): WOBBLE heads the BASS palette (additive, tempo-synced) */
    { { 28, 27, 25 }, { 28, 11, 20 }, { 14, 9, 2 }, { 28, 23, 24 }, { 34, 19, 13 }, { 12, 7, 13 } },   /* BREAKBEAT */
    { { 25, 28, 29 }, { 37, 11, 31 }, { 2, 10, 14 }, { 28, 24, 23 }, { 19, 17, 16 }, { 12, 18, 6 } },   /* UK DRUM AND BASS — v39 (item 3): REESE heads the BASS palette; the WAVESHAPING growl is OUT of the head slot (Ian: that growl is dubstep's) */
    { { 28, 25, 27 }, { 37, 11, 20 }, { 14, 3, 9 }, { 28, 23, 24 }, { 34, 13, 19 }, { 12, 13, 7 } },   /* JUNGLE — v39: REESE heads the BASS palette */
    { { 27, 28, 25 }, { 37, 20, 31 }, { 39, 15, 14 }, { 27, 24, 28 }, { 13, 15, 17 }, { 13, 12, 7 } },   /* LIQUID — v39: the gentle REESE heads BASS, the EP heads LINE */
    { { 25, 29, 22 }, { 36, 37, 10 }, { 2, 10, 18 }, { 28, 23, 24 }, { 18, 19, 17 }, { 12, 18, 6 } },   /* NEUROFUNK — v39: WOBBLE (gentle depth = the morphing mid-bass) + REESE head the BASS palette */
    { { 30, 25, 22 }, { 8, 31, 10 }, { 8, 2, 16 }, { 23, 29, 24 }, { 16, 19, 17 }, { 12, 18, 6 } },   /* GRIME */
    { { 28, 27, 22 }, { 21, 20, 14 }, { 21, 14, 13 }, { 28, 24, 19 }, { 19, 13, 16 }, { 21, 12, 13 } },   /* IDM */
    { { 28, 22, 25 }, { 18, 21, 10 }, { 18, 13, 8 }, { 24, 28, 19 }, { 19, 16, 33 }, { 12, 18, 13 } },   /* GLITCH */
    { { 30, 25, 29 }, { 31, 11, 18 }, { 38, 16, 14 }, { 23, 29, 24 }, { 34, 16, 19 }, { 12, 18, 7 } },   /* PHONK — v39 (item 1): COWBELL heads the LINE palette — the genre's lead instrument exists now */
    { { 30, 27, 29 }, { 20, 31, 11 }, { 32, 6, 21 }, { 27, 29, 24 }, { 34, 19, 17 }, { 12, 6, 18 } },   /* DUB */
    { { 27, 30, 29 }, { 20, 14, 31 }, { 32, 15, 20 }, { 27, 23, 29 }, { 13, 17, 34 }, { 12, 6, 21 } },   /* REGGAE */
    { { 30, 29, 25 }, { 20, 31, 14 }, { 9, 14, 16 }, { 23, 29, 24 }, { 17, 13, 19 }, { 12, 6, 21 } },   /* DANCEHALL */
    { { 30, 29, 22 }, { 18, 20, 31 }, { 6, 18, 2 }, { 27, 29, 24 }, { 19, 33, 17 }, { 12, 18, 6 } },   /* SCI-DUB */
    { { 22, 27, 23 }, { 20, 10, 9 }, { 40, 20, 9 }, { 23, 27, 22 }, { 19, 13, 17 }, { 20, 7, 12 } },   /* PUNK — v39 (item 12): GUITAR heads LINE */
    { { 27, 22, 29 }, { 20, 9, 31 }, { 40, 20, 9 }, { 27, 23, 29 }, { 19, 13, 17 }, { 20, 7, 12 } },   /* ROCK — v39 (item 12): GUITAR heads LINE */
    { { 22, 27, 29 }, { 20, 10, 31 }, { 40, 10, 20 }, { 27, 23, 29 }, { 19, 13, 17 }, { 20, 7, 12 } },   /* HARD ROCK — v39 (item 12): GUITAR heads LINE */
    { { 22, 29, 27 }, { 20, 9, 10 }, { 40, 20, 9 }, { 23, 22, 27 }, { 19, 13, 17 }, { 20, 7, 12 } },   /* PUNK ROCK — v39 (item 12): GUITAR heads LINE */
    { { 30, 25, 29 }, { 31, 18, 11 }, { 16, 9, 14 }, { 27, 30, 23 }, { 34, 17, 19 }, { 12, 7, 13 } },   /* BAILE FUNK — v39 (item 16): ACOUSTIC (the toms) heads PERC */
    { { 30, 27, 22 }, { 20, 31, 21 }, { 21, 6, 20 }, { 27, 23, 33 }, { 33, 19, 17 }, { 12, 21, 6 } },   /* TRIBAL */
    { { 25, 27, 30 }, { 20, 31, 14 }, { 15, 14, 9 }, { 24, 27, 29 }, { 13, 17, 15 }, { 13, 7, 12 } },   /* TWO-STEP */
    { { 29, 30, 25 }, { 32, 31, 14 }, { 15, 14, 9 }, { 24, 29, 27 }, { 13, 15, 17 }, { 7, 12, 13 } },   /* UK GARAGE — v39 (item 10): ORGAN heads the BASS palette again (reversing the v38 re-point the audit flagged) */
    { { 27, 29, 22 }, { 20, 31, 10 }, { 40, 32, 9 }, { 27, 23, 24 }, { 13, 17, 19 }, { 7, 13, 12 } },   /* FUNK — v39 (item 12): GUITAR heads LINE (the wah chop, via TIMBRE) */
    { { 29, 30, 27 }, { 31, 20, 14 }, { 7, 15, 14 }, { 24, 29, 23 }, { 13, 15, 17 }, { 7, 13, 12 } },   /* DISCO */
    { { 0, 27, 22 }, { 20, 21, 7 }, { 39, 20, 21 }, { 0, 27, 24 }, { 21, 13, 15 }, { 7, 12, 21 } },   /* CLASSICAL — v39 (item 8): the EP heads LINE; the rename-or-resource call (item 15) stays Ian's — flagged in the RELEASE, not assumed */
    { { 27, 22, 0 }, { 20, 21, 14 }, { 39, 20, 7 }, { 27, 24, 19 }, { 21, 13, 19 }, { 12, 7, 21 } },   /* NEOCLASSICAL — v39 (item 8): the EP heads LINE */
    { { 27, 26, 25 }, { 20, 21, 14 }, { 39, 32, 20 }, { 42, 27, 26 }, { 13, 21, 17 }, { 7, 12, 21 } },   /* JAZZ — v39 (item 9): RIDE KIT heads PERC (the ride is the timekeeper), EP heads LINE (the comping) */
    { { 0, 27, 22 }, { 21, 20, 12 }, { 6, 21, 13 }, { 0, 24, 27 }, { 19, 13, 17 }, { 12, 6, 21 } },   /* AMBIENT */
    { { 27, 22, 30 }, { 20, 21, 31 }, { 7, 20, 15 }, { 27, 24, 23 }, { 21, 13, 19 }, { 7, 12, 21 } },   /* SOUNDTRACK */
    { { 29, 25, 22 }, { 31, 8, 10 }, { 35, 8, 16 }, { 24, 29, 23 }, { 16, 17, 19 }, { 13, 7, 12 } },   /* HYPERPOP — v39 (item 16): FORMANT heads LINE */
};

/* --- v36: the grammar + palette machinery. genre_apply pushes
 * the genre's grammar into the engine (ps_grammar_set) and draws
 * each track's engine from the genre's palette (weighted 3/2/1
 * when the spread roll lands, the full unified list otherwise —
 * preferences, never fences). The draw is a pure function of a
 * random word so the unit tests can hold it to account; the
 * rolling seed advances on every draw, so a dice re-roll draws
 * afresh.
 * v38 (audit F7): WHO draws is now explicit. The v36 code drew on
 * every apply that was not a boot restore — including a plain
 * hand pick on this page, which silently redrew all six of the
 * performer's engines. The v36 brief scoped palette draws to
 * generation and the dice re-roll, so from v38 the draw happens
 * ONLY on the dice path (genre_select_draw, called by
 * dice_full_reroll). A hand pick, a script pick and boot's
 * restore all preserve the performer's engines: the grammar (a
 * pure function of the genre) lands, the engines stay theirs. --- */
static uint32_t genre_pal_seed = 0x9E3779B9u;
static int genre_draw_engines;   /* v38 (F7): set only around the dice path's select */
static uint32_t genre_pal_rand(void)
{
    genre_pal_seed = genre_pal_seed * 1664525u + 1013904223u;
    return genre_pal_seed >> 8;
}
int genre_palette_engine(int g, int part, uint32_t r)
{
    /* the palette's rows are in the genre table's part order
     * (K/B/L/P/E/A, as type[6] has always been), while the part
     * arguments here are PART_* (KICK BASS PERC LINE EVENTS
     * ATMOS) — PERC and LINE swap rows. */
    static const uint8_t PAL_ROW[6] = { 0, 1, 3, 2, 4, 5 };
    const genre_gram_t *gr;
    uint32_t w;
    if (g <= 0 || g >= GENRE_N || part < 0 || part >= 6)
        return (int)(r % (uint32_t)ps_track_nengines(0));
    gr = &genre_gram[g];
    if ((r % 100u) < (uint32_t)gr->spread) {
        w = (r / 100u) % 6u;
        return genre_pal[g][PAL_ROW[part]][w < 3u ? 0 : w < 5u ? 1 : 2];
    }
    return (int)((r / 100u) % (uint32_t)ps_track_nengines(0));   /* v39: the full list is 43 now */
}
static void genre_roll_engines(int g)
{
    int p;
    for (p = 0; p < 6; p++)
        ps_track_engine(p, genre_palette_engine(g, p, genre_pal_rand()));
    logmsg("genre: palette draw -> KICK=%s BASS=%s LINE=%s PERC=%s EVENTS=%s ATMOS=%s (spread %d%%)\\n",
           ps_track_engine_name(0, ps_track_engine_now(0)), ps_track_engine_name(1, ps_track_engine_now(1)),
           ps_track_engine_name(2, ps_track_engine_now(2)), ps_track_engine_name(3, ps_track_engine_now(3)),
           ps_track_engine_name(4, ps_track_engine_now(4)), ps_track_engine_name(5, ps_track_engine_now(5)),
           genre_gram[g].spread);
}
static void genre_grammar_apply(int g)
{
    const genre_gram_t *gr = &genre_gram[g];
    const genre_gramx_t *gx = &genre_gramx[g];
    ps_grammar_t gg;
    int i;
    memset(&gg, 0, sizeof gg);
    gg.on = 1;
    gg.swing = gr->swing;
    gg.drum_w = gr->drum_w;
    gg.poly = gr->poly;
    gg.open = gr->open;
    gg.hat_prob = gr->hat_prob;
    gg.kick_mask = gr->kick;
    gg.hat_mask = gr->hat;
    gg.clap_mask = gr->clap;
    gg.bass_mask = gr->bass;
    for (i = 0; i < 16; i++)
        gg.bass_off[i] = GRAM_OFFS[gr->off][i];
    /* v39: the extension layer (all-zero for most rows) */
    gg.mode = gx->mode;
    gg.swing_mode = gx->swing_mode;
    gg.swing_hats = gx->swing_hats;
    gg.line_poly = gx->line_poly;
    gg.bass_lead = gx->bass_lead;
    gg.pat4 = gx->pat4;
    gg.ghost_mask = gx->ghost_mask;
    gg.ride_mask = gx->ride_mask;
    for (i = 0; i < 4; i++) {
        gg.chord[i] = gx->chord[i];
        gg.p4_kick[i] = gx->p4_kick[i];
        gg.p4_snare[i] = gx->p4_snare[i];
        gg.p4_hat[i] = gx->p4_hat[i];
        gg.p4_ghost[i] = gx->p4_ghost[i];
    }
    ps_grammar_set(&gg);
    logmsg("genre: grammar %s — kick %04x hat %04x clap %04x bass %04x swing %d drumw %d poly %d open %d hatp %d\\n",
           genre_defs[g].name, gg.kick_mask, gg.hat_mask, gg.clap_mask, gg.bass_mask,
           gg.swing, gg.drum_w, gg.poly, gg.open, gg.hat_prob);
    if (gx->mode || gx->pat4 || gx->ride_mask || gx->ghost_mask || gx->line_poly || gx->bass_lead || gx->swing_hats || gx->chord[0] || gx->chord[1] || gx->chord[2] || gx->chord[3])
        logmsg("genre: grammar-x %s — mode %d swing_mode %d swing_hats %d line_poly %d bass_lead %d pat4 %d ghost %04x ride %04x chord %d/%d/%d/%d\n",
               genre_defs[g].name, gg.mode, gg.swing_mode, gg.swing_hats, gg.line_poly, gg.bass_lead,
               gg.pat4, gg.ghost_mask, gg.ride_mask, gg.chord[0], gg.chord[1], gg.chord[2], gg.chord[3]);
}

/* --- the families: name + first row (OFF is row 0, before PSY). --- */
static const struct { const char *name; int first; } genre_families[GEN_FAM_N] = {
    { "PSY", 1 }, { "TECHNO", 8 }, { "DANCE", 16 }, { "DARK", 24 }, { "BASS", 31 },
    { "DUB", 41 }, { "ROCK", 45 }, { "GROOVE", 49 }, { "FEEL", 55 },
};
static const char *genre_name(int g) { return genre_defs[(g < 0 || g >= GENRE_N) ? 0 : g].name; }
static int genre_family_of(int g)   /* -1 for OFF */
{
    if (g <= 0) return -1;
    for (int f = GEN_FAM_N - 1; f >= 0; f--)
        if (g >= genre_families[f].first) return f;
    return 0;
}
static const char *genre_fit_name(int fit)
{
    return fit == GEN_FIT_NATIVE ? "NATIVE" : fit == GEN_FIT_STRETCH ? "STRETCH" : "SKETCH";
}
static uint16_t genre_fit_col(int fit)   /* NATIVE green, STRETCH white, SKETCH amber */
{
    return fit == GEN_FIT_NATIVE ? C_LATCH : fit == GEN_FIT_STRETCH ? C_TEXT : C_HELD;
}
/* A genre's effective echo values: its override if it has one, else
 * the PAR defaults (FB 42, TIME 3/16, LEVEL 50). Used by the page
 * (the breaks/echo line) and by the unit tests (the echo floor). */
static int genre_ov_get(int g, int p, int dflt)
{
    const genre_def_t *d = &genre_defs[g];
    for (int i = 0; i < 10 && d->ov[i].p >= 0; i++)
        if (d->ov[i].p == p) return d->ov[i].v;
    return dflt;
}
static int genre_echo_fb(int g) { return genre_ov_get(g, P_ECHO_FB, 42); }
static int genre_echo_time(int g) { return genre_ov_get(g, P_ECHO_TIME, 0); }
static int genre_echo_level(int g) { return genre_ov_get(g, P_ECHO_LEVEL, 50); }

/* v25: the echo TIME's floor, by GET_* code (3/16, 1/8, 1/4T, 3/32),
 * and the longest TIME that fits a given global BPM. A genre's TIME
 * is validated against the current global BPM, never the genre's
 * design BPM; if it does not fit, the longest TIME that does is
 * used instead (3/32 fits any global BPM >= 48, and the range is
 * 50..250, so there is always one). */
static int genre_echo_time_floor(int t)
{
    static const int floor[4] = { 97, 65, 86, 48 };   /* GET_3_16, GET_1_8, GET_1_4T, GET_3_32 */
    if (t < 0 || t > 3) t = 0;
    return floor[t];
}
static int genre_echo_time_fit(int t, int bpm)
{
    static const int order[4] = { 0, 2, 1, 3 };   /* longest -> shortest: 3/16, 1/4T, 1/8, 3/32 */
    int i;
    if (t < 0 || t > 3) t = 0;
    if (bpm >= genre_echo_time_floor(t)) return t;
    for (i = 0; i < 4; i++)
        if (bpm >= genre_echo_time_floor(order[i])) return order[i];
    return 3;
}

/* --- GENRE-LOCK state, read by app/auto.h (patches/genre-lock.patch).
 * Non-static by design: the unity TU (app.c -> auto.h) declares them
 * extern. genre_lock_on is 0 when no genre is selected or the lock
 * is off, and the chapter plan is then untouched. --- */
int genre_lock_on = 0;
int genre_lock_world = 2;   /* the selected genre's world */
int genre_lock_root = 30;   /* the selected genre's root note (MIDI), 27..33 */
int genre_lock_mac0 = 50, genre_lock_mac1 = 50, genre_lock_mac2 = 50, genre_lock_mac3 = 50;

/* au_genre_apply() lives in the patched auto.h (unity TU): it moves
 * a running AUTO PLAY set onto a genre picked mid-set (the macro
 * glide values only — v25: the tempo base is the global BPM and is
 * never moved). Declared here so genre_apply() can call it; the test
 * build stubs it. */
void au_genre_apply(const int mac[4]);

/* --- state --- */
static int genre_sel;              /* the selected row (GENRE_OFF = none) */
static int genre_modified;         /* the user steered away from the preset (*) */
static int genre_lock = 1;         /* GENRE-LOCK toggle, default ON */
static int genre_scroll;           /* top visible row (0..GENRE_N-8) */
static int genre_last_chapter = -1;   /* au.cur at the last poll (-1 = unset) */
static int genre_active = 0;       /* also tentatively declared before render_frame() */
static int genre_enter_page;
static void genre_scroll_to_sel(void)
{
    int max_scroll = GENRE_N - GENRE_ROWS_VISIBLE;
    if (max_scroll < 0) max_scroll = 0;
    if (genre_sel < genre_scroll) genre_scroll = genre_sel;
    if (genre_sel >= genre_scroll + GENRE_ROWS_VISIBLE)
        genre_scroll = genre_sel - GENRE_ROWS_VISIBLE + 1;
    if (genre_scroll < 0) genre_scroll = 0;
    if (genre_scroll > max_scroll) genre_scroll = max_scroll;
}
/* the status line ("GENRE DARK PSY", "*" when modified) — the page,
 * the log lines and the info blocks on every page share it. */
static const char *genre_status_name(void)
{
    static char buf[32];
    if (genre_sel == GENRE_OFF) return "OFF";
    snprintf(buf, sizeof buf, "%s%s", genre_name(genre_sel), genre_modified ? "*" : "");
    return buf;
}
static void genre_status_draw(int x, int y, int sc)
{
    if (genre_sel == GENRE_OFF) return;
    char buf[40];
    snprintf(buf, sizeof buf, "GENRE %s", genre_status_name());
    ftext(x, y, sc, genre_defs[genre_sel].fit == GEN_FIT_SKETCH ? C_HELD : C_TEXT, buf);
}

/* --- persistence: warp.store2 (OBJ_GENRE, app.h — added by the
 * v24 genre-lock patch, so the object number follows the enum, not
 * a literal) — the genre index plus the GENRE-LOCK state. --- */
#define GENRE_STORE_OBJ OBJ_GENRE
typedef struct { uint8_t genre, lock, reserved[2]; } genre_store_t;
static int genre_store_pack(uint8_t genre, uint8_t lock, genre_store_t *st)
{
    if (!st || genre >= GENRE_N) return -1;
    st->genre = genre;
    st->lock = lock ? 1 : 0;
    st->reserved[0] = st->reserved[1] = 0;
    return 0;
}
static int genre_store_unpack(const genre_store_t *st, size_t n, int *genre, int *lock)
{
    if (!st || n != sizeof(genre_store_t) || st->genre >= GENRE_N) return -1;
    if (genre) *genre = st->genre;
    if (lock) *lock = st->lock ? 1 : 0;
    return 0;
}
static void genre_save(void)
{
    genre_store_t st;
    if (genre_store_pack((uint8_t)genre_sel, (uint8_t)genre_lock, &st) != 0) return;
    if (plat_store_save(GENRE_STORE_OBJ, &st, sizeof st) == 0)
        logmsg("genre: saved %s (LOCK %s)\n", genre_status_name(), genre_lock ? "ON" : "OFF");
}
static int genre_load_saved(int *genre, int *lock)
{
    genre_store_t st;
    int n = plat_store_load(GENRE_STORE_OBJ, &st, sizeof st);
    if (n != (int)sizeof st) return -1;
    return genre_store_unpack(&st, (size_t)n, genre, lock);
}

/* --- applying a genre: reset all P_ to PAR defaults (except the
 * tempo — P_TEMPO is the global BPM, the user's, and a genre never
 * touches it), then the bundle. The type/style calls are queued
 * (ps_type/ps_line_style post a command the render drains at the
 * next block begin, so a type takes from the next note;
 * ps_bass_shape is immediate, from the next bar)
 * — the log below therefore shows the intended types and the
 * read-back of the synchronous state (BPM, world, root, macros,
 * overrides), which is what the headless proof checks. --- */
static void genre_apply(int g)
{
    const genre_def_t *d = &genre_defs[g];
    int p, i;
    for (p = 0; p < P_NPARAMS; p++)
        if (p != P_TEMPO)   /* v25: the global BPM survives a genre pick */
            ps_set(p, ps_param(p)->def);
    ps_world(d->world);
    /* v25: no tempo here. The global BPM is the user's (the GROOVE
     * page TEMPO knob, 50..250, default 136); the genre's bpm is
     * its design tempo, a reference only, never applied. */
    ps_set(P_ROOT, d->root);
    for (i = 0; i < 4; i++)
        ps_set(P_ENERGY + i, d->mac[i]);
    ps_type(PART_KICK, d->type[0]);
    ps_type(PART_BASS, d->type[1]);
    ps_type(PART_LINE, d->type[2]);
    ps_type(PART_PERC, d->type[3]);
    ps_type(PART_EVENTS, d->type[4]);
    ps_type(PART_ATMOS, d->type[5]);
    ps_bass_shape(d->shape);
    ps_line_style(d->style);
    for (i = 0; i < 10 && d->ov[i].p >= 0; i++)
        ps_set(d->ov[i].p, d->ov[i].v);
    ps_set(P_BREAKS, d->brk);
    ps_set(P_BREAK_LEN, d->brk_len);
    ps_set(P_BUILD_LEN, d->bld_len);
    /* v25: the echo TIME is validated against the current global BPM
     * (the genre's design BPM is never applied). A TIME that needs a
     * higher BPM than the global one falls back to the longest TIME
     * that fits — the genre's echo still sounds, at a subdivision the
     * buffer holds. */
    int applied_echo_time = ps_get(P_ECHO_TIME);
    {
        int fit = genre_echo_time_fit(applied_echo_time, ps_bpm());
        if (fit != applied_echo_time) {
            logmsg("genre: echo TIME %s needs BPM >= %d, global is %d — using %s\\n",
                   ps_echo_time_name(applied_echo_time), genre_echo_time_floor(applied_echo_time),
                   ps_bpm(), ps_echo_time_name(fit));
            ps_set(P_ECHO_TIME, fit);
            applied_echo_time = fit;
        }
    }
    /* v36: the genre's rhythm grammar goes into the engine.
     * v38 (F7): its voice palette is drawn onto the six tracks
     * ONLY when the dice path asked for a draw (genre_draw_engines,
     * set by genre_select_draw). A hand pick, a script pick and
     * boot's restore preserve the performer's engines — the
     * grammar lands, the engines stay theirs. */
    genre_grammar_apply(g);
    if (genre_draw_engines)
        genre_roll_engines(g);
    else
        logmsg("genre: engines preserved — the performer's set stays (v38 F7)\n");
    /* AUTO PLAY: the set owns the macros/root while it runs
     * (au_push rewrites them every bar), so a genre picked mid-set
     * has to move the set, not just the knobs. au_genre_apply()
     * moves au.val to the genre's macros (and, with the lock on, the
     * current chapter's macros too). The tempo is never moved: the
     * set's tempo base (au.base) is the global BPM, and only the
     * TEMPO knob moves it. The root goes through ps_auto_root (the
     * chapter staging consumes it at the next drop; with the lock on,
     * the plan clamps later chapters near it). With AUTO PLAY off,
     * clear any stale auto root so P_ROOT governs. */
    int au_on = 0;
    r36s_expect("autoplay", &au_on);
    int root_note = ps_world_root(d->world) + d->root;
    if (root_note < 27) root_note = 27;
    if (root_note > 33) root_note = 33;
    if (au_on) {
        ps_auto_root(root_note);
        int mac[4] = { d->mac[0], d->mac[1], d->mac[2], d->mac[3] };
        au_genre_apply(mac);
    } else {
        ps_auto_root(0);
    }
    logmsg("genre: applied %s (row %d/%d, %s, %s, %s) -> world %d %s design-bpm %d root %+d (note %d) mac %d/%d/%d/%d shape %s style %s types %s/%s/%s/%s/%s/%s breaks %d/%s/%s echo FB%d %s LVL%d [readback bpm=%d world=%d root=%d mac=%d/%d/%d/%d shape=%s]\n",
           d->name, g, GENRE_N - 1, genre_families[d->family].name, genre_fit_name(d->fit),
           d->tag == GEN_TAG_FEEL ? "feel" : "rhythm",
           d->world, ps_world_name(d->world), d->bpm, d->root, root_note,
           d->mac[0], d->mac[1], d->mac[2], d->mac[3],
           ps_bass_shape_name(d->shape), ps_line_style_name(d->style),
           ps_type_name(PART_KICK, d->type[0]), ps_type_name(PART_BASS, d->type[1]),
           ps_type_name(PART_LINE, d->type[2]), ps_type_name(PART_PERC, d->type[3]),
           ps_type_name(PART_EVENTS, d->type[4]), ps_type_name(PART_ATMOS, d->type[5]),
           d->brk, ps_phase_name(P_BREAK_LEN, d->brk_len), ps_phase_name(P_BUILD_LEN, d->bld_len),
           genre_echo_fb(g), ps_echo_time_name(applied_echo_time), genre_echo_level(g),
           ps_bpm(), ps_world_now(), ps_get(P_ROOT),
           ps_get(P_ENERGY), ps_get(P_DETAIL), ps_get(P_DARK), ps_get(P_DRIFT),
           ps_bass_shape_name(ps_bass_shape_now()));
}
/* keep the GENRE-LOCK globals (auto.h) in step with the selection:
 * the lock constrains chapters only while a genre is selected and
 * the toggle is on. */
static void genre_lock_sync(void)
{
    if (genre_sel == GENRE_OFF || !genre_lock) {
        genre_lock_on = 0;
        return;
    }
    const genre_def_t *d = &genre_defs[genre_sel];
    genre_lock_on = 1;
    genre_lock_world = d->world;
    int root_note = ps_world_root(d->world) + d->root;
    if (root_note < 27) root_note = 27;
    if (root_note > 33) root_note = 33;
    genre_lock_root = root_note;
    genre_lock_mac0 = d->mac[0];
    genre_lock_mac1 = d->mac[1];
    genre_lock_mac2 = d->mac[2];
    genre_lock_mac3 = d->mac[3];
}
/* v36: read-backs for the DICE page (part_macro.c): the selected
 * genre, and whether GENRE-LOCK currently binds (a genre selected
 * AND the lock on — genre_lock_on already encodes exactly that). */
int genre_current(void) { return genre_sel; }
int genre_locked_now(void) { return genre_lock_on && genre_sel != GENRE_OFF; }
static void genre_select(int sel)
{
    if (sel < 0 || sel >= GENRE_N) return;
    /* max2frames: a hand pick clears the dice roll's register
     * offset — rolled states sound two octaves down, hand-picked
     * states sound as written. (The dice path re-sets it after
     * its own select returns; see dice_full_reroll.) */
    if (ps_roll_oct_now() != 0) {
        ps_roll_oct(0);
        logmsg("genre: hand pick — the dice roll's -2 octave register is cleared\n");
    }
    genre_sel = sel;
    genre_scroll_to_sel();
    genre_modified = 0;
    genre_last_chapter = -1;   /* re-arm the chapter-change rule */
    genre_lock_sync();
    if (sel == GENRE_OFF) {
        ps_grammar_set(NULL);   /* v36: OFF means the native groove too — no grammar lingers */
        logmsg("genre: OFF (the engine is as the user left it)\n");
    } else {
        genre_apply(sel);
    }
    genre_save();
    live_dirty = 1;
}
/* v38 (audit F7): the DICE path's select — the one caller allowed
 * to draw the genre's palette onto the tracks (a re-roll is a
 * regeneration; a pick is not). dice_full_reroll (part_macro.c)
 * calls this instead of genre_select. */
static void genre_select_draw(int sel)
{
    genre_draw_engines = 1;
    genre_select(sel);
    genre_draw_engines = 0;
}
/* A toggles GENRE-LOCK (default ON). Only on the GENRE page with a
 * genre selected: with OFF there is nothing to lock. */
static void genre_lock_toggle(void)
{
    if (!genre_active || genre_sel == GENRE_OFF) return;
    genre_lock = !genre_lock;
    genre_lock_sync();
    genre_save();
    logmsg("genre: LOCK %s\n", genre_lock ? "ON (chapters stay in the genre)" : "OFF (chapters roam)");
    live_dirty = 1;
}
/* D-pad U/D on the GENRE page cycles the genre, with wrap; anywhere
 * else it still drives the PRESET encoder. Returns 1 when consumed. */
static int genre_cycle_enc(int d)
{
    if (!genre_active) return 0;
    genre_select((genre_sel + d + GENRE_N) % GENRE_N);
    return 1;
}
/* L1/R1 on the GENRE page jump by family: the next/previous family's
 * first genre, wrapping (FEEL -> PSY, PSY -> FEEL; from OFF, R1 goes
 * to PSY's first, L1 to FEEL's first). Anywhere else they still
 * drive the ALGO encoder. Returns 1 when consumed. */
static int genre_family_enc(int d)
{
    if (!genre_active) return 0;
    int fam = genre_family_of(genre_sel);
    int next;
    if (fam < 0) next = d > 0 ? GEN_FAM_PSY : GEN_FAM_FEEL;
    else next = (fam + d + GEN_FAM_N) % GEN_FAM_N;
    genre_select(genre_families[next].first);
    return 1;
}
/* --- navigation: GENRE sits one SELECT step past CALIB (GLOBAL ->
 * VIS -> HOOKS -> CALIB -> GENRE in this copy; after DICE at merge
 * — see the page-order note at the top). SELECT left from GENRE goes
 * back to DICE, right opens CONTROLS (v29d — the cycle wraps from
 * CONTROLS back to MAIN), and any firmware
 * page change closes it (genre_poll, after every app_frame). Leaving
 * GENRE does not un-apply the genre. --- */
static void genre_open(void)
{
    genre_active = 1;
    genre_enter_page = r36s_page_now();
    live_dirty = 1;
    logmsg("genre: GENRE page on (SELECT right past DICE)\n");
}
static void genre_close(void)
{
    genre_active = 0;
    live_dirty = 1;
    logmsg("genre: GENRE page off\n");
}
/* v24 (merge): the DICE page's right turn opens GENRE through this
 * hook. part_macro.c declares it weak — part 1's contract was that
 * part 3 would define it, but part 3 wired GENRE at CALIB instead,
 * so the merge adds it here. DICE calls it with d > 0 while GENRE
 * is not active; it returns 1 when GENRE opened (DICE then closes),
 * 0 when there is nothing to do. */
int genre_select_enc(int d)
{
    if (d > 0 && !genre_active) {
        genre_open();
        return 1;
    }
    return 0;
}
static void genre_poll(void)
{
    if (genre_active && r36s_page_now() != genre_enter_page) {
        genre_close();
        logmsg("genre: GENRE page off (firmware page changed to %s)\n", r36s_page_name());
    }
    if (genre_sel == GENRE_OFF) return;
    const genre_def_t *d = &genre_defs[genre_sel];
    int au_on = 0, chap = -1;
    r36s_expect("autoplay", &au_on);
    if (au_on) {
        r36s_expect("chapter", &chap);
        if (genre_last_chapter >= 0 && chap != genre_last_chapter && !genre_lock_on) {
            /* LOCK OFF: the first chapter change moves the engine on
             * from the preset. */
            genre_modified = 1;
            logmsg("genre: modified (*) — chapter %d moved on from %s (LOCK OFF)\n", chap, d->name);
        }
        genre_last_chapter = chap;
        return;   /* AUTO PLAY on + LOCK on: chapters stay in-genre by
                   * construction; a hand change is transient (AU_HOLD)
                   * and does not mark the genre modified. */
    }
    /* AUTO PLAY off: an exact comparison against the applied bundle
     * — a hand change to the world, macros or root marks the
     * genre modified. The tempo is not compared: it is the global
     * BPM, the user's, and a genre never sets it. */
    if (!genre_modified &&
        (ps_world_now() != (int)d->world ||
         ps_get(P_ENERGY) != (int)d->mac[0] || ps_get(P_DETAIL) != (int)d->mac[1] ||
         ps_get(P_DARK) != (int)d->mac[2] || ps_get(P_DRIFT) != (int)d->mac[3] ||
         ps_get(P_ROOT) != (int)d->root)) {
        genre_modified = 1;
        logmsg("genre: modified (*) — the user steered away from %s (world=%d bpm=%d root=%d mac=%d/%d/%d/%d)\n",
               d->name, ps_world_now(), ps_bpm(), ps_get(P_ROOT),
               ps_get(P_ENERGY), ps_get(P_DETAIL), ps_get(P_DARK), ps_get(P_DRIFT));
    }
}
/* Boot: re-apply the stored genre, if any (called from main(), after
 * app_init, so it lands before AUTO PLAY's default start). */
static void genre_boot(void)
{
    int g = GENRE_OFF, lock = 1;
    if (genre_load_saved(&g, &lock) != 0) return;
    genre_lock = lock ? 1 : 0;
    if (g == GENRE_OFF) {
        logmsg("genre: stored OFF (LOCK %s)\n", genre_lock ? "ON" : "OFF");
        return;
    }
    logmsg("genre: restoring stored %s (LOCK %s)\n", genre_name(g), genre_lock ? "ON" : "OFF");
    genre_select(g);   /* v38 (F7): a plain select preserves engines — the saved engines stay the performer's */
}
/* --- the page itself: a scrollable list of the 60 genres (OFF at
 * the top), the selected one in red, the fit tag in its colour
 * (NATIVE green, STRETCH white, SKETCH amber), the family header,
 * the selected genre's preset detail, the SKETCH "needs" note, the
 * LOCK state, and the shared chrome (BPM, AUTO PLAY — the v13
 * knob-select works here too: the right stick drives the selected
 * knob on GENRE, like VIS/HOOKS/CALIB). --- */
static void render_genre(void)
{
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));   /* v32: the theme's list plate */
    hostpage_frame();   /* v38 (F5): the framed field, as the firmware pages have */
    /* max2frames: the HEADER FRAME (4,4,464,54) — the title,
     * world, subtitle, family header and the BEAT readout all
     * live inside it, clipped at its right edge (468), which is
     * the preview frame's left edge: nothing reaches under the
     * preview any more, structurally. */
    frm_push_clip(4, 4, 464, 54);
    ftext(8, 6, 2, C_TEXT, "GENRE");
    {
        const char *w = ps_world_name(ps_world_now());
        int x = 8 + ftext_w("GENRE", 2) + 8;
        ftext(x, 6, 2, C_DIMT, page_pos_text());   /* v29d: the page-cycle position */
        x += ftext_w(page_pos_text(), 2) + 8;
        for (int i = 0; w[i]; i++, x += 8)
            ftext(x, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
    }
    el_beat_readout(468, 6);   /* max2frames: the shared BEAT element, right-aligned to the header frame's edge */
    ftext(8, 44, 2, C_DIMT, "SIXTY GENRES - PICK ONE, STEER IT");   /* v36: size 2 (was 1); max2tess: shortened to end left of the mini-viz strip */
    /* the family header + the window readout, top right. The rows are
     * numbered as the log numbers them (OFF = 0, PSYTRANCE = 1, ...),
     * so the window is scroll .. scroll+7, not 1-based. */
    {
        char fh[48];
        int fam = genre_family_of(genre_sel);
        int lo = genre_scroll;
        int hi = genre_scroll + GENRE_ROWS_VISIBLE - 1;
        if (hi > GENRE_N - 1) hi = GENRE_N - 1;
        if (fam < 0)
            snprintf(fh, sizeof fh, "FAMILY: -  ROWS %d-%d OF %d", lo, hi, GENRE_N);
        else
            snprintf(fh, sizeof fh, "FAMILY: %s %d/9  ROWS %d-%d OF %d",
                     genre_families[fam].name, fam + 1, lo, hi, GENRE_N);
        ftext(468 - ftext_w(fh, 2), 44, 2, C_DIMT, fh);   /* max2tess: kept left of the mini-viz strip */   /* v36: size 2 (was 1) */
    }
    frm_pop();
    /* max2frames: the LIST FRAME (4,56,462,240) — the rows are
     * clipped at x 466, the preview frame's edge; the list is
     * sized to the space actually left, not painted under. */
    frm_push_clip_box(4, 56, 462, 240);   /* v38 (F5): the list's frame (rows end at 294) */
    /* the visible rows: 8 rows, 34 px each, from y 60. Name (size 2)
     * on the first line, BPM + world + fit + tag (size 1) below it. */
    for (int i = 0; i < GENRE_ROWS_VISIBLE; i++) {
        int g = genre_scroll + i;
        if (g >= GENRE_N) break;
        int y = 60 + i * 34;
        int sel = (g == genre_sel);
        if (sel) ftext(8, y, 2, 0xF800u, ">");
        if (g == GENRE_OFF) {
            ftext(32, y, 2, sel ? 0xF800u : C_DIMT, "OFF");
            ftext(32, y + 20, 2, C_DIMT, "generative only, as the user left it");   /* v36: size 2 (was 1) */
        } else {
            const genre_def_t *d = &genre_defs[g];
            ftext(32, y, 2, sel ? 0xF800u : C_DIMT, d->name);
            /* detail: "design 150 BPM - FROSTWIRE - " + fit (its colour)
             * + " - RHYTHM". The BPM shown is the genre's design tempo;
             * the music plays at the global BPM (the info block below). */
            char pre[64], post[16];
            int dx = 32;
            snprintf(pre, sizeof pre, "design %d BPM - %s - ", d->bpm, ps_world_name(d->world));
            ftext(dx, y + 20, 2, C_DIMT, pre);   /* v36: the row detail is size 2 (was 1) — it fits the 34 px row like HOOKS' */
            dx += ftext_w(pre, 2);
            ftext(dx, y + 20, 2, genre_fit_col(d->fit), genre_fit_name(d->fit));
            dx += ftext_w(genre_fit_name(d->fit), 2);
            snprintf(post, sizeof post, " - %s", d->tag == GEN_TAG_FEEL ? "FEEL" : "RHYTHM");
            ftext(dx, y + 20, 2, C_DIMT, post);
        }
    }
    /* scroll markers at the right edge: ^ when more above, v when
     * more below (the ROWS readout above says the same thing). */
    if (genre_scroll > 0)
        ftext(456, 60, 2, C_DIMT, "^");   /* max2tess: was 624, under the mini-viz */
    if (genre_scroll + GENRE_ROWS_VISIBLE < GENRE_N)
        ftext(456, 60 + (GENRE_ROWS_VISIBLE - 1) * 34, 2, C_DIMT, "v");
    frm_pop();
    /* max2frames: the PRESET FRAME (4,300,632,72) — full width:
     * it starts below the preview frame's bottom edge (296). */
    frm_push_clip_box(4, 300, 632, 72);   /* v38 (F5): the preset block's frame (lines end at 372) */
    /* the selected genre's preset, in full. */
    if (genre_sel == GENRE_OFF) {
        ftext(8, 306, 2, C_TEXT, "OFF - generative only");   /* v29e: was 340 */
    } else {
        const genre_def_t *d = &genre_defs[genre_sel];
        char det[96], pre[80];
        int dx = 8;
        snprintf(pre, sizeof pre, "%s - design %d BPM - %s - ", d->name, d->bpm, ps_world_name(d->world));
        ftext(dx, 306, 2, C_TEXT, pre);
        dx += ftext_w(pre, 2);
        ftext(dx, 306, 2, genre_fit_col(d->fit), genre_fit_name(d->fit));
        dx += ftext_w(genre_fit_name(d->fit), 2);
        snprintf(det, sizeof det, " - %s%s", d->tag == GEN_TAG_FEEL ? "FEEL" : "RHYTHM",
                 genre_modified ? "  *" : "");
        ftext(dx, 306, 2, C_TEXT, det);
        /* the six part types. */
        snprintf(det, sizeof det, "K %s  B %s  L %s  P %s  E %s  A %s",
                 ps_type_name(PART_KICK, d->type[0]), ps_type_name(PART_BASS, d->type[1]),
                 ps_type_name(PART_LINE, d->type[2]), ps_type_name(PART_PERC, d->type[3]),
                 ps_type_name(PART_EVENTS, d->type[4]), ps_type_name(PART_ATMOS, d->type[5]));
        ftext(8, 326, 2, C_DIMT, det);   /* v29e: was 360; v35: size 2 (worst case 54 chars = 430 px — every type name is <= 7 chars) */
        /* SKETCH: the honest note. Anything else: breaks + echo. */
        if (d->fit == GEN_FIT_SKETCH) {
            snprintf(det, sizeof det, "SKETCH - needs: %s", d->needs ? d->needs : "?");
            ftext(8, 344, 2, C_HELD, det);   /* v29e: was 378; v35: size 2 */
        } else {
            static const char *const BLN[5] = { "WORLD", "4", "8", "16", "32" };
            static const char *const BDN[3] = { "2", "4", "8" };
            snprintf(det, sizeof det, "BREAKS %d - BREAK %s - BUILD %s - ECHO FB %d %s LVL %d",
                     d->brk, BLN[d->brk_len], BDN[d->bld_len],
                     genre_echo_fb(genre_sel), ps_echo_time_name(ps_get(P_ECHO_TIME)),
                     genre_echo_level(genre_sel));
            ftext(8, 344, 2, C_DIMT, det);   /* v35: size 2 (was 1) */
        }
    }
    /* GENRE-LOCK state. */
    {
        char lb[72];
        if (genre_sel == GENRE_OFF)
            snprintf(lb, sizeof lb, "LOCK %s - no genre selected", genre_lock ? "ON" : "OFF");
        else if (genre_lock)
            snprintf(lb, sizeof lb, "LOCK ON - chapters stay in %s", genre_name(genre_sel));
        else
            snprintf(lb, sizeof lb, "LOCK OFF - chapters roam");
        ftext(8, 360, 2, genre_lock ? C_LATCH : C_DIMT, lb);   /* v29e: was 396. max2frames: 360, not 362 — the PRESET frame's bottom border sits at 370 and must not touch the glyphs */
    }
    hook_status_draw(372, 360, 2, 30);   /* the hook status joins the LOCK line's right side (drawn inside the PRESET frame) */
    frm_pop();
    /* info block: BPM, AUTO PLAY, the hook. v36: the block is
     * size 2 throughout (it was this page's last size-1 holdout);
     * AUTO PLAY and the hook move to their own line at 402 to
     * make room — the strip still owns the band below. */
    {
        char buf[32];
        int au_on = 0;
        r36s_expect("autoplay", &au_on);
        /* max2frames: the INFO FRAME (4,372,632,10) — the BPM
         * line moved up from 380 to 372 so it abuts the PRESET
         * frame and clears the strip frame (382). */
        frm_push_clip(4, 372, 632, 10);
        snprintf(buf, sizeof buf, "%d BPM global", ps_bpm());
        ftext(8, 372, 2, C_TEXT, buf);   /* v36: size 2 (was 1) */
        /* v20: play/pause state indicator, right of the battery. */
        {
            char bb[20];
            int px = 8 + ftext_w(buf, 2) + 16;
            battery_text(bb, sizeof bb);
            if (bb[0]) { ftext(px, 372, 2, C_TEXT, bb); px += ftext_w(bb, 2) + 16; }
            play_ind_draw(px, 372, 2);
            /* the genre, right of the play indicator (as on VIS /
             * HOOKS / CALIB — the status line on every page). */
            genre_status_draw(px + 8 + ftext_w("PLAYING", 2) + 16, 372, 2);
        }
        /* v36: AUTO PLAY rides the right end of the BPM line (the
         * strip's label row owns the band below 400 — a second
         * line there collided with it), and the hook status joins
         * the LOCK line's right side, also size 2. */
        ftext(470, 372, 2, au_on ? C_LATCH : 0xF800u, au_on ? "AUTO PLAY ON" : "AUTO PLAY OFF");
        frm_pop();
        frm_push_clip(4, 442, 632, 20);   /* max2frames: the HINT FRAME */
        ftext(8, 448, 2, C_DIMT, "D-PAD U/D GENRE   A LOCK   L1/R1 FAMILY   D-PAD L/R PAGE   R3 ECHO");   /* v35: size 2 (was 1) */
        frm_pop();
        el_knob_strip();   /* v29e: the frame */
    }
}
