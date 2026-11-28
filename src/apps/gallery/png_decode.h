#ifndef PNG_DECODE_H
#define PNG_DECODE_H

/* png_decode.h — PNG -> 8-bit grayscale, for the panel's image apps.
 *
 * Deliberately not a general PNG implementation. It handles what the device's
 * own assets and a user's photos are: 8-bit non-interlaced, colour type 0
 * (grayscale) or 2 (RGB). Palette (3), 16-bit, alpha and interlacing are
 * refused with a clear code rather than half-decoded into garbage on the glass.
 *
 * zlib does the inflate; the filter reconstruction is in png_filter.c.
 */

#include <stddef.h>
#include <stdint.h>

typedef struct png_image {
    unsigned width;
    unsigned height;
    uint8_t *gray; /* width*height, 0..255, owned by the image */
} png_image;

/* Error codes, because "failed" is not actionable on a device with no console. */
enum {
    PNG_OK = 0,
    PNG_ERR_SIGNATURE = -1,
    PNG_ERR_TRUNCATED = -2,
    PNG_ERR_UNSUPPORTED = -3, /* bit depth, colour type or interlace */
    PNG_ERR_INFLATE = -4,
    PNG_ERR_FILTER = -5,
    PNG_ERR_NOMEM = -6,
    PNG_ERR_CRC = -7,
};

/* Decode a whole file image in memory. Returns PNG_OK and fills `out`, or a
 * negative code and leaves `out` empty. */
int png_decode_gray(const uint8_t *data, size_t len, png_image *out);

void png_free(png_image *img);

/* Human-readable name for a decode error (static storage). */
const char *png_error_name(int code);

#endif /* PNG_DECODE_H */
