/* compose_text.c — the 5x7 bitmap font, glyph blit, text metrics and alignment.
 *
 * The table is COLUMN-major (5 bytes = 5 columns, bit0 = top row). Reading it
 * row-major transposes every glyph to 7x5 — that was a shipped bug; the axis
 * assertions in tests/test_compose.c pin it.
 */

#include "compose_internal.h"

#include <string.h>

const uint8_t compose_font5x7[95][5] = {
    /* 32 space */ {0, 0, 0, 0, 0},
    /* 33 ! */     {0, 0, 95, 0, 0},
    /* 34 " */     {0, 7, 0, 7, 0},
    /* 35 # */     {20, 127, 20, 127, 20},
    /* 36 $ */     {36, 42, 127, 42, 18},
    /* 37 % */     {35, 19, 8, 100, 97},
    /* 38 & */     {54, 73, 85, 34, 80},
    /* 39 ' */     {0, 5, 3, 0, 0},
    /* 40 ( */     {0, 28, 34, 65, 0},
    /* 41 ) */     {0, 65, 34, 28, 0},
    /* 42 * */     {84, 56, 127, 56, 84},
    /* 43 + */     {8, 8, 62, 8, 8},
    /* 44 , */     {0, 80, 48, 0, 0},
    /* 45 - */     {8, 8, 8, 8, 8},
    /* 46 . */     {0, 96, 96, 0, 0},
    /* 47 / */     {32, 16, 8, 4, 2},
    /* 48 0 */     {62, 81, 73, 69, 62},
    /* 49 1 */     {0, 66, 127, 64, 0},
    /* 50 2 */     {66, 97, 81, 73, 70},
    /* 51 3 */     {33, 65, 69, 75, 49},
    /* 52 4 */     {24, 20, 18, 127, 16},
    /* 53 5 */     {39, 69, 69, 69, 57},
    /* 54 6 */     {60, 74, 73, 73, 48},
    /* 55 7 */     {1, 113, 9, 5, 3},
    /* 56 8 */     {54, 73, 73, 73, 54},
    /* 57 9 */     {6, 73, 73, 41, 62},
    /* 58 : */     {0, 54, 54, 0, 0},
    /* 59 ; */     {0, 86, 54, 0, 0},
    /* 60 < */     {0, 8, 20, 34, 65},
    /* 61 = */     {20, 20, 20, 20, 20},
    /* 62 > */     {65, 34, 20, 8, 0},
    /* 63 ? */     {2, 1, 81, 9, 6},
    /* 64 @ */     {50, 73, 121, 65, 62},
    /* 65 A */     {126, 17, 17, 17, 126},
    /* 66 B */     {127, 73, 73, 73, 54},
    /* 67 C */     {62, 65, 65, 65, 34},
    /* 68 D */     {127, 65, 65, 34, 28},
    /* 69 E */     {127, 73, 73, 73, 65},
    /* 70 F */     {127, 9, 9, 1, 1},
    /* 71 G */     {62, 65, 65, 81, 50},
    /* 72 H */     {127, 8, 8, 8, 127},
    /* 73 I */     {0, 65, 127, 65, 0},
    /* 74 J */     {32, 64, 65, 63, 1},
    /* 75 K */     {127, 8, 20, 34, 65},
    /* 76 L */     {127, 64, 64, 64, 64},
    /* 77 M */     {127, 2, 12, 2, 127},
    /* 78 N */     {127, 4, 8, 16, 127},
    /* 79 O */     {62, 65, 65, 65, 62},
    /* 80 P */     {127, 9, 9, 9, 6},
    /* 81 Q */     {62, 65, 81, 33, 94},
    /* 82 R */     {127, 9, 25, 41, 70},
    /* 83 S */     {70, 73, 73, 73, 49},
    /* 84 T */     {1, 1, 127, 1, 1},
    /* 85 U */     {63, 64, 64, 64, 63},
    /* 86 V */     {31, 32, 64, 32, 31},
    /* 87 W */     {127, 32, 24, 32, 127},
    /* 88 X */     {99, 20, 8, 20, 99},
    /* 89 Y */     {3, 4, 120, 4, 3},
    /* 90 Z */     {97, 81, 73, 69, 67},
    /* 91 [ */     {0, 127, 65, 65, 0},
    /* 92 \ */     {2, 4, 8, 16, 32},
    /* 93 ] */     {0, 65, 65, 127, 0},
    /* 94 ^ */     {4, 2, 1, 2, 4},
    /* 95 _ */     {64, 64, 64, 64, 64},
    /* 96 ` */     {0, 1, 2, 4, 0},
    /* 97 a */     {32, 84, 84, 84, 120},
    /* 98 b */     {127, 72, 68, 68, 56},
    /* 99 c */     {56, 68, 68, 68, 32},
    /* 100 d */    {56, 68, 68, 72, 127},
    /* 101 e */    {56, 84, 84, 84, 24},
    /* 102 f */    {8, 126, 9, 1, 2},
    /* 103 g */    {12, 82, 82, 82, 62},
    /* 104 h */    {127, 8, 4, 4, 120},
    /* 105 i */    {0, 68, 125, 64, 0},
    /* 106 j */    {32, 64, 68, 62, 4},
    /* 107 k */    {127, 16, 40, 68, 0},
    /* 108 l */    {0, 65, 127, 64, 0},
    /* 109 m */    {124, 4, 24, 4, 120},
    /* 110 n */    {124, 8, 4, 4, 120},
    /* 111 o */    {56, 68, 68, 68, 56},
    /* 112 p */    {124, 20, 20, 20, 8},
    /* 113 q */    {8, 20, 20, 24, 124},
    /* 114 r */    {124, 8, 4, 4, 8},
    /* 115 s */    {72, 84, 84, 84, 32},
    /* 116 t */    {4, 63, 68, 64, 32},
    /* 117 u */    {60, 64, 64, 32, 124},
    /* 118 v */    {28, 32, 64, 32, 28},
    /* 119 w */    {60, 64, 48, 64, 60},
    /* 120 x */    {68, 40, 16, 40, 68},
    /* 121 y */    {12, 80, 80, 80, 60},
    /* 122 z */    {68, 100, 84, 76, 68},
    /* 123 { */    {0, 8, 54, 65, 0},
    /* 124 | */    {0, 0, 127, 0, 0},
    /* 125 } */    {0, 65, 54, 8, 0},
    /* 126 ~ */    {16, 8, 16, 32, 16},
};

static void draw_glyph(canvas *ctx, unsigned char ch, size_t x, size_t y,
                       unsigned scale)
{
    if (ch < 32 || ch > 126) {
        ch = ' ';
    }
    const uint8_t *glyph = compose_font5x7[ch - 32];
    for (size_t col = 0; col < CANVAS_GLYPH_W; ++col) {
        uint8_t bits = glyph[col];
        for (size_t row = 0; row < CANVAS_GLYPH_H; ++row) {
            if ((bits >> row) & 1u) {
                for (unsigned sy = 0; sy < scale; ++sy) {
                    for (unsigned sx = 0; sx < scale; ++sx) {
                        compose_put(ctx, x + col * scale + sx, y + row * scale + sy);
                    }
                }
            }
        }
    }
}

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
        draw_glyph(ctx, ch, cx, cy, scale);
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
