/* dither_fs.c — Floyd-Steinberg error diffusion.
 *
 * The one dither here that carries state between pixels: each quantisation error
 * is pushed 7/16 right, 3/16 down-left, 5/16 down and 1/16 down-right. Two float
 * rows hold it, which is what the context's scratch is for.
 *
 * Used for greyscale content that needs tone rather than structure (the 4G
 * experiments), not for the menu: diffusion on a partial e-paper refresh leaves
 * a mottled look where ordered dithering leaves a clean pattern.
 */

#include "dither_internal.h"

#include <string.h>

int dither_floyd_steinberg(dither_ctx *ctx, const uint8_t *src, uint8_t *dst)
{
    if (ctx == NULL || src == NULL || dst == NULL) {
        return -1;
    }
    const size_t w = ctx->width;
    const size_t h = ctx->height;

    /* err_next holds accumulated diffusion for the row below; err_cur is the
     * current row's, which rolls on each pass. */
    float *err = ctx->err_cur;
    float *nxt = ctx->err_next;

    memset(err, 0, w * sizeof(float));
    memset(nxt, 0, w * sizeof(float));

    for (size_t y = 0; y < h; ++y) {
        const uint8_t *srow = src + y * w;
        uint8_t *drow = dst + y * w;

        for (size_t x = 0; x < w; ++x) {
            const float old_pixel = (float)srow[x] + err[x];
            const uint8_t new_pixel = (old_pixel > 128.0f) ? 255 : 0;
            const float error = old_pixel - (float)new_pixel;
            drow[x] = new_pixel;

            if (x + 1 < w) { /* right 7/16 */
                err[x + 1] += error * (7.0f / 16.0f);
            }
            if (x > 0) { /* down-left 3/16 */
                nxt[x - 1] += error * (3.0f / 16.0f);
            }
            nxt[x] += error * (5.0f / 16.0f); /* down 5/16 */
            if (x + 1 < w) { /* down-right 1/16 */
                nxt[x + 1] += error * (1.0f / 16.0f);
            }
        }

        float *tmp = err;
        err = nxt;
        nxt = tmp;
        memset(nxt, 0, w * sizeof(float));
    }

    return 0;
}
