/* gui_header.c — the header strip: title, battery gauge, link icon, rule.
 *
 * Kept separate from the rows because it is the only part of the frame that
 * reports state rather than offering a choice, and because its rule is a
 * negative one: a value that is not known must draw nothing. There is no fuel
 * gauge on this unit (probed at 0x55 on six buses, silent), so the battery path
 * is exercised only by tests and by units that do have one — which is exactly
 * why the "unknown" case has to be explicit rather than defaulting to 0 %.
 */

#include "gui_internal.h"

#include <string.h>

#include "icons.h"

void gui_draw_header(canvas *c, const gui_shell *g, const gui_layout *l)
{
    canvas_set_pen(c, 0);
    /* The address takes the title's place when it is known — v1's top bar did the
     * same, and "where is this thing on the network" is worth more than the word
     * DISTILLER. It only takes the place if it fits at the title's scale; a clipped
     * IP is worse than none, and the indicators to its right must keep their room. */
    const size_t icons_w = 22 + GUI_LINK_W + 12;
    const size_t room = (g->width > l->margin * 2 + icons_w)
                            ? g->width - l->margin * 2 - icons_w
                            : 0;
    const size_t ip_w = strlen(g->ip) * 6 * l->header_scale;
    const int show_ip = (g->ip[0] != '\0' && ip_w <= room);
    const char *title = show_ip ? g->ip : "DISTILLER";
    canvas_draw_text_bold(c, title, l->margin + 2, l->header_y,
                          (unsigned)l->header_scale);

    /* Both indicators stay right-aligned and are laid out right to left:
     * battery first, then the link icon, each skipped when unknown. */
    const size_t bat_w = 22, bat_h = 10;
    size_t cursor = g->width > l->margin ? g->width - l->margin : l->margin;
    if (g->battery_pct >= 0) {
        const size_t bat_x = (cursor > bat_w) ? cursor - bat_w : l->margin;
        const int pct = g->battery_pct > 100 ? 100 : g->battery_pct;
        canvas_rect(c, bat_x, l->header_y + 2, bat_w - 2, bat_h, 1);
        const size_t inner = (bat_w - 6) * (size_t)pct / 100;
        if (inner > 0) {
            canvas_fill_rect(c, bat_x + 2, l->header_y + 4, inner, bat_h - 4);
        }
        canvas_fill_rect(c, bat_x + bat_w - 2, l->header_y + 5, 2, bat_h - 6); /* nub */
        cursor = bat_x;
    }

    const size_t icon_x =
        (cursor > GUI_LINK_W + 2) ? cursor - GUI_LINK_W - 4 : l->margin;
    canvas_draw_icon(c, gui_icon_link, icon_x, l->header_y, GUI_LINK_W, GUI_LINK_H);
    if (g->wifi_ok == 0) {
        /* Link down: the same icon with a slash through it. */
        for (size_t d = 0; d < GUI_LINK_H; ++d) {
            canvas_set_pen(c, 255);
            canvas_vline(c, icon_x + d, l->header_y + d, 1, 1);
        }
        canvas_set_pen(c, 0);
    }
    /* wifi_ok < 0 means unknown: the icon alone, no claim either way. */

    canvas_hline(c, l->margin, l->rule_y,
                 (g->width > 2 * l->margin) ? g->width - 2 * l->margin : g->width,
                 l->rule_t);
}
