#ifndef CAMFEED_INTERNAL_H
#define CAMFEED_INTERNAL_H

/* camfeed_internal.h — private to the Media Foundation bring-up TUs.
 *
 * File map:
 *   camfeed_device.c   the opaque handle: open, close, grab
 *   camfeed_info.c     stream facts (size, pixel format tag, stride)
 *   camfeed_select.c   which physical device we attach to
 *   camfeed_format.c   which pixel format we ask it for
 *
 * Media Foundation types are confined to these three files; the capture loop
 * only ever holds a void*.
 */

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "camfeed_rig.h"

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>


/* Pixel format tags as the capture loop understands them. */
#define CAMFMT_RGB32 0
#define CAMFMT_NV12 1
#define CAMFMT_UNKNOWN 2

/* The handle the capture loop holds as void*: one source reader, nothing else. */
typedef struct {
    IMFSourceReader *reader;
} cam_dev;

/* Pick a device by friendly-name substring (g_device), else the first one that
 * enumerates. Returns an AddRef'd activate object the caller must Release, or
 * NULL when nothing enumerated. */
IMFActivate *camfeed_pick_device(void);

/* Set the capture format: RGB32 when the device allows it, else its native type.
 * Returns 0 when a media type was applied, -1 when neither worked. */
int camfeed_apply_format(IMFSourceReader *reader);

#endif /* CAMFEED_INTERNAL_H */
