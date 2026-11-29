/* compose_draw.c — rectangles, rounded rectangles, rules, icons, region invert.
 *
 * All of it paints with the current pen (canvas_set_pen), so an inverted band
 * is "fill black, set pen white, draw the same shapes". Bitmap blits (icons,
 * region invert) are compose_bitmap.c.
 */

#include "compose_internal.h"

#include <string.h>

void canvas_fill_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h)
{
    if (ctx == NULL || w == 0 || h == 0) {
        return;
    }
    const size_t x1 = (x + w < ctx->width) ? x + w : ctx->width;
    const size_t y1 = (y + h < ctx->height) ? y + h : ctx->height;
    for (size_t yy = y; yy < y1; ++yy) {
        for (size_t xx = x; xx < x1; ++xx) {
            ctx->data[yy * ctx->width + xx] = ctx->pen;
        }
    }
}

void canvas_hline(canvas *ctx, size_t x, size_t y, size_t w, size_t t)
{
    if (t == 0) {
        t = 1;
    }
    canvas_fill_rect(ctx, x, y, w, t);
}

void canvas_vline(canvas *ctx, size_t x, size_t y, size_t h, size_t t)
{
    if (t == 0) {
        t = 1;
    }
    canvas_fill_rect(ctx, x, y, t, h);
}

void canvas_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h, size_t t)
{
    if (ctx == NULL || w == 0 || h == 0) {
        return;
    }
    if (t == 0) {
        t = 1;
    }
    if (t * 2 >= w || t * 2 >= h) { /* degenerate: just fill */
        canvas_fill_rect(ctx, x, y, w, h);
        return;
    }
    canvas_fill_rect(ctx, x, y, w, t);                     /* top */
    canvas_fill_rect(ctx, x, y + h - t, w, t);             /* bottom */
    canvas_fill_rect(ctx, x, y + t, t, h - 2 * t);         /* left */
    canvas_fill_rect(ctx, x + w - t, y + t, t, h - 2 * t); /* right */
}
