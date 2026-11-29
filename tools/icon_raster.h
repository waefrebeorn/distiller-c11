#ifndef ICON_RASTER_H
#define ICON_RASTER_H

/* icon_raster.h — PNG art down to a 1-bit panel glyph, shared by nothing else.
 *
 * Split out of tools/gen_icons.c: the rasteriser is the part with rules worth reading
 * (polarity from the border, threshold from the picture's own levels), while the
 * driver only walks a list and prints. Keeping them apart also means the threshold can
 * be changed and re-rendered without touching the emitted format.
 */

#include <stdint.h>

typedef struct icon_gray {
    unsigned width;
    unsigned height;
    unsigned char *pixels; /* width*height, 0..255 */
} icon_gray;

/* Decode `path` to grayscale. 0 on success, -1 when it cannot be read or decoded. */
int icon_gray_load(const char *path, icon_gray *out);
void icon_gray_free(icon_gray *img);

/* Box-average to n x n, decide polarity from the border, threshold between the
 * picture's own ink and paper levels. `ink` holds n*n bytes, 1 = ink, MSB-first rows
 * are the caller's business. Returns 0 on success, -1 when the art is smaller than n. */
int icon_rasterise(const icon_gray *img, unsigned n, unsigned char *ink);

#endif /* ICON_RASTER_H */
