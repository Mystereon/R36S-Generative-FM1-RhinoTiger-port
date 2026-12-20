/* ============================================================
 * R36S port — part_controls.c: the CONTROLS page (v29d)
 *
 * A pure-HUD text page in the CALIB mould that teaches the whole
 * instrument: the two-step quit first and prominent, then play,
 * pages, worlds, knobs, flippers, buttons, AUTO PLAY, the page
 * list and the screensaver. It is the LAST page of the SELECT
 * cycle — one step past GENRE — so no existing page moved when it
 * arrived; the cycle wraps from CONTROLS back to MAIN (the wrap
 * itself lives in hostpage_select_enc, part_hooks.c). The content
 * is longer than one screen, so D-pad U/D scrolls it
 * (controls_scroll_enc, in the U/D dispatch chain after HOOKS /
 * GENRE / CALIB, like the other list pages). Any firmware page
 * change closes it (controls_poll, after every app_frame). Like
 * GENRE it is not parked by the idle screensaver — render
 * priority puts the idle VIS over it and it is still there on
 * wake, so the screensaver's pure-picture rule is untouched.
 *
 * v35: the type doubles (Ian: "info page maybe larger font —
 * at least double"). Body and headers render at FONT35 size 2
 * (was 1), pitch 16, 18 rows in the window; the subtitle and
 * the LINES readout double too. All 104 lines stay reachable
 * by the same D-pad U/D scroll — nothing was deleted to make
 * it fit — and a scrollbar at the right edge (dim track, theme
 * accent thumb) shows where the window sits.
 *
 * v36: doubled AGAIN (Ian on v35, on the device: the type was
 * still "very very very difficult to read"). The body and the
 * section headers render at size 4 (20 px glyphs), the subtitle
 * and the quit banner at size 3; the whole text is re-wrapped
 * to 38 columns for the wider face (105 -> 168 lines, wording
 * unchanged, two v36 paragraphs added: the dice's full
 * regeneration and the genres' own rhythms), pitch 24, 14 rows
 * in the window, and the scroll steps three lines a press.
 * ============================================================ */
static int controls_active = 0;   /* also tentatively declared before render_frame() */
static int controls_enter_page;
static int controls_scroll;

/* v39: the audio watcher lives in part_main.c; the CONTROLS page
 * shows its reset count and carries the manual AUDIO RESET. */
int audio_resets_total(void);
void audio_reset_manual(void);
static char controls_counter_buf[48];
static const char *controls_counter_text(void)
{
    snprintf(controls_counter_buf, sizeof controls_counter_buf,
             "  AUDIO RESETS SO FAR: %d", audio_resets_total());
    return controls_counter_buf;
}
/* A on CONTROLS: the manual audio reset (the BTN_SOUTH dispatch
 * routes here while the page is open). */
static void controls_audio_reset(void)
{
    if (!controls_active) return;
    audio_reset_manual();
    live_dirty = 1;
}

static void controls_open(void)
{
    controls_active = 1;
    controls_enter_page = r36s_page_now();
    controls_scroll = 0;
    live_dirty = 1;
    logmsg("controls: CONTROLS page on (SELECT right past GENRE)\n");
}
static void controls_close(void)
{
    controls_active = 0;
    live_dirty = 1;
    logmsg("controls: CONTROLS page off\n");
}
static void controls_poll(void)
{
    if (!controls_active) return;
    if (r36s_page_now() != controls_enter_page) {
        controls_close();
        logmsg("controls: CONTROLS page off (firmware page changed to %s)\n", r36s_page_name());
    }
}

/* the text: head = a section header (red, the house accent),
 * otherwise a body line in the normal text colour. Indented
 * continuation lines start with two spaces. */
