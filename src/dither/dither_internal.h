#ifndef DITHER_INTERNAL_H
#define DITHER_INTERNAL_H

/* dither_internal.h — private to src/dither/. NOT a public header.
 *
 * File map:
 *   dither_core.c       lifecycle, plus the stateless threshold kernel
 *   dither_bayer.c      the 8x8 ordered matrix and its kernel
 *   dither_fs.c         Floyd-Steinberg error diffusion (needs row scratch)
 *
 * The three kernels share one context because the caller picks the algorithm at
 * runtime (eink_set_dither_mode); only FS needs scratch, and it is allocated once
 * per context so a photo does not re-allocate two float rows per frame.
 *
 * dither_threshold() lives in dither_core.c on purpose: it is a three-line loop
 * with no scratch, and a file whose entire content is that loop would be noise
 * rather than organisation.
 */

#include "dither.h"

#include <stddef.h>

struct dither_ctx {
    size_t width;
    size_t height;
    /* scratch for FS error diffusion (float, one row + next row) */
    float *err_cur;
    float *err_next;
};

#endif /* DITHER_INTERNAL_H */
