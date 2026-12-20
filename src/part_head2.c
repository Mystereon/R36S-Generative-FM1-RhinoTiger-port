/* The app's own contract + engine API. app.h brings APP_BLOCK (256),
 * OBJ_SETTINGS/OBJ_PANEL, B_* / EN_*, NKEYS; fm1b_config.h brings
 * APP_GAIN(m) ((m*m)>>12); psy.h brings ps_*; r36s.h brings the LCD
 * buffer + lcd_* + the app-state accessor the live layer uses. */
#include "app.h"
#include "fm1b_config.h"
#include "psy.h"
#include "r36s.h"

/* v32 (theming v2): the host chrome ink (part_theme.c). C_TEXT /
 * C_DIMT in the spliced mini-font block are these variables, so
 * every host surface — strip, page text, live panel — takes the
 * live theme's colours; ch_sel / ch_border feed the strip's
 * selected cell and the VIS beat border. (max2frames: the plate
 * entry points that were declared here are retired with the
 * plates.) */
extern uint16_t ch_text, ch_dim, ch_sel, ch_border, ch_band;
extern int ch_style;
static void host_theme_poll(void);

/* max2ours (the adoption build): the adopted firmware pages
 * (part_fw.c, spliced late — after every page part). Declared here
 * because render_frame() (spliced early) hands the firmware pages
 * to render_fw_page(), and part_main.c's present cadence asks
 * fw_pages_active(). fw_adopt_enable() is called once from main(),
 * after app_ui_init(): it sets the host flag and tells the app to
 * stop drawing into the LCD (r36s_adopt_pages). */
static void fw_adopt_enable(void);
static int fw_adopted(void);
static void render_fw_page(void);
static int fw_pages_active(void);
