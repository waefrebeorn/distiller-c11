/* compose_round.c — rounded rectangles: filled, and outlined with a border.
 *
 * Split out of compose_draw.c when the pair grew past the file budget, and it earns
 * the split: both shapes share a box (clamped radius, four edges, clipped loop
 * bounds) and an arc-centre helper, and both measure inside/outside from that one
 * place. The plain rectangles and rules stayed behind in compose_draw.c.
 */

#include "compose_internal.h"

/* Everything both shapes need: the radius clamped to the box, the four edges, and
 * the clipped loop bounds. Two copies of this block is two chances for the two
 * shapes to disagree about what "the same box" means. */
typedef struct {
    long x0, y0, x1, y1;
    size_t xend, yend;
    size_t r;
} round_box;

static round_box box_of(const canvas *ctx, size_t x, size_t y, size_t w, size_t h,
                        size_t r)
{
    if (r * 2 > w) {
        r = w / 2;
    }
    if (r * 2 > h) {
        r = h / 2;
    }
    round_box b;
    b.r = r;
    b.x0 = (long)x;
    b.y0 = (long)y;
    b.x1 = (long)(x + w - 1);
    b.y1 = (long)(y + h - 1);
    b.yend = (y + h < ctx->height) ? y + h : ctx->height;
    b.xend = (x + w < ctx->width) ? x + w : ctx->width;
    return b;
}

/* Offset from the pixel to the centre of the corner arc it belongs to, clamped into
 * that arc's quadrant. The outer and the inner radius test both measure from here,
 * which is why the inner test no longer carries its own copy of the clamping. */
static void corner_delta(size_t px, size_t py, const round_box *b, long r, long *dx,
                         long *dy)
{
    const long cx = (long)px < b->x0 + r ? b->x0 + r
                    : ((long)px > b->x1 - r ? b->x1 - r : (long)px);
    const long cy = (long)py < b->y0 + r ? b->y0 + r
                    : ((long)py > b->y1 - r ? b->y1 - r : (long)py);
    *dx = (long)px - cx;
    *dy = (long)py - cy;
}

/* Negative inside the rounded shape, positive outside it. */
static long rr_dist(size_t px, size_t py, const round_box *b)
{
    long dx = 0, dy = 0;
    const long r = (long)b->r;
    corner_delta(px, py, b, r, &dx, &dy);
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
    const round_box b = box_of(ctx, x, y, w, h, r);
    for (size_t py = y; py < b.yend; ++py) {
        for (size_t px = x; px < b.xend; ++px) {
            if (rr_dist(px, py, &b) <= 0) {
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
    const round_box b = box_of(ctx, x, y, w, h, r);
    const long inner_r = (long)b.r - (long)t;
    const long inner = inner_r > 0 ? inner_r * inner_r : -1;
    for (size_t py = y; py < b.yend; ++py) {
        for (size_t px = x; px < b.xend; ++px) {
            if (rr_dist(px, py, &b) > 0) {
                continue; /* outside the rounded shape */
            }
            int on_edge = (long)px < b.x0 + (long)t || (long)px > b.x1 - (long)t ||
                          (long)py < b.y0 + (long)t || (long)py > b.y1 - (long)t;
            if (!on_edge && inner >= 0) {
                /* in a corner region? then measure against the inner radius from
                 * the same arc centre, one border width in */
                long dx = 0, dy = 0;
                corner_delta(px, py, &b, (long)b.r, &dx, &dy);
                on_edge = (dx * dx + dy * dy) > inner;
            }
            if (on_edge) {
                ctx->data[py * ctx->width + px] = ctx->pen;
            }
        }
    }
}
