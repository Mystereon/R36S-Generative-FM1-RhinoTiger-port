/* --------------------------------------------------- v32 theming v2 --- */
/* Theming v2, host side (THEMING-V2-DESIGN.md): the ten themes stop
 * being firmware-only. This part owns the host half of a theme:
 *
 *   CHROME — the colours the host's own ink takes (the unified knob
 *   strip, host page text, the VIS beat border, the live panel):
 *   ch_text / ch_dim / ch_sel / ch_border below replace the hard-coded
 *   white / grey / red (C_TEXT and C_DIMT are these variables now —
 *   see assemble_host.py). ch_style selects the strip's per-theme
 *   treatment inside knob_strip_draw (part_vis.c). The strip's
 *   presence, geometry and truthfulness never change — styling only.
 *
 * max2frames: THE PLATES ARE RETIRED. A plate was a full-page
 * picture painted UNDER the page's content — a layer, and layers
 * are what the frames replaced. The four plate families, their
 * PNG decode (stb_image), the cached buffers and the LCD plate
 * are all gone; every surface now paints its own ground (the
 * stock fills the plates always fell back to), and the themes
 * dress the FRAMES instead: frame borders, section chrome and
 * the strip all draw in the ch_* ink above. r36s_plate_lcd
 * stays NULL forever — unity_r36s.c's lcd_blit keeps its stock
 * behaviour, and the adopted pages' field fill (part_fw.c) is
 * the plain stock black it always fell back to.
 *
 * host_theme_poll() runs at the top of every render_frame (an
 * assemble_host.py rep) and applies the chrome when the app's
 * theme index changes — boot load included. */

/* stb_image stays for ONE surviving user: the DANCER mode's
 * halo gobo (part_vis.c), which loads plates/warp_logo.png as a
 * stencil. That file is a content asset of a surviving mode,
 * not a theme plate — the plates' own decode machinery is gone
 * (see above), this is only the PNG reader it also used. */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
/* the bullseye sysroot's gcc-10 arm_neon.h cannot be compiled by
 * the newer cross g++ (v31 never pulled NEON in; stb_image does).
 * The gobo decode is a one-off — scalar is fine. */
#define STBI_NO_SIMD
#include "stb_image.h"

#define C565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

/* the strip treatments (knob_strip_draw switches on these) */
enum {
    CH_PLAIN = 0,   /* NEON: as stock — the control case */
    CH_INVERT,      /* ACID: the selected cell inverts (dark on acid) */
    CH_DBLRULE,     /* INFRA: a double rule over the strip, values right-aligned */
    CH_UNDERLINE,   /* ICE: the selected cell is underlined, not recoloured */
    CH_CELLRULES,   /* MONO: vertical rules between the cells */
    CH_BAND,        /* EMBER: a filled dark band behind the cells */
    CH_TICKS,       /* VIOLET: corner ticks on the selected cell */
    CH_BRACKETS,    /* FOREST: squared brackets round the selected cell */
    CH_BLOCK,       /* BLOOD: the selected cell is a solid block */
    CH_GOLDBLOCK    /* SOLAR: a gold block, dark text */
};

typedef struct {
    uint16_t text, dim, sel, border, band;
    uint8_t style;
} chrome_t;

/* index order is app.c's THEME order — never reorder (stored settings) */
static const chrome_t THEME_CHROME[10] = {
    /* REAPPROACH DSv1: THE 10-THEME SYSTEM IS RETIRED (draft \u00a70).
     * One look, hard-coded: every stored theme index now maps to
     * the single brutalist palette, so the retired THEME knob is
     * inert in the presented interface whatever its stored value.
     * Index order is kept only so stored settings stay valid. */
    /* ALL    */ { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
    { C565(215, 222, 230), C565(107, 118, 131), C565(255, 176, 0), C565(42, 49, 56), C565(20, 24, 29), CH_PLAIN },
};

/* the live chrome ink (NEON values until the first poll applies) */
uint16_t ch_text = 0xD6FCu, ch_dim = 0x6BB0u, ch_sel = 0xFD80u, ch_border = 0x2987u, ch_band = 0x10A5u;   /* DSv1 single palette defaults */
int ch_style = CH_PLAIN;

/* --- v38 (audit F5): the framed host-page chrome. The audit's
 * page-format finding: the original pages live in the firmware's
 * framed LCD world (a title block, thin rules between sections,
 * labelled rows, the knob row closing the field), while HOOKS /
 * GENRE / CALIB / CONTROLS were flat full-bleed text over the
 * shared list plate. These two helpers give the four host pages
 * the LCD pages' furniture language in the host renderer: an
 * outer frame in the theme's border ink around the whole field,
 * a title rule under the title block, and a framed section
 * around each content group. Every text size and position from
 * v36 is unchanged — the frames sit in the gaps the layout
 * already had. max2frames: the backdrop is no longer the list
 * plate (retired with all the plates) — each page paints its
 * own stock ground, and these borders are the frames' chrome.
 * The text stays in the host mini-font (the theme font sets
 * live only inside the firmware's LCD renderer). --- */
static void hostpage_frame(void)
{
    fborder(4, 4, 632, 472, 2, ch_border);   /* the field's outer frame */
    frect(8, 34, 624, 2, ch_border);         /* the title block's rule */
}
/* max2frames: hostpage_section is retired — every section is
 * a frame now (frm_push_clip_box draws the same themed border
 * and clips what is inside it). */

/* apply chrome + plates when the app's theme changes (boot included) */
static int theme_applied = -1;
static void host_theme_poll(void)
{
    int t = r36s_theme();
    if (t < 0 || t > 9) t = 0;
    if (t == theme_applied) return;
    theme_applied = t;
    const chrome_t *c = &THEME_CHROME[t];
    ch_text = c->text; ch_dim = c->dim; ch_sel = c->sel;
    ch_border = c->border; ch_band = c->band; ch_style = c->style;
    logmsg("theme: %s — host chrome applied (max2frames: the frames wear it; the plates are retired)\n", r36s_theme_name());
}
