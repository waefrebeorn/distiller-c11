/* gui_render.c — layout maths, per-row drawing, the packed-frame render.
 *
 * The layout is derived from the surface, so the same code renders the real
 * 240x416 panel and the wider frames tools/dump_frame.c emits for inspection.
 */

#include "gui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../compose/compose.h"
#include "../../dither/dither.h"
#include "../../pack/pack.h"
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

static const uint8_t *icon_for(const char *label)
{
    static const struct {
        const char *needle;
        const uint8_t *bits;
    } table[] = {
        {"WIFI", gui_icon_wifi},       {"NET", gui_icon_wifi},
        {"WLAN", gui_icon_wifi},       {"CAMERA", gui_icon_camera},
        {"PHOTO", gui_icon_camera},    {"AUDIO", gui_icon_audio},
        {"SPEECH", gui_icon_audio},    {"VOICE", gui_icon_audio},
        {"DISPLAY", gui_icon_gallery}, {"GALLERY", gui_icon_gallery},
        {"IMAGE", gui_icon_gallery},   {"TEXT", gui_icon_text},
        {"NOTE", gui_icon_text},
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); ++i) {
        if (strstr(label, table[i].needle) != NULL) {
            return table[i].bits;
        }
    }
    return gui_icon_text;
}

void gui_draw_row(canvas *c, const gui_layout *l, const gui_menu_item *item,
                     size_t box_y, int inverted)
{
    const size_t cw = canvas_width(c);
    const size_t box_x = l->margin;
    const size_t box_w = (cw > 2 * l->margin) ? cw - 2 * l->margin : cw;

    canvas_set_pen(c, 0);
    if (inverted) {
        canvas_fill_round_rect(c, box_x, box_y, box_w, l->box_h, l->box_r);
    } else {
        canvas_round_rect(c, box_x, box_y, box_w, l->box_h, l->box_r, l->box_t);
    }
    canvas_set_pen(c, inverted ? 255 : 0);

    /* label: shrink to scale 1 rather than run into the icon column */
    const size_t max_w = (l->icon_x > l->label_x + 6) ? l->icon_x - 6 - l->label_x
                                                      : box_w;
    unsigned scale = canvas_fit_scale(item->label, max_w, (unsigned)l->label_scale);
    if (scale == 0) {
        scale = 1;
    }
    const size_t th = canvas_text_height(scale);
    const size_t ty = box_y + ((l->box_h > th) ? (l->box_h - th) / 2 : 0);
    canvas_draw_text_bold(c, item->label, l->label_x, ty, scale);

    /* icon, vertically centred in the band */
    const size_t iy = box_y + ((l->box_h > GUI_ICON_H) ? (l->box_h - GUI_ICON_H) / 2 : 0);
    canvas_draw_icon(c, icon_for(item->label), l->icon_x, iy, GUI_ICON_W, GUI_ICON_H);

    canvas_set_pen(c, 0);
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

    /* Header: title + vitals, then a rule under it. */
    canvas_set_pen(c, 0);
    canvas_draw_text_bold(c, "DISTILLER", l.margin + 2, l.header_y,
                          (unsigned)l.header_scale);
    /* Link icon, then the battery gauge to its right. Both stay right-aligned
     * and both are skipped when their value is unknown. */
    const size_t bat_w = 22, bat_h = 10;
    size_t cursor = g->width > l.margin ? g->width - l.margin : l.margin;
    if (g->battery_pct >= 0) {
        const size_t bat_x = (cursor > bat_w) ? cursor - bat_w : l.margin;
        const int pct = g->battery_pct > 100 ? 100 : g->battery_pct;
        canvas_rect(c, bat_x, l.header_y + 2, bat_w - 2, bat_h, 1);
        const size_t inner = (bat_w - 6) * (size_t)pct / 100;
        if (inner > 0) {
            canvas_fill_rect(c, bat_x + 2, l.header_y + 4, inner, bat_h - 4);
        }
        canvas_fill_rect(c, bat_x + bat_w - 2, l.header_y + 5, 2, bat_h - 6); /* nub */
        cursor = bat_x;
    }
    if (g->wifi_ok != 0) { /* -1 unknown: show the icon, no claim either way */
        const size_t icon_x = (cursor > GUI_ICON_W + 2) ? cursor - GUI_ICON_W - 4
                                                        : l.margin;
        canvas_draw_icon(c, gui_icon_wifi, icon_x, l.header_y, GUI_ICON_W, GUI_ICON_H);
    } else {
        /* Link down: the same icon with a slash through it. */
        const size_t icon_x = (cursor > GUI_ICON_W + 2) ? cursor - GUI_ICON_W - 4
                                                        : l.margin;
        canvas_draw_icon(c, gui_icon_wifi, icon_x, l.header_y, GUI_ICON_W, GUI_ICON_H);
        for (size_t d = 0; d < GUI_ICON_H; ++d) {
            canvas_set_pen(c, 255);
            canvas_vline(c, icon_x + d, l.header_y + d, 1, 1);
        }
        canvas_set_pen(c, 0);
    }
    canvas_hline(c, l.margin, l.rule_y,
                 (g->width > 2 * l.margin) ? g->width - 2 * l.margin : g->width,
                 l.rule_t);

    /* Rows. */
    for (size_t i = 0; i < g->count; i++) {
        const size_t box_y = l.rows_top + i * l.pitch;
        if (box_y + 4 >= g->height) {
            break;
        }
        gui_draw_row(c, &l, &g->items[i], box_y, i == g->selected);
    }

    /* dither + pack. The shell paints pure 0/255 so the dither pass is a
     * no-op here; it stays in the chain because full-frame image apps reuse
     * this path with grayscale content. */
    dither_ctx *d = dither_create(g->width, g->height);
    if (d == NULL) {
        canvas_free(c);
        return -1;
    }
    uint8_t *raw = malloc(g->width * g->height);
    if (raw == NULL) {
        dither_free(d);
        canvas_free(c);
        return -1;
    }
    dither_bayer8(d, canvas_data(c), raw);
    pack_ctx *p = pack_create(g->width, g->height);
    if (p == NULL) {
        free(raw);
        dither_free(d);
        canvas_free(c);
        return -1;
    }
    pack_bits(p, raw, packed_out);
    pack_free(p);
    free(raw);
    dither_free(d);
    canvas_free(c);
    return 0;
}
