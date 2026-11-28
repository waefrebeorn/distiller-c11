/* compose_bitmap.c — bitmap blits: 1-bpp icons and whole-region inversion.
 *
 * Separate from the shape drawing in compose_draw.c because these are the two
 * operations that move existing bits rather than painting a geometric figure:
 * a blit walks a source bitmap, an invert flips a rectangle's bytes in place.
 * Both are used when a band is already painted and now needs content or a
 * highlight on it.
 */

#include "compose_internal.h"

int canvas_draw_icon(canvas *ctx, const uint8_t *bits, size_t x, size_t y,
                     size_t w, size_t h)
{
    if (ctx == NULL || bits == NULL || w == 0 || h == 0 || (w % 8) != 0) {
        return -1;
    }
    const size_t stride = w / 8;
    for (size_t iy = 0; iy < h; ++iy) {
        for (size_t ix = 0; ix < w; ++ix) {
            uint8_t byte = bits[iy * stride + ix / 8];
            if ((byte >> (7 - (ix % 8))) & 1u) {
                compose_put(ctx, x + ix, y + iy);
            }
        }
    }
    return 0;
}

void canvas_invert_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h)
{
    if (ctx == NULL || w == 0 || h == 0) {
        return;
    }
    const size_t x1 = (x + w < ctx->width) ? x + w : ctx->width;
    const size_t y1 = (y + h < ctx->height) ? y + h : ctx->height;
    for (size_t yy = y; yy < y1; ++yy) {
        for (size_t xx = x; xx < x1; ++xx) {
            ctx->data[yy * ctx->width + xx] =
                (uint8_t)(255 - ctx->data[yy * ctx->width + xx]);
        }
    }
}
