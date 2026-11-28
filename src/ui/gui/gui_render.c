/* gui_render.c — layout maths and the packed-frame render.
 *
 * The layout is derived from the surface, so the same code renders the real
 * 240x416 panel and the wider frames tools/dump_frame.c emits for inspection.
 * The drawing itself is split by what changes: gui_header.c for the state strip,
 * gui_row.c for a selectable band; this file lays them out and packs the frame.
 */

#include "gui_internal.h"

#include <stdlib.h>
#include <string.h>

#include "icons.h"

void gui_layout_for(const gui_shell *g, size_t count, gui_layout *l)
{
    const int wide = g->width >= 200;
    memset(l, 0, sizeof(*l));
    l->margin = wide ? 8 : 4;
    l->header_y = l->margin;
    l->header_scale = wide ? 2 : 1;
    l->rule_y = l->header_y + CANVAS_GLYPH_H * l->header_scale + 6;
    l->rule_t = 2;
    l->rows_top = l->rule_y + 6;
    const size_t rows_bottom = (g->height > l->margin) ? g->height - l->margin : g->height;
    const size_t span = (rows_bottom > l->rows_top) ? rows_bottom - l->rows_top : 0;
    l->pitch = count ? span / count : span;
    l->box_h = (l->pitch > 6) ? l->pitch - 6 : l->pitch; /* 6 px gap */
    l->box_r = 8;
    l->box_t = 2;
    l->label_x = l->margin + 12;
    l->label_scale = wide ? 2 : 1;
    l->icon_x = (g->width > l->margin + 12 + GUI_ICON_W)
                    ? g->width - l->margin - 12 - GUI_ICON_W
                    : l->margin;
}

int gui_shell_render(gui_shell *g, uint8_t *packed_out)
{
    if (g == NULL || packed_out == NULL || g->count == 0) {
        return -1;
    }
    canvas *c = canvas_create(g->width, g->height);
    if (c == NULL) {
        return -1;
    }
    gui_layout l;
    gui_layout_for(g, g->count, &l);

    gui_draw_header(c, g, &l);
    for (size_t i = 0; i < g->count; i++) {
        const size_t box_y = l.rows_top + i * l.pitch;
        if (box_y + 4 >= g->height) {
            break;
        }
        gui_draw_row(c, &l, &g->items[i], box_y, i == g->selected);
    }

    /* dither + pack through the one pipeline in the tree (src/eink). The shell
     * paints pure 0/255 so the bayer pass is a no-op on the content, but the
     * chain has to be the same one photo apps use — two hand-rolled copies of
     * "dither, then pack" is how they drift apart. */
    if (eink_render_gray(g->pipe, canvas_data(c), packed_out) < 0) {
        canvas_free(c);
        return -1;
    }
    canvas_free(c);
    return 0;
}
