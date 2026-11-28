#ifndef PNG_FILTER_H
#define PNG_FILTER_H

/* png_filter.h — PNG scanline filter reconstruction (RFC 2083 section 6).
 *
 * One row at a time: `row` is reconstructed in place, given the previous
 * reconstructed row and the bytes-per-pixel of the colour type. Keeping this
 * separate from the chunk/zlib plumbing is what makes the filter maths testable
 * on its own.
 */

#include <stddef.h>
#include <stdint.h>

/* filter: 0 none, 1 sub, 2 up, 3 average, 4 paeth. prev may be NULL for the
 * first row (treated as zeros). Returns 0, or -1 on an unknown filter type. */
int png_unfilter_row(uint8_t filter, uint8_t *row, const uint8_t *prev,
                     size_t len, size_t bpp);

#endif /* PNG_FILTER_H */
