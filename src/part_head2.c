/* The app's own contract + engine API. app.h brings APP_BLOCK (256),
 * OBJ_SETTINGS/OBJ_PANEL, B_* / EN_*, NKEYS; fm1b_config.h brings
 * APP_GAIN(m) ((m*m)>>12); psy.h brings ps_*; r36s.h brings the LCD
 * buffer + lcd_* + the app-state accessor the live layer uses. */
#include "app.h"
#include "fm1b_config.h"
#include "psy.h"
#include "r36s.h"
