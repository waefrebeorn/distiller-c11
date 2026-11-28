/* dither_bayer.c — the 8x8 ordered matrix and its kernel.
 *
 * Ordered dithering is the right choice for this panel's UI: it is deterministic
 * (the same frame always produces the same bytes, so it can be hash-compared),
 * it has no error to carry, and its regular pattern survives the partial
 * waveform without the cross-hatch that diffusion produces on a slow e-paper
 * refresh. Photos use it too, which is why it is the default everywhere.
 */

#include "dither_internal.h"

#include <stdint.h>

/* 8x8 Bayer matrix (values 0..63). */
static const uint8_t BAYER8[64] = {
     0, 32,  8, 40,  2, 34, 10, 42,
    48, 16, 56, 24, 50, 18, 58, 26,
    12, 44,  4, 36, 14, 46,  6, 38,
    60, 28, 52, 20, 62, 30, 54, 22,
     3, 35, 11, 43,  1, 33,  9, 41,
    51, 19, 59, 27, 49, 17, 57, 25,
    15, 47,  7, 39, 13, 45,  5, 37,
    63, 31, 55, 23, 61, 29, 53, 21,
};

int dither_bayer8(dither_ctx *ctx, const uint8_t *src, uint8_t *dst)
{
    if (ctx == NULL || src == NULL || dst == NULL) {
        return -1;
    }
    const size_t w = ctx->width;
    const size_t h = ctx->height;

    for (size_t y = 0; y < h; ++y) {
        const uint8_t *srow = src + y * w;
        uint8_t *drow = dst + y * w;
        const uint8_t *brow = BAYER8 + (y & 7) * 8;
        for (size_t x = 0; x < w; ++x) {
            /* Bayer threshold: 0..63 -> scaled 0..255-ish (x4) */
            const int thresh = (int)brow[x & 7] * 4;
            drow[x] = (srow[x] > thresh) ? 255 : 0;
        }
    }
    return 0;
}