struct ctl_line { const char *s; int head; };
static const struct ctl_line controls_lines[] = {
    { "TO QUIT", 1 },
    { "THE RED LINE AT THE TOP OF THIS", 0 },
    { "  PAGE. PRESS THEM TOGETHER,", 0 },
    { "THEN TOGETHER AGAIN WITHIN 5 S. ANY", 0 },
    { "  OTHER KEY (OR LETTING", 0 },
    { "THE 5 S RUN OUT) CANCELS. FROM THE", 0 },
    { "  SCREENSAVER, THE FIRST", 0 },
    { "PRESS WAKES IT INSTEAD OF QUITTING.", 0 },
    { "THE BASICS", 1 },
    { "START - PLAY / PAUSE", 0 },
    { "THE PLAY INDICATOR IS A TINY DANCER", 0 },
    { "  (THE SAME DANCER AS THE DANCER VIS", 0 },
    { "  MODE, SMALL): GREEN AND DANCING", 0 },
    { "  MEANS PLAYING; RED AND FROZEN", 0 },
    { "  MID-STEP MEANS STOPPED. THE WORD", 0 },
    { "  BESIDE HER SAYS IT TOO.", 0 },
    { "SELECT (ON THE GLOBAL PAGE) - SAVE", 0 },
    { "D-PAD LEFT / RIGHT - PAGE. THE PAGES", 0 },
    { "  LOOP ROUND: AFTER CONTROLS COMES", 0 },
    { "  MAIN AGAIN, AND BACKWARDS TOO.", 0 },
    { "D-PAD UP / DOWN - WORLD (THE", 0 },
    { "  PRESET). ON HOOKS AND GENRE IT MOVES", 0 },
    { "  THE LIST; ON THIS PAGE IT SCROLLS.", 0 },
    { "VOLUME + / - - MASTER VOLUME", 0 },
    { "FN - JUMP STRAIGHT TO THE GLOBAL", 0 },
    { "  PAGE", 0 },
    { "KNOBS", 1 },
    { "L2 / R2 - CHOOSE THE KNOB (K1 K2 K3", 0 },
    { "  K4, AND ROUND AGAIN) (ON A TRACK", 0 },
    { "  PAGE THERE IS A FIFTH: K5 ENGINE.)", 0 },
    { "RIGHT STICK UP / DOWN - TURN THE", 0 },
    { "  CHOSEN KNOB", 0 },
    { "RIGHT STICK LEFT / RIGHT - ON A TRACK", 0 },
    { "  PAGE, STEP THE VOICE INSIDE THE", 0 },
    { "  ENGINE: THE CORE TYPE, A SIXOP PATCH", 0 },
    { "  BY NAME, A CHORD, A SPEECH GROUP, A", 0 },
    { "  SAMPLER BED, OR IT SAYS ONE VOICE.", 0 },
    { "LEFT STICK - NAVIGATION: ON ECHO IT", 0 },
    { "  MOVES THE GRID CURSOR - A PUNCHES", 0 },
    { "  THE CELL. ON LINE-SEQ IT STEPS THE", 0 },
    { "  LINE STYLE. ELSEWHERE IT WORKS", 0 },
    { "  LIKE THE D-PAD: LEFT / RIGHT TURN", 0 },
    { "  THE PAGE, UP / DOWN MOVE THROUGH", 0 },
    { "  THE PAGE. ON CALIB IT JUST READS.", 0 },
    { "TRACK ENGINES", 1 },
    { "EVERY TRACK PAGE (KICK BASS PERC", 0 },
    { "  EVENTS ATMOS LINE) HAS A FIFTH KNOB:", 0 },
    { "  K5 ENGINE. CHOOSE IT WITH L2 / R2", 0 },
    { "  LIKE THE OTHERS - THE STRIP SCROLLS", 0 },
    { "  TO SHOW IT - AND TURN IT WITH THE", 0 },
    { "  RIGHT STICK. CORE IS THE TRACK'S OWN", 0 },
    { "  VOICE; THE REST LEND IT A BANK VOICE", 0 },
    { "  - THE SAME FULL LIST ON EVERY TRACK:", 0 },
    { "  ALL 42 BANK ENGINES, DRUMS AND NOISE", 0 },
    { "  INCLUDED, NOT JUST THE TWELVE THE", 0 },
    { "  MACRO PAGE OFFERS. THE PATTERN NEVER", 0 },
    { "  CHANGES, ONLY THE VOICE - AND A", 0 },
    { "  CHANGE CROSSFADES OVER TWO BEATS,", 0 },
    { "  NEVER A CUT. GENRES, THE DICE AND", 0 },
    { "  AUTO PLAY NEVER TOUCH IT: ONLY YOU", 0 },
    { "  DO.", 0 },
    { "310 VOICES - EVERY VOICE ON EVERY", 0 },
    { "  TRACK (NOTES)", 0 },
    { "PERFORMANCE", 1 },
    { "GLOBAL K3 IS PERFORMANCE: FULL NEVER", 0 },
    { "  SLOWS THE RENDER DOWN, AUTO LIGHTENS", 0 },
    { "  IT WHEN IT RUNS HOT (AS IT ALWAYS", 0 },
    { "  HAS), ECONOMY HOLDS THE LIGHTER", 0 },
    { "  RENDER ON. THE NUMBERS BESIDE IT ARE", 0 },
    { "  THE LOAD AND ITS PEAK - ! MEANS IT", 0 },
    { "  IS RUNNING LIGHT. IT IS NOT SAVED:", 0 },
    { "  IT STARTS AT AUTO.", 0 },
    { "THEMES", 1 },
    { "GLOBAL K2 CHOOSES THE THEME: TEN OF", 0 },
    { "  THEM - NEON ACID INFRA ICE MONO", 0 },
    { "  EMBER VIOLET FOREST BLOOD SOLAR. A", 0 },
    { "  THEME IS NOW THE WHOLE LOOK, NOT", 0 },
    { "  JUST A COLOUR: ITS OWN TYPEFACE ON", 0 },
    { "  THE FIRMWARE PAGES, ITS OWN COLOURS", 0 },
    { "  IN THE STRIP AND ON THE HOST PAGES,", 0 },
    { "  AND ITS OWN BACKDROP ARTWORK UNDER", 0 },
    { "  THE PAGES. THE ARTWORK LIVES IN THE", 0 },
    { "  PLATES FOLDER BESIDE THE PROGRAM - A", 0 },
    { "  MISSING PLATE JUST MEANS THE PLAIN", 0 },
    { "  BACKGROUND, NEVER A FAILURE. THE", 0 },
    { "  PICTURE MODES THAT PAINT THEIR OWN", 0 },
    { "  SCREEN (THE DANCER, GOOM, THE", 0 },
    { "  SCENES) WEAR NO ART - THEY ARE THE", 0 },
    { "  PICTURE. THE THEME IS SAVED WITH THE", 0 },
    { "  OTHER GLOBAL SETTINGS.", 0 },
    { "THE FLIPPERS (L1 / R1)", 1 },
    { "L1 / R1 - THE ALGO ENCODER, ON MOST", 0 },
    { "  PAGES", 0 },
    { "ON HOOKS - CYCLE THE HOOK VOICE", 0 },
    { "  (LUSH, THE DX9 VOICES)", 0 },
    { "ON GLOBAL - CYCLE THE MACRO TRACK'S", 0 },
    { "  ENGINE (THE PANEL SAYS WHICH, NEXT", 0 },
    { "  TO 'L1/R1 ENGINE')", 0 },
    { "ON GENRE - JUMP A WHOLE FAMILY", 0 },
    { "THE BUTTONS (A B X Y)", 1 },
    { "A B X Y - ONE-SHOT NOTES (F3 G3 A3", 0 },
    { "  B3)", 0 },
    { "ON THE ECHO PAGE - PUNCH THE FX GRID", 0 },
    { "  INSTEAD (A QUICK CLICK LATCHES THE", 0 },
    { "  CELL, HOLDING IS MOMENTARY)", 0 },
    { "ON VIS - A CYCLES THE PICTURE. ON", 0 },
    { "  HOOKS - A TOGGLES ROTATE. ON GENRE -", 0 },
    { "  A TOGGLES GENRE-LOCK. ON MACRO AND", 0 },
    { "  DICE - A ROLLS THE DICE.", 0 },
    { "ON VIS - B TURNS CYCLE ON / OFF (THE", 0 },
    { "  VIS PAGE'S STRIP SAYS WHICH - SEE", 0 },
    { "  LEAVE IT ALONE, BELOW).", 0 },
    { "R3 - JUMP STRAIGHT TO THE ECHO PAGE", 0 },
    { "L3 - THE LIVE LAYER: GRID / MACRO", 0 },
    { "AUTO PLAY", 1 },
    { "THE AUTO PAGE DRIVES ITSELF: K1 ON /", 0 },
    { "  OFF, K2 HOW LONG (30 / 60 / 90", 0 },
    { "  MINUTES), K3 SEED, K4 PERFORM.", 0 },
    { "IT PLAYS CHAPTERS - PARTS, FILLS AND", 0 },
    { "  EFFECTS CHANGE BY THEMSELVES. THE", 0 },
    { "  TEMPO IS ALWAYS THE ONE GLOBAL BPM:", 0 },
    { "  SET IT WITH THE TEMPO KNOB ON THE", 0 },
    { "  GROOVE PAGE AND EVERYTHING FOLLOWS -", 0 },
    { "  HOOKS AND GENRES INCLUDED. ONLY YOU", 0 },
    { "  CHANGE IT.", 0 },
    { "THE DICE", 1 },
    { "A ON DICE (OR ON MACRO) ROLLS IT,", 0 },
    { "  AND THE FACE THAT LANDS SEEDS THE", 0 },
    { "  NEW WORLD. THE K1 SLOT IN THE DICE", 0 },
    { "  PAGE'S STRIP SETS ITS SIDES: 4, 6,", 0 },
    { "  8, 12 OR 20 - FEWER SIDES, FEWER", 0 },
    { "  WORLDS THAT COME ROUND AGAIN; MORE", 0 },
    { "  SIDES, MORE WORLDS. IT REMEMBERS ITS", 0 },
    { "  SIDES.", 0 },
    { "A ROLL RE-DRAWS EVERY TRACK'S ENGINE", 0 },
    { "  AND ITS RHYTHM TOO, INSIDE THE", 0 },
    { "  ACTIVE GENRE'S RULES - WITH", 0 },
    { "  GENRE-LOCK ON THE ROLL STAYS IN THE", 0 },
    { "  LOCKED GENRE. THE TEMPO NEVER MOVES.", 0 },
    { "THE GENRES", 1 },
    { "EACH OF THE SIXTY HAS ITS OWN", 0 },
    { "  RHYTHM, ITS OWN SWING AND ITS OWN", 0 },
    { "  FAVOURITE VOICES, DRAWN FROM THE", 0 },
    { "  WHOLE BANK WHEN YOU PICK IT. SOME", 0 },
    { "  HAVE NO DRUMS AT ALL. OFF IS THE", 0 },
    { "  PLAIN ENGINE, AS YOU LEFT IT.", 0 },
    { "THE TEMPLATES (8, DSv1)", 1 },
    { "SEQ TRACK MIX FX GEN TESS SCOPE SYS", 0 },
    { "  VIS - THE OLD PAGES LIVE ON AS", 0 },
    { "SUB-PAGES OF THEIR TEMPLATE: MAIN", 0 },
    { "  GROOVE BREAK BUILD UNDER SEQ,", 0 },
    { "THE SIX TRACKS UNDER TRACK, ECHO", 0 },
    { "  UNDER FX, GLOBAL UNDER SYS.", 0 },
    { "THE FOOTER OF EVERY PAGE NAMES", 0 },
    { "  ITS TEMPLATE AND ITS PLACE:", 0 },
    { "SEQ IS 1/8, SYS IS 7/8, THIS", 0 },
    { "  MANUAL IS A SYS SUB-PAGE.", 0 },
    { "LEAVE IT ALONE", 1 },
    { "NO INPUT FOR A WHILE AND THE", 0 },
    { "  SCREENSAVER SHOWS ONE", 0 },
    { "FRAMELESS PICTURE - NO FRAME, NO", 0 },
    { "  TEXT (GLOBAL K1 SETS", 0 },
    { "HOW LONG FIRST). IT CHANGES PICTURE", 0 },
    { "  BY ITSELF ONLY", 0 },
    { "WHEN CYCLE IS ON (SET IT WITH B ON", 0 },
    { "  THE VIS PAGE) -", 0 },
    { "OFF, IT STAYS ON THE ONE PICTURE FOR", 0 },
    { "  AS LONG AS YOU", 0 },
    { "LEAVE IT. IN THE SCREENSAVER, A AND", 0 },
    { "  B BOTH STEP THE", 0 },
    { "PICTURE BY HAND AND STAY IN THE", 0 },
    { "  PICTURE; ANY OTHER", 0 },
    { "KEY WAKES IT, BACK WHERE YOU WERE.", 0 },
    { "AUDIO", 1 },
    { "IF THE SOUND EVER DIES WHILE THE", 0 },
    { "  MUSIC IS PLAYING, WARP NOW", 0 },
    { "RESETS ITS OWN AUDIO IN PLACE -", 0 },
    { "  THE MUSIC KEEPS ITS PLACE.", 0 },
    { "YOU CAN FORCE A RESET YOURSELF:", 0 },
    { "  PRESS A ON THIS PAGE.", 0 },
    { "THE FRAME", 1 },
    { "EVERY PAGE SITS IN THE SAME GRID:", 0 },
    { "  HEADER, FIELD, KNOB STRIP, FOCUS", 0 },
    { "BAR, FOOTER. ONE LOOK ONLY - THE", 0 },
    { "  THEME SYSTEM IS RETIRED. THE", 0 },
    { "  WINDOW TOP RIGHT IS VIS, LIVE.", 0 },
    { "TESSERACT (TEMPLATE 6/8)", 1 },
    { "A CHAOS PAD ON TOP OF A CHAOS PAD.", 0 },
    { "  LEFT STICK: X IS WARP, Y IS", 0 },
    { "REVERB. RIGHT STICK: W IS GLITCH,", 0 },
    { "  Z IS ECHO FEEDBACK. THE STICKS", 0 },
    { "DRIVE THE SOUND WHILE YOU ARE ON", 0 },
    { "  THE PAGE; LEAVING KEEPS THE", 0 },
    { "VALUES, LIKE A KNOB TURN.", 0 },
    { "FN CHANGES THE FORM: HYPERCUBE,", 0 },
    { "  FIELDS, 24-CELL, ORGANIC. L2 / R2", 0 },
    { "  CHOOSE THE KNOB HERE, AS ON", 0 },
    { "  EVERY OTHER PAGE.", 0 },
    { "ON THE DICE PAGE, D-PAD UP/DOWN", 0 },
    { "  PICKS A TRACK AND X ARMS OR", 0 },
    { "HOLDS IT: A ROLL ONLY RE-ROLLS", 0 },
    { "  THE ARMED TRACKS.", 0 },
    { NULL, 0 },   /* v39: the live counter line (controls_counter_text) */
};
#define CONTROLS_NLINES ((int)(sizeof controls_lines / sizeof controls_lines[0]))
#define CONTROLS_ROWS_VISIBLE 12   /* v36: 12 rows of the size-4 face fill the window, clear of the strip's label row (v35: 18 at size 2). max2frames: 12 rows of the size-3 face at pitch 20 in the narrower window frame */
#define CONTROLS_TOP_Y 92
#define CONTROLS_PITCH 20          /* v36: the size-4 face is 20 px tall; 24 pitch (v35: 16 at size 2). max2frames: 20 — the size-3 face is 15 px tall */

