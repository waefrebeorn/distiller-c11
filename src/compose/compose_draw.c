/* compose_draw.c — rectangles, rounded rectangles, rules, icons, region invert.
 *
 * All of it paints with the current pen (canvas_set_pen), so an inverted band
 * is "fill black, set pen white, draw the same shapes".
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

static long rr_dist(size_t px, size_t py, long x0, long y0, long x1, long y1,
                    long r)
{
    long cx = (long)px < x0 + r ? x0 + r : ((long)px > x1 - r ? x1 - r : (long)px);
    long cy = (long)py < y0 + r ? y0 + r : ((long)py > y1 - r ? y1 - r : (long)py);
    long dx = (long)px - cx;
    long dy = (long)py - cy;
    return dx * dx + dy * dy - r * r;
}

void canvas_fill_round_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h,
                            size_t r)
{
    if (ctx == NULL || w == 0 || h == 0) {
        return;
    }
    if (r == 0) {
        canvas_fill_rect(ctx, x, y, w, h);
        return;
    }
    if (r * 2 > w) {
        r = w / 2;
    }
    if (r * 2 > h) {
        r = h / 2;
    }
    const long x0 = (long)x, y0 = (long)y;
    const long x1 = (long)(x + w - 1), y1 = (long)(y + h - 1);
    const size_t yend = (y + h < ctx->height) ? y + h : ctx->height;
    const size_t xend = (x + w < ctx->width) ? x + w : ctx->width;
    for (size_t py = y; py < yend; ++py) {
        for (size_t px = x; px < xend; ++px) {
            if (rr_dist(px, py, x0, y0, x1, y1, (long)r) <= 0) {
                ctx->data[py * ctx->width + px] = ctx->pen;
            }
        }
    }
}

void canvas_round_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h,
                       size_t r, size_t t)
{
    if (ctx == NULL || w == 0 || h == 0) {
        return;
    }
    if (t == 0) {
        t = 1;
    }
    if (r == 0) {
        canvas_rect(ctx, x, y, w, h, t);
        return;
    }
    if (r * 2 > w) {
        r = w / 2;
    }
    if (r * 2 > h) {
        r = h / 2;
    }
    const long x0 = (long)x, y0 = (long)y;
    const long x1 = (long)(x + w - 1), y1 = (long)(y + h - 1);
    const long outer = (long)r * (long)r;
    const long inner_r = (long)r - (long)t;
    const long inner = inner_r > 0 ? inner_r * inner_r : -1;
    const size_t yend = (y + h < ctx->height) ? y + h : ctx->height;
    const size_t xend = (x + w < ctx->width) ? x + w : ctx->width;
    for (size_t py = y; py < yend; ++py) {
        for (size_t px = x; px < xend; ++px) {
            long d = rr_dist(px, py, x0, y0, x1, y1, (long)r);
            if (d > 0) {
                continue; /* outside the rounded shape */
            }
            int on_edge = (long)px < x0 + (long)t || (long)px > x1 - (long)t ||
                          (long)py < y0 + (long)t || (long)py > y1 - (long)t;
            if (!on_edge && inner >= 0) {
                /* in a corner region? then check the inner radius */
                long cx = (long)px < x0 + (long)r
                              ? x0 + (long)r
                              : ((long)px > x1 - (long)r ? x1 - (long)r : (long)px);
                long cy = (long)py < y0 + (long)r
                              ? y0 + (long)r
                              : ((long)py > y1 - (long)r ? y1 - (long)r : (long)py);
                long dx = (long)px - cx, dy = (long)py - cy;
                on_edge = (dx * dx + dy * dy) > inner;
            }
            if (on_edge) {
                ctx->data[py * ctx->width + px] = ctx->pen;
            }
        }
    }
    (void)outer;
}

int canvas_draw_icon(canvas *ctx, const uint8_t *bits,
                     size_t x, size_t y, size_t w, size_t h)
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
