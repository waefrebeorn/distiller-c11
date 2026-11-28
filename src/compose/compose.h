#ifndef COMPOSE_H
#define COMPOSE_H

/* compose.h — text/canvas composition for the e-ink (C11).
 *
 * A 1-bit drawing surface plus a 5x7 bitmap font. No external font files,
 * no deps — fully self-contained.
 *
 * Conventions (these match pack.h and the panel RAM):
 *   canvas pixel 0   = black ink
 *   canvas pixel 255 = white paper (canvas starts white)
 *   pack_bits() maps nonzero -> 1 = white, 0 -> black.
 *
 * Every drawing call paints with the current PEN (see canvas_set_pen), so an
 * inverted row is "fill black, set pen to white, draw the same shapes".
 */

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Font metrics: glyph box is 5x7 px, one column of tracking, so a scale-s
 * character advances 6*s px and is 7*s px tall. '\n' advances 9*s px. */
#define CANVAS_GLYPH_W 5u
#define CANVAS_GLYPH_H 7u
#define CANVAS_GLYPH_ADV 6u
#define CANVAS_LINE_H 9u

typedef struct canvas canvas;

/* Create a canvas w x h, initialized to white (255). */
canvas *canvas_create(size_t width, size_t height);
void canvas_free(canvas *ctx);

/* Raw buffer access (w*h bytes, row-major). */
uint8_t *canvas_data(canvas *ctx);
size_t canvas_width(const canvas *ctx);
size_t canvas_height(const canvas *ctx);

/* Fill the whole canvas with a value (0 = black, 255 = white). */
void canvas_clear(canvas *ctx, uint8_t value);

/* Ink value used by every subsequent drawing call. Default 0 (black). */
void canvas_set_pen(canvas *ctx, uint8_t value);
uint8_t canvas_pen(const canvas *ctx);

/* Text. Glyphs are column-major (bit0 = top row), leftmost pixel at x.
 * Returns 0 on success, -1 on bad args. */
int canvas_draw_text(canvas *ctx, const char *text,
                     size_t x, size_t y, unsigned scale);

/* Same, but only the first n characters. */
int canvas_draw_text_n(canvas *ctx, const char *text, size_t n,
                       size_t x, size_t y, unsigned scale);

/* Pseudo-bold: the glyph plus a 1 px copy at x+1. Reads better on a 1-bit
 * panel at scale 1-2 without carrying a second font. */
int canvas_draw_text_bold(canvas *ctx, const char *text,
                          size_t x, size_t y, unsigned scale);

/* Measured width/height of a string in pixels (no trailing tracking). */
size_t canvas_text_width(const char *text, unsigned scale);
size_t canvas_text_height(unsigned scale);

/* Right-aligned at x_right (exclusive right edge); centered in [x0,x0+w). */
int canvas_draw_text_right(canvas *ctx, const char *text,
                           size_t x_right, size_t y, unsigned scale);
int canvas_draw_text_center(canvas *ctx, const char *text,
                            size_t x0, size_t w, size_t y, unsigned scale);

/* Largest scale in [1,max_scale] at which text fits max_w px (0 if none). */
unsigned canvas_fit_scale(const char *text, size_t max_w, unsigned max_scale);

/* Rectangles. All clipped to the canvas. */
void canvas_fill_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h);
void canvas_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h, size_t t);
void canvas_fill_round_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h,
                            size_t r);
void canvas_round_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h,
                       size_t r, size_t t);

/* Rules. */
void canvas_hline(canvas *ctx, size_t x, size_t y, size_t w, size_t t);
void canvas_vline(canvas *ctx, size_t x, size_t y, size_t h, size_t t);

/* 1-bit icon blit: MSB-first rows (bit7 of byte0 = x=0), w a multiple of 8,
 * 1 = ink painted with the current pen. */
int canvas_draw_icon(canvas *ctx, const uint8_t *bits,
                     size_t x, size_t y, size_t w, size_t h);

/* Invert a region (paper<->ink), clipped. */
void canvas_invert_rect(canvas *ctx, size_t x, size_t y, size_t w, size_t h);

/* Invert the whole canvas (255<->0). */
void canvas_invert(canvas *ctx);

#ifdef __cplusplus
}
#endif

#endif /* COMPOSE_H */