static int controls_scroll_max(void)
{
    int m = CONTROLS_NLINES - CONTROLS_ROWS_VISIBLE;
    return m > 0 ? m : 0;
}
/* D-pad U/D on CONTROLS scrolls the text; anywhere else it falls
 * through to the PRESET encoder (see the dispatch chain). */
static int controls_scroll_enc(int d)
{
    if (!controls_active) return 0;
    int s = controls_scroll + (d > 0 ? 3 : -3);   /* v36: three lines a press — the text is 168 lines now */
    if (s < 0) s = 0;
    if (s > controls_scroll_max()) s = controls_scroll_max();
    controls_scroll = s;
    live_dirty = 1;
    return 1;
}

static void render_controls(void)
{
    frect(0, 0, 640, 480, r36s_vis_part_col(1, 14));   /* v32: the theme's list plate */
    hostpage_frame();   /* v38 (F5): the framed field, as the firmware pages have */
    /* title row: CONTROLS + position + the world name in the
     * firmware's rainbow, beat count at the right (the house
     * chrome, as on CALIB).
     * max2frames: the HEADER FRAME (4,4,464,56). */
    frm_push_clip(4, 4, 464, 56);
    ftext(8, 6, 3, C_TEXT, "CONTROLS");   /* v36: size 3 (was 2) */
    {
        int mx = 8 + ftext_w("CONTROLS", 3) + 8;
        ftext(mx, 6, 2, C_DIMT, page_pos_text());   /* v29d: the page-cycle position */
        mx += ftext_w(page_pos_text(), 2) + 8;
        const char *w = ps_world_name(ps_world_now());
        for (int i = 0; w[i]; i++, mx += 8)
            ftext(mx, 6, 2, r36s_vis_world_col(i), (char[]){ w[i], 0 });
    }
    el_beat_readout(468, 6);   /* max2frames: the shared BEAT element */
    ftext(8, 44, 3, C_DIMT, "HOW TO PLAY IT");   /* v36: size 3 (was 2). max2frames: shortened again — at size 3 the old subtitle ran into the LINES readout (they share the row); the manual itself teaches the scrolling */
    /* the window readout, top right of the subtitle line (the
     * HOOKS/GENRE convention). */
    {
        char rows[32];
        int lo = controls_scroll + 1;
        int hi = controls_scroll + CONTROLS_ROWS_VISIBLE;
        if (hi > CONTROLS_NLINES) hi = CONTROLS_NLINES;
        snprintf(rows, sizeof rows, "LINES %d-%d OF %d", lo, hi, CONTROLS_NLINES);
        ftext(468 - ftext_w(rows, 2), 44, 2, C_DIMT, rows);   /* max2tess: kept left of the mini-viz strip */
    }
    frm_pop();
    /* max2frames: the BANNER FRAME (4,60,462,22) — the quit,
     * first and prominent: its own banner line under the
     * subtitle, in the alert red, before the text starts. */
    frm_push_clip(4, 60, 462, 22);
    ftext(8, 62, 3, 0xF800u, "START+SELECT X2 = QUIT TO MENU");   /* v36: size 3 (was 2) */
    frm_pop();
    /* max2frames: the WINDOW FRAME (4,86,462,296) — sized to the
     * space actually left beside the preview frame; the manual
     * reflows inside it: size 3 (was 4) at pitch 20, the same
     * 38-column wrap (456 px at size 3), the scrollbar moved
     * inside the frame's right edge. */
    frm_push_clip_box(4, 86, 462, 296);   /* v38 (F5): the manual window's frame (rows end at 376; the scrollbar rides just outside the right edge) */
    /* the text window. */
    for (int i = 0; i < CONTROLS_ROWS_VISIBLE; i++) {
        int li = controls_scroll + i;
        if (li >= CONTROLS_NLINES) break;
        const struct ctl_line *L = &controls_lines[li];
        ftext(8, CONTROLS_TOP_Y + i * CONTROLS_PITCH, 3,   /* v36: size 4 — double v35's face; the text is re-wrapped to 38 columns for it. max2frames: size 3 in the narrower frame — the same 38-column wrap fits (456 px) */
              L->head ? 0xF800u : C_TEXT, L->s ? L->s : controls_counter_text());
    }
    /* v35: the scrollbar — a dim track down the right edge of
     * the window with the thumb in the theme accent, sized and
     * placed by the window's share of the whole text. */
    {
        int track_y = CONTROLS_TOP_Y;
        int track_h = (CONTROLS_ROWS_VISIBLE - 1) * CONTROLS_PITCH + 10;
        int smax = controls_scroll_max();
        int thumb_h = track_h * CONTROLS_ROWS_VISIBLE / CONTROLS_NLINES;
        int thumb_y = track_y + (smax > 0 ? (track_h - thumb_h) * controls_scroll / smax : 0);
        if (thumb_h < 8) thumb_h = 8;
        frect(453, track_y, 3, track_h, C_DIMT);   /* max2frames: inside the window frame (was 631, under the preview) */
        frect(452, thumb_y, 5, thumb_h, ch_sel);
    }
    frm_pop();
    el_knob_strip();   /* v29e: the frame */
}
