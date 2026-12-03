/* Minimal gst/gst.h shim for the vendored Goom core.
 *
 * Only plugin_info.c includes <gst/gst.h>, and only for the debug macros:
 *   GST_DEBUG_CATEGORY_EXTERN (goom_debug);
 *   GST_INFO ("...");
 * The core does no GStreamer work. This shim turns both into no-ops.
 * The vendored files are NOT modified; this shim is found first via -I.
 */
#ifndef GOOM_SHIM_GST_H
#define GOOM_SHIM_GST_H

#define GST_DEBUG_CATEGORY_EXTERN(cat) /* no-op: no GStreamer in the host */
#define GST_INFO(...)                 do { } while (0)

#endif /* GOOM_SHIM_GST_H */
