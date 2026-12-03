/* Minimal glib.h shim for the vendored Goom core.
 *
 * The Goom core (gst-plugins-good, gst/goom/) includes <glib.h> only for
 * integer typedefs, byte-order macros and G_PI (see glib's gtypes.h).
 * It uses no glib functions at all. This shim provides exactly what the
 * core needs, so the v17 build stays hermetic: no glib in the aarch64
 * sysroot, no new system dependency on the device.
 *
 * The vendored files are NOT modified; this shim is found first via -I.
 * It must NOT be used together with a real glib (the include path order
 * in the build script guarantees the shim wins).
 */
#ifndef GOOM_SHIM_GLIB_H
#define GOOM_SHIM_GLIB_H

#include <stdint.h>
#include <stddef.h>

/* Integer types (glib gtypes.h) */
typedef int8_t   gint8;
typedef uint8_t  guint8;
typedef int16_t  gint16;
typedef uint16_t guint16;
typedef int32_t  gint32;
typedef uint32_t guint32;
typedef int64_t  gint64;
typedef uint64_t guint64;
typedef int      gint;
typedef unsigned int guint;
typedef int      gboolean;
typedef void    *gpointer;
typedef float    gfloat;
typedef double   gdouble;
typedef char     gchar;
typedef unsigned char guchar;
typedef size_t   gsize;
typedef long     gssize;

#ifndef TRUE
#define TRUE  1
#endif
#ifndef FALSE
#define FALSE 0
#endif

/* Byte order (glib gtypes.h). Both build targets are little-endian. */
#define G_LITTLE_ENDIAN 1234
#define G_BIG_ENDIAN    4321
#define G_BYTE_ORDER    G_LITTLE_ENDIAN

/* Constants (glib gtypes.h) */
#define G_PI    3.1415926535897932384626433832795028841971693993751
#define G_PI_2  1.5707963267948966192313216916397514420985846996876
#define G_PI_4  0.78539816339744830961566084581987572104929234984378

#endif /* GOOM_SHIM_GLIB_H */
