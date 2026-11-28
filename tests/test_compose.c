/* test_compose.c — unit tests for the compose module. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compose/compose.h"

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
        failures++; \
    } \
} while (0)

int main(void)
{
    canvas *c = canvas_create(100, 50);
    CHECK(c != NULL, "create");
    CHECK(canvas_width(c) == 100 && canvas_height(c) == 50, "dims");

    /* initial: all white */
    uint8_t *d = canvas_data(c);
    int allwhite = 1;
    for (int i = 0; i < 100 * 50; i++) if (d[i] != 255) allwhite = 0;
    CHECK(allwhite, "starts white");

    /* fill_rect paints black */
    canvas_fill_rect(c, 10, 10, 5, 5);
    CHECK(d[10 * 100 + 10] == 0, "rect pixel black");
    CHECK(d[0] == 255, "outside rect white");

    /* draw text: 'I' = {0,65,127,65,0} — five COLUMNS with bit0 = top row.
     * The stem is column x=2 rows 0..6 with serifs at x=1/x=3 on rows 0 and
     * 6, and the whole glyph is 5 wide x 7 tall. Reading the table row-major
     * (the shipped bug) transposed every glyph to 7x5 — these pin the axes. */
    canvas *t = canvas_create(20, 10);
    canvas_draw_text(t, "I", 0, 0, 1);
    uint8_t *td = canvas_data(t);
    CHECK(td[0 * 20 + 2] == 0, "I stem top (row0,col2) black");
    CHECK(td[3 * 20 + 2] == 0, "I stem middle (row3,col2) black");
    CHECK(td[6 * 20 + 2] == 0, "I stem bottom (row6,col2) black");
    CHECK(td[3 * 20 + 1] == 255, "I serif row3 col1 white");
    CHECK(td[7 * 20 + 2] == 255, "glyph is 7 px tall, row7 clean");
    CHECK(td[3 * 20 + 5] == 255, "glyph is 5 px wide, col5 clean");

    /* 'L' = {127,64,64,64,64}: left column full height, bottom row across */
    canvas *tl = canvas_create(20, 10);
    canvas_draw_text(tl, "L", 0, 0, 1);
    uint8_t *ld = canvas_data(tl);
    CHECK(ld[0 * 20 + 0] == 0, "L left column top black");
    CHECK(ld[6 * 20 + 4] == 0, "L bottom bar right end black");
    CHECK(ld[3 * 20 + 4] == 255, "L interior above the bar stays white");
    canvas_free(tl);

    /* metrics */
    CHECK(canvas_text_width("DISTILLER", 2) == 106, "text width = (9*6-1)*2");
    CHECK(canvas_text_height(2) == 14, "text height = 7*2");
    CHECK(canvas_fit_scale("DISTILLER", 60, 2) == 1, "fit_scale shrinks to 1");
    canvas_free(t);

    /* invert flips everything */
    canvas_invert(c);
    CHECK(d[10 * 100 + 10] == 255, "invert: black->white");
    CHECK(d[0] == 0, "invert: white->black");

    /* NULL safety */
    CHECK(canvas_draw_text(NULL, "x", 0, 0, 1) == -1, "null canvas");
    CHECK(canvas_draw_text(c, NULL, 0, 0, 1) == -1, "null text");
    CHECK(canvas_draw_text(c, "x", 0, 0, 0) == -1, "scale 0");

    canvas_free(c);
    if (failures == 0) {
        printf("test_compose: ALL PASS\n");
        return 0;
    }
    printf("test_compose: %d FAILURES\n", failures);
    return 1;
}
