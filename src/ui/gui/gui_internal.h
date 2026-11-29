#ifndef GUI_INTERNAL_H
#define GUI_INTERNAL_H

/* gui_internal.h — private to src/ui/gui/. NOT a public header.
 *
 * File map:
 *   gui_core.c    lifecycle, menu ownership, navigation, button edge detection
 *   gui_render.c  layout maths and the packed-frame render (composes the rest)
 *   gui_row.c     one menu row: band, label, icon
 *   gui_header.c  header strip: title, battery gauge, link icon, rule
 */

#include "gui.h"
#include "../../compose/compose.h"
#include "../../eink/eink.h"

struct gui_shell {
    size_t width;
    size_t height;
    gui_menu_item *items;
    size_t count;
    size_t selected;
    uint8_t last_button;
    int battery_pct; /* -1 unknown */
    int wifi_ok;     /* -1 unknown */
    char ip[16];     /* empty when unknown: the header then draws nothing */
    eink_frame *pipe; /* dither + pack scratch, owned for the shell's life */
};

typedef struct gui_layout {
    size_t margin;
    size_t header_y;
    size_t header_scale;
    size_t rule_y;
    size_t rule_t;
    size_t rows_top;
    size_t pitch;
    size_t box_h;
    size_t box_r;
    size_t box_t;
    size_t label_x;
    size_t label_scale;
    size_t icon_x;
} gui_layout;

/* Layout for a surface of `count` rows. */
void gui_layout_for(const gui_shell *g, size_t count, gui_layout *l);

/* One menu row. inverted = solid rounded band with white glyphs. */
void gui_draw_row(canvas *c, const gui_layout *l, const gui_menu_item *item,
                  size_t box_y, int inverted);

/* Title, vitals and the rule under them. Draws nothing for a value it does not
 * know: battery -1 draws no gauge, wifi -1 draws the icon slashed. */
void gui_draw_header(canvas *c, const gui_shell *g, const gui_layout *l);

#endif /* GUI_INTERNAL_H */
