#ifndef COMPOSE_INTERNAL_H
#define COMPOSE_INTERNAL_H

/* compose_internal.h — private to src/compose/. NOT a public header.
 *
 * The 1-bit surface behind opaque `canvas`, the shared font table and the one
 * pixel helper. Consumers see compose.h only.
 *
 * File map:
 *   compose_core.c   lifecycle, buffer access, pen, whole-canvas invert
 *   compose_text.c   the 5x7 font, glyph blit, text metrics/alignment
 *   compose_draw.c   rects, rules, icons, region invert
 *   compose_round.c  rounded rects, filled and outlined, over one shared box
 *
 * Pixel convention: 0 = black ink, 255 = paper. Every drawing call writes the
 * current pen; pack_bits() maps nonzero -> 1 = white.
 */

#include <stddef.h>
#include <stdint.h>

#include "compose.h"

struct canvas {
    size_t width;
    size_t height;
    uint8_t pen;
    uint8_t *data;
};

/* The 5x7 font: 5 columns per glyph, bit n of a column = row n (bit0 = top). */
extern const uint8_t compose_font5x7[95][5];

/* One pixel with the current pen, bounds-checked. */
static inline void compose_put(canvas *ctx, size_t x, size_t y)
{
    if (x < ctx->width && y < ctx->height) {
        ctx->data[y * ctx->width + x] = ctx->pen;
    }
}

/* Draw one glyph at (x,y) scaled by `scale` (compose_font.c). */
void compose_blit_glyph(canvas *ctx, unsigned char ch, size_t x, size_t y,
                        unsigned scale);

#endif /* COMPOSE_INTERNAL_H */
