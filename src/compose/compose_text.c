/* compose_text.c — text placement: runs, weight, metrics and alignment.
 *
 * The font itself and the glyph blit live in compose_font.c; this file decides
 * where runs of text go and how wide they are, so callers never do their own
 * centring arithmetic (which is how the two sides of the menu drifted apart).
 */

#include "compose_internal.h"

#include <string.h>

int canvas_draw_text_n(canvas *ctx, const char *text, size_t n,
                       size_t x, size_t y, unsigned scale)
{
    if (ctx == NULL || text == NULL || scale == 0) {
        return -1;
    }
    if (scale > 4) {
        scale = 4;
    }
    size_t cx = x;
    size_t cy = y;
    for (size_t i = 0; i < n && text[i] != '\0'; ++i) {
        unsigned char ch = (unsigned char)text[i];
        if (ch == '\n') {
            cx = x;
            cy += CANVAS_LINE_H * scale;
            continue;
        }
        compose_blit_glyph(ctx, ch, cx, cy, scale);
        cx += CANVAS_GLYPH_ADV * scale;
    }
    return 0;
}

int canvas_draw_text(canvas *ctx, const char *text,
                     size_t x, size_t y, unsigned scale)
{
    if (text == NULL) {
        return -1;
    }
    return canvas_draw_text_n(ctx, text, (size_t)-1, x, y, scale);
}

int canvas_draw_text_bold(canvas *ctx, const char *text,
                          size_t x, size_t y, unsigned scale)
{
    if (ctx == NULL || text == NULL || scale == 0) {
        return -1;
    }
    if (canvas_draw_text_n(ctx, text, (size_t)-1, x, y, scale) != 0) {
        return -1;
    }
    return canvas_draw_text_n(ctx, text, (size_t)-1, x + 1, y, scale);
}

size_t canvas_text_width(const char *text, unsigned scale)
{
    if (text == NULL || scale == 0) {
        return 0;
    }
    size_t n = strlen(text);
    if (n == 0) {
        return 0;
    }
    return (n * CANVAS_GLYPH_ADV - 1) * scale;
}

size_t canvas_text_height(unsigned scale)
{
    return scale ? CANVAS_GLYPH_H * scale : 0;
}

int canvas_draw_text_right(canvas *ctx, const char *text,
                           size_t x_right, size_t y, unsigned scale)
{
    if (ctx == NULL || text == NULL) {
        return -1;
    }
    size_t w = canvas_text_width(text, scale);
    size_t x = (x_right > w) ? x_right - w : 0;
    return canvas_draw_text(ctx, text, x, y, scale);
}

int canvas_draw_text_center(canvas *ctx, const char *text,
                            size_t x0, size_t w, size_t y, unsigned scale)
{
    if (ctx == NULL || text == NULL) {
        return -1;
    }
    size_t tw = canvas_text_width(text, scale);
    size_t x = x0 + (w > tw ? (w - tw) / 2 : 0);
    return canvas_draw_text(ctx, text, x, y, scale);
}

unsigned canvas_fit_scale(const char *text, size_t max_w, unsigned max_scale)
{
    if (text == NULL || max_scale == 0) {
        return 0;
    }
    if (max_scale > 4) {
        max_scale = 4;
    }
    for (unsigned s = max_scale; s > 0; --s) {
        if (canvas_text_width(text, s) <= max_w) {
            return s;
        }
    }
    return 0;
}
